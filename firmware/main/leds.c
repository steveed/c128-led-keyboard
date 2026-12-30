// The LED engine's task: per-key lighting on the SK6812 chain, settings saved to NVS.
//
// The scan task hands key changes over through a queue (it never waits on the LEDs); this
// task draws a frame every 20 ms with led_engine.c and sends it out over RMT.  Settings
// changes are saved 2 s after the last one, so stepping through the patterns doesn't wear
// the flash.
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "pins.h"
#include "keymap.h"
#include "led_map.h"
#include "led_engine.h"
#include "locks.h"
#include "ws2812.h"
#include "leds.h"

static const char *TAG = "leds";

#define FRAME_MS     20
#define SAVE_AFTER_MS 2000
#define CFG_VERSION  3        // 2: lock_bri added; 3: master_bri

typedef struct { uint8_t version; led_settings_t s; } saved_t;

static led_settings_t cfg;
static QueueHandle_t events;            // uint16_t: led | down << 15
static nvs_handle_t nvs;
static volatile bool dirty;
static volatile uint32_t dirty_ms, last_ma;
static uint8_t frame[3 * LED_MAX];
static volatile bool blank_tail = true;  // send black past the chain's end (boot, count lowered)

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

// LED mode overlay: which setting the number-row bar shows (MENU_OFF: no overlay)
enum { MENU_OFF, MENU_MASTER, MENU_PATTERN, MENU_SPEED, MENU_ACTION, MENU_ACTION_BRI };
static volatile int menu = MENU_OFF;
#define BAR_LEN 16
static const char *const BAR_KEYS[BAR_LEN] = {"LeftArrow", "1", "2", "3", "4", "5", "6", "7", "8",
                                              "9", "0", "+", "-", "£", "Clr/Home", "Inst/Del"};
static const char *const MENU_KEYS[] = {"Crsr-Up", "Crsr-Down", "Crsr-Left", "Crsr-Right"};
static uint8_t bar_led[BAR_LEN], menu_led[4], setup_led;
static volatile bool setup_blink;

static uint8_t led_named(const char *name)
{
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++)
            if (KEY_NAMES[r][c] && strcmp(KEY_NAMES[r][c], name) == 0) return LED_OF_KEY[r][c];
    return LED_NONE;
}

static void put(int led, uint8_t r, uint8_t g, uint8_t b)
{
    if (led == LED_NONE || led >= cfg.count) return;
    frame[3 * led] = g; frame[3 * led + 1] = r; frame[3 * led + 2] = b;
}

// Drawn over the engine's frame at a fixed level, so it reads at any master brightness.
static void menu_overlay(void)
{
    int n;
    switch (menu) {
    case MENU_PATTERN:    n = cfg.pattern + 1; break;
    case MENU_SPEED:      n = cfg.speed; break;
    case MENU_ACTION:     n = cfg.action + 1; break;
    case MENU_ACTION_BRI: n = cfg.action_bri; break;
    default:              n = cfg.master_bri; break;
    }
    for (int i = 0; i < BAR_LEN; i++) {
        if (i < n) put(bar_led[i], 40, 40, 40);
        else put(bar_led[i], 0, 0, 0);
    }
    for (int i = 0; i < 4; i++) put(menu_led[i], 0, 40, 10);
}

void leds_menu(bool on)
{
    menu = on ? MENU_MASTER : MENU_OFF;
}

void leds_menu_cmd(int ch)
{
    switch (ch) {
    case '*': case '/': menu = MENU_MASTER; break;
    case 'p': case 'o': menu = MENU_PATTERN; break;
    case '>': case '<': menu = MENU_SPEED; break;
    case 'a':           menu = MENU_ACTION; break;
    case ']': case '[': menu = MENU_ACTION_BRI; break;
    default: return;
    }
    leds_console(ch);
}

static void load(void)
{
    led_defaults(&cfg);
    if (nvs_open("leds", NVS_READWRITE, &nvs) != ESP_OK) { nvs = 0; return; }
    saved_t sv;
    size_t len = sizeof sv;
    if (nvs_get_blob(nvs, "cfg", &sv, &len) == ESP_OK && len == sizeof sv && sv.version == CFG_VERSION)
        cfg = sv.s;
    led_clamp(&cfg);
}

static void save(void)
{
    if (!nvs) return;
    saved_t sv = {.version = CFG_VERSION, .s = cfg};
    nvs_set_blob(nvs, "cfg", &sv, sizeof sv);
    nvs_commit(nvs);
}

static void changed(void)
{
    led_clamp(&cfg);
    dirty = true;
    dirty_ms = now_ms();
}

static void led_task(void *arg)
{
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        uint32_t t = now_ms();
        uint16_t ev;
        while (xQueueReceive(events, &ev, 0) == pdTRUE)
            engine_key(&cfg, ev & 0x7FFF, ev >> 15, t);
        led_locks_t lk = {locks_get(LOCK_SHIFT), locks_get(LOCK_CAPS), locks_get(LOCK_4080)};
        last_ma = engine_frame(&cfg, lk, t, frame);
        if (setup_blink) put(setup_led, 0, 0, t / 500 % 2 ? 60 : 0);
        if (menu != MENU_OFF) menu_overlay();
        int n = cfg.count;
        if (blank_tail) {                 // LEDs past the end keep their last color otherwise
            blank_tail = false;
            memset(frame + 3 * n, 0, 3 * (LED_MAX - n));
            n = LED_MAX;
        }
        ws2812_show(frame, n);
        if (dirty && t - dirty_ms > SAVE_AFTER_MS) { dirty = false; save(); }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(FRAME_MS));
    }
}

void leds_init(void)
{
    load();
    engine_reset((uint32_t)esp_timer_get_time() | 1);
    events = xQueueCreate(64, sizeof(uint16_t));
    for (int i = 0; i < BAR_LEN; i++) bar_led[i] = led_named(BAR_KEYS[i]);
    for (int i = 0; i < 4; i++) menu_led[i] = led_named(MENU_KEYS[i]);
    setup_led = led_named("W");
    ESP_ERROR_CHECK(ws2812_init(PIN_LED_DATA, LED_MAX));
#ifdef PIN_LED_EN
    // rev 3: Q4 switches the LEDs' 5 V and is off until this pin goes high.  The data line
    // idles low, so the first LED is not powered through DIN; give the rail ~10 ms to come up
    // through the soft-start before the first frame.
    gpio_set_level(PIN_LED_EN, 1);
    gpio_set_direction(PIN_LED_EN, GPIO_MODE_OUTPUT);
    vTaskDelay(pdMS_TO_TICKS(10));
#endif
    xTaskCreate(led_task, "leds", 4096, NULL, 4, NULL);
    ESP_LOGI(TAG, "%d LEDs, pattern %d (%s), cap %d mA", cfg.count, cfg.pattern,
             LED_PATTERN_NAMES[cfg.pattern], cfg.cap_ma);
}

static void post(int led, bool down)
{
    if (led == LED_NONE || !events) return;
    uint16_t ev = (uint16_t)(led | (down ? 0x8000 : 0));
    xQueueSend(events, &ev, 0);           // never block the scan; a full queue drops a flash
}

void leds_key(int row, int col, bool down) { post(LED_OF_KEY[row][col], down); }
void leds_restore(bool down) { post(LED_RESTORE, down); }

led_settings_t leds_get(void) { return cfg; }
int leds_current_ma(void) { return (int)last_ma; }
void leds_setup_blink(bool on) { setup_blink = on; }

void leds_set(led_settings_t s)
{
    led_clamp(&s);
    bool shorter = s.count < cfg.count;
    cfg = s;
    if (shorter) blank_tail = true;
    changed();
}

void leds_dump(void)
{
    printf("leds: master brightness %d; pattern %d %s, brightness %d, speed %d; key action %d %s, brightness %d; "
           "lock brightness %d; cap %d mA (now ~%lu mA), %d LEDs\n",
           cfg.master_bri, cfg.pattern, LED_PATTERN_NAMES[cfg.pattern], cfg.pattern_bri, cfg.speed,
           cfg.action, LED_ACTION_NAMES[cfg.action], cfg.action_bri, cfg.lock_bri, cfg.cap_ma,
           (unsigned long)last_ma, cfg.count);
}

bool leds_console(int ch)
{
    switch (ch) {
    case 'p': cfg.pattern = (cfg.pattern + 1) % LED_PATTERNS; break;
    case 'o': cfg.pattern = (cfg.pattern + LED_PATTERNS - 1) % LED_PATTERNS; break;
    case 'a': cfg.action = (cfg.action + 1) % LED_ACTIONS; break;
    case '+': cfg.pattern_bri++; break;
    case '-': if (cfg.pattern_bri > 1) cfg.pattern_bri--; break;
    case ']': cfg.action_bri++; break;
    case '[': if (cfg.action_bri > 1) cfg.action_bri--; break;
    case '*': cfg.master_bri++; break;
    case '/': if (cfg.master_bri > 1) cfg.master_bri--; break;
    case '}': cfg.lock_bri++; break;
    case '{': if (cfg.lock_bri > 1) cfg.lock_bri--; break;
    case '>': cfg.speed++; break;
    case '<': if (cfg.speed > 1) cfg.speed--; break;
    case 'M': cfg.cap_ma += 50; break;
    case 'm': if (cfg.cap_ma > 50) cfg.cap_ma -= 50; break;
    case 'N': cfg.count++; break;
    case 'n': if (cfg.count > 1) { cfg.count--; blank_tail = true; } break;
    case 'z': led_defaults(&cfg); blank_tail = true; break;
    case 'l': leds_dump(); return true;
    default: return false;
    }
    changed();
    leds_dump();
    return true;
}
