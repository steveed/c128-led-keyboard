#include "web.h"
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "core.h"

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

#define STATUS_LEN 200
static void put_copy(void *ctx, const char *s) { strlcpy(ctx, s, STATUS_LEN); }

static esp_err_t status(httpd_req_t *req)
{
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
    };
    for (unsigned i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(server, &uris[i]);
    ESP_LOGI(TAG, "listening on port 80");
}
