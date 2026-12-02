#include "wifi.h"
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "web.h"

static const char *TAG = "wifi";
static char ip[16];
static bool joined;           // a network is saved and we are trying it

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (joined) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ip[0] = 0;
        if (joined) esp_wifi_connect();       // the driver paces its own retries
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        snprintf(ip, sizeof ip, IPSTR, IP2STR(&e->ip_info.ip));
        ESP_LOGI(TAG, "%s, also http://%s.local/", ip, WIFI_HOSTNAME);
        static bool started;
        if (!started) {
            started = true;
            mdns_init();
            mdns_hostname_set(WIFI_HOSTNAME);
            mdns_instance_name_set("C128 dongle");
            mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
            web_start();
        }
    }
}

void wifi_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(sta, WIFI_HOSTNAME);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    wifi_config_t cfg = {0};
    esp_wifi_get_config(WIFI_IF_STA, &cfg);   // the saved network, if any
    joined = cfg.sta.ssid[0] != 0;
    ESP_ERROR_CHECK(esp_wifi_start());
    // no modem sleep: with it, each packet waits for the next beacon (100-350 ms), which the
    // web page's live keys and typing feel.  Costs ~80 mA, fine on the C128's or USB's 5 V.
    esp_wifi_set_ps(WIFI_PS_NONE);
}

bool wifi_up(void) { return ip[0] != 0; }

void wifi_join(const char *ssid, const char *pass)
{
    wifi_config_t cfg = {0};
    strlcpy((char *)cfg.sta.ssid, ssid, sizeof cfg.sta.ssid);
    strlcpy((char *)cfg.sta.password, pass, sizeof cfg.sta.password);
    cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    joined = false;
    esp_wifi_disconnect();
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    joined = true;
    ip[0] = 0;
    esp_wifi_connect();
}

void wifi_forget(void)
{
    joined = false;
    ip[0] = 0;
    esp_wifi_disconnect();
    wifi_config_t cfg = {0};
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
}

void wifi_describe(char *buf, size_t n)
{
    wifi_config_t cfg = {0};
    esp_wifi_get_config(WIFI_IF_STA, &cfg);
    if (!joined) snprintf(buf, n, "off");
    else if (!ip[0]) snprintf(buf, n, "connecting %s", (const char *)cfg.sta.ssid);
    else snprintf(buf, n, "%s %s", ip, (const char *)cfg.sta.ssid);
}
