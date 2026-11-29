// Turns bytes from a terminal into C128 keystrokes: the dongle's "type from the Mac" input.
// No ESP-IDF calls, so it is tested on the host (test/test_typist.c).
//
// Letters: lower case types the key alone, upper case with SHIFT, as the C128 itself does in
// its lower/upper case mode.  With swap_case set, the other way round: upper case alone and
// lower case with SHIFT, so a listing written in capitals types as BASIC keywords.  Symbols go to the key that carries them (SHIFT+2 for ", SHIFT+:
// for [ and so on); \ and a UTF-8 £ type £, ^ types the up arrow, _ the left arrow, UTF-8 π
// types SHIFT+up arrow.  Return (\r, \n or \r\n), backspace (0x08 or 0x7f) is INST/DEL, Tab,
// ctrl-C is RUN/STOP, other ctrl-letters are CTRL+letter.  The arrow, Home, End, Insert and
// F1-F8 escape sequences of a VT100/xterm terminal map to the C128's own keys (F2 = SHIFT+F1
// and so on); a lone ESC is the C128's ESC key.
//
// Listing tokens in braces, as magazines and petcat print them, type the key that makes the
// character: {CLR} {HOME} {UP} {DOWN} {LEFT} {RIGHT} {INST} {DEL}, {RVS ON} {RVS OFF}, the
// colors {BLK} {WHT} {RED} {CYN} {PUR} {GRN} {BLU} {YEL} (CTRL+1-8) and {ORNG} {BRN} {LRED}
// {GRY1} {GRY2} {LGRN} {LBLU} {GRY3} (C=+1-8), {SPACE} {PI} {POUND} {ESC} {BELL}, and the
// graphics {CBM-A} {SHIFT-*} (C= or SHIFT with any key, whatever swap_case says).  A count
// repeats it: {3 DOWN}, {5 SPACES}.  Case, and spaces inside a name, don't matter.  The C128's
// function keys type their KEY strings, not the F1-F8 codes, so {F1} and the like are not
// tokens.  An unknown token, or one cut off by a control byte or 23 characters, reports '{'
// unmapped and is dropped.
//
// ctrl-] starts a command: the next byte comes back as TY_COMMAND for the caller.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TY_MOD_SHIFT 0x01      // right SHIFT, so a held SHIFT LOCK (left SHIFT) is never released
#define TY_MOD_CTRL  0x02
#define TY_MOD_CBM   0x04      // C=

#define TY_COMMAND_KEY 0x1D    // ctrl-]

typedef enum { TY_NONE, TY_STROKE, TY_COMMAND, TY_UNMAPPED } ty_kind_t;

typedef struct {
    ty_kind_t kind;
    uint8_t row, col;          // TY_STROKE: host matrix position
    uint8_t mods;              // TY_STROKE: TY_MOD_* held around the key
    uint8_t count;             // TY_STROKE: how many times to type it (a token's count; else 1)
    uint8_t byte;              // TY_COMMAND: the command byte; TY_UNMAPPED: the byte with no key
} ty_event_t;

typedef struct {
    uint8_t seq[8];            // escape or UTF-8 sequence being collected
    int n;
    bool command;              // ctrl-] seen, next byte is a command
    bool after_cr;             // last byte was \r, so a following \n is the same Return
    bool swap_case;            // capitals type without SHIFT, lower case with it (kept by init's caller)
    char tok[24];              // a {token} being collected (in_tok)
    int tn;
    bool in_tok;
} typist_t;

#define TY_MAX_EVENTS 3        // most events one call can return

void typist_init(typist_t *t);
// Feed one byte; writes up to TY_MAX_EVENTS events to out and returns how many.
int typist_feed(typist_t *t, uint8_t b, ty_event_t *out);
// Call when no byte has come for a while (about 50 ms): ends a pending lone ESC.  An open
// {token} stays open, so a token can be typed by hand.
int typist_idle(typist_t *t, ty_event_t *out);
// The host position of a key by its legend in keymap.h ("Return", "A", "F1" ...); false if none.
bool typist_key(const char *name, uint8_t *row, uint8_t *col);
