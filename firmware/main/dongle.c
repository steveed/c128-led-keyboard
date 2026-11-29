// Breadboard dongle (make build-dongle): a devkit and a CH446Q on the 128D's keyboard port,
// typing what comes in over the USB console.  No matrix scan and no LEDs; the CH446Q, lock
// lines and RESTORE are the bench rig's (main/pins.h), and the 128D's own keyboard can stay
// plugged in alongside.  Wiring and tests: dongle/bench/README.md.
//
// Every byte typed in the terminal becomes a C128 keystroke (main/typist.h has the map).
// ctrl-] then one character is a command:
//   ?  help     d  state     x  release every key (then re-apply SHIFT LOCK)
//   S  SHIFT LOCK   C  CAPS LOCK   8  40/80 (each a toggle, saved)
//   R  RESTORE      r  RUN/STOP + RESTORE      k / c  C= / CTRL with the next key
//   u  swap case (capitals type without SHIFT, for listings written in capitals)
//   T  type the test line      + / -  slower / faster typing
//   p  switch to the line protocol for programs (main/proto.h); its "raw" command comes back
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "ch446q.h"
#include "locks.h"
#include "proto.h"
#include "typist.h"

static const char *TAG = "dongle";

// Each key is held across at least two of the KERNAL's 60 Hz scans and released for at least
// one, so repeated letters ("ll") register twice.  About 14 keys a second at the defaults,
// slow enough that BASIC keeps up with a pasted line.
static int hold_ms = 40, gap_ms = 30;
#define MOD_SETTLE_MS 2       // modifiers close this long before the key
#define QUIET_MS 50           // no byte for this long ends a lone ESC
// The USB driver drops bytes once its receive buffer is full (it doesn't hold the host back),
// and a paste arrives far faster than the ~14 keys a second we type.  16 KB holds a listing
// of several hundred lines; the queue only smooths the hand-off to the typer.
#define RX_BUFFER 16384
#define QUEUE_LEN 1024

static QueueHandle_t bytes;
static uint8_t shift_r, shift_c, ctrl_r, ctrl_c, cbm_r, cbm_c;
static uint8_t next_mods;     // ctrl-] k / c: C= / CTRL with the next key
static typist_t typer;        // the console's typist; ctrl-] u flips its swap_case

// the line protocol (ctrl-] p): replies, keys held with "hold", the line being collected
static bool proto_on;
#define MAX_HELD 16
static uint8_t held_r[MAX_HELD], held_c[MAX_HELD];
static int held_n;
static char line[4096];
static size_t line_n;
static bool line_over, resync;

// every character the typist maps, for the screen to show in one line (the quote itself is
// tested by the line's own quotes)
static const char TEST_LINE[] =
    "?\"abcdefghijklmnopqrstuvwxyz 0123456789 !#$%&'()*+,-./:;<=>?@[]^_\\\"\r";

static void mods(uint8_t m, bool on)
{
    if (m & TY_MOD_SHIFT) ch446q_set(shift_r, shift_c, on);
    if (m & TY_MOD_CTRL) ch446q_set(ctrl_r, ctrl_c, on);
    if (m & TY_MOD_CBM) ch446q_set(cbm_r, cbm_c, on);
}

static void type(const ty_event_t *e)
{
    uint8_t m = e->mods | next_mods;
    next_mods = 0;
    for (int i = 0; i < (e->count ? e->count : 1); i++) {   // {3 DOWN} is three strokes
        if (m) { mods(m, true); vTaskDelay(pdMS_TO_TICKS(MOD_SETTLE_MS)); }
        ch446q_set(e->row, e->col, true);
        vTaskDelay(pdMS_TO_TICKS(hold_ms));
        ch446q_set(e->row, e->col, false);
        if (m) mods(m, false);
        vTaskDelay(pdMS_TO_TICKS(gap_ms));
    }
}

static void restore_press(void)
{
    restore_drive(true);
    vTaskDelay(pdMS_TO_TICKS(100));
    restore_drive(false);
}

static void runstop_restore(void)
{
    uint8_t r, col;
    typist_key("Run/Stop", &r, &col);
    ch446q_set(r, col, true);
    vTaskDelay(pdMS_TO_TICKS(30));
    restore_press();
    vTaskDelay(pdMS_TO_TICKS(30));
    ch446q_set(r, col, false);
}

static void reply(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

static void feed_string(const char *s);
static void proto_start(void);

static void command(uint8_t c)
{
    switch (c) {
    case '?': case 'h':
        printf("ctrl-] then: ? d x S C 8 R r k c u T + - p  (type anything else straight to the C128)\n");
        break;
    case 'd':
        printf("shift=%d caps=%d 80col=%d restore=%d swapcase=%d hold=%d ms gap=%d ms\n", locks_get(LOCK_SHIFT),
               locks_get(LOCK_CAPS), locks_get(LOCK_4080), restore_pressed(), typer.swap_case, hold_ms, gap_ms);
        break;
    case 'x': ch446q_reset(); locks_reapply(); printf("every key released\n"); break;
    case 'S': locks_toggle(LOCK_SHIFT); break;
    case 'C': locks_toggle(LOCK_CAPS); break;
    case '8': locks_toggle(LOCK_4080); printf("40/80 applies at the next reset\n"); break;
    case 'R': restore_press(); printf("RESTORE\n"); break;
    case 'r': runstop_restore(); printf("RUN/STOP+RESTORE\n"); break;
    case 'p': proto_start(); break;
    case 'k': next_mods |= TY_MOD_CBM; break;
    case 'c': next_mods |= TY_MOD_CTRL; break;
    case 'u':
        typer.swap_case = !typer.swap_case;
        printf("case swap %s: %s\n", typer.swap_case ? "on" : "off",
               typer.swap_case ? "capitals type without SHIFT" : "lower case types without SHIFT");
        break;
    case 'T': feed_string(TEST_LINE); break;
    case '+': hold_ms += 10; gap_ms += 10; printf("hold %d ms, gap %d ms\n", hold_ms, gap_ms); break;
    case '-':
        if (hold_ms > 20) { hold_ms -= 10; gap_ms -= 10; }
        printf("hold %d ms, gap %d ms\n", hold_ms, gap_ms);
        break;
    default: printf("no command '%c' (ctrl-] ? for the list)\n", c); break;
    }
}

static void run(const ty_event_t *ev, int n)
{
    for (int i = 0; i < n; i++) {
        switch (ev[i].kind) {
        case TY_STROKE: type(&ev[i]); break;
        case TY_COMMAND: command(ev[i].byte); break;
        case TY_UNMAPPED:
            if (ev[i].byte == '{') printf("%sunknown or unfinished {token}, skipped\n", proto_on ? "warn " : "");
            else printf("%sno C128 key for 0x%02x\n", proto_on ? "warn " : "", ev[i].byte);
            break;
        default: break;
        }
    }
}

static void feed_string(const char *s)   // always in normal case: TEST_LINE is written for it
{
    typist_t t;
    typist_init(&t);
    ty_event_t ev[TY_MAX_EVENTS];
    for (; *s; s++) run(ev, typist_feed(&t, (uint8_t)*s, ev));
}

// ---- the line protocol ---------------------------------------------------------------------

static int held_find(uint8_t r, uint8_t c)
{
    for (int i = 0; i < held_n; i++)
        if (held_r[i] == r && held_c[i] == c) return i;
    return -1;
}

static void proto_start(void)
{
    proto_on = true;
    esp_log_level_set("*", ESP_LOG_NONE);       // nothing but replies on the console
    line_n = 0;
    line_over = false;
    reply("ok proto 1");
}

static void proto_type(const char *text, size_t len)
{
    typist_t t;
    typist_init(&t);
    t.swap_case = typer.swap_case;
    ty_event_t ev[TY_MAX_EVENTS];
    for (size_t i = 0; i < len; i++) {
        int n = typist_feed(&t, (uint8_t)text[i], ev);
        for (int k = 0; k < n; k++)
            if (ev[k].kind == TY_COMMAND) {
                reply("warn ctrl-] in text: skipped it and the byte after");
                ev[k].kind = TY_NONE;
            }
        run(ev, n);
    }
    run(ev, typist_idle(&t, ev));
}

static void proto_line(char *text)
{
    proto_t p;
    proto_parse(text, &p);
    switch (p.cmd) {
    case P_EMPTY: return;                      // no reply
    case P_ERR: reply("err %s", p.err); return;
    case P_PING: break;
    case P_TYPE: proto_type(p.text, p.len); break;
    case P_PRESS: {
        int last = p.nkeys - 1;
        for (int i = 0; i < last; i++) ch446q_set(p.row[i], p.col[i], true);
        if (last) vTaskDelay(pdMS_TO_TICKS(MOD_SETTLE_MS));
        ch446q_set(p.row[last], p.col[last], true);
        vTaskDelay(pdMS_TO_TICKS(hold_ms));
        for (int i = last; i >= 0; i--)        // a key that "hold" holds stays down
            if (held_find(p.row[i], p.col[i]) < 0) ch446q_set(p.row[i], p.col[i], false);
        vTaskDelay(pdMS_TO_TICKS(gap_ms));
        break;
    }
    case P_HOLD:
        for (int i = 0; i < p.nkeys; i++) {
            if (held_find(p.row[i], p.col[i]) >= 0) continue;
            if (held_n == MAX_HELD) { reply("err too many keys held"); return; }
            ch446q_set(p.row[i], p.col[i], true);
            held_r[held_n] = p.row[i];
            held_c[held_n++] = p.col[i];
        }
        break;
    case P_RELEASE:
        for (int i = 0; i < p.nkeys; i++) {
            ch446q_set(p.row[i], p.col[i], false);
            int k = held_find(p.row[i], p.col[i]);
            if (k >= 0) { held_n--; held_r[k] = held_r[held_n]; held_c[k] = held_c[held_n]; }
        }
        break;
    case P_RELEASE_ALL: ch446q_reset(); locks_reapply(); held_n = 0; break;
    case P_LOCK: {
        static const lock_t L[] = {[PROTO_LOCK_SHIFT] = LOCK_SHIFT, [PROTO_LOCK_CAPS] = LOCK_CAPS,
                                   [PROTO_LOCK_4080] = LOCK_4080};
        locks_set(L[p.lock], p.on);
        if (p.lock == PROTO_LOCK_4080) { reply("ok applies at the next reset"); return; }
        break;
    }
    case P_RESTORE: restore_press(); break;
    case P_RUNSTOP_RESTORE: runstop_restore(); break;
    case P_CASE: typer.swap_case = p.on; break;
    case P_SPEED: hold_ms = p.hold_ms; gap_ms = p.gap_ms; break;
    case P_STATUS:
        reply("ok shift=%d caps=%d 4080=%d case=%s hold=%d gap=%d held=%d", locks_get(LOCK_SHIFT),
              locks_get(LOCK_CAPS), locks_get(LOCK_4080), typer.swap_case ? "swap" : "normal",
              hold_ms, gap_ms, held_n);
        return;
    case P_KEYS: {
        printf("ok");
        for (int i = 0; proto_key_name(i); i++) {   // spaces dropped: names match without them
            putchar(' ');
            for (const char *c = proto_key_name(i); *c; c++)
                if (*c != ' ') putchar(*c);
        }
        printf("\n");
        fflush(stdout);
        return;
    }
    case P_RAW:
        proto_on = false;
        esp_log_level_set("*", ESP_LOG_INFO);
        reply("ok raw");
        return;
    }
    reply("ok");
}

// ctrl-] p in the protocol starts over; \r or \n ends a line
static void proto_byte(uint8_t b)
{
    if (resync) {
        resync = false;
        if (b == 'p') { line_n = 0; line_over = false; reply("ok proto 1"); return; }
    }
    if (b == TY_COMMAND_KEY) { resync = true; return; }
    if (b == '\r' || b == '\n') {
        if (line_over) reply("err line too long");
        else { line[line_n] = 0; proto_line(line); }
        line_n = 0;
        line_over = false;
        return;
    }
    if (line_n < sizeof line - 1) line[line_n++] = (char)b;
    else line_over = true;
}

// bytes from the console go through a queue to the typer; a paste waits in the driver's
// RX_BUFFER while keys are typed out
static void console_task(void *arg)
{
    for (;;) {
        int ch = getchar();
        if (ch < 0) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
        uint8_t b = (uint8_t)ch;
        xQueueSend(bytes, &b, portMAX_DELAY);
    }
}

static void typer_task(void *arg)
{
    ty_event_t ev[TY_MAX_EVENTS];
    bool restore_was = false;
    for (;;) {
        uint8_t b;
        if (xQueueReceive(bytes, &b, pdMS_TO_TICKS(QUIET_MS)) == pdTRUE) {
            if (proto_on) proto_byte(b);
            else run(ev, typist_feed(&typer, b, ev));
        } else if (!proto_on) {
            run(ev, typist_idle(&typer, ev));
        }
        bool restore_now = restore_pressed();          // the 128D keyboard's RESTORE, through D3
        if (restore_now != restore_was) {
            restore_was = restore_now;
            if (proto_on) reply("evt restore %s", restore_now ? "down" : "up");
            else printf("%s RESTORE\n", restore_now ? "down" : "up  ");
        }
    }
}

void app_main(void)
{
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    cfg.rx_buffer_size = RX_BUFFER;
    usb_serial_jtag_driver_install(&cfg);
    usb_serial_jtag_vfs_use_driver();

    ESP_LOGI(TAG, "breadboard dongle: type here, ctrl-] ? for commands");
    ch446q_init();          // everything open first
    locks_init();           // then the saved lock state
    typist_key("R-Shift", &shift_r, &shift_c);
    typist_key("Ctrl", &ctrl_r, &ctrl_c);
    typist_key("C=", &cbm_r, &cbm_c);

    typist_init(&typer);
    bytes = xQueueCreate(QUEUE_LEN, 1);
    xTaskCreate(typer_task, "typer", 4096, NULL, 10, NULL);
    xTaskCreate(console_task, "console", 4096, NULL, 5, NULL);
}
