#include "auth.h"
#include <stdio.h>
#include <string.h>
#include "esp_random.h"
#include "esp_timer.h"
#include "mbedtls/pkcs5.h"
#include "nvs.h"

static char token[33];
static void load_password(void);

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
        if (err == ESP_OK && strlen(token) == 32) { load_password(); return; }
    }
    make();
    load_password();
}

const char *auth_token(void) { return token; }
void auth_regenerate(void) { make(); }

// ---- the password ------------------------------------------------------------------------------

#define ITER 4000                               // ~0.1 s on the S3's SHA hardware
static uint8_t salt[16], hash[32];
static bool has_pw;
static int fails;
static int64_t locked_until;                    // esp_timer µs

static void derive(const char *pw, const uint8_t s[16], uint8_t out[32])
{
    mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const unsigned char *)pw, strlen(pw), s, 16, ITER, 32, out);
}

static void load_password(void)
{
    nvs_handle_t h;
    if (nvs_open("auth", NVS_READONLY, &h) != ESP_OK) return;
    size_t ns = sizeof salt, nh = sizeof hash;
    has_pw = nvs_get_blob(h, "pwsalt", salt, &ns) == ESP_OK && ns == sizeof salt &&
             nvs_get_blob(h, "pwhash", hash, &nh) == ESP_OK && nh == sizeof hash;
    nvs_close(h);
}

bool auth_has_password(void) { return has_pw; }

bool auth_set_password(const char *pw)
{
    size_t n = strlen(pw);
    if (n < AUTH_PASSWORD_MIN || n > AUTH_PASSWORD_MAX) return false;
    esp_fill_random(salt, sizeof salt);
    derive(pw, salt, hash);
    nvs_handle_t h;
    if (nvs_open("auth", NVS_READWRITE, &h) != ESP_OK) return false;
    nvs_set_blob(h, "pwsalt", salt, sizeof salt);
    nvs_set_blob(h, "pwhash", hash, sizeof hash);
    nvs_commit(h);
    nvs_close(h);
    has_pw = true;
    fails = 0;
    make();                                     // every old sign-in is signed out
    return true;
}

const char *auth_login(const char *pw, int *wait_s)
{
    int64_t now = esp_timer_get_time();
    *wait_s = 0;
    if (!has_pw) return NULL;
    if (now < locked_until) { *wait_s = (int)((locked_until - now) / 1000000) + 1; return NULL; }
    uint8_t got[32];
    derive(pw, salt, got);
    unsigned diff = 0;
    for (int i = 0; i < 32; i++) diff |= got[i] ^ hash[i];
    if (diff == 0) { fails = 0; return token; }
    // a second between tries, and a minute after five in a row
    locked_until = now + (++fails >= 5 ? 60 : 1) * 1000000LL;
    if (fails >= 5) fails = 0;
    *wait_s = (int)((locked_until - now) / 1000000);
    return NULL;
}

bool auth_check(const char *header)
{
    if (!header || strncmp(header, "Bearer ", 7) != 0) return false;
    const char *t = header + 7;
    if (strlen(t) != 32) return false;
    unsigned diff = 0;                          // the same time whatever matches
    for (int i = 0; i < 32; i++) diff |= (unsigned)(t[i] ^ token[i]);
    return diff == 0;
}
