// The keyboard's access token: 32 hex characters made on first boot and kept in NVS.  Everything
// under /api wants it as "Authorization: Bearer <token>".  People don't handle it: they set a
// password (setup mode's page, main/setup.h), and a browser that signs in with it
// (POST /api/login) is given the token and keeps it.  Scripts can use it too (make ota).  Only a
// salted PBKDF2 hash of the password is kept.  Setting a password makes a new token, so a
// forgotten-password reset (setup mode) signs every old browser out.
// From the C128 WiFiKey's firmware.
#pragma once
#include <stdbool.h>

void auth_init(void);                       // after nvs is up (locks_init)
const char *auth_token(void);
bool auth_check(const char *authorization); // the header's value, or NULL

#define AUTH_PASSWORD_MIN 8
#define AUTH_PASSWORD_MAX 64
bool auth_has_password(void);
bool auth_set_password(const char *pw);     // false if too short or too long; makes a new token
// Sign in: the password's token, or NULL.  After a wrong one, tries are refused for a while
// (*wait_s says how long): 5 wrong in a row lock it for 60 s.
const char *auth_login(const char *pw, int *wait_s);
