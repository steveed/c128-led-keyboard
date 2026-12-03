#include "web.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "auth.h"
#include "core.h"
#include "keymap.h"
#include "mcp.h"
#include "ota.h"
#include "setup.h"
#include "wifi.h"
#include "cJSON.h"
#include "lwip/sockets.h"
#include "usbkbd.h"

static const char *TAG = "web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const char keymap_html_start[] asm("_binary_keymap_html_start");
extern const char keymap_html_end[] asm("_binary_keymap_html_end");
extern const char setup_html_start[] asm("_binary_setup_html_start");
extern const char setup_html_end[] asm("_binary_setup_html_end");

// did this request come in on the setup network (the dongle's own, 192.168.4.1)?
static bool on_setup_net(httpd_req_t *req)
{
    struct sockaddr_in6 a;
    socklen_t l = sizeof a;
    if (getsockname(httpd_req_to_sockfd(req), (struct sockaddr *)&a, &l) != 0) return false;
    // httpd listens on IPv6, so IPv4 arrives mapped: ::ffff:192.168.4.1
    const uint8_t *b = (const uint8_t *)&a.sin6_addr;
    if (a.sin6_family == AF_INET6) return b[12] == 192 && b[13] == 168 && b[14] == 4 && b[15] == 1;
    const struct sockaddr_in *v4 = (const struct sockaddr_in *)&a;
    return ntohl(v4->sin_addr.s_addr) == 0xC0A80401;
}

static esp_err_t to_setup(httpd_req_t *req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/setup");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, NULL, 0);
}

// The server has one task, so a request that types would leave it deaf until the typing ended,
// cancel included.  Requests that type go to a worker instead (httpd's async handlers keep the
// connection), and the server stays free for quick ones: status, cancel, the page, MCP's
// initialize and tools/list.  Jobs run one at a time in arrival order; each is stamped with the
// cancel count when it arrives, so a cancel also drops what is queued.
typedef struct {
    httpd_req_t *req;          // the async copy
    char *body;
    size_t len;
    bool mcp;
    uint32_t gen;
} job_t;

static QueueHandle_t jobs;
#define MAX_BODY 32768
#define MAX_JOBS 4

static esp_err_t page(httpd_req_t *req)
{
    if (setup_active() && on_setup_net(req)) return to_setup(req);
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    // EMBED_TXTFILES adds a NUL, which the page doesn't want
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

static esp_err_t keymap_page(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, keymap_html_start, keymap_html_end - keymap_html_start - 1);
}

// every route but the page wants "Authorization: Bearer <token>"; false = 401 already sent
static bool authorized(httpd_req_t *req)
{
    char hdr[48] = "";
    if (httpd_req_get_hdr_value_len(req, "Authorization") < sizeof hdr)
        httpd_req_get_hdr_value_str(req, "Authorization", hdr, sizeof hdr);
    if (auth_check(hdr)) return true;
    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Bearer");
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "err not signed in: sign in with the password on the web page (POST /api/login), or send the key as Authorization: Bearer <key>\n");
    return false;
}

// the whole body, malloc'd and NUL-ended; NULL after answering an error
static char *read_body(httpd_req_t *req, size_t *len)
{
    if (req->content_len > MAX_BODY) {
        httpd_resp_send_err(req, HTTPD_413_CONTENT_TOO_LARGE, "request too large");
        return NULL;
    }
    char *body = malloc(req->content_len + 1);
    if (!body) { httpd_resp_send_500(req); return NULL; }
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) { free(body); return NULL; }
        got += r;
    }
    body[got] = 0;
    *len = got;
    return body;
}

#define STATUS_LEN 256
static void put_copy(void *ctx, const char *s) { strlcpy(ctx, s, STATUS_LEN); }

static esp_err_t status(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char cmd_line[] = "status", reply[STATUS_LEN] = "";
    core_exec(cmd_line, put_copy, reply);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_sendstr(req, reply);
}

static esp_err_t cancel(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char cmd_line[] = "cancel", reply[STATUS_LEN] = "";
    bool queued = uxQueueMessagesWaiting(jobs) > 0;
    core_exec(cmd_line, put_copy, reply);
    httpd_resp_set_type(req, "text/plain");
    if (queued && strstr(reply, "nothing")) strlcpy(reply, "ok cancelled", sizeof reply);
    return httpd_resp_sendstr(req, reply);
}

// ---- the keymap page's data --------------------------------------------------------------------

// GET /api/keymap: the map in use, every named PC key, and the C128's keys
//   {"layout":"symbolic","keys":[["Esc",9,"esc"],...],"map":[[usage,"name","entry","shifted",key,mods,key,mods,changed],...]}
// keys: each C128 key's legend, code and name in an entry.  Legends hold no quote or backslash.
static esp_err_t keymap_json(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    char buf[256];
    snprintf(buf, sizeof buf, "{\"layout\":\"%s\",\"keys\":[", hidmap_layout_name(usbkbd_layout()));
    httpd_resp_sendstr_chunk(req, buf);
    bool first = true;
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            if (!KEY_NAMES[r][c] || KEY_HOST[r][c] == HOST_NONE) continue;
            char name[32];
            hidmap_format((hm_entry_t){KEY_HOST[r][c], 0}, name, sizeof name);
            snprintf(buf, sizeof buf, "%s[\"%s\",%d,\"%s\"]", first ? "" : ",", KEY_NAMES[r][c], KEY_HOST[r][c], name);
            httpd_resp_sendstr_chunk(req, buf);
            first = false;
        }
    httpd_resp_sendstr_chunk(req, "],\"map\":[");
    const hm_map_t *m = usbkbd_map(false), *d = usbkbd_map(true);
    first = true;
    for (int u = HM_FIRST_NAMED; u <= HM_LAST_NAMED; u++) {
        const char *name = hidmap_usage_name(u);
        if (!name) continue;
        char a[40], b[40];
        hm_entry_t e0 = m->e[u][0], e1 = m->e[u][1];
        hidmap_format(e0, a, sizeof a);
        hidmap_format(e1, b, sizeof b);
        bool changed = memcmp(m->e[u], d->e[u], sizeof m->e[u]) != 0;
        snprintf(buf, sizeof buf, "%s[%d,\"%s\",\"%s\",\"%s\",%d,%d,%d,%d,%d]", first ? "" : ",", u, name, a, b,
                 e0.key, e0.mods, e1.key, e1.mods, changed);
        httpd_resp_sendstr_chunk(req, buf);
        first = false;
    }
    httpd_resp_sendstr_chunk(req, "]}");
    return httpd_resp_sendstr_chunk(req, NULL);
}

// What the USB keyboard holds now: GET /api/kbd, and pushed on /api/live
//   {"kbd":1,"layout":"symbolic","held":[4,31],"mods":2,"m":[0,0,...],"last":31}
static void kbd_state(char *buf, size_t size)
{
    uint8_t held[HM_MAX_HELD], mods, last;
    uint16_t m[8];
    int n;
    usbkbd_live(held, &n, &mods, m, &last);
    size_t l = (size_t)snprintf(buf, size, "{\"kbd\":%d,\"layout\":\"%s\",\"held\":[", usbkbd_connected(),
                                hidmap_layout_name(usbkbd_layout()));
    for (int i = 0; i < n; i++) l += (size_t)snprintf(buf + l, size - l, "%s%d", i ? "," : "", held[i]);
    l += (size_t)snprintf(buf + l, size - l, "],\"mods\":%d,\"m\":[", mods);
    for (int i = 0; i < 8; i++) l += (size_t)snprintf(buf + l, size - l, "%s%d", i ? "," : "", m[i]);
    snprintf(buf + l, size - l, "],\"last\":%d}", last);
}

static esp_err_t kbd_json(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char buf[200];
    kbd_state(buf, sizeof buf);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_sendstr(req, buf);
}

// /api/live: a WebSocket the keymap page keeps open.  A browser can't put a header on one, so
// the first message is the token; after that the dongle sends kbd_state each time the keyboard
// changes.  Changes arrive on the keyboard's task and are sent from the server's own (httpd's
// work queue), one send pending at a time: a burst collapses into the latest state.
static httpd_handle_t server;
#define MAX_LIVE 4
static int live_fd[MAX_LIVE];            // 0 = free
static volatile bool live_pending;

static void live_send(int fd)
{
    char buf[200];
    kbd_state(buf, sizeof buf);
    httpd_ws_frame_t f = {.type = HTTPD_WS_TYPE_TEXT, .payload = (uint8_t *)buf, .len = strlen(buf), .final = true};
    httpd_ws_send_frame_async(server, fd, &f);
}

static void live_push(void *arg)
{
    live_pending = false;
    for (int i = 0; i < MAX_LIVE; i++) {
        if (!live_fd[i]) continue;
        if (httpd_ws_get_fd_info(server, live_fd[i]) != HTTPD_WS_CLIENT_WEBSOCKET) { live_fd[i] = 0; continue; }
        live_send(live_fd[i]);
    }
}

static void live_changed(void)
{
    if (!server || live_pending) return;
    live_pending = true;
    if (httpd_queue_work(server, live_push, NULL) != ESP_OK) live_pending = false;
}

static esp_err_t live(httpd_req_t *req)
{
    if (req->method == HTTP_GET) return ESP_OK;          // the handshake
    uint8_t buf[64];
    httpd_ws_frame_t f = {.payload = buf};
    if (httpd_ws_recv_frame(req, &f, 0) != ESP_OK) return ESP_FAIL;
    if (f.len >= sizeof buf - 8) return ESP_FAIL;
    if (httpd_ws_recv_frame(req, &f, f.len) != ESP_OK) return ESP_FAIL;
    if (f.type != HTTPD_WS_TYPE_TEXT) return ESP_OK;
    char hdr[48];
    snprintf(hdr, sizeof hdr, "Bearer %.*s", (int)f.len, (char *)buf);
    if (!auth_check(hdr)) return ESP_FAIL;               // closes it
    int fd = httpd_req_to_sockfd(req), slot = -1;
    for (int i = 0; i < MAX_LIVE; i++) {
        if (live_fd[i] == fd) { slot = i; break; }
        if (slot < 0 && (!live_fd[i] || httpd_ws_get_fd_info(server, live_fd[i]) != HTTPD_WS_CLIENT_WEBSOCKET)) slot = i;
    }
    if (slot < 0) return ESP_FAIL;                       // too many open
    live_fd[slot] = fd;
    live_send(fd);
    return ESP_OK;
}

// POST /api/ota: a dongle app image (build-dongle/c128-dongle.bin) as the body.  Written into the
// other app slot as it arrives, checked, then booted a second after "ok installed <version>".
// It runs on the server's task, so the page and status wait while it uploads (some seconds).
static esp_err_t ota_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    httpd_resp_set_type(req, "text/plain");
    static char buf[4096];                // off the server task's stack; one upload at a time
    char err[120];
    if (!ota_write_begin(req->content_len, err, sizeof err)) goto fail;
    size_t left = req->content_len;
    while (left) {
        int r = httpd_req_recv(req, buf, left < sizeof buf ? left : sizeof buf);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) { ota_write_abort(); return ESP_FAIL; }      // the client went away
        if (!ota_write(buf, (size_t)r, err, sizeof err)) {
            // drain what is left so the client reads the answer, not a reset
            while ((left -= (size_t)r) && (r = httpd_req_recv(req, buf, left < sizeof buf ? left : sizeof buf)) > 0) {}
            goto fail;
        }
        left -= (size_t)r;
    }
    char version[40];
    if (!ota_write_end(version, sizeof version, err, sizeof err)) goto fail;
    snprintf(buf, sizeof buf, "ok installed %s, restarting\n", version);
    httpd_resp_sendstr(req, buf);
    ota_restart_later(1000);
    return ESP_OK;
fail:
    snprintf(buf, sizeof buf, "err %s\n", err);
    httpd_resp_set_status(req, "400 Bad Request");
    return httpd_resp_sendstr(req, buf);
}

// ---- setup mode (main/setup.h): no token, but only while it runs ---------------------------------

static esp_err_t send_json(httpd_req_t *req, cJSON *j)
{
    char *s = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    esp_err_t e = httpd_resp_sendstr(req, s ? s : "{}");
    cJSON_free(s);
    return e;
}

// only while setup mode runs, and only from the dongle's own network: someone on the home
// network can't set the password in the minutes after PAIR is held
static bool setup_open(httpd_req_t *req)
{
    if (setup_active() && on_setup_net(req)) return true;
    httpd_resp_set_status(req, "403 Forbidden");
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, setup_active() ? "setup is only on the dongle's own network\n"
                                           : "setup mode is off: hold PAIR on the dongle for 3 seconds\n");
    return false;
}

static esp_err_t setup_page(httpd_req_t *req)
{
    if (!setup_active() || !on_setup_net(req)) {                       // over: the normal page
        httpd_resp_set_status(req, "302 Found");
        httpd_resp_set_hdr(req, "Location", "/");
        return httpd_resp_send(req, NULL, 0);
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, setup_html_start, setup_html_end - setup_html_start - 1);
}

// GET /api/setup/scan: {"nets":[["homenet",-52,true],...]}, strongest first
static esp_err_t setup_scan(httpd_req_t *req)
{
    if (!setup_open(req)) return ESP_OK;
    static wifi_net_t nets[20];
    int n = wifi_scan(nets, 20);
    cJSON *j = cJSON_CreateObject(), *a = cJSON_AddArrayToObject(j, "nets");
    for (int i = 0; i < n; i++) {
        cJSON *e = cJSON_CreateArray();
        cJSON_AddItemToArray(e, cJSON_CreateString(nets[i].ssid));
        cJSON_AddItemToArray(e, cJSON_CreateNumber(nets[i].rssi));
        cJSON_AddItemToArray(e, cJSON_CreateBool(nets[i].secure));
        cJSON_AddItemToArray(a, e);
    }
    return send_json(req, j);
}

// POST /api/setup/join {"ssid":"homenet","password":"...","admin":"..."}: a trial join, which
// /api/setup/state follows; admin, the dongle's own password, is set at once (needed if there is
// none yet, optional after)
static esp_err_t setup_join(httpd_req_t *req)
{
    if (!setup_open(req)) return ESP_OK;
    char body[384] = "";
    int n = req->content_len < sizeof body ? httpd_req_recv(req, body, req->content_len) : -1;
    cJSON *in = n > 0 ? cJSON_ParseWithLength(body, n) : NULL;
    const char *ssid = cJSON_GetStringValue(cJSON_GetObjectItem(in, "ssid"));
    const char *pass = cJSON_GetStringValue(cJSON_GetObjectItem(in, "password"));
    const char *admin = cJSON_GetStringValue(cJSON_GetObjectItem(in, "admin"));
    cJSON *j = cJSON_CreateObject();
    if (!ssid || !*ssid || strlen(ssid) > 32 || (pass && strlen(pass) > 63)) {
        cJSON_AddStringToObject(j, "error", "a network name (up to 32 characters) and its password (up to 63)");
    } else if (!(admin && *admin) && !auth_has_password()) {
        cJSON_AddStringToObject(j, "error", "choose a password for the dongle");
    } else if (admin && *admin && !auth_set_password(admin)) {
        cJSON_AddStringToObject(j, "error", "the dongle's password: 8 to 64 characters");
    } else {
        wifi_try(ssid, pass ? pass : "");
        cJSON_AddBoolToObject(j, "ok", true);
    }
    cJSON_Delete(in);
    return send_json(req, j);
}

// GET /api/setup/state: {"ap":"C128-Dongle-3F2A","left":540,"network":"homenet","ip":"10.0.0.128",
//   "join":"idle|trying|joined|failed","why":"...","password":true}
static esp_err_t setup_state(httpd_req_t *req)
{
    if (!setup_open(req)) return ESP_OK;
    static const char *const JOIN[] = {"idle", "trying", "joined", "failed"};
    char why[48], net[64];
    wifi_try_t t = wifi_try_state(why, sizeof why);
    wifi_describe(net, sizeof net);               // "off", "connecting homenet", "10.0.0.128 homenet"
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "ap", wifi_ap_name());
    cJSON_AddNumberToObject(j, "left", setup_seconds_left());
    cJSON_AddStringToObject(j, "join", JOIN[t]);
    if (why[0]) cJSON_AddStringToObject(j, "why", why);
    char *sp = strchr(net, ' ');
    if (sp) {
        *sp = 0;
        cJSON_AddStringToObject(j, "network", sp + 1);
    }
    if (wifi_up() && t != WIFI_TRY_TRYING) cJSON_AddStringToObject(j, "ip", net);
    cJSON_AddBoolToObject(j, "password", auth_has_password());
    return send_json(req, j);
}

// ---- signing in (main/auth.h) -------------------------------------------------------------------

// POST /api/login, the password as the body: "ok <token>", or 401 "err ..."
static esp_err_t login(httpd_req_t *req)
{
    char pw[AUTH_PASSWORD_MAX + 2] = "";
    int n = req->content_len <= AUTH_PASSWORD_MAX ? httpd_req_recv(req, pw, req->content_len) : -1;
    if (n >= 0) pw[n] = 0;
    while (n > 0 && (pw[n - 1] == '\n' || pw[n - 1] == '\r')) pw[--n] = 0;
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    if (!auth_has_password()) {
        httpd_resp_set_status(req, "401 Unauthorized");
        return httpd_resp_sendstr(req, "err no password set yet: hold PAIR on the dongle for 3 seconds to set one\n");
    }
    int wait = 0;
    const char *t = n > 0 ? auth_login(pw, &wait) : NULL;
    memset(pw, 0, sizeof pw);
    char reply[96];
    if (t) {
        snprintf(reply, sizeof reply, "ok %s\n", t);
        return httpd_resp_sendstr(req, reply);
    }
    httpd_resp_set_status(req, "401 Unauthorized");
    if (wait > 1) snprintf(reply, sizeof reply, "err too many wrong passwords: wait %d s\n", wait);
    else snprintf(reply, sizeof reply, "err wrong password\n");
    return httpd_resp_sendstr(req, reply);
}

// POST /api/password {"old":"...","new":"..."}, signed in: a new password, and so a new token
// ("ok <token>"), which signs out every other browser and MCP client
static esp_err_t password(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char body[200] = "";
    int n = req->content_len < sizeof body ? httpd_req_recv(req, body, req->content_len) : -1;
    cJSON *in = n > 0 ? cJSON_ParseWithLength(body, n) : NULL;
    memset(body, 0, sizeof body);
    const char *old = cJSON_GetStringValue(cJSON_GetObjectItem(in, "old"));
    const char *nw = cJSON_GetStringValue(cJSON_GetObjectItem(in, "new"));
    int wait;
    char reply[96];
    httpd_resp_set_type(req, "text/plain");
    if (auth_has_password() && (!old || !auth_login(old, &wait))) {
        httpd_resp_set_status(req, "403 Forbidden");
        snprintf(reply, sizeof reply, "err the current password is wrong\n");
    } else if (!nw || !auth_set_password(nw)) {
        httpd_resp_set_status(req, "400 Bad Request");
        snprintf(reply, sizeof reply, "err a new password of %d to %d characters\n", AUTH_PASSWORD_MIN, AUTH_PASSWORD_MAX);
    } else {
        snprintf(reply, sizeof reply, "ok %s\n", auth_token());
    }
    cJSON_Delete(in);
    return httpd_resp_sendstr(req, reply);
}

// anything else, in setup mode on the setup network: the setup page (phones' captive checks)
static esp_err_t not_found(httpd_req_t *req, httpd_err_code_t err)
{
    if (setup_active() && on_setup_net(req)) return to_setup(req);
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Nothing matches the given URI");
    return ESP_FAIL;
}

// a job for the worker; answers busy if the queue is full
static esp_err_t queue_job(httpd_req_t *req, char *body, size_t len, bool mcp)
{
    httpd_req_t *copy;
    if (httpd_req_async_handler_begin(req, &copy) != ESP_OK) {
        free(body);
        return httpd_resp_send_500(req);
    }
    job_t j = {.req = copy, .body = body, .len = len, .mcp = mcp, .gen = core_cancel_gen()};
    if (xQueueSend(jobs, &j, 0) != pdTRUE) {
        httpd_resp_set_status(copy, "503 Service Unavailable");
        httpd_resp_sendstr(copy, mcp ? "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32000,\"message\":\"busy\"}}"
                                     : "err busy: too much queued\n");
        httpd_req_async_handler_complete(copy);
        free(body);
    }
    return ESP_OK;
}

// ---- /api/cmd: protocol lines, replies streamed as they finish ---------------------------------

static void put_chunk(void *ctx, const char *s)
{
    httpd_req_t *req = ctx;
    httpd_resp_send_chunk(req, s, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(req, "\n", 1);
}

static void run_cmd(job_t *j)
{
    httpd_resp_set_type(j->req, "text/plain");
    httpd_resp_set_hdr(j->req, "Cache-Control", "no-cache");
    char *save = NULL;
    for (char *l = strtok_r(j->body, "\r\n", &save); l; l = strtok_r(NULL, "\r\n", &save)) {
        if (core_cancel_gen() != j->gen) { put_chunk(j->req, "err cancelled"); continue; }
        if (strlen(l) > 4095) { put_chunk(j->req, "err line too long"); continue; }
        if (core_exec(l, put_chunk, j->req) == P_RAW) put_chunk(j->req, "err raw is for the USB console only");
    }
    httpd_resp_send_chunk(j->req, NULL, 0);
}

static esp_err_t cmd(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    size_t len;
    char *body = read_body(req, &len);
    if (!body) return ESP_OK;
    return queue_job(req, body, len, false);
}

// ---- MCP --------------------------------------------------------------------------------------

static void mcp_exec(char *l, mcp_out_fn out, void *ctx) { core_exec(l, out, ctx); }

static void mcp_type(const char *text, size_t len, bool capitals, mcp_out_fn out, void *ctx)
{
    core_lock();                               // the case swap is for this text only
    bool was = core_swap_case();
    core_set_swap_case(capitals);
    core_type(text, len, out, ctx);
    core_set_swap_case(was);
    core_unlock();
}

static const mcp_backend_t BACKEND = {mcp_exec, mcp_type};

static esp_err_t mcp_send(httpd_req_t *req, char *resp)
{
    if (!resp) {                               // a notification
        httpd_resp_set_status(req, "202 Accepted");
        return httpd_resp_send(req, NULL, 0);
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t err = httpd_resp_sendstr(req, resp);
    free(resp);
    return err;
}

static void run_mcp(job_t *j)
{
    char *resp = core_cancel_gen() != j->gen ? mcp_cancelled(j->body, j->len) : mcp_handle(j->body, j->len, &BACKEND);
    mcp_send(j->req, resp);
}

static esp_err_t mcp_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    size_t len;
    char *body = read_body(req, &len);
    if (!body) return ESP_OK;
    if (!mcp_is_quick(body, len)) return queue_job(req, body, len, true);
    char *resp = mcp_handle(body, len, &BACKEND);
    free(body);
    return mcp_send(req, resp);
}

// no server-to-client stream (the transport lets a server refuse one)
static esp_err_t mcp_get(httpd_req_t *req)
{
    httpd_resp_set_status(req, "405 Method Not Allowed");
    httpd_resp_set_hdr(req, "Allow", "POST");
    return httpd_resp_send(req, NULL, 0);
}

static void worker(void *arg)
{
    for (;;) {
        job_t j;
        xQueueReceive(jobs, &j, portMAX_DELAY);
        if (j.mcp) run_mcp(&j);
        else run_cmd(&j);
        free(j.body);
        httpd_req_async_handler_complete(j.req);
    }
}

void web_start(void)
{
    // setup mode and joining a network both start it, from different tasks: only the first does
    static portMUX_TYPE once_mux = portMUX_INITIALIZER_UNLOCKED;
    static bool once;
    portENTER_CRITICAL(&once_mux);
    bool first = !once;
    once = true;
    portEXIT_CRITICAL(&once_mux);
    if (!first) return;
    // browsers and MCP clients drop kept-alive connections whenever they like, which httpd
    // reports as "error in recv : 104" (ECONNRESET) at warning level: routine, not a fault
    esp_log_level_set("httpd_txrx", ESP_LOG_ERROR);
    jobs = xQueueCreate(MAX_JOBS, sizeof(job_t));
    xTaskCreate(worker, "web-worker", 8192, NULL, 5, NULL);

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.recv_wait_timeout = 30;
    cfg.send_wait_timeout = 30;
    cfg.max_open_sockets = 7;
    cfg.max_uri_handlers = 20;
    cfg.lru_purge_enable = true;               // a client that went away doesn't hold a socket
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "no web server");
        return;
    }
    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page},
        {.uri = "/keymap", .method = HTTP_GET, .handler = keymap_page},
        {.uri = "/api/keymap", .method = HTTP_GET, .handler = keymap_json},
        {.uri = "/api/kbd", .method = HTTP_GET, .handler = kbd_json},
        {.uri = "/api/live", .method = HTTP_GET, .handler = live, .is_websocket = true},
        {.uri = "/setup", .method = HTTP_GET, .handler = setup_page},
        {.uri = "/api/setup/scan", .method = HTTP_GET, .handler = setup_scan},
        {.uri = "/api/setup/join", .method = HTTP_POST, .handler = setup_join},
        {.uri = "/api/setup/state", .method = HTTP_GET, .handler = setup_state},
        {.uri = "/api/login", .method = HTTP_POST, .handler = login},
        {.uri = "/api/password", .method = HTTP_POST, .handler = password},
        {.uri = "/api/status", .method = HTTP_GET, .handler = status},
        {.uri = "/api/cmd", .method = HTTP_POST, .handler = cmd},
        {.uri = "/api/cancel", .method = HTTP_POST, .handler = cancel},
        {.uri = "/api/ota", .method = HTTP_POST, .handler = ota_post},
        {.uri = "/mcp", .method = HTTP_POST, .handler = mcp_post},
        {.uri = "/mcp", .method = HTTP_GET, .handler = mcp_get},
    };
    for (unsigned i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(server, &uris[i]);
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, not_found);
    usbkbd_on_change(live_changed);
    ESP_LOGI(TAG, "listening on port 80");
}
