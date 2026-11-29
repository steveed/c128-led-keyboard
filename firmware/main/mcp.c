#include "mcp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

static const char *const VERSIONS[] = {"2025-06-18", "2025-03-26", "2024-11-05"};

static const char INSTRUCTIONS[] =
    "These tools type on a real Commodore 128 through its keyboard matrix. There is no screen "
    "feedback: you cannot see what the C128 shows, so ask the user when you need to know. "
    "Typing runs at about 14 keys a second and each call returns when the C128 has finished. "
    "BASIC keywords must be typed in lower case (the C128 shows them in capitals); set "
    "capitals=true to type a listing written in upper case. A newline is RETURN.";

// ---- the tools ------------------------------------------------------------------------------

static const char TOOLS_JSON[] =
    "["
    "{\"name\":\"type_text\",\"description\":\"Type text on the C128. A newline is RETURN, so end a BASIC line "
    "with \\\\n. Listing tokens in braces type special keys: {CLR} {HOME} {UP} {DOWN} {LEFT} {RIGHT} {INST} {DEL} "
    "{RVS ON} {RVS OFF}, colors {BLK} {WHT} {RED} {CYN} {PUR} {GRN} {BLU} {YEL} {ORNG} {BRN} {LRED} {GRY1} {GRY2} "
    "{LGRN} {LBLU} {GRY3}, graphics {CBM-A} {SHIFT-*}, and counts {3 DOWN}. Lower case letters type plain keys "
    "(what BASIC needs); upper case types SHIFT+key, a graphics character in the C128's default character set, "
    "unless capitals is true.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"text\":{\"type\":\"string\",\"description\":\"what to type\"},"
    "\"capitals\":{\"type\":\"boolean\",\"description\":\"the text is written in upper case: type capitals "
    "without SHIFT and lower case with it\",\"default\":false}},\"required\":[\"text\"]}},"

    "{\"name\":\"press_keys\",\"description\":\"Tap a key, or a combination: every key but the last is held "
    "while the last is tapped. Examples: return, runstop, shift+home (clear screen), cbm+shift (switch "
    "character set), f1, up. list_keys gives every name.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"keys\":{\"type\":\"string\",\"description\":\"key names joined with +\"}},\"required\":[\"keys\"]}},"

    "{\"name\":\"hold_keys\",\"description\":\"Close keys and leave them down (for games and chords) until "
    "release_keys.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"keys\":{\"type\":\"string\",\"description\":\"key names joined with +\"}},\"required\":[\"keys\"]}},"

    "{\"name\":\"release_keys\",\"description\":\"Release held keys, or all of them.\",\"inputSchema\":{"
    "\"type\":\"object\",\"properties\":{\"keys\":{\"type\":\"string\",\"description\":\"key names joined with +, "
    "or all\"}},\"required\":[\"keys\"]}},"

    "{\"name\":\"set_lock\",\"description\":\"Turn SHIFT LOCK, CAPS LOCK or 40/80 on or off (saved on the "
    "dongle; 40/80 takes effect at the next reset).\",\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"lock\":{\"type\":\"string\",\"enum\":[\"shift\",\"caps\",\"4080\"]},\"on\":{\"type\":\"boolean\"}},"
    "\"required\":[\"lock\",\"on\"]}},"

    "{\"name\":\"restore\",\"description\":\"Press RESTORE.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"

    "{\"name\":\"runstop_restore\",\"description\":\"RUN/STOP + RESTORE: stop a running program and reset the "
    "screen, without losing the program.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"

    "{\"name\":\"status\",\"description\":\"The locks, typing speed, keys held and network state.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"

    "{\"name\":\"list_keys\",\"description\":\"Every key name press_keys and hold_keys accept.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"

    "{\"name\":\"cancel\",\"description\":\"Stop whatever the dongle is typing, at once, and drop anything "
    "queued behind it. Use it if a type_text call timed out (the dongle keeps typing after a client gives up) or "
    "the keys are going somewhere they shouldn't.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{}}}"
    "]";

// the replies to one call, collected for the tool result
typedef struct {
    char *buf;
    size_t n, cap;
    bool err;
} collect_t;

static void collect(void *ctx, const char *line)
{
    collect_t *c = ctx;
    if (strncmp(line, "err", 3) == 0) c->err = true;
    size_t l = strlen(line);
    if (c->n + l + 2 > c->cap) {
        size_t cap = (c->cap ? c->cap * 2 : 256) + l;
        char *b = realloc(c->buf, cap);
        if (!b) return;
        c->buf = b;
        c->cap = cap;
    }
    if (c->n) c->buf[c->n++] = '\n';
    memcpy(c->buf + c->n, line, l);
    c->n += l;
    c->buf[c->n] = 0;
}

static void exec_fmt(const mcp_backend_t *be, collect_t *c, const char *fmt, const char *a, const char *b)
{
    char line[256];
    snprintf(line, sizeof line, fmt, a, b);
    be->exec(line, collect, c);
}

// a key list is one protocol word: no spaces or control bytes inside it
static bool keys_ok(const char *k)
{
    if (!k || !*k) return false;
    for (; *k; k++)
        if ((unsigned char)*k < 0x20) return false;
    return true;
}

static cJSON *call(const cJSON *params, const mcp_backend_t *be)
{
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(params, "name"));
    const cJSON *args = cJSON_GetObjectItem(params, "arguments");
    collect_t c = {0};
    const char *problem = NULL;

    if (!name) {
        problem = "no tool name";
    } else if (!strcmp(name, "type_text")) {
        const cJSON *text = cJSON_GetObjectItem(args, "text");
        if (!cJSON_IsString(text)) problem = "text is required";
        else be->type(text->valuestring, strlen(text->valuestring),
                      cJSON_IsTrue(cJSON_GetObjectItem(args, "capitals")), collect, &c);
    } else if (!strcmp(name, "press_keys") || !strcmp(name, "hold_keys") || !strcmp(name, "release_keys")) {
        const char *keys = cJSON_GetStringValue(cJSON_GetObjectItem(args, "keys"));
        if (!keys_ok(keys) || strlen(keys) > 200) problem = "keys is required: names joined with +";
        else exec_fmt(be, &c, "%s %s", name[0] == 'p' ? "press" : name[0] == 'h' ? "hold" : "release", keys);
    } else if (!strcmp(name, "set_lock")) {
        const char *lock = cJSON_GetStringValue(cJSON_GetObjectItem(args, "lock"));
        const cJSON *on = cJSON_GetObjectItem(args, "on");
        if (!lock || !cJSON_IsBool(on) || strlen(lock) > 8 || strchr(lock, ' ')) problem = "lock and on are required";
        else exec_fmt(be, &c, "lock %s %s", lock, cJSON_IsTrue(on) ? "on" : "off");
    } else if (!strcmp(name, "restore") || !strcmp(name, "runstop_restore") || !strcmp(name, "status") ||
               !strcmp(name, "list_keys") || !strcmp(name, "cancel")) {
        const char *cmd = !strcmp(name, "runstop_restore") ? "runstop-restore" : !strcmp(name, "list_keys") ? "keys" : name;
        exec_fmt(be, &c, "%s%s", cmd, "");
    } else {
        problem = "no such tool";
    }

    cJSON *res = cJSON_CreateObject();
    cJSON *content = cJSON_AddArrayToObject(res, "content");
    cJSON *item = cJSON_CreateObject();
    cJSON_AddStringToObject(item, "type", "text");
    if (problem) {
        cJSON_AddStringToObject(item, "text", problem);
    } else {
        // "ok" alone says nothing useful to a model; say what happened
        const char *t = c.buf ? c.buf : "";
        cJSON_AddStringToObject(item, "text", !strcmp(t, "ok") ? "done" : !strncmp(t, "ok ", 3) ? t + 3 : t);
    }
    cJSON_AddItemToArray(content, item);
    cJSON_AddBoolToObject(res, "isError", problem != NULL || c.err);
    free(c.buf);
    return res;
}

static cJSON *error(cJSON *id, int code, const char *msg)
{
    cJSON *r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "jsonrpc", "2.0");
    cJSON_AddItemToObject(r, "id", id ? cJSON_Duplicate(id, 1) : cJSON_CreateNull());
    cJSON *e = cJSON_AddObjectToObject(r, "error");
    cJSON_AddNumberToObject(e, "code", code);
    cJSON_AddStringToObject(e, "message", msg);
    return r;
}

static char *print(cJSON *r)
{
    char *s = cJSON_PrintUnformatted(r);
    cJSON_Delete(r);
    return s;
}

// the calls that answer at once (no typing), which a server can run while a long one is busy
static const char *const QUICK_TOOLS[] = {"status", "list_keys", "cancel"};

bool mcp_is_quick(const char *body, size_t len)
{
    cJSON *req = cJSON_ParseWithLength(body, len);
    if (!req) return true;                     // a parse error answers at once
    const char *method = cJSON_GetStringValue(cJSON_GetObjectItem(req, "method"));
    bool quick = true;
    if (method && !strcmp(method, "tools/call")) {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetObjectItem(req, "params"), "name"));
        quick = false;
        for (unsigned i = 0; name && i < sizeof QUICK_TOOLS / sizeof QUICK_TOOLS[0]; i++)
            if (!strcmp(name, QUICK_TOOLS[i])) quick = true;
    }
    cJSON_Delete(req);
    return quick;
}

char *mcp_cancelled(const char *body, size_t len)
{
    cJSON *req = cJSON_ParseWithLength(body, len);
    cJSON *id = req ? cJSON_GetObjectItem(req, "id") : NULL;
    cJSON *r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "jsonrpc", "2.0");
    cJSON_AddItemToObject(r, "id", id ? cJSON_Duplicate(id, 1) : cJSON_CreateNull());
    cJSON *res = cJSON_AddObjectToObject(r, "result");
    cJSON *item = cJSON_CreateObject();
    cJSON_AddStringToObject(item, "type", "text");
    cJSON_AddStringToObject(item, "text", "cancelled before it started");
    cJSON_AddItemToArray(cJSON_AddArrayToObject(res, "content"), item);
    cJSON_AddBoolToObject(res, "isError", true);
    cJSON_Delete(req);
    return print(r);
}

char *mcp_handle(const char *body, size_t len, const mcp_backend_t *be)
{
    cJSON *req = cJSON_ParseWithLength(body, len);
    if (!req) return print(error(NULL, -32700, "parse error"));
    if (!cJSON_IsObject(req)) { cJSON_Delete(req); return print(error(NULL, -32600, "one request per POST")); }

    cJSON *id = cJSON_GetObjectItem(req, "id");
    const char *method = cJSON_GetStringValue(cJSON_GetObjectItem(req, "method"));
    const cJSON *params = cJSON_GetObjectItem(req, "params");
    if (!id) { cJSON_Delete(req); return NULL; }         // a notification (initialized, cancelled)
    if (!method) { cJSON *r = error(id, -32600, "no method"); cJSON_Delete(req); return print(r); }

    cJSON *result = NULL;
    if (!strcmp(method, "initialize")) {
        const char *want = cJSON_GetStringValue(cJSON_GetObjectItem(params, "protocolVersion"));
        const char *ver = VERSIONS[0];
        for (unsigned i = 0; want && i < sizeof VERSIONS / sizeof VERSIONS[0]; i++)
            if (!strcmp(want, VERSIONS[i])) ver = VERSIONS[i];
        result = cJSON_CreateObject();
        cJSON_AddStringToObject(result, "protocolVersion", ver);
        cJSON_AddObjectToObject(cJSON_AddObjectToObject(result, "capabilities"), "tools");
        cJSON *info = cJSON_AddObjectToObject(result, "serverInfo");
        cJSON_AddStringToObject(info, "name", "c128-dongle");
        cJSON_AddStringToObject(info, "version", "1");
        cJSON_AddStringToObject(result, "instructions", INSTRUCTIONS);
    } else if (!strcmp(method, "ping")) {
        result = cJSON_CreateObject();
    } else if (!strcmp(method, "tools/list")) {
        result = cJSON_CreateObject();
        cJSON_AddItemToObject(result, "tools", cJSON_Parse(TOOLS_JSON));
    } else if (!strcmp(method, "tools/call")) {
        result = call(params, be);
    } else {
        cJSON *r = error(id, -32601, "method not found");
        cJSON_Delete(req);
        return print(r);
    }

    cJSON *r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "jsonrpc", "2.0");
    cJSON_AddItemToObject(r, "id", cJSON_Duplicate(id, 1));
    cJSON_AddItemToObject(r, "result", result);
    cJSON_Delete(req);
    return print(r);
}
