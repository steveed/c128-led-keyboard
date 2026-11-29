// The dongle's access token: 32 hex characters made on first boot and kept in NVS.  The web
// page, /api/* and /mcp want it as "Authorization: Bearer <token>"; the USB console (physical
// access) shows it with the protocol's "token" and makes a new one with "token new".
#pragma once
#include <stdbool.h>

void auth_init(void);                       // after nvs is up (locks_init)
const char *auth_token(void);
void auth_regenerate(void);
bool auth_check(const char *authorization); // the header's value, or NULL
