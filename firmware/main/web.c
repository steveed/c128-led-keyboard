#include "web.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "cJSON.h"
#include "lwip/sockets.h"
#include "auth.h"
#include "leds.h"
#include "locks.h"
#include "ota.h"
#include "setup.h"
#include "wifi.h"

static const char *TAG = "web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const char setup_html_start[] asm("_binary_setup_html_start");
extern const char setup_html_end[] asm("_binary_setup_html_end");

// did this request come in on the setup network (the keyboard's own, 192.168.4.1)?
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

static esp_err_t page(httpd_req_t *req)
{
    if (setup_active() && on_setup_net(req)) return to_setup(req);
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    // EMBED_TXTFILES adds a NUL, which the page doesn't want
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
}

// ---- the LEDs, the locks and the page's state --------------------------------------------------

// The most the page may set the LEDs' current cap to.  The board's 5 V comes in on one connector
// pin good for about 1 A, which the ESP32 shares (docs/rev3-power-bodge.md); the console allows more.
#define WEB_CAP_MAX 800

// a small JSON body, or NULL
static cJSON *read_json(httpd_req_t *req)
{
    char body[384];
    if (req->content_len == 0 || req->content_len >= sizeof body) return NULL;
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r <= 0) return NULL;
        got += (size_t)r;
    }
    return cJSON_ParseWithLength(body, got);
}

static esp_err_t bad(httpd_req_t *req, const char *why)
{
    httpd_resp_set_status(req, "400 Bad Request");
    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, why);
}

static cJSON *leds_json(void)
{
    led_settings_t s = leds_get();
    cJSON *j = cJSON_CreateObject();
    cJSON_AddNumberToObject(j, "master", s.master_bri);
    cJSON_AddNumberToObject(j, "pattern", s.pattern);
    cJSON_AddNumberToObject(j, "patternBri", s.pattern_bri);
    cJSON_AddNumberToObject(j, "speed", s.speed);
    cJSON_AddNumberToObject(j, "action", s.action);
    cJSON_AddNumberToObject(j, "actionBri", s.action_bri);
    cJSON_AddNumberToObject(j, "lockBri", s.lock_bri);
    cJSON_AddNumberToObject(j, "cap", s.cap_ma);
    cJSON_AddNumberToObject(j, "ma", leds_current_ma());
    return j;
}

static esp_err_t state(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char net[64];
    wifi_describe(net, sizeof net);
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "version", ota_version());
    cJSON_AddStringToObject(j, "wifi", net);
    cJSON_AddItemToObject(j, "leds", leds_json());
    cJSON_AddItemToObject(j, "patterns", cJSON_CreateStringArray(LED_PATTERN_NAMES, LED_PATTERNS));
    cJSON_AddItemToObject(j, "actions", cJSON_CreateStringArray(LED_ACTION_NAMES, LED_ACTIONS));
    cJSON *l = cJSON_AddObjectToObject(j, "locks");
    cJSON_AddBoolToObject(l, "shift", locks_get(LOCK_SHIFT));
    cJSON_AddBoolToObject(l, "caps", locks_get(LOCK_CAPS));
    cJSON_AddBoolToObject(l, "4080", locks_get(LOCK_4080));
    return send_json(req, j);
}

// j[name] as a number kept within lo..hi, or now if it isn't there
static int field(const cJSON *j, const char *name, int now, int lo, int hi)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, name);
    if (!cJSON_IsNumber(v)) return now;
    return v->valuedouble < lo ? lo : v->valuedouble > hi ? hi : v->valueint;
}

static esp_err_t leds_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    cJSON *j = read_json(req);
    if (!cJSON_IsObject(j)) { cJSON_Delete(j); return bad(req, "err a JSON object of LED settings\n"); }
    led_settings_t s = leds_get();
    if (cJSON_IsTrue(cJSON_GetObjectItem(j, "defaults"))) led_defaults(&s);
    s.master_bri = (uint8_t)field(j, "master", s.master_bri, 1, LED_LEVELS);
    s.pattern = (uint8_t)field(j, "pattern", s.pattern, 0, LED_PATTERNS - 1);
    s.pattern_bri = (uint8_t)field(j, "patternBri", s.pattern_bri, 1, LED_LEVELS);
    s.speed = (uint8_t)field(j, "speed", s.speed, 1, LED_SPEEDS);
    s.action = (uint8_t)field(j, "action", s.action, 0, LED_ACTIONS - 1);
    s.action_bri = (uint8_t)field(j, "actionBri", s.action_bri, 1, LED_LEVELS);
    s.lock_bri = (uint8_t)field(j, "lockBri", s.lock_bri, 1, LED_LEVELS);
    s.cap_ma = (uint16_t)field(j, "cap", s.cap_ma, 50, WEB_CAP_MAX);
    cJSON_Delete(j);
    leds_set(s);
    return send_json(req, leds_json());
}

static esp_err_t lock_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    cJSON *j = read_json(req);
    const char *w = cJSON_GetStringValue(cJSON_GetObjectItem(j, "lock"));
    const cJSON *on = cJSON_GetObjectItem(j, "on");
    int which = !w ? -1 : !strcmp(w, "shift") ? LOCK_SHIFT : !strcmp(w, "caps") ? LOCK_CAPS : !strcmp(w, "4080") ? LOCK_4080 : -1;
    bool ok = which >= 0 && cJSON_IsBool(on);
    if (ok) locks_set((lock_t)which, cJSON_IsTrue(on));
    cJSON_Delete(j);
    if (!ok) return bad(req, "err {\"lock\":\"shift|caps|4080\",\"on\":true|false}\n");
    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, "ok\n");
}

// The download runs while this waits, so the page gets no other answer meanwhile; the keys and
// the LEDs carry on.
static esp_err_t update_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    char w[12] = "", reply[180];
    if (req->content_len < sizeof w) httpd_req_recv(req, w, req->content_len);
    if (strcmp(w, "check") && strcmp(w, "install")) return bad(req, "err check or install\n");
    bool installed = ota_release(w[0] == 'i', reply, sizeof reply);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, reply);
    if (installed) ota_restart_later(1000);
    return ESP_OK;
}

// POST /api/ota: an app image (build-rev3/c128-keyboard-rev3.bin) as the body.  Written into the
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

// only while setup mode runs, and only from the keyboard's own network: someone on the home
// network can't set the password in the minutes after setup mode is started
static bool setup_open(httpd_req_t *req)
{
    if (setup_active() && on_setup_net(req)) return true;
    httpd_resp_set_status(req, "403 Forbidden");
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, setup_active() ? "setup is only on the keyboard's own network\n"
                                           : "setup mode is off: press CTRL + C= + W on the keyboard\n");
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
// /api/setup/state follows; admin, the keyboard's own password, is set at once (needed if there is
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
        cJSON_AddStringToObject(j, "error", "choose a password for the keyboard");
    } else if (admin && *admin && !auth_set_password(admin)) {
        cJSON_AddStringToObject(j, "error", "the keyboard's password: 8 to 64 characters");
    } else {
        wifi_try(ssid, pass ? pass : "");
        cJSON_AddBoolToObject(j, "ok", true);
    }
    cJSON_Delete(in);
    return send_json(req, j);
}

// GET /api/setup/state: {"ap":"C128-Keyboard-3F2A","left":540,"network":"homenet","ip":"10.0.0.128",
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
        return httpd_resp_sendstr(req, "err no password set yet: press CTRL + C= + W on the keyboard to set one\n");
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
// ("ok <token>"), which signs out every other browser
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
    // browsers drop kept-alive connections whenever they like, which httpd reports as
    // "error in recv : 104" (ECONNRESET) at warning level: routine, not a fault
    esp_log_level_set("httpd_txrx", ESP_LOG_ERROR);

    httpd_handle_t server;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.core_id = 0;                           // the key scan has core 1
    cfg.recv_wait_timeout = 30;
    cfg.send_wait_timeout = 30;
    cfg.max_open_sockets = 7;
    cfg.max_uri_handlers = 16;
    cfg.lru_purge_enable = true;               // a client that went away doesn't hold a socket
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "no web server");
        return;
    }
    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page},
        {.uri = "/api/state", .method = HTTP_GET, .handler = state},
        {.uri = "/api/leds", .method = HTTP_POST, .handler = leds_post},
        {.uri = "/api/lock", .method = HTTP_POST, .handler = lock_post},
        {.uri = "/api/login", .method = HTTP_POST, .handler = login},
        {.uri = "/api/password", .method = HTTP_POST, .handler = password},
        {.uri = "/api/ota", .method = HTTP_POST, .handler = ota_post},
        {.uri = "/api/update", .method = HTTP_POST, .handler = update_post},
        {.uri = "/setup", .method = HTTP_GET, .handler = setup_page},
        {.uri = "/api/setup/scan", .method = HTTP_GET, .handler = setup_scan},
        {.uri = "/api/setup/join", .method = HTTP_POST, .handler = setup_join},
        {.uri = "/api/setup/state", .method = HTTP_GET, .handler = setup_state},
    };
    for (unsigned i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(server, &uris[i]);
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, not_found);
    ESP_LOGI(TAG, "listening on port 80");
}
