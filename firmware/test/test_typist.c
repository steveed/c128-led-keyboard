// Host tests for main/typist.c (no ESP-IDF).  `make test` builds and runs them with the
// container's gcc, against the bench rig's keymap (the C128's own matrix order), which the
// dongle build uses.  Positions are checked against the C128 matrix itself (row = the line the
// CIA reads, column = the line it drives), not just against keymap.h.
#include <stdio.h>
#include <string.h>
#include "typist.h"

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static typist_t t;
static ty_event_t ev[64];

// feed a whole string (then idle once, as the dongle does after 50 ms of quiet)
static int feed(const char *s, size_t len)
{
    typist_init(&t);
    int n = 0;
    for (size_t i = 0; i < len; i++) n += typist_feed(&t, (uint8_t)s[i], ev + n);
    n += typist_idle(&t, ev + n);
    return n;
}
#define FEED(lit) feed(lit, sizeof lit - 1)

static int is_stroke(const ty_event_t *e, int row, int col, int mods)
{
    return e->kind == TY_STROKE && e->row == row && e->col == col && e->mods == mods;
}

static void test_known_positions(void)
{
    static const struct { const char *s; int row, col, mods; } K[] = {
        {"a", 2, 1, 0}, {"A", 2, 1, TY_MOD_SHIFT}, {"q", 6, 7, 0}, {"z", 4, 1, 0},
        {"1", 0, 7, 0}, {"0", 3, 4, 0}, {" ", 4, 7, 0}, {"\r", 1, 0, 0}, {"\x7f", 0, 0, 0},
        {"\"", 3, 7, TY_MOD_SHIFT}, {"!", 0, 7, TY_MOD_SHIFT}, {"?", 7, 6, TY_MOD_SHIFT},
        {"[", 5, 5, TY_MOD_SHIFT}, {"]", 2, 6, TY_MOD_SHIFT}, {"*", 1, 6, 0}, {"@", 6, 5, 0},
        {"\\", 0, 6, 0}, {"^", 6, 6, 0}, {"_", 1, 7, 0}, {"\x03", 7, 7, 0},
        {"\t", 3, 8, 0}, {"\x01", 2, 1, TY_MOD_CTRL},
        {"\x1b[A", 7, 0, TY_MOD_SHIFT}, {"\x1b[B", 7, 0, 0}, {"\x1b[D", 2, 0, TY_MOD_SHIFT}, {"\x1b[C", 2, 0, 0},
        {"\x1bOP", 4, 0, 0}, {"\x1bOQ", 4, 0, TY_MOD_SHIFT}, {"\x1b[18~", 3, 0, 0},
        {"\x1b[19~", 3, 0, TY_MOD_SHIFT}, {"\x1b[H", 3, 6, 0}, {"\x1b[2~", 0, 0, TY_MOD_SHIFT},
        {"\x1b", 0, 9, 0}, {"\xc2\xa3", 0, 6, 0}, {"\xcf\x80", 6, 6, TY_MOD_SHIFT},
    };
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) {
        int n = feed(K[i].s, strlen(K[i].s));
        CHECK(n == 1 && is_stroke(&ev[0], K[i].row, K[i].col, K[i].mods),
              "\"%s\": %d events, kind %d at (%d,%d) mods %d; want (%d,%d) mods %d", K[i].s, n,
              ev[0].kind, ev[0].row, ev[0].col, ev[0].mods, K[i].row, K[i].col, K[i].mods);
    }
}

static void test_printable_ascii(void)
{
    for (int c = 0x20; c < 0x7F; c++) {
        char s[2] = {(char)c, 0};
        int n = feed(s, 1);
        if (c == '{') continue;                       // starts a {token}: test_tokens
        bool none = strchr("|}~`", c) != NULL;      // no C128 key for these
        CHECK(n == 1, "'%c': %d events", c, n);
        if (none)
            CHECK(ev[0].kind == TY_UNMAPPED && ev[0].byte == c, "'%c' should be unmapped", c);
        else
            CHECK(ev[0].kind == TY_STROKE, "'%c' not typed (kind %d)", c, ev[0].kind);
    }
}

static void test_letters_share_keys(void)
{
    for (int c = 'a'; c <= 'z'; c++) {
        char lo[2] = {(char)c, 0}, up[2] = {(char)(c - 32), 0};
        feed(lo, 1);
        ty_event_t a = ev[0];
        feed(up, 1);
        CHECK(a.mods == 0 && ev[0].mods == TY_MOD_SHIFT && a.row == ev[0].row && a.col == ev[0].col,
              "'%c' and '%c' are not the same key with and without SHIFT", c, c - 32);
    }
}

static void test_swap_case(void)
{
    for (int c = 'a'; c <= 'z'; c++) {
        typist_init(&t);
        t.swap_case = true;
        typist_feed(&t, (uint8_t)(c - 32), ev);
        ty_event_t up = ev[0];
        typist_feed(&t, (uint8_t)c, ev);
        CHECK(up.mods == 0 && ev[0].mods == TY_MOD_SHIFT && up.row == ev[0].row && up.col == ev[0].col,
              "swap_case: '%c' should type alone and '%c' with SHIFT", c - 32, c);
    }
    typist_init(&t);
    t.swap_case = true;
    int n = 0;
    for (const char *s = "PRINT \"!\"\r"; *s; s++) n += typist_feed(&t, (uint8_t)*s, ev + n);
    CHECK(n == 10 && ev[0].mods == 0 && ev[6].mods == TY_MOD_SHIFT && ev[7].mods == TY_MOD_SHIFT,
          "swap_case: symbols keep their SHIFT (%d events)", n);
}

static void test_tokens(void)
{
    static const struct { const char *s; int row, col, mods, count; } T[] = {
        {"{CLR}", 3, 6, TY_MOD_SHIFT, 1}, {"{clr}", 3, 6, TY_MOD_SHIFT, 1}, {"{HOME}", 3, 6, 0, 1},
        {"{DOWN}", 7, 0, 0, 1}, {"{3 DOWN}", 7, 0, 0, 3}, {"{3DOWN}", 7, 0, 0, 3},
        {"{UP}", 7, 0, TY_MOD_SHIFT, 1}, {"{LEFT}", 2, 0, TY_MOD_SHIFT, 1}, {"{RGHT}", 2, 0, 0, 1},
        {"{INST}", 0, 0, TY_MOD_SHIFT, 1}, {"{DEL}", 0, 0, 0, 1},
        {"{RVS ON}", 0, 4, TY_MOD_CTRL, 1}, {"{RVS}", 0, 4, TY_MOD_CTRL, 1}, {"{RVSON}", 0, 4, TY_MOD_CTRL, 1},
        {"{RVS OFF}", 3, 4, TY_MOD_CTRL, 1}, {"{OFF}", 3, 4, TY_MOD_CTRL, 1},
        {"{BLK}", 0, 7, TY_MOD_CTRL, 1}, {"{WHT}", 3, 7, TY_MOD_CTRL, 1}, {"{RED}", 0, 1, TY_MOD_CTRL, 1},
        {"{CYN}", 3, 1, TY_MOD_CTRL, 1}, {"{PUR}", 0, 2, TY_MOD_CTRL, 1}, {"{GRN}", 3, 2, TY_MOD_CTRL, 1},
        {"{BLU}", 0, 3, TY_MOD_CTRL, 1}, {"{YEL}", 3, 3, TY_MOD_CTRL, 1},
        {"{ORNG}", 0, 7, TY_MOD_CBM, 1}, {"{BRN}", 3, 7, TY_MOD_CBM, 1}, {"{LRED}", 0, 1, TY_MOD_CBM, 1},
        {"{GRY1}", 3, 1, TY_MOD_CBM, 1}, {"{GRY2}", 0, 2, TY_MOD_CBM, 1}, {"{LGRN}", 3, 2, TY_MOD_CBM, 1},
        {"{LBLU}", 0, 3, TY_MOD_CBM, 1}, {"{GRY3}", 3, 3, TY_MOD_CBM, 1}, {"{light blue}", 0, 3, TY_MOD_CBM, 1},
        {"{SPACE}", 4, 7, 0, 1}, {"{5 SPACES}", 4, 7, 0, 5}, {"{PI}", 6, 6, TY_MOD_SHIFT, 1},
        {"{POUND}", 0, 6, 0, 1}, {"{ESC}", 0, 9, 0, 1},
        {"{CBM-A}", 2, 1, TY_MOD_CBM, 1}, {"{cbm a}", 2, 1, TY_MOD_CBM, 1}, {"{C=A}", 2, 1, TY_MOD_CBM, 1},
        {"{SHIFT-A}", 2, 1, TY_MOD_SHIFT, 1}, {"{SHIFT-*}", 1, 6, TY_MOD_SHIFT, 1},
        {"{SHIFT--}", 3, 5, TY_MOD_SHIFT, 1}, {"{SHIFT-+}", 0, 5, TY_MOD_SHIFT, 1},
        {"{CBM-\xc2\xa3}", 0, 6, TY_MOD_CBM, 1}, {"{SHIFT-SPACE}", 4, 7, TY_MOD_SHIFT, 1},
        {"{CBM-@}", 6, 5, TY_MOD_CBM, 1}, {"{3 CBM-I}", 1, 4, TY_MOD_CBM, 3}, {"{SHIFT-^}", 6, 6, TY_MOD_SHIFT, 1},
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) {
        int n = feed(T[i].s, strlen(T[i].s));
        CHECK(n == 1 && is_stroke(&ev[0], T[i].row, T[i].col, T[i].mods) && ev[0].count == T[i].count,
              "%s: %d events, kind %d at (%d,%d) mods %d count %d; want (%d,%d) mods %d count %d", T[i].s, n,
              ev[0].kind, ev[0].row, ev[0].col, ev[0].mods, ev[0].count, T[i].row, T[i].col, T[i].mods, T[i].count);
    }
    // in a line: the token between letters, nothing lost either side
    int n = FEED("a{RED}b");
    CHECK(n == 3 && is_stroke(&ev[0], 2, 1, 0) && is_stroke(&ev[1], 0, 1, TY_MOD_CTRL) && is_stroke(&ev[2], 4, 3, 0),
          "a{RED}b: %d events", n);
    // swap_case doesn't touch a graphics token
    typist_init(&t);
    t.swap_case = true;
    n = 0;
    for (const char *s = "{SHIFT-A}"; *s; s++) n += typist_feed(&t, (uint8_t)*s, ev + n);
    CHECK(n == 1 && ev[0].mods == TY_MOD_SHIFT, "{SHIFT-A} with swap_case: mods %d", ev[0].mods);
    // unknown, cut off and overlong tokens report '{' and type what follows
    n = FEED("{F1}x");
    CHECK(n == 2 && ev[0].kind == TY_UNMAPPED && ev[0].byte == '{' && is_stroke(&ev[1], 7, 2, 0), "{F1}x: %d", n);
    n = FEED("{RED\r");
    CHECK(n == 2 && ev[0].kind == TY_UNMAPPED && ev[0].byte == '{' && is_stroke(&ev[1], 1, 0, 0), "{RED<cr>: %d", n);
    n = FEED("{abcdefghijklmnopqrstuvwxyz}");
    CHECK(n >= 1 && ev[0].kind == TY_UNMAPPED && ev[0].byte == '{', "overlong token: %d", n);
    n = FEED("{{RED}");
    CHECK(n == 2 && ev[0].kind == TY_UNMAPPED && is_stroke(&ev[1], 0, 1, TY_MOD_CTRL), "{{RED}: %d", n);
    // an open token survives the idle that ends a lone ESC (typing it by hand)
    typist_init(&t);
    n = typist_feed(&t, '{', ev) + typist_feed(&t, 'r', ev) + typist_idle(&t, ev);
    n += typist_feed(&t, 'e', ev + n);
    n += typist_feed(&t, 'd', ev + n);
    n += typist_feed(&t, '}', ev + n);
    CHECK(n == 1 && is_stroke(&ev[0], 0, 1, TY_MOD_CTRL), "slow {red}: %d events", n);
}

static void test_returns(void)
{
    CHECK(FEED("\r\n") == 1, "\\r\\n should be one Return");
    CHECK(FEED("\n\n") == 2, "\\n\\n should be two Returns");
    CHECK(FEED("\r\r") == 2, "\\r\\r should be two Returns");
    CHECK(FEED("a\nb") == 3, "a\\nb should be three strokes");
}

static void test_escapes(void)
{
    int n = FEED("\x1bx");                          // ESC then a letter: the ESC key, then X
    CHECK(n == 2 && is_stroke(&ev[0], 0, 9, 0) && is_stroke(&ev[1], 7, 2, 0), "ESC x: %d events", n);
    n = FEED("\x1b\x1b[A");                         // ESC, then up arrow
    CHECK(n == 2 && is_stroke(&ev[0], 0, 9, 0) && is_stroke(&ev[1], 7, 0, TY_MOD_SHIFT), "ESC ESC [A: %d events", n);
    n = FEED("\x1b[99~a");                          // unknown sequence, then a
    CHECK(n == 2 && ev[0].kind == TY_UNMAPPED && is_stroke(&ev[1], 2, 1, 0), "ESC [99~ a: %d events", n);
    n = FEED("\x1b[");                              // never finished
    CHECK(n == 1 && ev[0].kind == TY_UNMAPPED, "ESC [ then quiet: %d events", n);
    n = FEED("\x1b[1;2A");                          // xterm shifted arrow: a parameter, then A
    CHECK(n == 1 && ev[0].kind == TY_UNMAPPED, "ESC [1;2A: %d events, kind %d", n, ev[0].kind);
}

static void test_utf8(void)
{
    int n = FEED("\xc2" "a");                       // a lead byte, then ASCII: unmapped, then A
    CHECK(n == 2 && ev[0].kind == TY_UNMAPPED && is_stroke(&ev[1], 2, 1, 0), "C2 a: %d events", n);
    n = FEED("\xc2\xa9");                           // © has no key
    CHECK(n == 1 && ev[0].kind == TY_UNMAPPED, "C2 A9: %d events", n);
}

static void test_commands(void)
{
    int n = FEED("\x1dR");
    CHECK(n == 1 && ev[0].kind == TY_COMMAND && ev[0].byte == 'R', "ctrl-] R: %d events", n);
    n = FEED("\x1d\x1d" "a");
    CHECK(n == 2 && ev[0].kind == TY_COMMAND && ev[0].byte == 0x1D && is_stroke(&ev[1], 2, 1, 0),
          "ctrl-] ctrl-] a: %d events", n);
}

static void test_modifier_keys(void)
{
    uint8_t r, c;
    CHECK(typist_key("R-Shift", &r, &c) && r == 4 && c == 6, "R-Shift at (%d,%d)", r, c);
    CHECK(typist_key("Ctrl", &r, &c) && r == 2 && c == 7, "Ctrl at (%d,%d)", r, c);
    CHECK(typist_key("C=", &r, &c) && r == 5 && c == 7, "C= at (%d,%d)", r, c);
    CHECK(!typist_key("ShiftLock", &r, &c), "ShiftLock is a lock, not a crosspoint");
}

int main(void)
{
    test_known_positions();
    test_printable_ascii();
    test_letters_share_keys();
    test_swap_case();
    test_tokens();
    test_returns();
    test_escapes();
    test_utf8();
    test_commands();
    test_modifier_keys();
    printf("typist: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
