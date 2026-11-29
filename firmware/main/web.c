#include "web.h"
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "auth.h"
#include "core.h"
#include "mcp.h"

static const char *TAG = "web";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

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
    cfg.lru_purge_enable = true;               // a client that went away doesn't hold a socket
    httpd_handle_t server;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "no web server");
        return;
    }
    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page},
        {.uri = "/api/status", .method = HTTP_GET, .handler = status},
        {.uri = "/api/cmd", .method = HTTP_POST, .handler = cmd},
        {.uri = "/api/cancel", .method = HTTP_POST, .handler = cancel},
        {.uri = "/mcp", .method = HTTP_POST, .handler = mcp_post},
        {.uri = "/mcp", .method = HTTP_GET, .handler = mcp_get},
    };
    for (unsigned i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(server, &uris[i]);
    ESP_LOGI(TAG, "listening on port 80");
}
