// A USB keyboard on the dongle's USB port, typing live on the C128: the ESP32-S3's USB in host
// mode (through a powered hub on the devkit), Espressif's HID host driver in boot protocol,
// and main/hidmap.c for which C128 keys each report closes.
#pragma once
#include <stdbool.h>
#include "core.h"
#include "hidmap.h"

void usbkbd_init(void);           // the maps, with any saved edits (after nvs_flash_init)
void usbkbd_start(void);          // host mode: installs the USB host stack; keyboards come and go after
hm_layout_t usbkbd_layout(void);
void usbkbd_set_layout(hm_layout_t which);   // saved
bool usbkbd_connected(void);
// the protocol's map command (main/proto.h): its arguments; one reply line to out
void usbkbd_command(char *args, core_out_fn out, void *ctx);
