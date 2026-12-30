// The keyboard's web server, started once it has an address or setup mode begins:
//
//   GET  /             the page (main/web/index.html): LEDs, locks, updates, password
//   GET  /api/state    everything the page shows, as JSON
//   POST /api/leds     any of the LED settings as JSON, e.g. {"pattern":4,"speed":7}, or
//                      {"defaults":true}; answers with the settings now in use
//   POST /api/lock     {"lock":"shift|caps|4080","on":true}
//   POST /api/login    the password as the body: "ok <token>"
//   POST /api/password {"old":"...","new":"..."}
//   POST /api/ota      an app image as the body (make ota, the page's file picker)
//   POST /api/update   "check" or "install" as the body: the latest GitHub release
//   /setup, /api/setup/*   setup mode's page (main/setup.h), on the keyboard's own network only
//
// Everything under /api but login and setup wants "Authorization: Bearer <token>" (main/auth.h).
#pragma once

void web_start(void);
