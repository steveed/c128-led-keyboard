// Breadboard dongle (make build-dongle): a devkit and a CH446Q on the 128D's keyboard port,
// typing what comes in over the USB console.  No matrix scan and no LEDs; the CH446Q, lock
// lines and RESTORE are the bench rig's (main/pins.h), and the 128D's own keyboard can stay
// plugged in alongside.  Wiring and tests: dongle/bench/README.md.  This file is the USB
// console; main/core.c does the typing, shared with the other ways in.
//
// Every byte typed in the terminal becomes a C128 keystroke (main/typist.h has the map).
// ctrl-] then one character is a command:
//   ?  help     d  state     x  release every key (then re-apply SHIFT LOCK)
//   S  SHIFT LOCK   C  CAPS LOCK   8  40/80 (each a toggle, saved)
//   R  RESTORE      r  RUN/STOP + RESTORE      k / c  C= / CTRL with the next key
//   u  swap case (capitals type without SHIFT, for listings written in capitals)
//   T  type the test line      + / -  slower / faster typing
//   p  switch to the line protocol for programs (main/proto.h); its "raw" command comes back
//   U  USB host mode on / off (saved; restarts): a USB keyboard types on the C128 (main/usbkbd.h)
//   M  the USB keyboard's map: symbolic / positional (saved; Pause on the keyboard does it too)
// ctrl-X (in either mode) stops whatever is typing and drops the input waiting behind it.
//
// The console is on UART0 (the devkit's UART port, 115200) always, and on the S3's own USB port
// in device mode (the default).  In host mode that USB port belongs to the keyboard.
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_system.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "ch446q.h"
#include "core.h"
#include "locks.h"
#include "auth.h"
#include "wifi.h"
#include "typist.h"
#include "ota.h"
#include "setup.h"
#include "usbkbd.h"

static const char *TAG = "dongle";

#define QUIET_MS 50           // no byte for this long ends a lone ESC
// The USB driver drops bytes once its receive buffer is full (it doesn't hold the host back),
// and a paste arrives far faster than the ~14 keys a second we type.  16 KB holds a listing
// of several hundred lines; the queue only smooths the hand-off to the typer.
#define RX_BUFFER 16384
#define QUEUE_LEN 1024

static QueueHandle_t bytes;
static typist_t typer;        // raw mode's typist; its swap_case follows the core's
static uint8_t next_mods;     // ctrl-] k / c: C= / CTRL with the next key
static bool usb_host;         // the USB port is a keyboard's, not the console's (saved)

static void save_usb_host(bool on)
{
    nvs_handle_t h;
    if (nvs_open("dongle", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "usbhost", on);
    nvs_commit(h);
    nvs_close(h);
}

static bool load_usb_host(void)
{
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open("dongle", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "usbhost", &v);
        nvs_close(h);
    }
    return v;
}

// the line protocol (ctrl-] p)
static bool proto_on;
static char line[4096];
static size_t line_n;
static bool line_over, resync;

// every character the typist maps, for the screen to show in one line (the quote itself is
// tested by the line's own quotes)
static const char TEST_LINE[] =
    "?\"abcdefghijklmnopqrstuvwxyz 0123456789 !#$%&'()*+,-./:;<=>?@[]^_\\\"\r";

static void put_line(void *ctx, const char *s)
{
    (void)ctx;
    printf("%s\n", s);
    fflush(stdout);
}

// raw mode's messages: the same text without the protocol's "warn " in front
static void put_message(void *ctx, const char *s)
{
    (void)ctx;
    printf("%s\n", strncmp(s, "warn ", 5) == 0 ? s + 5 : s);
}

static void proto_start(void)
{
    proto_on = true;
    esp_log_level_set("*", ESP_LOG_NONE);       // nothing but replies on the console
    line_n = 0;
    line_over = false;
    put_line(NULL, "ok proto 1");
}

static void command(uint8_t c)
{
    int h, g;
    switch (c) {
    case '?': case 'h':
        printf("ctrl-] then: ? d x S C 8 R r k c u T + - p U M W  (type anything else straight to the C128)\n");
        break;
    case 'd': {
        char s[200];
        core_status(s, sizeof s);
        printf("%s restore=%d token=%s usb=%s", s, restore_pressed(), auth_token(), usb_host ? "host" : "device");
        if (usb_host) printf(" keyboard=%s map=%s", usbkbd_connected() ? "yes" : "no", hidmap_layout_name(usbkbd_layout()));
        printf("\n");
        break;
    }
    case 'x': core_release_all(); printf("every key released\n"); break;
    case 'W': setup_start(); printf("setup mode: join the Wi-Fi network %s for 10 minutes\n", wifi_ap_name()); break;
    case 'S': locks_toggle(LOCK_SHIFT); break;
    case 'C': locks_toggle(LOCK_CAPS); break;
    case '8': locks_toggle(LOCK_4080); printf("40/80 applies at the next reset\n"); break;
    case 'R': core_restore(); printf("RESTORE\n"); break;
    case 'r': core_runstop_restore(); printf("RUN/STOP+RESTORE\n"); break;
    case 'k': next_mods |= TY_MOD_CBM; break;
    case 'c': next_mods |= TY_MOD_CTRL; break;
    case 'u':
        core_set_swap_case(!core_swap_case());
        printf("case swap %s: %s\n", core_swap_case() ? "on" : "off",
               core_swap_case() ? "capitals type without SHIFT" : "lower case types without SHIFT");
        break;
    case 'T': {                                // always in normal case: the line is written for it
        bool swap = core_swap_case();
        core_set_swap_case(false);
        core_type(TEST_LINE, sizeof TEST_LINE - 1, put_message, NULL);
        core_set_swap_case(swap);
        break;
    }
    case '+':
        core_speed(&h, &g);
        core_set_speed(h + 10, g + 10);
        printf("hold %d ms, gap %d ms\n", h + 10, g + 10);
        break;
    case '-':
        core_speed(&h, &g);
        if (h > 20) { h -= 10; g -= 10; core_set_speed(h, g); }
        printf("hold %d ms, gap %d ms\n", h, g);
        break;
    case 'p': proto_start(); break;
    case 'U':
        save_usb_host(!usb_host);
        printf("USB %s mode: restarting%s\n", usb_host ? "device" : "host",
               usb_host ? "" : "; the console is on the UART port from now on (ctrl-] U there to undo)");
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(200));
        esp_restart();
        break;
    case 'M':
        usbkbd_set_layout(usbkbd_layout() == HM_SYMBOLIC ? HM_POSITIONAL : HM_SYMBOLIC);
        printf("USB keyboard map: %s\n", hidmap_layout_name(usbkbd_layout()));
        break;
    default: printf("no command '%c' (ctrl-] ? for the list)\n", c); break;
    }
}

static void run(ty_event_t *ev, int n)
{
    for (int i = 0; i < n; i++) {
        switch (ev[i].kind) {
        case TY_STROKE: core_stroke(&ev[i], next_mods); next_mods = 0; break;
        case TY_COMMAND: command(ev[i].byte); break;
        case TY_UNMAPPED:
            if (ev[i].byte == '{') printf("unknown or unfinished {token}, skipped\n");
            else printf("no C128 key for 0x%02x\n", ev[i].byte);
            break;
        default: break;
        }
    }
}

// the protocol: ctrl-] p starts over; \r or \n ends a line
static void proto_byte(uint8_t b)
{
    if (resync) {
        resync = false;
        if (b == 'p') { line_n = 0; line_over = false; put_line(NULL, "ok proto 1"); return; }
    }
    if (b == TY_COMMAND_KEY) { resync = true; return; }
    if (b == '\r' || b == '\n') {
        if (line_over) {
            put_line(NULL, "err line too long");
        } else {
            line[line_n] = 0;
            if (core_exec(line, put_line, NULL) == P_RAW) {
                proto_on = false;
                esp_log_level_set("*", ESP_LOG_INFO);
                put_line(NULL, "ok raw");
            }
        }
        line_n = 0;
        line_over = false;
        return;
    }
    if (line_n < sizeof line - 1) line[line_n++] = (char)b;
    else line_over = true;
}

// bytes from the console go through a queue to the typer; a paste waits in the driver's
// RX_BUFFER while keys are typed out.  ctrl-X never reaches the queue: it cancels at once, empties
// the queue, and drops whatever else arrives in the next 300 ms (the rest of a paste in flight).
#define CANCEL_BYTE 0x18
#define CANCEL_QUIET_MS 300

static int read_uart(uint8_t *b) { return uart_read_bytes(UART_NUM_0, b, 1, portMAX_DELAY); }
static int read_usb(uint8_t *b) { return usb_serial_jtag_read_bytes(b, 1, portMAX_DELAY); }

// one per way in: arg is its read function
static void console_task(void *arg)
{
    int (*read)(uint8_t *) = arg;
    TickType_t dropping_until = 0;
    for (;;) {
        uint8_t b;
        if (read(&b) != 1) continue;
        TickType_t now = xTaskGetTickCount();
        if (b == CANCEL_BYTE) {
            core_cancel();
            xQueueReset(bytes);
            dropping_until = now + pdMS_TO_TICKS(CANCEL_QUIET_MS);
            if (!proto_on) printf("cancelled\n");
            continue;
        }
        if ((int32_t)(dropping_until - now) > 0) {
            dropping_until = now + pdMS_TO_TICKS(CANCEL_QUIET_MS);
            continue;
        }
        xQueueSend(bytes, &b, portMAX_DELAY);
    }
}

static void typer_task(void *arg)
{
    ty_event_t ev[TY_MAX_EVENTS];
    bool restore_was = false;
    for (;;) {
        uint8_t b;
        typer.swap_case = core_swap_case();
        if (xQueueReceive(bytes, &b, pdMS_TO_TICKS(QUIET_MS)) == pdTRUE) {
            if (proto_on) proto_byte(b);
            else run(ev, typist_feed(&typer, b, ev));
        } else if (!proto_on) {
            run(ev, typist_idle(&typer, ev));
        }
        bool restore_now = restore_pressed();          // the 128D keyboard's RESTORE, through D3
        if (restore_now != restore_was) {
            restore_was = restore_now;
            if (proto_on) put_line(NULL, restore_now ? "evt restore down" : "evt restore up");
            else printf("%s RESTORE\n", restore_now ? "down" : "up  ");
        }
    }
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();          // locks_init() erases a full or old store
    usb_host = err == ESP_OK && load_usb_host();
    // output goes to both (UART0 the primary console, USB the secondary: sdkconfig.dongle)
    uart_driver_install(UART_NUM_0, RX_BUFFER, 0, 0, NULL, 0);
    uart_vfs_dev_use_driver(UART_NUM_0);
    if (!usb_host) {
        usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
        cfg.rx_buffer_size = RX_BUFFER;
        usb_serial_jtag_driver_install(&cfg);
        usb_serial_jtag_vfs_use_driver();
    }

    ESP_LOGI(TAG, "breadboard dongle: type here, ctrl-] ? for commands; USB %s mode", usb_host ? "host" : "device");
    ch446q_init();          // everything open first
    locks_init();           // then the saved lock state
    auth_init();            // the web page's and MCP's token, made on first boot
    core_init();
    usbkbd_init();          // the USB keyboard's maps, editable in either mode
    wifi_start();           // joins the saved network, if any; the web page follows
    if (usb_host) usbkbd_start();
    ota_boot_check();       // a new app is kept once it is back on Wi-Fi
    setup_init();           // PAIR held 3 s, or no network saved: setup mode (main/setup.h)

    typist_init(&typer);
    bytes = xQueueCreate(QUEUE_LEN, 1);
    xTaskCreate(typer_task, "typer", 6144, NULL, 10, NULL);
    xTaskCreate(console_task, "console_uart", 4096, read_uart, 5, NULL);
    if (!usb_host) xTaskCreate(console_task, "console_usb", 4096, read_usb, 5, NULL);
}
