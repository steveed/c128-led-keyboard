#include "ota.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "wifi.h"

static const char *TAG = "ota";
static volatile bool busy;            // one update at a time, from either way in
static portMUX_TYPE busy_mux = portMUX_INITIALIZER_UNLOCKED;

static bool claim(void)
{
    portENTER_CRITICAL(&busy_mux);
    bool ok = !busy;
    busy = true;
    portEXIT_CRITICAL(&busy_mux);
    return ok;
}
static void unclaim(void) { busy = false; }

const char *ota_version(void) { return esp_app_get_description()->version; }

// ---- keep or roll back ------------------------------------------------------------------------

#define VERIFY_S 120

static void verify_task(void *arg)
{
    for (int s = 0; s < VERIFY_S; s++) {
        if (wifi_up()) {
            esp_ota_mark_app_valid_cancel_rollback();
            ESP_LOGI(TAG, "%s is on the network: kept", ota_version());
            vTaskDelete(NULL);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    ESP_LOGE(TAG, "%s not on the network after %d s: back to the previous app", ota_version(), VERIFY_S);
    esp_ota_mark_app_invalid_rollback_and_reboot();
    vTaskDelete(NULL);
}

void ota_boot_check(void)
{
    esp_ota_img_states_t state;
    const esp_partition_t *running = esp_ota_get_running_partition();
    ESP_LOGI(TAG, "running %s from %s", ota_version(), running->label);
    if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
        ESP_LOGW(TAG, "a new app: kept once it is back on Wi-Fi");
        xTaskCreate(verify_task, "ota_verify", 3072, NULL, 3, NULL);
    }
}

// ---- restarting -------------------------------------------------------------------------------

static void restart_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS((int)(intptr_t)arg));
    core_cancel();
    core_release_all();               // nothing left closed on the 128D while the dongle boots
    esp_restart();
}

void ota_restart_later(int delay_ms) { xTaskCreate(restart_task, "ota_restart", 3072, (void *)(intptr_t)delay_ms, 20, NULL); }

// ---- checking an image's description ----------------------------------------------------------

// the app's description sits after the image header and the first segment's header
#define DESC_AT (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t))

static bool check_desc(const esp_app_desc_t *d, char *err, size_t n)
{
    if (d->magic_word != ESP_APP_DESC_MAGIC_WORD) { snprintf(err, n, "not an ESP-IDF app image"); return false; }
    if (strncmp(d->project_name, OTA_PROJECT, sizeof d->project_name) != 0) {
        snprintf(err, n, "this is a %.32s build, not the dongle's (%s)", d->project_name, OTA_PROJECT);
        return false;
    }
    return true;
}

// ---- an upload --------------------------------------------------------------------------------

static esp_ota_handle_t up_handle;
static const esp_partition_t *up_part;
static uint8_t up_head[DESC_AT + sizeof(esp_app_desc_t)];
static size_t up_got;

bool ota_write_begin(size_t size, char *err, size_t n)
{
    if (!claim()) { snprintf(err, n, "busy: an update is already running"); return false; }
    up_part = esp_ota_get_next_update_partition(NULL);
    if (!up_part) { snprintf(err, n, "no app slot to write (an old partition table? flash once over USB)"); unclaim(); return false; }
    if (size > up_part->size) { snprintf(err, n, "too big: %u bytes for a %u byte slot", (unsigned)size, (unsigned)up_part->size); unclaim(); return false; }
    up_got = 0;
    up_handle = 0;
    return true;
}

bool ota_write(const void *data, size_t len, char *err, size_t n)
{
    const uint8_t *p = data;
    // hold the start back until the description can be checked: nothing is erased for a wrong file
    if (up_got < sizeof up_head) {
        size_t take = len < sizeof up_head - up_got ? len : sizeof up_head - up_got;
        memcpy(up_head + up_got, p, take);
        up_got += take;
        p += take;
        len -= take;
        if (up_got < sizeof up_head) return true;
        const esp_image_header_t *h = (const esp_image_header_t *)up_head;
        if (h->magic != ESP_IMAGE_HEADER_MAGIC) { snprintf(err, n, "not an app image (a full flash image? use c128-dongle.bin)"); goto fail; }
        if (h->chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID) { snprintf(err, n, "built for another chip (id %d)", h->chip_id); goto fail; }
        if (!check_desc((const esp_app_desc_t *)(up_head + DESC_AT), err, n)) goto fail;
        esp_err_t e = esp_ota_begin(up_part, OTA_WITH_SEQUENTIAL_WRITES, &up_handle);
        if (e != ESP_OK) { snprintf(err, n, "esp_ota_begin: %s", esp_err_to_name(e)); goto fail; }
        e = esp_ota_write(up_handle, up_head, sizeof up_head);
        if (e != ESP_OK) { snprintf(err, n, "write: %s", esp_err_to_name(e)); goto fail; }
    }
    if (len) {
        esp_err_t e = esp_ota_write(up_handle, p, len);
        if (e != ESP_OK) { snprintf(err, n, "write: %s", esp_err_to_name(e)); goto fail; }
        up_got += len;
    }
    return true;
fail:
    ota_write_abort();
    return false;
}

bool ota_write_end(char *version, size_t vn, char *err, size_t n)
{
    if (!up_handle) { snprintf(err, n, "too short for an app image"); ota_write_abort(); return false; }
    esp_err_t e = esp_ota_end(up_handle);              // checks the whole image and its SHA-256
    up_handle = 0;
    if (e == ESP_OK) e = esp_ota_set_boot_partition(up_part);
    if (e != ESP_OK) {
        snprintf(err, n, "%s", e == ESP_ERR_OTA_VALIDATE_FAILED ? "the image is damaged or incomplete" : esp_err_to_name(e));
        unclaim();
        return false;
    }
    const esp_app_desc_t *d = (const esp_app_desc_t *)(up_head + DESC_AT);
    snprintf(version, vn, "%.32s", d->version);
    ESP_LOGI(TAG, "uploaded %s into %s; restarting", version, up_part->label);
    return true;                      // stays busy: a restart follows
}

void ota_write_abort(void)
{
    if (up_handle) esp_ota_abort(up_handle);
    up_handle = 0;
    unclaim();
}

// ---- the latest release, fetched by the dongle ------------------------------------------------

typedef struct {
    bool install, force;
    char reply[160];
    SemaphoreHandle_t done;
} job_t;

static void release_task(void *arg)
{
    job_t *j = arg;
    esp_http_client_config_t http = {
        .url = OTA_RELEASE_URL,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .buffer_size = 4096,          // GitHub redirects to a long signed URL
        .buffer_size_tx = 2048,
        .keep_alive_enable = true,
    };
    esp_https_ota_config_t cfg = {.http_config = &http};
    esp_https_ota_handle_t h = NULL;
    esp_err_t e = esp_https_ota_begin(&cfg, &h);
    if (e != ESP_OK) {
        snprintf(j->reply, sizeof j->reply, "err could not fetch the latest release (none published yet, or no internet): %s", esp_err_to_name(e));
        goto out;
    }
    esp_app_desc_t d;
    char err[96];
    if ((e = esp_https_ota_get_img_desc(h, &d)) != ESP_OK) {
        snprintf(j->reply, sizeof j->reply, "err the release's image: %s", esp_err_to_name(e));
        esp_https_ota_abort(h);
        goto out;
    }
    if (!check_desc(&d, err, sizeof err)) {
        snprintf(j->reply, sizeof j->reply, "err the release: %s", err);
        esp_https_ota_abort(h);
        goto out;
    }
    bool same = strncmp(d.version, ota_version(), sizeof d.version) == 0;
    if (!j->install || (same && !j->force)) {
        snprintf(j->reply, sizeof j->reply, "ok running=%s latest=%.32s%s", ota_version(), d.version,
                 same ? " up to date" : " (update installs it)");
        esp_https_ota_abort(h);
        goto out;
    }
    ESP_LOGI(TAG, "installing %.32s from the latest release", d.version);
    while ((e = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {}
    if (e != ESP_OK || !esp_https_ota_is_complete_data_received(h)) {
        snprintf(j->reply, sizeof j->reply, "err the download stopped: %s", esp_err_to_name(e));
        esp_https_ota_abort(h);
        goto out;
    }
    if ((e = esp_https_ota_finish(h)) != ESP_OK) {    // checks the image and sets it to boot
        snprintf(j->reply, sizeof j->reply, "err %s", e == ESP_ERR_OTA_VALIDATE_FAILED ? "the image is damaged" : esp_err_to_name(e));
        goto out;
    }
    snprintf(j->reply, sizeof j->reply, "ok installed %.32s, restarting", d.version);
out:
    xSemaphoreGive(j->done);
    vTaskDelete(NULL);
}

void ota_command(const char *args, core_out_fn out, void *ctx)
{
    char w[16] = "";
    sscanf(args ? args : "", "%15s", w);
    static job_t j;
    j.install = strcmp(w, "check") != 0;
    j.force = strcmp(w, "force") == 0;
    if (w[0] && strcmp(w, "check") && strcmp(w, "force")) {
        if (out) out(ctx, "err usage: update [check|force]");
        return;
    }
    if (!wifi_up()) { if (out) out(ctx, "err not on Wi-Fi"); return; }
    if (!claim()) { if (out) out(ctx, "err busy: an update is already running"); return; }
    j.reply[0] = 0;
    if (!j.done) j.done = xSemaphoreCreateBinary();
    // TLS wants more stack than the callers' tasks have
    if (xTaskCreate(release_task, "ota_fetch", 10240, &j, 5, NULL) != pdPASS) {
        unclaim();
        if (out) out(ctx, "err no memory for the download");
        return;
    }
    xSemaphoreTake(j.done, portMAX_DELAY);
    bool restarting = j.install && strncmp(j.reply, "ok installed", 12) == 0;
    if (out) out(ctx, j.reply);
    if (restarting) ota_restart_later(1000);
    else unclaim();
}
