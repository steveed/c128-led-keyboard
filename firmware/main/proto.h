// The dongle's line protocol, for programs (a Mac app, an MCP server) rather than people.
// No ESP-IDF calls, so it is tested on the host (test/test_proto.c).
//
// From raw mode, ctrl-] p switches to it (and says "ok proto 1"); sending ctrl-] p again while
// in it discards any partial line and says the same, so an app can always start with it.
// One command per line; every line gets exactly one reply, "ok ..." or "err ...", sent once
// the command has finished (a type command answers after the last key is released).  Lines
// starting "warn" or "evt" can come before a reply or between commands; ignore anything else.
//
//   ping                          ok
//   type <text>                   types text with the console's mapping; \n or \r Return,
//                                 \t Tab, \e Esc, \\ backslash, \xHH any byte
//   press <key>[+<key>...]        holds every key but the last, taps the last: press shift+home
//   hold <key>[+<key>...]         closes the keys and leaves them closed
//   release <key>[+<key>...]      opens them;  release all  opens every key
//   lock shift|caps|4080 on|off   the saved locks
//   restore                       RESTORE for 100 ms;  runstop-restore  RUN/STOP + RESTORE
//   case normal|swap              the type command's case mapping (ctrl-] u in raw mode)
//   speed <hold_ms> <gap_ms>      typing speed (20-500, 10-500)
//   status                        ok shift=0 caps=0 4080=0 case=normal hold=40 gap=30 held=0 wifi=off
//   keys                          ok and every key name
//   cancel                        stop what is typing (answers at once; over the USB console a
//                                 ctrl-X byte does the same without waiting for the line to queue)
//   wifi                          ok and the network state: off, connecting, or the address
//   wifi <ssid> <password>        join a network and save it (quote a name with spaces:
//                                 wifi "my net" secret); wifi off forgets it
//   token                         ok and the access token for the web page, /api and /mcp
//   token new                     make a new one (everything using the old one stops working)
//   map ...                       the USB keyboard's key map (main/hidmap.h for names and entries):
//     map                         ok map=symbolic keyboard=yes changed=0 last=f12
//     map symbolic|positional     use that map (saved; Pause on the keyboard switches too)
//     map <pckey>                 ok <pckey> <entry> <shifted entry> [changed]
//     map <pckey> <e> [<shifted>] set it (one entry: both), in the map in use, saved
//     map <pckey> default         back to the built-in entry;  map reset  the whole map
//     map changed                 ok and every key that differs: pckey=entry,shifted ...
//     map pckeys                  ok and every PC key name
//   update [check|force]          install the latest GitHub release over Wi-Fi (main/ota.h);
//                                 check: ok running=<version> latest=<version>; force: even if
//                                 it is the one running.  Restarts the dongle after "ok installed"
//   raw                           back to raw mode (USB console only)
//
// Key names are keymap.h's legends, matched ignoring case, spaces and - / _ (so "clrhome",
// "Clr/Home" and "CLR-HOME" are the same key), plus aliases: shift (right SHIFT), lshift,
// rshift, ctrl, cbm / commodore (C=), home, clr, del, inst, runstop, enter, space, pound, plus
// (the + key), and down, right, up, left as the C64's two cursor keys (up and left add right
// SHIFT), which work in C64 mode and cartridge menus too; crsr-up and the like are the
// C128's own arrow keys, which only 128 mode sees.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    P_EMPTY, P_ERR, P_PING, P_TYPE, P_PRESS, P_HOLD, P_RELEASE, P_RELEASE_ALL, P_LOCK,
    P_RESTORE, P_RUNSTOP_RESTORE, P_CASE, P_SPEED, P_STATUS, P_KEYS, P_RAW, P_WIFI, P_TOKEN, P_CANCEL,
    P_MAP, P_UPDATE,
} proto_cmd_t;

#define PROTO_MAX_KEYS 8
#define PROTO_LOCK_SHIFT 0
#define PROTO_LOCK_CAPS 1
#define PROTO_LOCK_4080 2

typedef struct {
    proto_cmd_t cmd;
    const char *err;                          // P_ERR: why
    uint8_t row[PROTO_MAX_KEYS], col[PROTO_MAX_KEYS];
    int nkeys;                                // P_PRESS, P_HOLD, P_RELEASE
    char *text;                               // P_TYPE: unescaped, in the line's own buffer; P_MAP, P_UPDATE: the arguments
    size_t len;
    int lock;                                 // P_LOCK: PROTO_LOCK_*
    bool on;                                  // P_LOCK; P_CASE: true = swap; P_TOKEN: true = new
    int hold_ms, gap_ms;                      // P_SPEED
    char *ssid, *pass;                        // P_WIFI: both NULL to show, ssid "" to forget
} proto_t;

// Parse one line (without its newline).  The line is modified: P_TYPE's text points into it.
void proto_parse(char *line, proto_t *p);
// A key by name or alias; false if there is none (lock keys are not keys here: use lock).
bool proto_key(const char *name, uint8_t *row, uint8_t *col);
// The i-th key name for "keys", NULL past the end.
const char *proto_key_name(int i);
