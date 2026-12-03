#include "setup.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "web.h"
#include "wifi.h"

static const char *TAG = "setup";

#define PIN_PAIR    0             // BOOT on the devkit and the dongle (SW1, BOOT / PAIR)
#define HOLD_MS     3000
#define SETUP_S     600           // setup mode's life
#define AFTER_JOIN_S 60           // and how long it stays once a join has worked

static volatile bool active;
static volatile TickType_t ends;

bool setup_active(void) { return active; }

int setup_seconds_left(void)
{
    if (!active) return 0;
    TickType_t now = xTaskGetTickCount();
    return now < ends ? (int)((ends - now) / configTICK_RATE_HZ) : 0;
}

// ---- DNS: every name is the dongle, so a phone's "is there internet?" check finds the page ---

static void dns_task(void *arg)
{
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) < 0) {
        ESP_LOGE(TAG, "no DNS socket");
        if (s >= 0) close(s);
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
    vTaskDelete(NULL);
}

// ---- the mode's life ---------------------------------------------------------------------------

static void life_task(void *arg)
{
    bool joined = false;
    while (active) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!joined && wifi_try_state(NULL, 0) == WIFI_TRY_JOINED) {
            joined = true;
            TickType_t soon = xTaskGetTickCount() + pdMS_TO_TICKS(AFTER_JOIN_S * 1000);
            if (soon < ends) ends = soon;
        }
        if (xTaskGetTickCount() >= ends) active = false;
    }
    wifi_ap(false);
    ESP_LOGI(TAG, "setup mode over");
    vTaskDelete(NULL);
}

void setup_start(void)
{
    ends = xTaskGetTickCount() + pdMS_TO_TICKS(SETUP_S * 1000);   // again: a fresh 10 minutes
    if (active) return;
    active = true;
    wifi_ap(true);
    web_start();
    xTaskCreate(dns_task, "setup_dns", 3072, NULL, 4, NULL);
    xTaskCreate(life_task, "setup", 3072, NULL, 3, NULL);
    ESP_LOGW(TAG, "setup mode: join the Wi-Fi network %s for 10 minutes", wifi_ap_name());
}

// ---- PAIR ---------------------------------------------------------------------------------------

static void button_task(void *arg)
{
    int held = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (gpio_get_level(PIN_PAIR) == 0) {
            held += 50;
            if (held == HOLD_MS) setup_start();
        } else {
            held = 0;
        }
    }
}

void setup_init(void)
{
    gpio_config_t io = {.pin_bit_mask = 1ULL << PIN_PAIR, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&io);
    xTaskCreate(button_task, "pair", 4096, NULL, 3, NULL);   // setup_start runs here: Wi-Fi calls and logging
    if (!wifi_saved()) setup_start();
}
