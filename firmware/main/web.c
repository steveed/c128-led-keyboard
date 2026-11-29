#include "web.h"
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "auth.h"
#include "core.h"
#include "mcp.h"

static const char *TAG = "web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

static esp_err_t page(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    // EMBED_TXTFILES adds a NUL, which the page doesn't want
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start - 1);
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
    httpd_resp_sendstr(req, "err the token is missing or wrong (token on the USB console shows it)\n");
    return false;
}

#define STATUS_LEN 200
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

// each reply line goes out as its own chunk, so the page sees progress while a listing types
static void put_chunk(void *ctx, const char *s)
{
    httpd_req_t *req = ctx;
    httpd_resp_send_chunk(req, s, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(req, "\n", 1);
}

static char line[4096];       // one handler runs at a time (one server task)

static void run_line(httpd_req_t *req, size_t n, bool over)
{
    if (over) { put_chunk(req, "err line too long"); return; }
    line[n] = 0;
    if (core_exec(line, put_chunk, req) == P_RAW) put_chunk(req, "err raw is for the USB console only");
}

static esp_err_t cmd(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    char buf[512];
    size_t n = 0;
    bool over = false;
    int left = req->content_len;
    while (left > 0) {
        int got = httpd_req_recv(req, buf, left < (int)sizeof buf ? left : (int)sizeof buf);
        if (got == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (got <= 0) return ESP_FAIL;
        left -= got;
        for (int i = 0; i < got; i++) {
            char c = buf[i];
            if (c == '\n' || c == '\r') {
                if (n || over) run_line(req, n, over);
                n = 0;
                over = false;
            } else if (n < sizeof line - 1) {
                line[n++] = c;
            } else {
                over = true;
            }
        }
    }
    if (n || over) run_line(req, n, over);
    return httpd_resp_send_chunk(req, NULL, 0);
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
#define MCP_MAX_BODY 32768

static esp_err_t mcp_post(httpd_req_t *req)
{
    if (!authorized(req)) return ESP_OK;
    if (req->content_len > MCP_MAX_BODY) {
        httpd_resp_send_err(req, HTTPD_413_CONTENT_TOO_LARGE, "request too large");
        return ESP_OK;
    }
    char *body = malloc(req->content_len + 1);
    if (!body) return httpd_resp_send_500(req);
    size_t got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) { free(body); return ESP_FAIL; }
        got += r;
    }
    char *resp = mcp_handle(body, got, &BACKEND);
    free(body);
    if (!resp) {                               // a notification
        httpd_resp_set_status(req, "202 Accepted");
        return httpd_resp_send(req, NULL, 0);
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t err = httpd_resp_sendstr(req, resp);
    free(resp);
    return err;
}

// no server-to-client stream (the transport lets a server refuse one)
static esp_err_t mcp_get(httpd_req_t *req)
{
    httpd_resp_set_status(req, "405 Method Not Allowed");
    httpd_resp_set_hdr(req, "Allow", "POST");
    return httpd_resp_send(req, NULL, 0);
}

void web_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.recv_wait_timeout = 30;               // a long paste types between reads
    cfg.send_wait_timeout = 30;
    httpd_handle_t server;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "no web server");
        return;
    }
    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page},
        {.uri = "/api/status", .method = HTTP_GET, .handler = status},
        {.uri = "/api/cmd", .method = HTTP_POST, .handler = cmd},
        {.uri = "/mcp", .method = HTTP_POST, .handler = mcp_post},
        {.uri = "/mcp", .method = HTTP_GET, .handler = mcp_get},
    };
    for (unsigned i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(server, &uris[i]);
    ESP_LOGI(TAG, "listening on port 80");
}
