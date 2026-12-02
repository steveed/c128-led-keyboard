#include "usbkbd.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs.h"
#include "usb/usb_host.h"
#include "usb/hid_host.h"
#include "ch446q.h"
#include "core.h"
#include "keymap.h"
#include "locks.h"

static const char *TAG = "usbkbd";

static hm_map_t maps[HM_LAYOUTS], defaults[HM_LAYOUTS];
static const char *const MAP_KEYS[HM_LAYOUTS] = {"sym", "pos"};   // NVS: a map's edits, the whole table
static hm_layout_t layout;
static hidmap_t engine;
static uint16_t applied[8];          // the crosspoints the keyboard has closed
static int keyboards;                // open now
static void (*changed)(void);        // the web server's live view

// what reaches the keyboard task: a device arriving, or a report (or a keyboard gone: len 0)
typedef struct {
    hid_host_device_handle_t dev;
    bool arrived;
    uint8_t len;
    uint8_t data[8];
} msg_t;
static QueueHandle_t q;

static void save_layout(void)
{
    nvs_handle_t h;
    if (nvs_open("usbkbd", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "layout", layout);
    nvs_commit(h);
    nvs_close(h);
}

static void save_map(hm_layout_t which)
{
    nvs_handle_t h;
    if (nvs_open("usbkbd", NVS_READWRITE, &h) != ESP_OK) return;
    if (memcmp(&maps[which], &defaults[which], sizeof maps[which]) == 0) nvs_erase_key(h, MAP_KEYS[which]);
    else nvs_set_blob(h, MAP_KEYS[which], &maps[which], sizeof maps[which]);
    nvs_commit(h);
    nvs_close(h);
}

static void load_maps(void)
{
    nvs_handle_t h;
    bool open = nvs_open("usbkbd", NVS_READONLY, &h) == ESP_OK;
    for (int i = 0; i < HM_LAYOUTS; i++) {
        hidmap_default(&defaults[i], i);
        size_t n = sizeof maps[i];
        if (!open || nvs_get_blob(h, MAP_KEYS[i], &maps[i], &n) != ESP_OK || n != sizeof maps[i])
            maps[i] = defaults[i];
    }
    if (open) nvs_close(h);
}

static void load_layout(void)
{
    nvs_handle_t h;
    uint8_t v = HM_SYMBOLIC;
    if (nvs_open("usbkbd", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "layout", &v);
        nvs_close(h);
    }
    layout = v < HM_LAYOUTS ? v : HM_SYMBOLIC;
}

// Close and open crosspoints to match: everything that opens first, so a key that needs SHIFT
// off (the PC's shift-2, the C128's @) never meets the SHIFT it replaces in one scan.
static void apply(const uint16_t want[8])
{
    core_lock();
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < HOST_COLS; c++)
            if ((applied[r] & ~want[r]) & (1u << c)) ch446q_set(r, c, false);
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < HOST_COLS; c++)
            if ((want[r] & ~applied[r]) & (1u << c)) ch446q_set(r, c, true);
    memcpy(applied, want, sizeof applied);
    core_unlock();
    if (changed) changed();
}

static void run_action(const hm_action_t *a)
{
    switch (a->kind) {
    case HM_ACT_LOCK:
        locks_toggle(a->lock == HOST_LOCK_CAPS ? LOCK_CAPS : a->lock == HOST_LOCK_4080 ? LOCK_4080 : LOCK_SHIFT);
        if (a->lock == HOST_LOCK_4080) ESP_LOGI(TAG, "40/80 %s, applies at the next reset", locks_get(LOCK_4080) ? "80" : "40");
        break;
    case HM_ACT_RESTORE: core_restore(); break;
    case HM_ACT_RUNSTOP_RESTORE: core_runstop_restore(); break;
    case HM_ACT_MAP_TOGGLE: usbkbd_set_layout(layout == HM_SYMBOLIC ? HM_POSITIONAL : HM_SYMBOLIC); break;
    }
}

hm_layout_t usbkbd_layout(void) { return layout; }
const hm_map_t *usbkbd_map(bool builtin) { return builtin ? &defaults[layout] : &maps[layout]; }

// read from the web server's task while the keyboard task writes: a torn read only shows a
// stale key for one poll
void usbkbd_live(uint8_t held[HM_MAX_HELD], int *n, uint8_t *modifiers, uint16_t matrix[8], uint8_t *last)
{
    *n = engine.n;
    memcpy(held, engine.usage, sizeof engine.usage);
    *modifiers = engine.modifiers;
    memcpy(matrix, applied, sizeof applied);
    *last = engine.last;
}
bool usbkbd_connected(void) { return keyboards > 0; }
void usbkbd_on_change(void (*fn)(void)) { changed = fn; }

void usbkbd_set_layout(hm_layout_t which)
{
    if (which >= HM_LAYOUTS) return;
    layout = which;
    engine.map = &maps[which];        // keys held keep the entries they went down with
    save_layout();
    if (changed) changed();
    ESP_LOGI(TAG, "%s map", hidmap_layout_name(which));
}

static void interface_event(hid_host_device_handle_t dev, const hid_host_interface_event_t event, void *arg)
{
    msg_t m = {.dev = dev};
    switch (event) {
    case HID_HOST_INTERFACE_EVENT_INPUT_REPORT: {
        uint8_t buf[64];
        size_t n = 0;
        if (hid_host_device_get_raw_input_report_data(dev, buf, sizeof buf, &n) != ESP_OK || n < 8) return;
        memcpy(m.data, buf, 8);
        m.len = 8;
        xQueueSend(q, &m, 0);
        break;
    }
    case HID_HOST_INTERFACE_EVENT_DISCONNECTED:
        xQueueSend(q, &m, portMAX_DELAY);           // len 0: gone
        break;
    default:
        break;
    }
}

static void driver_event(hid_host_device_handle_t dev, const hid_host_driver_event_t event, void *arg)
{
    if (event != HID_HOST_DRIVER_EVENT_CONNECTED) return;
    msg_t m = {.dev = dev, .arrived = true};
    xQueueSend(q, &m, portMAX_DELAY);
}

static void open_device(hid_host_device_handle_t dev)
{
    hid_host_dev_params_t p;
    if (hid_host_device_get_params(dev, &p) != ESP_OK) return;
    // only boot keyboards: a keyboard's media keys and a mouse are other interfaces
    if (p.sub_class != HID_SUBCLASS_BOOT_INTERFACE || p.proto != HID_PROTOCOL_KEYBOARD) {
        ESP_LOGI(TAG, "HID interface %d (protocol %d) is not a keyboard, ignored", p.iface_num, p.proto);
        return;
    }
    const hid_host_device_config_t cfg = {.callback = interface_event};
    if (hid_host_device_open(dev, &cfg) != ESP_OK) return;
    hid_class_request_set_protocol(dev, HID_REPORT_PROTOCOL_BOOT);
    hid_class_request_set_idle(dev, 0, 0);
    if (hid_host_device_start(dev) != ESP_OK) {
        hid_host_device_close(dev);
        return;
    }
    keyboards++;
    ESP_LOGI(TAG, "keyboard connected, %s map (Pause switches)", hidmap_layout_name(layout));
}

static void keyboard_task(void *arg)
{
    for (;;) {
        msg_t m;
        xQueueReceive(q, &m, portMAX_DELAY);
        if (m.arrived) { open_device(m.dev); continue; }
        uint16_t want[8];
        if (m.len == 0) {                            // gone: let go of everything it held
            hid_host_device_close(m.dev);
            if (keyboards > 0) keyboards--;
            hidmap_init(&engine, &maps[layout]);
            memset(want, 0, sizeof want);
            apply(want);
            ESP_LOGI(TAG, "keyboard disconnected");
            continue;
        }
        hm_action_t acts[HM_MAX_ACTIONS];
        int n = hidmap_report(&engine, m.data, m.len, want, acts);
        if (n < 0) continue;
        apply(want);
        for (int i = 0; i < n; i++) run_action(&acts[i]);
        if (n) {                                     // a map switch changes what is held
            hidmap_matrix(&engine, want);
            apply(want);
        }
    }
}

static void usb_lib_task(void *arg)
{
    for (;;) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
    }
}

void usbkbd_init(void)
{
    load_maps();
    load_layout();
    hidmap_init(&engine, &maps[layout]);
}

void usbkbd_command(char *args, core_out_fn out, void *ctx)
{
    static char reply[1200];
    char w[16] = "";
    sscanf(args, "%15s", w);
    hm_map_t *m = &maps[layout];
    if (!w[0]) {
        const char *last = engine.last ? hidmap_usage_name(engine.last) : "none";
        snprintf(reply, sizeof reply, "ok map=%s keyboard=%s changed=%d last=%s", hidmap_layout_name(layout),
                 keyboards ? "yes" : "no", hidmap_changes(m, &defaults[layout], NULL, 0), last ? last : "?");
    } else if (strcasecmp(w, "symbolic") == 0 || strcasecmp(w, "positional") == 0) {
        usbkbd_set_layout(tolower((unsigned char)w[0]) == 's' ? HM_SYMBOLIC : HM_POSITIONAL);
        snprintf(reply, sizeof reply, "ok map=%s", hidmap_layout_name(layout));
    } else if (strcasecmp(w, "reset") == 0) {
        *m = defaults[layout];
        save_map(layout);
        snprintf(reply, sizeof reply, "ok %s map back to the built-in one", hidmap_layout_name(layout));
    } else if (strcasecmp(w, "changed") == 0) {
        char *list = reply + 3;
        strcpy(reply, "ok ");
        hidmap_changes(m, &defaults[layout], list, sizeof reply - 3);
        if (!*list) reply[2] = 0;
    } else if (strcasecmp(w, "pckeys") == 0) {
        size_t n = (size_t)snprintf(reply, sizeof reply, "ok");
        for (int u = HM_FIRST_NAMED; u <= HM_LAST_NAMED; u++) {
            const char *name = hidmap_usage_name(u);
            if (name && n + strlen(name) + 2 < sizeof reply) n += (size_t)snprintf(reply + n, sizeof reply - n, " %s", name);
        }
    } else if (hidmap_edit(m, &defaults[layout], args, reply, sizeof reply)) {
        save_map(layout);
    }
    if (out) out(ctx, reply);
}

void usbkbd_start(void)
{
    q = xQueueCreate(32, sizeof(msg_t));

    const usb_host_config_t host = {.intr_flags = ESP_INTR_FLAG_LEVEL1};
    ESP_ERROR_CHECK(usb_host_install(&host));
    xTaskCreate(usb_lib_task, "usb_lib", 4096, NULL, 2, NULL);
    const hid_host_driver_config_t hid = {
        .create_background_task = true,
        .task_priority = 5,
        .stack_size = 4096,
        .core_id = 0,
        .callback = driver_event,
    };
    ESP_ERROR_CHECK(hid_host_install(&hid));
    xTaskCreate(keyboard_task, "usbkbd", 4096, NULL, 9, NULL);
    ESP_LOGI(TAG, "USB host: plug a keyboard (or a powered hub) into the USB port");
}
