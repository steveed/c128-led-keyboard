#include "wifi.h"
#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mdns.h"
#include "web.h"

static const char *TAG = "wifi";
static char ip[16];
static bool joined;           // a network is saved and we are trying it

// a trial join from setup mode
static volatile wifi_try_t try_state;
static char try_why[48];
static int try_fails;
static TickType_t try_since;
static wifi_config_t try_before;      // what was saved, to put back if the trial fails
static bool try_before_joined;
#define TRY_FAILS 4
#define TRY_MS 30000

static const char *reason(int r)
{
    switch (r) {
    case WIFI_REASON_AUTH_FAIL: case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE: case WIFI_REASON_CONNECTION_FAIL:
        return "the password was not accepted";
    case WIFI_REASON_NO_AP_FOUND: case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD: case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        return "the network was not found";
    default: return "it could not connect";
    }
}

static void try_fail(const char *why)
{
    snprintf(try_why, sizeof try_why, "%s", why);
    try_state = WIFI_TRY_FAILED;
    esp_wifi_disconnect();
    // back to the saved network (the trial was RAM only, so flash still holds it)
    esp_wifi_set_config(WIFI_IF_STA, &try_before);
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    joined = try_before_joined;
    if (joined) esp_wifi_connect();
    ESP_LOGW(TAG, "trial join failed: %s", why);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (joined) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ip[0] = 0;
        if (try_state == WIFI_TRY_TRYING) {
            const wifi_event_sta_disconnected_t *d = data;
            if (++try_fails >= TRY_FAILS || xTaskGetTickCount() - try_since > pdMS_TO_TICKS(TRY_MS)) {
                try_fail(reason(d->reason));
                return;
            }
        }
        if (joined) esp_wifi_connect();       // the driver paces its own retries
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        snprintf(ip, sizeof ip, IPSTR, IP2STR(&e->ip_info.ip));
        ESP_LOGI(TAG, "%s, also http://%s.local/", ip, WIFI_HOSTNAME);
        if (try_state == WIFI_TRY_TRYING) {   // it works: now save it
            wifi_config_t cfg;
            esp_wifi_get_config(WIFI_IF_STA, &cfg);
            esp_wifi_set_storage(WIFI_STORAGE_FLASH);
            esp_wifi_set_config(WIFI_IF_STA, &cfg);
            try_state = WIFI_TRY_JOINED;
        }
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

bool wifi_saved(void)
{
    wifi_config_t cfg = {0};
    esp_wifi_get_config(WIFI_IF_STA, &cfg);
    return cfg.sta.ssid[0] != 0;
}

// ---- setup mode -------------------------------------------------------------------------------

static char ap_name[24];
static bool ap_on;

const char *wifi_ap_name(void)
{
    if (!ap_name[0]) {
        uint8_t mac[6];
        esp_wifi_get_mac(WIFI_IF_AP, mac);
        snprintf(ap_name, sizeof ap_name, "C128-Dongle-%02X%02X", mac[4], mac[5]);
    }
    return ap_name;
}

void wifi_ap(bool on)
{
    if (on == ap_on) return;
    ap_on = on;
    if (on) {
        static bool netif;
        if (!netif) { esp_netif_create_default_wifi_ap(); netif = true; }
        esp_wifi_set_mode(WIFI_MODE_APSTA);
        wifi_config_t cfg = {0};
        // the AP's settings stay in RAM: setup mode never comes back by itself after a restart
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        strlcpy((char *)cfg.ap.ssid, wifi_ap_name(), sizeof cfg.ap.ssid);
        cfg.ap.ssid_len = strlen(wifi_ap_name());
        cfg.ap.authmode = WIFI_AUTH_OPEN;
        cfg.ap.max_connection = 4;
        cfg.ap.channel = 1;
        esp_wifi_set_config(WIFI_IF_AP, &cfg);
        if (try_state != WIFI_TRY_TRYING) esp_wifi_set_storage(WIFI_STORAGE_FLASH);
        ESP_LOGI(TAG, "setup: join the Wi-Fi network %s, then http://192.168.4.1/setup", wifi_ap_name());
    } else {
        esp_wifi_set_mode(WIFI_MODE_STA);
        ESP_LOGI(TAG, "setup over");
    }
}

int wifi_ap_clients(void)
{
    wifi_sta_list_t l;
    return ap_on && esp_wifi_ap_get_sta_list(&l) == ESP_OK ? l.num : 0;
}

int wifi_scan(wifi_net_t *nets, int max)
{
    // a station still retrying a network that isn't there blocks a scan: pause it
    bool was = joined && !ip[0];
    if (was) { joined = false; esp_wifi_disconnect(); vTaskDelay(pdMS_TO_TICKS(100)); }
    int n = 0;
    if (esp_wifi_scan_start(NULL, true) == ESP_OK) {
        uint16_t got = 24;
        static wifi_ap_record_t recs[24];
        if (esp_wifi_scan_get_ap_records(&got, recs) == ESP_OK)
            for (int i = 0; i < got && n < max; i++) {     // strongest first already; drop repeats
                if (!recs[i].ssid[0]) continue;
                bool dup = false;
                for (int j = 0; j < n && !dup; j++) dup = strcmp(nets[j].ssid, (char *)recs[i].ssid) == 0;
                if (dup) continue;
                strlcpy(nets[n].ssid, (char *)recs[i].ssid, sizeof nets[n].ssid);
                nets[n].rssi = recs[i].rssi;
                nets[n].secure = recs[i].authmode != WIFI_AUTH_OPEN;
                n++;
            }
    }
    if (was) { joined = true; esp_wifi_connect(); }
    return n;
}

void wifi_try(const char *ssid, const char *pass)
{
    if (try_state != WIFI_TRY_TRYING) {
        memset(&try_before, 0, sizeof try_before);
        esp_wifi_get_config(WIFI_IF_STA, &try_before);
        try_before_joined = joined;
    }
    wifi_config_t cfg = {0};
    strlcpy((char *)cfg.sta.ssid, ssid, sizeof cfg.sta.ssid);
    strlcpy((char *)cfg.sta.password, pass, sizeof cfg.sta.password);
    cfg.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    joined = false;
    esp_wifi_disconnect();
    try_fails = 0;
    try_since = xTaskGetTickCount();
    try_why[0] = 0;
    try_state = WIFI_TRY_TRYING;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);              // saved only once it works
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
    joined = true;
    ip[0] = 0;
    esp_wifi_connect();
}

wifi_try_t wifi_try_state(char *why, size_t n)
{
    // no event at all for a while (the driver's retries stalled): call it failed
    if (try_state == WIFI_TRY_TRYING && xTaskGetTickCount() - try_since > pdMS_TO_TICKS(TRY_MS + 5000))
        try_fail("it could not connect");
    if (why && n) snprintf(why, n, "%s", try_why);
    return try_state;
}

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
