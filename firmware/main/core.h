// The dongle's command core: everything that touches the CH446Q, the locks and RESTORE, and
// the typing settings, shared by every way in (the USB console's raw keys and line protocol
// now; the web page and MCP next).  A recursive lock serializes callers, so keys from two
// sources never interleave: every core_* call takes it itself, and a caller that needs several
// calls in a row (raw typing, a whole paste) can hold it around them with core_lock().
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "proto.h"
#include "typist.h"

// one reply line (ok / err / warn / evt), without its newline
typedef void (*core_out_fn)(void *ctx, const char *line);

void core_init(void);                 // after ch446q_init() and locks_init()
void core_lock(void);
void core_unlock(void);

// Run one protocol line (main/proto.h).  out() gets any "warn" lines and then exactly one
// "ok"/"err" line; P_EMPTY and P_RAW get nothing, since only the console has a raw mode.
// Returns the command that ran.
proto_cmd_t core_exec(char *line, core_out_fn out, void *ctx);

// Type text with the protocol's mapping (escape sequences, tokens, UTF-8); warn() hears about
// bytes with no key.  Returns when the last key is released.
void core_type(const char *text, size_t len, core_out_fn warn, void *ctx);
// One typist event, with extra modifiers on top (the console's ctrl-] k / c).
void core_stroke(const ty_event_t *e, uint8_t extra_mods);

void core_restore(void);              // RESTORE for 100 ms
void core_runstop_restore(void);
void core_release_all(void);          // every switch open, saved locks back on, nothing held

// Stop what is typing now, from any task: it lets go of its key, drops the rest, and its
// command answers "err cancelled".  Work queued elsewhere checks core_cancel_gen() against the
// value it took when queued.  Status, ping, keys and cancel never wait for the lock.
void core_cancel(void);
uint32_t core_cancel_gen(void);
bool core_busy(void);

bool core_swap_case(void);
void core_set_swap_case(bool on);
void core_speed(int *hold_ms, int *gap_ms);
void core_set_speed(int hold_ms, int gap_ms);
// "shift=0 caps=0 4080=0 case=normal hold=40 gap=30 held=0 wifi=192.168.1.20 busy=0 version=v0.1.0"
void core_status(char *buf, size_t n);
