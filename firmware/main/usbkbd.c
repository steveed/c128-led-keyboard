// USB keyboard mode (usbkbd.h).  The keys are mapped by their legends, PC style: letters,
// digits and punctuation as printed (forcing SHIFT where a PC needs it, as for @ and :),
// RUN/STOP is Pause, C= is the GUI key, INST/DEL is Backspace, CLR/HOME is Home, HELP,
// LINE FEED and 40/80 are F9 to F11, and the keypad is the keypad.  SHIFT LOCK holds left
// SHIFT while it is on.
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/rtc_cntl_struct.h"
#include "tinyusb.h"
#include "tusb_cdc_acm.h"
#include "tusb_console.h"
#include "keymap.h"
#include "locks.h"
#include "usbkbd.h"

static const char *TAG = "usbkbd";

// ---------------------------------------------------------------- descriptors

enum { ITF_CDC = 0, ITF_CDC_DATA, ITF_HID, ITF_COUNT };
#define EP_CDC_NOTIF 0x81
#define EP_CDC_OUT   0x02
#define EP_CDC_IN    0x82
#define EP_HID       0x83
#define CFG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN)

static const uint8_t hid_report_desc[] = { TUD_HID_REPORT_DESC_KEYBOARD() };

static const uint8_t cfg_desc[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CFG_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(ITF_CDC, 4, EP_CDC_NOTIF, 8, EP_CDC_OUT, EP_CDC_IN, 64),
    TUD_HID_DESCRIPTOR(ITF_HID, 5, HID_ITF_PROTOCOL_KEYBOARD, sizeof(hid_report_desc), EP_HID, 8, 1),
};

// Espressif's VID with TinyUSB's usual PID for a CDC + HID device: fine for a hobby board.
static const tusb_desc_device_t dev_desc = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,
    .idProduct = 0x4005,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

static const char *str_desc[] = {
    (const char[]){0x09, 0x04},     // 0: English (US)
    "C128 LED keyboard",            // 1: manufacturer
    "C128 LED keyboard",            // 2: product
    "rev3",                         // 3: serial
    "C128 keyboard console",        // 4: CDC
    "C128 keyboard",                // 5: HID
};

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    (void)instance;
    return hid_report_desc;
}

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type, uint8_t *buf, uint16_t len)
{
    (void)instance; (void)id; (void)type; (void)buf; (void)len;
    return 0;
}

// The PC's LED report (its own CAPS LOCK etc.): the C128's locks are the keyboard's own, so ignore it.
void tud_hid_set_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type, uint8_t const *buf, uint16_t len)
{
    (void)instance; (void)id; (void)type; (void)buf; (void)len;
}

// ---------------------------------------------------------------- key map

#define FORCE_SHIFT 0x80        // in .mod: send with left SHIFT even if no SHIFT is held

typedef struct { const char *name; uint8_t usage; uint8_t mod; } legend_t;

static const legend_t LEGENDS[] = {
    {"Esc", HID_KEY_ESCAPE, 0}, {"Tab", HID_KEY_TAB, 0}, {"Alt", 0, KEYBOARD_MODIFIER_LEFTALT},
    {"CapsLock", HID_KEY_CAPS_LOCK, 0}, {"Help", HID_KEY_F9, 0}, {"LineFeed", HID_KEY_F10, 0},
    {"40/80", HID_KEY_F11, 0}, {"NoScroll", HID_KEY_SCROLL_LOCK, 0},
    {"Crsr-Up", HID_KEY_ARROW_UP, 0}, {"Crsr-Down", HID_KEY_ARROW_DOWN, 0},
    {"Crsr-Left", HID_KEY_ARROW_LEFT, 0}, {"Crsr-Right", HID_KEY_ARROW_RIGHT, 0},
    {"Crsr Vert", HID_KEY_ARROW_DOWN, 0}, {"Crsr Horiz", HID_KEY_ARROW_RIGHT, 0},
    {"F1", HID_KEY_F1, 0}, {"F3", HID_KEY_F3, 0}, {"F5", HID_KEY_F5, 0}, {"F7", HID_KEY_F7, 0},
    {"LeftArrow", HID_KEY_GRAVE, 0},
    {"1", HID_KEY_1, 0}, {"2", HID_KEY_2, 0}, {"3", HID_KEY_3, 0}, {"4", HID_KEY_4, 0},
    {"5", HID_KEY_5, 0}, {"6", HID_KEY_6, 0}, {"7", HID_KEY_7, 0}, {"8", HID_KEY_8, 0},
    {"9", HID_KEY_9, 0}, {"0", HID_KEY_0, 0},
    {"+", HID_KEY_KEYPAD_ADD, 0}, {"-", HID_KEY_MINUS, 0}, {"£", HID_KEY_BACKSLASH, 0},
    {"Clr/Home", HID_KEY_HOME, 0}, {"Inst/Del", HID_KEY_BACKSPACE, 0},
    {"Ctrl", 0, KEYBOARD_MODIFIER_LEFTCTRL},
    {"@", HID_KEY_2, FORCE_SHIFT}, {"*", HID_KEY_KEYPAD_MULTIPLY, 0}, {"UpArrow", HID_KEY_6, FORCE_SHIFT},
    {"Run/Stop", HID_KEY_PAUSE, 0},
    {":", HID_KEY_SEMICOLON, FORCE_SHIFT}, {";", HID_KEY_SEMICOLON, 0}, {"=", HID_KEY_EQUAL, 0},
    {"Return", HID_KEY_ENTER, 0},
    {"C=", 0, KEYBOARD_MODIFIER_LEFTGUI}, {"L-Shift", 0, KEYBOARD_MODIFIER_LEFTSHIFT},
    {"R-Shift", 0, KEYBOARD_MODIFIER_RIGHTSHIFT},
    {",", HID_KEY_COMMA, 0}, {".", HID_KEY_PERIOD, 0}, {"/", HID_KEY_SLASH, 0},
    {"Space", HID_KEY_SPACE, 0},
    {"Num0", HID_KEY_KEYPAD_0, 0}, {"Num1", HID_KEY_KEYPAD_1, 0}, {"Num2", HID_KEY_KEYPAD_2, 0},
    {"Num3", HID_KEY_KEYPAD_3, 0}, {"Num4", HID_KEY_KEYPAD_4, 0}, {"Num5", HID_KEY_KEYPAD_5, 0},
    {"Num6", HID_KEY_KEYPAD_6, 0}, {"Num7", HID_KEY_KEYPAD_7, 0}, {"Num8", HID_KEY_KEYPAD_8, 0},
    {"Num9", HID_KEY_KEYPAD_9, 0}, {"Num.", HID_KEY_KEYPAD_DECIMAL, 0},
    {"Num+", HID_KEY_KEYPAD_ADD, 0}, {"Num-", HID_KEY_KEYPAD_SUBTRACT, 0},
    {"NumEnter", HID_KEY_KEYPAD_ENTER, 0},
    // ShiftLock: no usage of its own, it holds left SHIFT through the lock state
};

static uint8_t usage_of[MATRIX_ROWS][MATRIX_COLS];
static uint8_t mod_of[MATRIX_ROWS][MATRIX_COLS];
static volatile bool held[MATRIX_ROWS][MATRIX_COLS];
static volatile bool enabled = true;     // keys to the PC; off while testing on the C128
static volatile bool paused;             // LED mode has the keys

static void build_map(void)
{
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            const char *n = KEY_NAMES[r][c];
            if (!n) continue;
            if (n[0] >= 'A' && n[0] <= 'Z' && n[1] == 0) {          // single letters
                usage_of[r][c] = HID_KEY_A + (n[0] - 'A');
                continue;
            }
            for (size_t i = 0; i < sizeof LEGENDS / sizeof LEGENDS[0]; i++)
                if (strcmp(n, LEGENDS[i].name) == 0) {
                    usage_of[r][c] = LEGENDS[i].usage;
                    mod_of[r][c] = LEGENDS[i].mod;
                    break;
                }
        }
}

void usbkbd_key(int r, int c, bool down)
{
    if (r >= 0 && r < MATRIX_ROWS && c >= 0 && c < MATRIX_COLS) held[r][c] = down;
}

bool usbkbd_mounted(void)
{
    return tud_mounted();
}

// ---------------------------------------------------------------- report task

// Build the boot report from what is held now: modifiers, up to six usages, or the
// roll-over error code in all six when more are down.
static void build_report(uint8_t *mods, uint8_t keys[6])
{
    uint8_t m = 0;
    int n = 0;
    bool force_shift = false, over = false;
    memset(keys, 0, 6);
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            if (!held[r][c]) continue;
            m |= mod_of[r][c] & ~FORCE_SHIFT;
            if (mod_of[r][c] & FORCE_SHIFT) force_shift = true;
            uint8_t u = usage_of[r][c];
            if (!u) continue;
            if (n < 6) keys[n++] = u; else over = true;
        }
    if (locks_get(LOCK_SHIFT) || force_shift) m |= KEYBOARD_MODIFIER_LEFTSHIFT;
    if (over) memset(keys, HID_KEY_NONE + 1, 6);    // 0x01: ErrorRollOver
    *mods = m;
}

static void report_task(void *arg)
{
    uint8_t last_mods = 0, last_keys[6] = {0};
    bool sent_once = false;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1));
        if (!tud_mounted()) { sent_once = false; continue; }
        uint8_t mods = 0, keys[6] = {0};
        if (enabled && !paused) build_report(&mods, keys);    // off: an empty report releases anything held
        if (sent_once && mods == last_mods && memcmp(keys, last_keys, 6) == 0) continue;
        if (tud_suspended()) { tud_remote_wakeup(); continue; }
        if (!tud_hid_ready()) continue;
        if (tud_hid_keyboard_report(0, mods, keys)) {
            last_mods = mods; memcpy(last_keys, keys, 6); sent_once = true;
        }
    }
}

// ---------------------------------------------------------------- init

void usbkbd_init(void)
{
    build_map();
    const tinyusb_config_t cfg = {
        .device_descriptor = &dev_desc,
        .string_descriptor = str_desc,
        .string_descriptor_count = sizeof str_desc / sizeof str_desc[0],
        .external_phy = false,
        .configuration_descriptor = cfg_desc,
    };
    ESP_ERROR_CHECK(tinyusb_driver_install(&cfg));
    const tinyusb_config_cdcacm_t acm = {
        .usb_dev = TINYUSB_USBDEV_0,
        .cdc_port = TINYUSB_CDC_ACM_0,
    };
    ESP_ERROR_CHECK(tusb_cdc_acm_init(&acm));
    ESP_ERROR_CHECK(esp_tusb_init_console(TINYUSB_CDC_ACM_0));
    setvbuf(stdout, NULL, _IOLBF, 256);
    xTaskCreate(report_task, "usbkbd", 3072, NULL, 9, NULL);
    ESP_LOGI(TAG, "USB keyboard + console up");
}

void usbkbd_pause(bool on)
{
    paused = on;
}

void usbkbd_load(void)
{
    nvs_handle_t h;
    uint8_t v = 1;
    if (nvs_open("usb", NVS_READONLY, &h) == ESP_OK) { nvs_get_u8(h, "hid", &v); nvs_close(h); }
    enabled = v;
    if (!enabled) printf("USB keys off (U turns them on)\n");
}

void usbkbd_toggle(void)
{
    enabled = !enabled;
    nvs_handle_t h;
    if (nvs_open("usb", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "hid", enabled);
        nvs_commit(h);
        nvs_close(h);
    }
    printf("USB keys %s\n", enabled ? "on" : "off");
}

void usbkbd_download_mode(void)
{
    printf("restarting into download mode\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(100));
    // Map the internal PHY back to the USB Serial/JTAG (the ROM's download port).  These are
    // RTC registers, so they survive the restart; the ROM then sees the forced-download flag.
    RTCCNTL.usb_conf.sw_hw_usb_phy_sel = 1;
    RTCCNTL.usb_conf.sw_usb_phy_sel = 0;
    REG_WRITE(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT);
    esp_restart();
}
