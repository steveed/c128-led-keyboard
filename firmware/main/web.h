// The dongle's web server, started by main/wifi.c once the dongle has an address:
//
//   GET  /             the page (main/web/index.html): status, locks, paste a listing, keys
//   GET  /api/status   "ok shift=0 ... wifi=..."
//   POST /api/cmd      a body of protocol lines (main/proto.h), run in order; the reply streams
//                      back as they finish, one ok/err line per command plus any warn lines
//
// There is no login yet: anything on the network can type on the C128.
#pragma once

void web_start(void);
