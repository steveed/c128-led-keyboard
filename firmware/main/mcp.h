// MCP (Model Context Protocol) for the dongle: JSON-RPC 2.0 requests from an AI client, over
// the streamable HTTP transport's simplest form (POST /mcp, one JSON response; no sessions, no
// SSE).  Tools type on the C128 and work its keys; each returns once the C128 has finished.
// No ESP-IDF calls: the dongle's work goes through mcp_backend_t, so this is tested on the
// host (test/test_mcp.c) with ESP-IDF's own cJSON.
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef void (*mcp_out_fn)(void *ctx, const char *line);

typedef struct {
    // run one protocol line (main/proto.h); out() gets warn lines and one ok/err line
    void (*exec)(char *line, mcp_out_fn out, void *ctx);
    // type text as it is (tokens, \n for Return); capitals = case swap for this text only
    void (*type)(const char *text, size_t len, bool capitals, mcp_out_fn out, void *ctx);
} mcp_backend_t;

// Handle one request body.  Returns a malloc'd JSON response for the caller to send and
// free, or NULL for a notification (answer 202 with no body).
char *mcp_handle(const char *body, size_t len, const mcp_backend_t *be);

// True if the request answers at once (anything but a tools/call of a typing tool), so a
// server can run it while a long call is still typing.
bool mcp_is_quick(const char *body, size_t len);
// The response for a call that was cancelled while it waited its turn (malloc'd).
char *mcp_cancelled(const char *body, size_t len);
