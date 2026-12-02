#include "core.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ch446q.h"
#include "locks.h"
#include "auth.h"
#include "wifi.h"
#include "ota.h"
#include "usbkbd.h"

// Each key is held across at least two of the KERNAL's 60 Hz scans and released for at least
// one, so repeated letters ("ll") register twice.  About 14 keys a second at the defaults,
// slow enough that BASIC keeps up with a pasted line.
static int hold_ms = 40, gap_ms = 30;
#define MOD_SETTLE_MS 2       // modifiers close this long before the key
// After RETURN, BASIC tokenizes the line and, for a program line, moves the program up to fit
// it in; the C128 does that with bank switching that can hold off the keyboard scan for longer
// than a key is down, so a key typed then is lost (seen: "next:rTURN" late in a long listing).
// Waiting this long after each RETURN lets it finish.
#define RETURN_SETTLE_MS 250
static bool swap_case;

static SemaphoreHandle_t mutex;
static int depth;                       // how deep the holder is in core_lock (holder only)

// Cancelling: core_cancel() bumps cancel_gen from any task, without the lock.  The work under
// way took op_gen when it first locked, so it sees the change and stops at its next key; work
// queued elsewhere (the web server's jobs, the console's bytes) compares its own stamp.
static volatile uint32_t cancel_gen;
static uint32_t op_gen;
static uint8_t shift_r, shift_c, ctrl_r, ctrl_c, cbm_r, cbm_c, return_r, return_c;

#define MAX_HELD 16           // keys "hold" left closed
static uint8_t held_r[MAX_HELD], held_c[MAX_HELD];
static int held_n;

void core_init(void)
{
    mutex = xSemaphoreCreateRecursiveMutex();
    typist_key("R-Shift", &shift_r, &shift_c);
    typist_key("Ctrl", &ctrl_r, &ctrl_c);
    typist_key("C=", &cbm_r, &cbm_c);
    typist_key("Return", &return_r, &return_c);
}

void core_lock(void)
{
    xSemaphoreTakeRecursive(mutex, portMAX_DELAY);
    if (depth++ == 0) op_gen = cancel_gen;
}

void core_unlock(void)
{
    depth--;
    xSemaphoreGiveRecursive(mutex);
}

void core_cancel(void) { cancel_gen++; }
uint32_t core_cancel_gen(void) { return cancel_gen; }
bool core_busy(void) { return depth > 0; }
static bool cancelled(void) { return op_gen != cancel_gen; }

// a delay that ends early on a cancel; true if it did
static bool wait(int ms)
{
    while (ms > 0) {
        int step = ms < 10 ? ms : 10;
        vTaskDelay(pdMS_TO_TICKS(step));
        ms -= step;
        if (cancelled()) return true;
    }
    return false;
}

static void mods(uint8_t m, bool on)
{
    if (m & TY_MOD_SHIFT) ch446q_set(shift_r, shift_c, on);
    if (m & TY_MOD_CTRL) ch446q_set(ctrl_r, ctrl_c, on);
    if (m & TY_MOD_CBM) ch446q_set(cbm_r, cbm_c, on);
}

void core_stroke(const ty_event_t *e, uint8_t extra_mods)
{
    if (e->kind != TY_STROKE) return;
    core_lock();
    uint8_t m = e->mods | extra_mods;
    for (int i = 0; i < (e->count ? e->count : 1) && !cancelled(); i++) {   // {3 DOWN} is three strokes
        if (m) { mods(m, true); vTaskDelay(pdMS_TO_TICKS(MOD_SETTLE_MS)); }
        ch446q_set(e->row, e->col, true);
        bool stop = wait(hold_ms);             // a cancel lets go of the key straight away
        ch446q_set(e->row, e->col, false);
        if (m) mods(m, false);
        if (stop || wait(gap_ms)) break;
        if (e->row == return_r && e->col == return_c && wait(RETURN_SETTLE_MS)) break;
    }
    core_unlock();
}

static void out_line(core_out_fn out, void *ctx, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void out_line(core_out_fn out, void *ctx, const char *fmt, ...)
{
    if (!out) return;
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    out(ctx, buf);
}

static void warn_unmapped(const ty_event_t *e, core_out_fn warn, void *ctx)
{
    if (e->byte == '{') out_line(warn, ctx, "warn unknown or unfinished {token}, skipped");
    else out_line(warn, ctx, "warn no C128 key for 0x%02x", e->byte);
}

static void run_events(ty_event_t *ev, int n, core_out_fn warn, void *ctx)
{
    for (int k = 0; k < n && !cancelled(); k++) {
        switch (ev[k].kind) {
        case TY_STROKE: core_stroke(&ev[k], 0); break;
        case TY_UNMAPPED: warn_unmapped(&ev[k], warn, ctx); break;
        case TY_COMMAND: out_line(warn, ctx, "warn ctrl-] in text: skipped it and the byte after"); break;
        default: break;
        }
    }
}

void core_type(const char *text, size_t len, core_out_fn warn, void *ctx)
{
    core_lock();
    typist_t t;
    typist_init(&t);
    t.swap_case = swap_case;
    ty_event_t ev[TY_MAX_EVENTS];
    for (size_t i = 0; i < len && !cancelled(); i++) run_events(ev, typist_feed(&t, (uint8_t)text[i], ev), warn, ctx);
    run_events(ev, typist_idle(&t, ev), warn, ctx);
    if (t.in_tok) out_line(warn, ctx, "warn unknown or unfinished {token}, skipped");
    core_unlock();
}

void core_restore(void)
{
    core_lock();
    restore_drive(true);
    vTaskDelay(pdMS_TO_TICKS(100));
    restore_drive(false);
    core_unlock();
}

void core_runstop_restore(void)
{
    core_lock();
    uint8_t r, c;
    typist_key("Run/Stop", &r, &c);
    ch446q_set(r, c, true);
    vTaskDelay(pdMS_TO_TICKS(30));
    core_restore();
    vTaskDelay(pdMS_TO_TICKS(30));
    ch446q_set(r, c, false);
    core_unlock();
}

void core_release_all(void)
{
    core_lock();
    ch446q_reset();
    locks_reapply();
    held_n = 0;
    core_unlock();
}

bool core_swap_case(void) { return swap_case; }
void core_set_swap_case(bool on) { swap_case = on; }

void core_speed(int *h, int *g)
{
    *h = hold_ms;
    *g = gap_ms;
}

void core_set_speed(int h, int g)
{
    core_lock();
    hold_ms = h;
    gap_ms = g;
    core_unlock();
}

// no lock: it answers while something types, and the values it reads are single words
void core_status(char *buf, size_t n)
{
    char net[64];
    wifi_describe(net, sizeof net);
    char *sp = strchr(net, ' ');               // the address, "off" or "connecting"
    if (sp) *sp = 0;
    snprintf(buf, n, "shift=%d caps=%d 4080=%d case=%s hold=%d gap=%d held=%d wifi=%s", locks_get(LOCK_SHIFT),
             locks_get(LOCK_CAPS), locks_get(LOCK_4080), swap_case ? "swap" : "normal", hold_ms, gap_ms, held_n, net);
    size_t l = strlen(buf);
    snprintf(buf + l, n - l, " busy=%d version=%s", core_busy(), ota_version());
}

static int held_find(uint8_t r, uint8_t c)
{
    for (int i = 0; i < held_n; i++)
        if (held_r[i] == r && held_c[i] == c) return i;
    return -1;
}

static void press(const proto_t *p)
{
    int last = p->nkeys - 1;
    for (int i = 0; i < last; i++) ch446q_set(p->row[i], p->col[i], true);
    if (last) vTaskDelay(pdMS_TO_TICKS(MOD_SETTLE_MS));
    ch446q_set(p->row[last], p->col[last], true);
    bool stop = wait(hold_ms);
    for (int i = last; i >= 0; i--)            // a key that "hold" holds stays down
        if (held_find(p->row[i], p->col[i]) < 0) ch446q_set(p->row[i], p->col[i], false);
    if (!stop) wait(gap_ms);
}

static bool hold(const proto_t *p)
{
    for (int i = 0; i < p->nkeys; i++) {
        if (held_find(p->row[i], p->col[i]) >= 0) continue;
        if (held_n == MAX_HELD) return false;
        ch446q_set(p->row[i], p->col[i], true);
        held_r[held_n] = p->row[i];
        held_c[held_n++] = p->col[i];
    }
    return true;
}

static void release(const proto_t *p)
{
    for (int i = 0; i < p->nkeys; i++) {
        ch446q_set(p->row[i], p->col[i], false);
        int k = held_find(p->row[i], p->col[i]);
        if (k >= 0) { held_n--; held_r[k] = held_r[held_n]; held_c[k] = held_c[held_n]; }
    }
}

proto_cmd_t core_exec(char *line, core_out_fn out, void *ctx)
{
    proto_t p;
    proto_parse(line, &p);
    if (p.cmd == P_EMPTY || p.cmd == P_RAW) return p.cmd;

    // these answer at once, without the lock, even while something else types
    switch (p.cmd) {
    case P_ERR: out_line(out, ctx, "err %s", p.err); return p.cmd;
    case P_PING: out_line(out, ctx, "ok"); return p.cmd;
    case P_CANCEL: {
        bool was = core_busy();
        core_cancel();
        out_line(out, ctx, was ? "ok cancelled" : "ok nothing was typing");
        return p.cmd;
    }
    case P_STATUS: {
        char s[200];
        core_status(s, sizeof s);
        out_line(out, ctx, "ok %s", s);
        return p.cmd;
    }
    case P_UPDATE: ota_command(p.text, out, ctx); return p.cmd;   // a download: not under the lock
    case P_KEYS: {
        // spaces dropped from the names: they match without them
        char buf[900] = "ok";
        size_t n = 2;
        for (int i = 0; proto_key_name(i) && n < sizeof buf - 24; i++) {
            buf[n++] = ' ';
            for (const char *c = proto_key_name(i); *c; c++)
                if (*c != ' ') buf[n++] = *c;
        }
        buf[n] = 0;
        if (out) out(ctx, buf);
        return p.cmd;
    }
    default: break;
    }

    core_lock();
    switch (p.cmd) {
    case P_TYPE:
        core_type(p.text, p.len, out, ctx);
        out_line(out, ctx, cancelled() ? "err cancelled" : "ok");
        break;
    case P_PRESS: press(&p); out_line(out, ctx, cancelled() ? "err cancelled" : "ok"); break;
    case P_HOLD:
        if (hold(&p)) out_line(out, ctx, "ok");
        else out_line(out, ctx, "err too many keys held");
        break;
    case P_RELEASE: release(&p); out_line(out, ctx, "ok"); break;
    case P_RELEASE_ALL: core_release_all(); out_line(out, ctx, "ok"); break;
    case P_LOCK: {
        static const lock_t L[] = {[PROTO_LOCK_SHIFT] = LOCK_SHIFT, [PROTO_LOCK_CAPS] = LOCK_CAPS,
                                   [PROTO_LOCK_4080] = LOCK_4080};
        locks_set(L[p.lock], p.on);
        out_line(out, ctx, p.lock == PROTO_LOCK_4080 ? "ok applies at the next reset" : "ok");
        break;
    }
    case P_RESTORE: core_restore(); out_line(out, ctx, "ok"); break;
    case P_RUNSTOP_RESTORE: core_runstop_restore(); out_line(out, ctx, "ok"); break;
    case P_CASE: swap_case = p.on; out_line(out, ctx, "ok"); break;
    case P_SPEED: core_set_speed(p.hold_ms, p.gap_ms); out_line(out, ctx, "ok"); break;
    case P_MAP: usbkbd_command(p.text, out, ctx); break;
    case P_TOKEN:
        if (p.on) auth_regenerate();
        out_line(out, ctx, "ok %s", auth_token());
        break;
    case P_WIFI: {
        char net[64];
        if (p.ssid && !*p.ssid) wifi_forget();
        else if (p.ssid) wifi_join(p.ssid, p.pass);
        wifi_describe(net, sizeof net);
        out_line(out, ctx, "ok %s", net);
        break;
    }
    default: break;
    }
    core_unlock();
    return p.cmd;
}
