// Wi-Fi: joins a saved network as c128-keyboard.local (mDNS) and starts the web server
// (main/web.c) once it has an address.  The network is chosen in setup mode (main/setup.h) and
// kept in NVS.  From the C128 WiFiKey's firmware (github.com/steveed/c128-wifikey).
//
// The keyboard has to work whatever Wi-Fi does: nothing here aborts, and after three crashes or
// brownouts in a row, each within a minute of starting, Wi-Fi stays off until the next power-up.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define WIFI_HOSTNAME "c128-keyboard"

void wifi_start(void);                                // after nvs is up (locks_init)
bool wifi_running(void);                              // the radio is on
bool wifi_enabled(void);                              // the saved setting, on by default
void wifi_enable(bool on);                            // save it; it applies at the next start
void wifi_forget(void);
// "off", "on, no network saved", "connecting homenet" or "192.168.1.20 homenet"
void wifi_describe(char *buf, size_t n);
bool wifi_up(void);                                   // has an address
bool wifi_saved(void);                                // a network is saved

// ---- for setup mode (main/setup.c) ----
// The keyboard's own open network, "C128-Keyboard-XXXX" at 192.168.4.1, beside the station.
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
