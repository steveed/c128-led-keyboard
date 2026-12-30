// Firmware updates over Wi-Fi.  The flash has two app slots (partitions.csv); an update is
// written into the one not running and booted next, so a failed or interrupted one leaves the
// running app alone.  A new app starts "pending": once it is back on Wi-Fi it is kept, and if it
// crashes first, or isn't on the network within three minutes, the old one comes back.
//
// Two ways in: POST /api/ota with a .bin (make ota, the web page's file picker), and
// POST /api/update, which fetches the latest GitHub release's app over HTTPS.
// From the C128 WiFiKey's firmware.
#pragma once
#include <stdbool.h>
#include <stddef.h>

// the project name in the image (CMakeLists.txt): one board's build refuses the other's
#if BOARD_REV3
#define OTA_PROJECT "c128-keyboard-rev3"
#else
#define OTA_PROJECT "c128kb"
#endif
#define OTA_RELEASE_URL "https://github.com/steveed/c128-led-keyboard/releases/latest/download/" OTA_PROJECT ".bin"

const char *ota_version(void);        // the running app's: the git describe it was built from
void ota_boot_check(void);            // after wifi_start: keep or roll back a new app

// An upload, chunk by chunk.  begin fails with a reason if another update is running.  write
// checks the image's description in the first chunk (this board's build, for this chip); end
// checks the whole image and makes it the one to boot.  Any failure leaves the running app.
bool ota_write_begin(size_t size, char *err, size_t n);
bool ota_write(const void *data, size_t len, char *err, size_t n);
bool ota_write_end(char *version, size_t vn, char *err, size_t n);
void ota_write_abort(void);

// The latest release: install it, or only say what it is.  Blocks while it downloads.  One line
// to reply, "ok ..." or "err ..."; true if it was installed, and then the caller restarts.
bool ota_release(bool install, char *reply, size_t n);

// Let go of every key on the C128, then restart, after delay_ms (so a reply gets out first).
void ota_restart_later(int delay_ms);
