// Host tests for main/hidmap.c (no ESP-IDF): the USB keyboard maps and the report engine,
// against the bench rig's keymap (the C128's own matrix order), as the dongle build uses.
#include <stdio.h>
#include <string.h>
#include "hidmap.h"
#include "keymap.h"

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

// C128 positions (host row, column)
#define K_RSHIFT HOST(4, 6)
#define K_LSHIFT HOST(7, 1)
#define K_CTRL   HOST(2, 7)
#define K_CBM    HOST(5, 7)
#define K_A      HOST(2, 1)
#define K_2      HOST(3, 7)
#define K_7      HOST(0, 3)
#define K_AT     HOST(6, 5)
#define K_PLUS   HOST(0, 5)
#define K_MINUS  HOST(3, 5)
#define K_RETURN HOST(1, 0)
#define K_RUNSTOP HOST(7, 7)
#define K_F1     HOST(4, 0)
#define K_UP     HOST(3, 10)
#define K_HOME   HOST(3, 6)

// HID usages
#define U_A 0x04
#define U_2 0x1F
#define U_7 0x24
#define U_MINUS 0x2D
#define U_QUOTE 0x34
#define U_ENTER 0x28
#define U_ESC 0x29
#define U_F2 0x3B
#define U_F12 0x45
#define U_CAPS 0x39
#define U_PAUSE 0x48
#define U_UP 0x52
#define U_END 0x4D
#define M_LSHIFT 0x02
#define M_LCTRL 0x01
#define M_LGUI 0x08

static hm_map_t sym, pos;
static hidmap_t h;
static uint16_t m[8];
static hm_action_t act[HM_MAX_ACTIONS];

static int report(uint8_t mods, uint8_t k0, uint8_t k1)
{
    uint8_t r[8] = {mods, 0, k0, k1, 0, 0, 0, 0};
    return hidmap_report(&h, r, 8, m, act);
}

static bool closed(uint8_t k) { return m[k >> 4] & (1u << (k & 15)); }
static int count(void)
{
    int n = 0;
    for (int r = 0; r < 8; r++) n += __builtin_popcount(m[r]);
    return n;
}

static void test_entries(void)
{
    hm_entry_t e = sym.e[U_A][0];
    CHECK(e.key == K_A && e.mods == 0, "a: key %02x mods %x", e.key, e.mods);
    e = sym.e[U_2][1];                                   // shift-2 on the PC: @
    CHECK(e.key == K_AT && e.mods == HM_NOSHIFT, "@: key %02x mods %x", e.key, e.mods);
    e = sym.e[U_QUOTE][1];                               // ": SHIFT+2
    CHECK(e.key == K_2 && e.mods == HM_SHIFT, "\": key %02x mods %x", e.key, e.mods);
    e = sym.e[U_QUOTE][0];                               // ': SHIFT+7
    CHECK(e.key == K_7 && e.mods == HM_SHIFT, "': key %02x mods %x", e.key, e.mods);
    e = sym.e[U_F2][0];
    CHECK(e.key == K_F1 && e.mods == HM_SHIFT, "F2: key %02x mods %x", e.key, e.mods);
    CHECK(sym.e[U_ESC][0].key == K_RUNSTOP, "Esc: %02x", sym.e[U_ESC][0].key);
    CHECK(sym.e[U_END][0].key == K_HOME && sym.e[U_END][0].mods == HM_SHIFT, "End");
    CHECK(sym.e[0xE1][0].key == K_RSHIFT, "left SHIFT is the right SHIFT: %02x", sym.e[0xE1][0].key);
    // positional: - is +, SHIFT+2 stays the C128's SHIFT+2
    CHECK(pos.e[U_MINUS][0].key == K_PLUS && pos.e[U_MINUS][0].mods == 0, "positional -");
    CHECK(pos.e[U_2][1].key == K_2 && pos.e[U_2][1].mods == 0, "positional shift-2");
    CHECK(sym.e[U_MINUS][0].key == K_MINUS, "symbolic -");
    // every character usage has something, unshifted (but the PC's {, |, } and ~ needn't)
    for (int u = 0x04; u <= 0x38; u++)
        CHECK(sym.e[u][0].key != HOST_NONE, "usage %02x unmapped", u);
}

static void test_typing(void)
{
    hidmap_init(&h, &sym);
    CHECK(report(0, U_A, 0) == 0 && closed(K_A) && count() == 1, "a down");
    CHECK(report(0, 0, 0) == 0 && count() == 0, "a up");

    // SHIFT then 2: SHIFT alone shows, then the @ key without it
    report(M_LSHIFT, 0, 0);
    CHECK(closed(K_RSHIFT) && count() == 1, "SHIFT down");
    report(M_LSHIFT, U_2, 0);
    CHECK(closed(K_AT) && !closed(K_RSHIFT) && count() == 1, "@: %d closed", count());
    report(M_LSHIFT, 0, 0);
    CHECK(closed(K_RSHIFT) && count() == 1, "@ up, SHIFT back");
    report(0, 0, 0);

    // ' needs SHIFT though the PC's is up
    report(0, U_QUOTE, 0);
    CHECK(closed(K_7) && closed(K_RSHIFT) && count() == 2, "'");
    report(0, 0, 0);

    // the entry is kept while held: let go of SHIFT with @ still down
    report(M_LSHIFT, U_2, 0);
    report(0, U_2, 0);
    CHECK(closed(K_AT) && count() == 1, "@ held after SHIFT up");
    report(0, 0, 0);

    // CTRL and C= chords pass through
    report(M_LCTRL, U_A, 0);
    CHECK(closed(K_CTRL) && closed(K_A) && count() == 2, "CTRL+a");
    report(M_LGUI, U_A, 0);
    CHECK(closed(K_CBM) && closed(K_A) && count() == 2, "C=+a");
    report(0, 0, 0);

    // two keys: the newer decides SHIFT
    report(0, U_A, 0);
    report(0, U_A, U_QUOTE);
    CHECK(closed(K_A) && closed(K_7) && closed(K_RSHIFT), "a then '");
    report(0, U_A, 0);
    CHECK(closed(K_A) && count() == 1, "' up");
    report(0, 0, 0);

    // the cursor keys and RETURN
    report(0, U_UP, 0);
    CHECK(closed(K_UP) && count() == 1, "up");
    report(0, U_ENTER, 0);
    CHECK(closed(K_RETURN) && count() == 1, "up up, return down");
    report(0, 0, 0);
}

static void test_actions(void)
{
    hidmap_init(&h, &sym);
    int n = report(0, U_CAPS, 0);
    CHECK(n == 1 && act[0].kind == HM_ACT_LOCK && act[0].lock == HOST_LOCK_CAPS && count() == 0, "caps: %d", n);
    CHECK(report(0, U_CAPS, 0) == 0, "caps held: no repeat");
    report(0, 0, 0);
    n = report(0, U_F12, 0);
    CHECK(n == 1 && act[0].kind == HM_ACT_RESTORE, "F12");
    report(0, 0, 0);
    n = report(0, U_PAUSE, 0);
    CHECK(n == 1 && act[0].kind == HM_ACT_MAP_TOGGLE, "Pause");
    report(0, 0, 0);

    // the keyboard's rollover report changes nothing
    report(0, U_A, 0);
    uint8_t r[8] = {0, 0, 1, 1, 1, 1, 1, 1};
    CHECK(hidmap_report(&h, r, 8, m, act) == -1, "rollover ignored");
    CHECK(h.n == 1, "a still held");
    CHECK(hidmap_report(&h, r, 4, m, act) == -1, "short report ignored");
}

static void test_names(void)
{
    CHECK(hidmap_usage("a") == U_A && hidmap_usage("F12") == U_F12 && hidmap_usage("LShift") == 0xE1, "pc key names");
    CHECK(hidmap_usage("0x2f") == 0x2F && hidmap_usage("nope") == -1 && hidmap_usage("0x123") == -1, "hex and bad names");
    for (int u = HM_FIRST_NAMED; u <= HM_LAST_NAMED; u++)
        if (hidmap_usage_name(u)) CHECK(hidmap_usage(hidmap_usage_name(u)) == u, "usage %02x round trip", u);

    // every entry of both maps prints as text that reads back as the same entry
    const hm_map_t *maps[] = {&sym, &pos};
    for (int i = 0; i < 2; i++)
        for (int u = 0; u < 256; u++)
            for (int sh = 0; sh < 2; sh++) {
                char t[48];
                hm_entry_t e = maps[i]->e[u][sh], back;
                hidmap_format(e, t, sizeof t);
                CHECK(hidmap_parse(t, &back) && back.key == e.key && back.mods == e.mods,
                      "map %d usage %02x/%d: \"%s\" reads back as %02x/%x", i, u, sh, t, back.key, back.mods);
            }

    hm_entry_t e;
    char t[48];
    hidmap_format(sym.e[U_2][1], t, sizeof t);
    CHECK(strcmp(t, "noshift+@") == 0, "@ prints as %s", t);
    CHECK(hidmap_parse("shift+F1", &e) && e.key == K_F1 && e.mods == HM_SHIFT, "shift+F1");
    CHECK(hidmap_parse("shift", &e) && e.key == K_RSHIFT && e.mods == 0, "shift alone is the key");
    CHECK(hidmap_parse("shift++", &e) && e.key == K_PLUS && e.mods == HM_SHIFT, "shift++");
    CHECK(hidmap_parse("plus", &e) && e.key == K_PLUS, "plus");
    CHECK(hidmap_parse("shift+c=", &e) && e.key == HOST(5, 7) && e.mods == HM_SHIFT, "shift+c=");
    CHECK(hidmap_parse("restore", &e) && e.key == HM_RESTORE, "restore");
    CHECK(hidmap_parse("40/80", &e) && e.key == HOST_LOCK_4080, "40/80");
    CHECK(!hidmap_parse("shift+noshift+a", &e) && !hidmap_parse("a+b", &e) && !hidmap_parse("shift+restore", &e)
          && !hidmap_parse("nope", &e) && !hidmap_parse("", &e), "bad entries refused");
}

static void test_edit(void)
{
    hm_map_t m = sym;
    char reply[200], args[64];
    strcpy(args, "2");
    CHECK(!hidmap_edit(&m, &sym, args, reply, sizeof reply) && strcmp(reply, "ok 2 noshift+2 noshift+@") == 0, "show: %s", reply);
    strcpy(args, "f9 help");
    CHECK(hidmap_edit(&m, &sym, args, reply, sizeof reply) && strcmp(reply, "ok f9 help help changed") == 0, "set: %s", reply);
    CHECK(m.e[0x42][0].key == HOST(0, 8), "F9 is HELP now");
    strcpy(args, "2 noshift+2 shift+2");
    CHECK(hidmap_edit(&m, &sym, args, reply, sizeof reply) && m.e[U_2][1].key == K_2 && m.e[U_2][1].mods == HM_SHIFT, "two entries: %s", reply);
    char list[200];
    CHECK(hidmap_changes(&m, &sym, list, sizeof list) == 2 && strcmp(list, "2=noshift+2,shift+2 f9=help,help") == 0, "changes: %s", list);
    strcpy(args, "f9 default");
    CHECK(hidmap_edit(&m, &sym, args, reply, sizeof reply) && hidmap_changes(&m, &sym, NULL, 0) == 1, "default: %s", reply);
    strcpy(args, "f9 default");
    CHECK(!hidmap_edit(&m, &sym, args, reply, sizeof reply), "default again changes nothing");
    strcpy(args, "lalt shift");
    CHECK(hidmap_edit(&m, &sym, args, reply, sizeof reply) && strcmp(reply, "ok lalt rshift changed") == 0, "modifier: %s", reply);
    strcpy(args, "lalt a b");
    CHECK(!hidmap_edit(&m, &sym, args, reply, sizeof reply) && reply[0] == 'e', "modifier with two: %s", reply);
    strcpy(args, "nope a");
    CHECK(!hidmap_edit(&m, &sym, args, reply, sizeof reply) && reply[0] == 'e', "bad key: %s", reply);
    strcpy(args, "a nope");
    CHECK(!hidmap_edit(&m, &sym, args, reply, sizeof reply) && reply[0] == 'e' && m.e[U_A][0].key == K_A, "bad entry: %s", reply);

    // an edited map types the new way, and learning sees the key
    hidmap_init(&h, &m);
    report(0, 0x42, 0);
    CHECK(closed(HOST(0, 8)) == false && h.last == 0x42, "F9 back to default (ESC), last is f9");
    report(0, 0, 0);
}

int main(void)
{
    hidmap_default(&sym, HM_SYMBOLIC);
    hidmap_default(&pos, HM_POSITIONAL);
    test_entries();
    test_typing();
    test_actions();
    test_names();
    test_edit();
    if (failures) { printf("hidmap: %d failures\n", failures); return 1; }
    printf("hidmap: all passed\n");
    return 0;
}
