// Host tests for main/mcp.c (no ESP-IDF), with ESP-IDF's cJSON and a fake backend that records
// what the dongle was asked to do.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "mcp.h"

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static char last_line[512], last_text[512];
static bool last_capitals;
static const char *reply = "ok";          // what the fake dongle answers

static void fake_exec(char *line, mcp_out_fn out, void *ctx)
{
    snprintf(last_line, sizeof last_line, "%s", line);
    out(ctx, reply);
}

static void fake_type(const char *text, size_t len, bool capitals, mcp_out_fn out, void *ctx)
{
    snprintf(last_text, sizeof last_text, "%.*s", (int)len, text);
    last_capitals = capitals;
    out(ctx, "warn no C128 key for 0x7c");
}

static const mcp_backend_t BE = {fake_exec, fake_type};

static cJSON *rpc(const char *body)
{
    last_line[0] = last_text[0] = 0;
    char *r = mcp_handle(body, strlen(body), &BE);
    if (!r) return NULL;
    cJSON *j = cJSON_Parse(r);
    free(r);
    return j;
}

static const char *result_text(cJSON *j)
{
    cJSON *content = cJSON_GetObjectItem(cJSON_GetObjectItem(j, "result"), "content");
    return cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(content, 0), "text"));
}

static bool is_error(cJSON *j) { return cJSON_IsTrue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "result"), "isError")); }

static cJSON *tool(const char *name, const char *args)
{
    char body[1024];
    snprintf(body, sizeof body, "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"%s\",\"arguments\":%s}}",
             name, args);
    return rpc(body);
}

static void test_lifecycle(void)
{
    cJSON *j = rpc("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\","
                   "\"capabilities\":{},\"clientInfo\":{\"name\":\"t\",\"version\":\"0\"}}}");
    cJSON *res = cJSON_GetObjectItem(j, "result");
    CHECK(res && !strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(res, "protocolVersion")), "2025-03-26"),
          "initialize echoes a version it knows");
    CHECK(cJSON_GetObjectItem(cJSON_GetObjectItem(res, "capabilities"), "tools"), "tools capability");
    CHECK(cJSON_GetNumberValue(cJSON_GetObjectItem(j, "id")) == 1, "id echoed");
    cJSON_Delete(j);

    j = rpc("{\"jsonrpc\":\"2.0\",\"id\":\"a\",\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"1999-01-01\"}}");
    CHECK(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "result"), "protocolVersion")), "2025-06-18"),
          "an unknown version gets the newest");
    CHECK(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(j, "id")), "a"), "string id echoed");
    cJSON_Delete(j);

    CHECK(rpc("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}") == NULL, "notification: no response");

    j = rpc("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"ping\"}");
    CHECK(cJSON_IsObject(cJSON_GetObjectItem(j, "result")), "ping");
    cJSON_Delete(j);

    j = rpc("{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/list\"}");
    cJSON *tools = cJSON_GetObjectItem(cJSON_GetObjectItem(j, "result"), "tools");
    CHECK(cJSON_GetArraySize(tools) == 10, "ten tools, got %d", cJSON_GetArraySize(tools));
    cJSON *t;
    cJSON_ArrayForEach(t, tools)
        CHECK(cJSON_GetStringValue(cJSON_GetObjectItem(t, "name")) && cJSON_IsObject(cJSON_GetObjectItem(t, "inputSchema")),
              "tool has a name and a schema");
    cJSON_Delete(j);

    j = rpc("{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"resources/list\"}");
    CHECK(cJSON_GetNumberValue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "error"), "code")) == -32601, "unknown method");
    cJSON_Delete(j);

    j = rpc("{not json");
    CHECK(cJSON_GetNumberValue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "error"), "code")) == -32700, "parse error");
    cJSON_Delete(j);

    j = rpc("[{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}]");
    CHECK(cJSON_GetNumberValue(cJSON_GetObjectItem(cJSON_GetObjectItem(j, "error"), "code")) == -32600, "batch refused");
    cJSON_Delete(j);
}

static void test_tools(void)
{
    cJSON *j = tool("type_text", "{\"text\":\"10 print \\\"hi\\\"\\n\",\"capitals\":true}");
    CHECK(!strcmp(last_text, "10 print \"hi\"\n") && last_capitals, "type_text: '%s' %d", last_text, last_capitals);
    CHECK(!is_error(j) && strstr(result_text(j), "0x7c"), "type_text passes warnings back: %s", result_text(j));
    cJSON_Delete(j);

    j = tool("type_text", "{}");
    CHECK(is_error(j) && !last_text[0], "type_text without text");
    cJSON_Delete(j);

    j = tool("press_keys", "{\"keys\":\"shift+home\"}");
    CHECK(!strcmp(last_line, "press shift+home") && !is_error(j) && !strcmp(result_text(j), "done"), "press: '%s'", last_line);
    cJSON_Delete(j);

    j = tool("hold_keys", "{\"keys\":\"a+s\"}");
    CHECK(!strcmp(last_line, "hold a+s"), "hold: '%s'", last_line);
    cJSON_Delete(j);

    j = tool("release_keys", "{\"keys\":\"all\"}");
    CHECK(!strcmp(last_line, "release all"), "release: '%s'", last_line);
    cJSON_Delete(j);

    j = tool("press_keys", "{\"keys\":\"return\\ntype evil\"}");
    CHECK(is_error(j) && !last_line[0], "a newline can't smuggle a second command");
    cJSON_Delete(j);

    j = tool("set_lock", "{\"lock\":\"caps\",\"on\":true}");
    CHECK(!strcmp(last_line, "lock caps on"), "set_lock: '%s'", last_line);
    cJSON_Delete(j);

    j = tool("set_lock", "{\"lock\":\"caps\"}");
    CHECK(is_error(j) && !last_line[0], "set_lock without on");
    cJSON_Delete(j);

    j = tool("runstop_restore", "{}");
    CHECK(!strcmp(last_line, "runstop-restore"), "runstop_restore: '%s'", last_line);
    cJSON_Delete(j);

    j = tool("list_keys", "{}");
    CHECK(!strcmp(last_line, "keys"), "list_keys: '%s'", last_line);
    cJSON_Delete(j);

    reply = "ok shift=0 caps=1";
    j = tool("status", "{}");
    CHECK(!strcmp(result_text(j), "shift=0 caps=1"), "status text: '%s'", result_text(j));
    cJSON_Delete(j);

    reply = "err no such key";
    j = tool("press_keys", "{\"keys\":\"nosuch\"}");
    CHECK(is_error(j) && !strcmp(result_text(j), "err no such key"), "a dongle error is a tool error");
    cJSON_Delete(j);
    reply = "ok";

    j = tool("format_disk", "{}");
    CHECK(is_error(j), "unknown tool");
    cJSON_Delete(j);
}

static void test_quick(void)
{
#define Q(s) mcp_is_quick(s, strlen(s))
    CHECK(Q("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}"), "tools/list is quick");
    CHECK(Q("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"cancel\"}}"), "cancel is quick");
    CHECK(Q("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"status\"}}"), "status is quick");
    CHECK(!Q("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"type_text\"}}"), "type_text is not");
    CHECK(!Q("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"press_keys\"}}"), "press_keys is not");
    CHECK(Q("{broken"), "a parse error is quick");
    cJSON *j = tool("cancel", "{}");
    CHECK(!strcmp(last_line, "cancel"), "cancel: '%s'", last_line);
    cJSON_Delete(j);
    const char *body = "{\"jsonrpc\":\"2.0\",\"id\":42,\"method\":\"tools/call\",\"params\":{\"name\":\"type_text\"}}";
    char *r = mcp_cancelled(body, strlen(body));
    j = cJSON_Parse(r);
    free(r);
    CHECK(cJSON_GetNumberValue(cJSON_GetObjectItem(j, "id")) == 42 && is_error(j) && strstr(result_text(j), "cancelled"),
          "a queued call that was cancelled");
    cJSON_Delete(j);
}

int main(void)
{
    test_lifecycle();
    test_tools();
    test_quick();
    printf("mcp: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
