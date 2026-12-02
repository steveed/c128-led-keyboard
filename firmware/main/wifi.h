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
