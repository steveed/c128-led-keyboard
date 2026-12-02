# Dongle firmware updates over Wi-Fi (plan)

Status: a plan, nothing built yet.  Today the dongle is flashed over USB (`make flash`, the
devkit's USB or UART port).  Once it sits in its case on the 128D, a cable to the Mac is a
nuisance; it is already on Wi-Fi with a web server, a token and MCP, so an update can arrive the
same way.

## What it takes

### 1. Partitions: room for two apps

ESP-IDF's OTA writes the new app into the slot that isn't running, then boots it, so a failed or
interrupted upload never touches the working one.  That needs two app slots and an `otadata`
partition that says which one to boot.  Today's table (`firmware/partitions.csv`) has one 3 MB
`factory` app and a 1 MB `storage` partition that nothing uses.

The ESP32-S3-MINI-1-N8 on the dongle (and the devkit) has 8 MB of flash; the app is about 0.9 MB
now.  A table that fits:

```
# Name,   Type, SubType, Offset,   Size
nvs,      data, nvs,     0x9000,   24K
otadata,  data, ota,     0xf000,   8K
phy_init, data, phy,     0x11000,  4K
ota_0,    app,  ota_0,   0x20000,  3M
ota_1,    app,  ota_1,   0x320000, 3M
```

`nvs` stays where it is, so Wi-Fi credentials, the token, the locks and the USB settings
survive.  The new table goes on **once, over USB** (`make flash` writes the partition table and
the bootloader); every update after that can be over Wi-Fi.  `make flash` must write the app to
`ota_0`'s offset and also write a blank `otadata` (esptool `erase-region`), or the bootloader
could boot a stale slot.

The keyboard firmware shares `partitions.csv`.  Either give the keyboard the same table (if its
module also has 8 MB, so check that first) or keep a second CSV just for the dongle build, as
`sdkconfig.dongle` does for its settings.

### 2. Upload: `POST /api/ota`

A new handler in `main/web.c`, behind the same token check as `/api/cmd`:

1. `esp_ota_get_next_update_partition()`, then `esp_ota_begin()`.
2. Read the request body in chunks (`httpd_req_recv`, a 4 KB buffer, not the whole image in
   RAM) and `esp_ota_write()` each one.
3. `esp_ota_end()` checks the image (its header, chip, and SHA-256); then
   `esp_ota_set_boot_partition()`, answer `ok`, and restart after a second so the reply gets out.
4. Before restarting: `core_cancel()` and `core_release_all()`, so no key is left closed on the
   128D while the dongle reboots, and the USB keyboard's keys let go too.

The server's receive timeout (`recv_wait_timeout`) needs raising for a 1 MB body, and only one
upload at a time (a flag; a second gets `err busy`).

### 3. Rollback: a bad update can't strand it

With `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`, a new app boots in a "pending verify" state.  The
dongle marks it good (`esp_ota_mark_app_valid_cancel_rollback()`) only once it has:

- started the core (CH446Q, locks) without errors,
- joined Wi-Fi and started the web server, so a next update can reach it.

If it crashes or resets before that, the bootloader goes back to the previous app on the next
boot.  An app that runs but can't get on Wi-Fi rolls back too, so a bad build never leaves a
dongle only a USB cable can fix.

### 4. From the Mac

- `make ota` (firmware Makefile): builds the dongle, then
  `curl --data-binary @build-dongle/c128kb.bin -H "Authorization: Bearer $TOKEN" http://c128-dongle.local/api/ota`
  (the token from `ctrl-] d`, or an environment variable, never in the repo).
- The web page: a "Firmware" box at the bottom to pick a `.bin` and upload it, with progress.
- Optionally an MCP tool, though uploading 1 MB through an AI client is awkward; `make ota` is
  the real way.
- `status` (protocol, web, MCP) reports the running version (`esp_app_get_description()`:
  the git describe it was built from), so you can see an update took.

## Security

The token already guards typing on the C128; an upload is more: whoever can upload can run any
code on the dongle.  On a home network over plain HTTP, the token is the only guard.  Options,
in order of effort:

1. **Token only** (as the rest of the API): fine on a trusted network.
2. **Signed apps** (`CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT`): the dongle accepts only an app
   signed with a private key kept on the Mac, so a leaked token can't load foreign firmware.  No
   eFuses burned, so nothing is permanent; a USB flash still works.
3. **Secure Boot v2**: the same check in the bootloader too, but it burns eFuses and is
   permanent.  Not worth it for this.

Recommendation: start with 1, add 2 when the dongle leaves the bench.

## Checks before calling it done

- An update over Wi-Fi from `make ota` and from the web page, then `status` shows the new
  version, and settings (Wi-Fi, token, locks, USB mode, key maps) are still there.
- Pull the power mid-upload: it boots the old app.
- Upload a build that resets on boot: it rolls back by itself.
- Upload garbage, a keyboard build, and an ESP32 (not S3) build: each is refused with an error
  and the dongle keeps running.
- A key held on the C128 (from the USB keyboard or `hold`) is released before the restart.
