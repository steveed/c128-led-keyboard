#include "setup.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include "leds.h"
#include "web.h"
#include "wifi.h"

static const char *TAG = "setup";

#define PIN_BOOT    0             // BOOT on the board (SW1) and the devkit
#define HOLD_MS     3000
#define SETUP_S     600           // setup mode's life
#define AFTER_JOIN_S 60           // and how long it stays once a join has worked

static volatile bool active;
static volatile bool up;          // its tasks are alive: true a moment longer than active
static volatile bool dns_up;
static volatile TickType_t ends;
static volatile bool requested;

bool setup_active(void) { return active; }

int setup_seconds_left(void)
{
    if (!active) return 0;
    TickType_t now = xTaskGetTickCount();
    return now < ends ? (int)((ends - now) / configTICK_RATE_HZ) : 0;
}

// ---- DNS: every name is the keyboard, so a phone's "is there internet?" check finds the page ---

static void dns_task(void *arg)
{
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) < 0) {
        ESP_LOGE(TAG, "no DNS socket");
        if (s >= 0) close(s);
        dns_up = false;
        vTaskDelete(NULL);
    }
    struct timeval tv = {.tv_sec = 1};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    uint8_t q[512];
    while (active) {
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int n = recvfrom(s, q, sizeof q - 16, 0, (struct sockaddr *)&from, &fl);
        if (n < 12 || (q[2] & 0x80)) continue;            // too short, or not a query
        // find the end of the first question: its name, then type and class
        int i = 12;
        while (i < n && q[i]) i += q[i] + 1;
        i += 5;
        if (i > n) continue;
        uint16_t type = (uint16_t)(q[i - 4] << 8 | q[i - 3]);
        q[2] = 0x84 | (q[2] & 0x01);                      // a response, authoritative, RD kept
        q[3] = 0x00;
        q[6] = 0; q[7] = type == 1 ? 1 : 0;               // one answer, for an A query
        q[8] = q[9] = q[10] = q[11] = 0;                  // no authority or extra records
        n = i;
        if (type == 1) {
            const uint8_t ans[16] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
            memcpy(q + n, ans, sizeof ans);
            n += sizeof ans;
        }
        sendto(s, q, n, 0, (struct sockaddr *)&from, fl);
    }
    close(s);
    dns_up = false;
    vTaskDelete(NULL);
}

// ---- the mode's life ---------------------------------------------------------------------------

static void life_task(void *arg)
{
    bool joined = false;
    while (active) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (!joined && wifi_try_state(NULL, 0) == WIFI_TRY_JOINED) {
            joined = true;
            TickType_t soon = xTaskGetTickCount() + pdMS_TO_TICKS(AFTER_JOIN_S * 1000);
            if (soon < ends) ends = soon;
        }
        if (xTaskGetTickCount() >= ends) active = false;
    }
    leds_setup_blink(false);
    wifi_ap(false);
    while (dns_up) vTaskDelay(pdMS_TO_TICKS(50));   // up to a second: it holds port 53
    ESP_LOGI(TAG, "setup mode over");
    up = false;
    vTaskDelete(NULL);
}

// Turned off by hand: remembered, so it doesn't start by itself at power-up until turned on again
static bool turned_off(void)
{
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open("wifinet", NVS_READONLY, &h) == ESP_OK) { nvs_get_u8(h, "setupoff", &v); nvs_close(h); }
    return v;
}

static void remember_off(bool off)
{
    nvs_handle_t h;
    if (off == turned_off() || nvs_open("wifinet", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "setupoff", off);
    nvs_commit(h);
    nvs_close(h);
}

static void setup_start(void)
{
    if (up && !active) return;        // still winding down
    ends = xTaskGetTickCount() + pdMS_TO_TICKS(SETUP_S * 1000);   // again: a fresh 10 minutes
    if (active) return;
    active = up = dns_up = true;
    leds_setup_blink(true);
    wifi_ap(true);
    web_start();
    if (xTaskCreate(dns_task, "setup_dns", 3072, NULL, 4, NULL) != pdPASS) dns_up = false;
    xTaskCreate(life_task, "setup", 3072, NULL, 3, NULL);
    ESP_LOGW(TAG, "setup mode: join the Wi-Fi network %s for 10 minutes", wifi_ap_name());
}

// ---- BOOT ---------------------------------------------------------------------------------------

static void button_task(void *arg)
{
    int held = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (requested && up == active) {              // else once the last one has wound down
            requested = false;
            remember_off(active);
            if (active) ends = xTaskGetTickCount();   // life_task sees it and ends the mode
            else setup_start();
        }
        if (gpio_get_level(PIN_BOOT) == 0) {
            held += 50;
            if (held == HOLD_MS) { remember_off(false); setup_start(); }
        } else {
            held = 0;
        }
    }
}

void setup_toggle(void) { requested = true; }

void setup_init(void)
{
    if (!wifi_running()) return;
    gpio_config_t io = {.pin_bit_mask = 1ULL << PIN_BOOT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&io);
    xTaskCreate(button_task, "setup_btn", 4096, NULL, 3, NULL);   // setup_start runs here: Wi-Fi calls and logging
    if (!wifi_saved() && !turned_off()) setup_start();
}
