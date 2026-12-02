// A USB keyboard's keys as C128 keys: the map from USB HID usages to the C128's matrix, and the
// engine that turns each boot-protocol report into the set of crosspoints to close.  No
// ESP-IDF calls, so it is tested on the host (test/test_hidmap.c); main/usbkbd.c feeds it.
//
// The map has an entry per usage, unshifted and shifted (the PC's SHIFT keys held when the key
// went down): a C128 key and what to do about SHIFT.  An entry "passes" SHIFT (the C128 sees
// SHIFT when the PC's is down), forces it on, or forces it off.  So symbolic typing works: on
// the PC, shift-2 is @, which on the C128 is its own key without SHIFT, and shift-' is ", the
// C128's SHIFT+2.  Two maps are built in:
//
//   symbolic    what the PC key says, through the same character map the typist uses
//   positional  the C128 key in the same place (` <- , - +, = -, [ @, ] *, \ up arrow, ; :,
//               ' ;, Delete pound, Page Up =), SHIFT always passed: for games and C= graphics
//
// Both share the keys that aren't characters: Esc RUN/STOP, F1-F8 the C128's (F2 = SHIFT+F1),
// F9 ESC, F10 HELP, F11 RUN/STOP+RESTORE, F12 RESTORE, Backspace and Delete INST/DEL, Insert
// SHIFT+INST/DEL, Home CLR/HOME, End SHIFT+CLR/HOME, Page Down LINE FEED, the arrows the
// cursor keys, Caps Lock CAPS LOCK, Scroll Lock NO SCROLL, Print Screen 40/80, Pause switches
// map, the keypad the C128's keypad, Ctrl CTRL, either SHIFT the right SHIFT (so a held SHIFT
// LOCK stays held), Alt ALT, Windows / Command C=.
//
// Entries are plain data, so a map can be edited key by key and saved.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// entry.mods
#define HM_SHIFT   0x01        // with SHIFT, whatever the PC's SHIFT says (same bits as TY_MOD_*)
#define HM_CTRL    0x02
#define HM_CBM     0x04
#define HM_NOSHIFT 0x08        // without SHIFT, whatever the PC's SHIFT says

// entry.key: HOST(row, col) from keymap.h, a HOST_LOCK_* (toggles that lock), HOST_NONE, or
#define HM_RESTORE         0xE0
#define HM_RUNSTOP_RESTORE 0xE1
#define HM_MAP_TOGGLE      0xE2

typedef struct { uint8_t key, mods; } hm_entry_t;
typedef struct { hm_entry_t e[256][2]; } hm_map_t;   // [usage][shifted]; 0xE0-0xE7 are the modifier keys, unshifted

typedef enum { HM_SYMBOLIC, HM_POSITIONAL, HM_LAYOUTS } hm_layout_t;
void hidmap_default(hm_map_t *m, hm_layout_t which);
const char *hidmap_layout_name(hm_layout_t which);

// actions on a key's way down
typedef enum { HM_ACT_LOCK, HM_ACT_RESTORE, HM_ACT_RUNSTOP_RESTORE, HM_ACT_MAP_TOGGLE } hm_action_kind_t;
typedef struct { hm_action_kind_t kind; uint8_t lock; } hm_action_t;   // lock: HOST_LOCK_*
#define HM_MAX_ACTIONS 6

#define HM_MAX_HELD 6          // the boot report's six keys
typedef struct {
    const hm_map_t *map;
    uint8_t usage[HM_MAX_HELD];          // held keys, oldest first
    hm_entry_t entry[HM_MAX_HELD];       // each one's entry, chosen when it went down
    int n;
    uint8_t modifiers;                   // the report's modifier byte
    uint8_t last;                        // the usage that last went down (0 = none yet), for learning a key
} hidmap_t;

void hidmap_init(hidmap_t *h, const hm_map_t *map);
// Feed one boot-protocol report (modifier byte, reserved byte, six usages).  Writes the
// crosspoints that should be closed now, one bit per host column in each of the 8 host rows,
// and any actions for keys that just went down; returns the number of actions, or -1 for a
// report to ignore (too short, or the keyboard's "too many keys" rollover report).
int hidmap_report(hidmap_t *h, const uint8_t *report, int len, uint16_t matrix[8], hm_action_t *actions);
// the matrix for what is held now (after a map switch, say)
void hidmap_matrix(const hidmap_t *h, uint16_t matrix[8]);

// ---- names and editing, for the protocol's map command (main/proto.h) ----
//
// A PC key by name: a-z, 0-9, enter, esc, backspace, tab, space, minus, equal, lbracket,
// rbracket, backslash, nonushash, semicolon, quote, grave, comma, period, slash, capslock,
// f1-f12, printscreen, scrolllock, pause, insert, home, pageup, delete, end, pagedown, right,
// left, down, up, numlock, kpslash, kpstar, kpminus, kpplus, kpenter, kp1-kp9, kp0, kpdot,
// nonusbackslash, menu, lctrl, lshift, lalt, lgui, rctrl, rshift, ralt, rgui; or 0xHH.
const char *hidmap_usage_name(uint8_t usage);       // NULL if it has none
int hidmap_usage(const char *name);                  // -1 if no such key
#define HM_FIRST_NAMED 0x04                         // usages with names lie between these
#define HM_LAST_NAMED  0xE7

// An entry as text: the modifiers then the C128 key, joined by +, as the press command writes
// them: "a", "noshift+@", "shift+f1", "ctrl+cbm+a", and none, restore, runstop-restore,
// map-toggle, shift-lock, caps-lock, 40/80.  A key is any name the protocol knows (proto_key).
void hidmap_format(hm_entry_t e, char *buf, size_t n);
bool hidmap_parse(const char *s, hm_entry_t *e);

// One map command's key part, on one map ("2", "2 noshift+2 noshift+@", "f9 esc", "f9 default"):
// shows or sets a key, and writes the reply line ("ok ..." / "err ...") to reply.  def is the
// built-in map, for "default" and to mark keys that differ.  Returns true if m changed.
bool hidmap_edit(hm_map_t *m, const hm_map_t *def, char *args, char *reply, size_t n);
// how many keys differ from def; with list, "pckey=unshifted,shifted" for each, space
// separated, into list (as many as fit)
int hidmap_changes(const hm_map_t *m, const hm_map_t *def, char *list, size_t n);
