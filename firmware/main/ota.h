// Firmware updates over Wi-Fi (docs/dongle-ota.md).  The flash has two app slots
// (partitions-dongle.csv); an update is written into the one not running and booted next, so a
// failed or interrupted one leaves the running app alone.  A new app starts "pending": once it
// is back on Wi-Fi with the web server up it is kept, and if it crashes first, or isn't on the
// network within two minutes, the bootloader goes back to the old one.
//
// Two ways in:
//   - POST /api/ota with a .bin (make ota, the web page's file picker): ota_write_begin/...
//   - the protocol's "update" command: the latest GitHub release's c128-dongle.bin, fetched by
//     the dongle itself over HTTPS
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "core.h"

#define OTA_RELEASE_URL "https://github.com/steveed/c128-led-keyboard/releases/latest/download/c128-dongle.bin"
#define OTA_PROJECT "c128-dongle"

const char *ota_version(void);        // the running app's: the git describe it was built from
void ota_boot_check(void);            // after wifi_start: keep or roll back a new app

// An upload, chunk by chunk.  begin fails with a reason if another update is running.  write
// checks the image's description in the first chunk (a dongle build, for this chip); end
// checks the whole image and makes it the one to boot.  Any failure leaves the running app.
bool ota_write_begin(size_t size, char *err, size_t n);
bool ota_write(const void *data, size_t len, char *err, size_t n);
bool ota_write_end(char *version, size_t vn, char *err, size_t n);
void ota_write_abort(void);

// The protocol's "update [check|force]" (main/proto.h); one reply line to out.  An install
// restarts the dongle a second after answering.
void ota_command(const char *args, core_out_fn out, void *ctx);

// Let go of every key on the 128D, then restart, after delay_ms (so a reply gets out first).
void ota_restart_later(int delay_ms);
