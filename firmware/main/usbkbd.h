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
// the map in use, or its built-in version
const hm_map_t *usbkbd_map(bool builtin);
// what the keyboard holds now, for the keymap page: its keys (usages), modifier byte, the
// crosspoints it has closed (a bit per host column in each row), and the last key down
void usbkbd_live(uint8_t held[HM_MAX_HELD], int *n, uint8_t *modifiers, uint16_t matrix[8], uint8_t *last);
// called (from the keyboard's task) whenever what it holds, or the map in use, changes
void usbkbd_on_change(void (*fn)(void));
// the protocol's map command (main/proto.h): its arguments; one reply line to out
void usbkbd_command(char *args, core_out_fn out, void *ctx);
