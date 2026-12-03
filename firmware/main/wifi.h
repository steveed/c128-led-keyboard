// The dongle's Wi-Fi: joins a saved network as c128-dongle.local (mDNS) and starts the web
// server (main/web.c) once it has an address.  The network is set with the protocol's
// "wifi <ssid> <password>" and kept by the Wi-Fi driver in NVS.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define WIFI_HOSTNAME "c128-dongle"

void wifi_start(void);                                // after nvs is up (locks_init)
void wifi_join(const char *ssid, const char *pass);   // save and connect
void wifi_forget(void);
// "off", "connecting homenet" or "192.168.1.20 homenet"
void wifi_describe(char *buf, size_t n);
bool wifi_up(void);                                   // has an address
bool wifi_saved(void);                                // a network is saved

// ---- for setup mode (main/setup.c) ----
// The dongle's own open network, "C128-Dongle-XXXX" at 192.168.4.1, beside the station.
void wifi_ap(bool on);
const char *wifi_ap_name(void);
int wifi_ap_clients(void);
// Networks in range, strongest first: up to max, each "ssid", its signal and whether it wants
// a password.  Blocks for a few seconds.
typedef struct { char ssid[33]; int rssi; bool secure; } wifi_net_t;
int wifi_scan(wifi_net_t *nets, int max);
// Join a network on trial: it is saved only once it gives an address; if it fails (wrong
// password, not found, 30 s) the network saved before comes back.
void wifi_try(const char *ssid, const char *pass);
typedef enum { WIFI_TRY_IDLE, WIFI_TRY_TRYING, WIFI_TRY_JOINED, WIFI_TRY_FAILED } wifi_try_t;
wifi_try_t wifi_try_state(char *why, size_t n);       // why: the reason it failed
