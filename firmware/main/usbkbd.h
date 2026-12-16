// USB keyboard mode: the USB-C port is a composite TinyUSB device, a boot-protocol HID
// keyboard plus a CDC serial port that carries the console.  Keys go to the PC and the C128
// at the same time.
#pragma once
#include <stdbool.h>

// Install TinyUSB, then move stdin/stdout/stderr to the CDC port.  Call before other tasks start.
void usbkbd_init(void);

// One debounced key change at a scanned (row, col).
void usbkbd_key(int r, int c, bool down);

// Keys to the PC on or off (the console stays up either way), saved in NVS.  Load after NVS
// is initialized (locks_init).
void usbkbd_load(void);
void usbkbd_toggle(void);

// LED mode: while paused the PC sees no keys held (an empty report), whatever is down.
void usbkbd_pause(bool on);

// True while a host has the device configured.
bool usbkbd_mounted(void);

// Give the PHY back to the USB Serial/JTAG and restart into the ROM's download mode, so
// esptool can flash over the same cable.  Does not return.
void usbkbd_download_mode(void);
