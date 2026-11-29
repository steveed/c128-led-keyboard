#include "auth.h"
#include <stdio.h>
#include <string.h>
#include "esp_random.h"
#include "nvs.h"

static char token[33];

static void make(void)
{
    for (int i = 0; i < 16; i++) snprintf(token + 2 * i, 3, "%02x", (unsigned)(esp_random() & 0xFF));
    nvs_handle_t h;
    if (nvs_open("auth", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "token", token);
        nvs_commit(h);
        nvs_close(h);
    }
}

void auth_init(void)
{
    nvs_handle_t h;
    size_t n = sizeof token;
    if (nvs_open("auth", NVS_READONLY, &h) == ESP_OK) {
        esp_err_t err = nvs_get_str(h, "token", token, &n);
        nvs_close(h);
        if (err == ESP_OK && strlen(token) == 32) return;
    }
    make();
}

const char *auth_token(void) { return token; }
void auth_regenerate(void) { make(); }

bool auth_check(const char *header)
{
    if (!header || strncmp(header, "Bearer ", 7) != 0) return false;
    const char *t = header + 7;
    if (strlen(t) != 32) return false;
    unsigned diff = 0;                          // the same time whatever matches
    for (int i = 0; i < 32; i++) diff |= (unsigned)(t[i] ^ token[i]);
    return diff == 0;
}
