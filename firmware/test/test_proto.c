// Host tests for main/proto.c (no ESP-IDF): the dongle's line protocol, against the bench
// rig's keymap like test_typist.c.  Positions are the C128's own (row = the line the CIA
// reads, column = the line it drives).
#include <stdio.h>
#include <string.h>
#include "proto.h"

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

static proto_t p;
static char buf[256];

static proto_t *parse(const char *line)
{
    snprintf(buf, sizeof buf, "%s", line);
    proto_parse(buf, &p);
    return &p;
}

static int key_at(int i, int row, int col) { return p.row[i] == row && p.col[i] == col; }

static void test_simple_commands(void)
{
    static const struct { const char *line; proto_cmd_t cmd; } T[] = {
        {"ping", P_PING}, {"PING", P_PING}, {"  status  ", P_STATUS}, {"keys", P_KEYS},
        {"raw", P_RAW}, {"restore", P_RESTORE}, {"runstop-restore", P_RUNSTOP_RESTORE},
        {"release all", P_RELEASE_ALL}, {"release ALL", P_RELEASE_ALL}, {"", P_EMPTY},
        {"   ", P_EMPTY}, {"ping\r", P_PING}, {"bogus", P_ERR}, {"type", P_TYPE}, {"cancel", P_CANCEL},
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++)
        CHECK(parse(T[i].line)->cmd == T[i].cmd, "'%s' parsed as %d, want %d", T[i].line, p.cmd, T[i].cmd);
}

static void test_type(void)
{
    parse("type 10 PRINT \"HI\"\\n");
    CHECK(p.cmd == P_TYPE && p.len == 14 && memcmp(p.text, "10 PRINT \"HI\"\n", 14) == 0,
          "type text: %d '%s'", p.cmd, p.text ? p.text : "");
    parse("type a\\tb\\e\\\\\\x41");
    CHECK(p.cmd == P_TYPE && p.len == 6 && memcmp(p.text, "a\tb\x1b\\A", 6) == 0, "escapes: len %zu", p.len);
    parse("type   two  spaces ");                 // every space after "type " is text
    CHECK(p.cmd == P_TYPE && strcmp(p.text, "  two  spaces ") == 0, "spaces: '%s'", p.text);
    CHECK(parse("status  ")->cmd == P_STATUS && parse("release all  ")->cmd == P_RELEASE_ALL, "trailing spaces");
    CHECK(parse("type bad\\q")->cmd == P_ERR, "\\q accepted");
    CHECK(parse("type trailing\\")->cmd == P_ERR, "a lone trailing backslash accepted");
    CHECK(parse("type \\x4")->cmd == P_ERR, "short \\x accepted");
}

static void test_keys(void)
{
    parse("press return");
    CHECK(p.cmd == P_PRESS && p.nkeys == 1 && key_at(0, 1, 0), "press return");
    parse("press SHIFT+Clr/Home");
    CHECK(p.cmd == P_PRESS && p.nkeys == 2 && key_at(0, 4, 6) && key_at(1, 3, 6), "shift+home");
    parse("press shift + clrhome");
    CHECK(p.cmd == P_PRESS && p.nkeys == 2 && key_at(1, 3, 6), "spaces around +, folded name");
    parse("hold c=+ctrl");
    CHECK(p.cmd == P_HOLD && p.nkeys == 2 && key_at(0, 5, 7) && key_at(1, 2, 7), "c= and ctrl");
    parse("release lshift");
    CHECK(p.cmd == P_RELEASE && p.nkeys == 1 && key_at(0, 7, 1), "lshift");
    static const struct { const char *name; int row, col; } K[] = {
        {"runstop", 7, 7}, {"Run/Stop", 7, 7}, {"down", 7, 0}, {"crsr-down", 4, 10}, {"crsrvert", 7, 0},
        {"right", 2, 0}, {"home", 3, 6}, {"del", 0, 0}, {"f1", 4, 0}, {"F7", 3, 0}, {"esc", 0, 9},
        {"tab", 3, 8}, {"space", 4, 7}, {"a", 2, 1}, {"Z", 4, 1}, {"1", 0, 7}, {"plus", 0, 5},
        {"-", 3, 5}, {"/", 7, 6}, {"pound", 0, 6}, {"cbm", 5, 7}, {"commodore", 5, 7},
        {"num5", 2, 8}, {"help", 0, 8}, {"noscroll", 7, 10}, {"linefeed", 3, 9},
    };
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) {
        uint8_t r = 0xFF, c = 0xFF;
        bool ok = proto_key(K[i].name, &r, &c);
        CHECK(ok && r == K[i].row && c == K[i].col, "key '%s': %d (%d,%d), want (%d,%d)", K[i].name, ok, r, c,
              K[i].row, K[i].col);
    }
    parse("press up");
    CHECK(p.cmd == P_PRESS && p.nkeys == 2 && key_at(0, 4, 6) && key_at(1, 7, 0), "up = shift + crsr vert");
    parse("press ctrl+left");
    CHECK(p.cmd == P_PRESS && p.nkeys == 3 && key_at(0, 2, 7) && key_at(1, 4, 6) && key_at(2, 2, 0), "ctrl+left");
    uint8_t r, c;
    CHECK(!proto_key("capslock", &r, &c) && !proto_key("40/80", &r, &c) && !proto_key("shiftlock", &r, &c),
          "lock keys are not keys");
    CHECK(!proto_key("nosuchkey", &r, &c) && !proto_key("", &r, &c), "unknown names");
    CHECK(parse("press nosuchkey")->cmd == P_ERR && strcmp(p.err, "no such key") == 0, "press nosuchkey");
    CHECK(parse("press")->cmd == P_ERR, "press with no key");
    CHECK(parse("press a+b+c+d+e+f+g+h+i")->cmd == P_ERR, "nine keys");
    int n = 0;
    while (proto_key_name(n)) n++;
    CHECK(n == 8 * 11, "keys lists %d names, want 88", n);
}

static void test_settings(void)
{
    parse("lock caps on");
    CHECK(p.cmd == P_LOCK && p.lock == PROTO_LOCK_CAPS && p.on, "lock caps on");
    parse("lock 4080 off");
    CHECK(p.cmd == P_LOCK && p.lock == PROTO_LOCK_4080 && !p.on, "lock 4080 off");
    parse("LOCK Shift ON");
    CHECK(p.cmd == P_LOCK && p.lock == PROTO_LOCK_SHIFT && p.on, "upper case lock");
    CHECK(parse("lock caps")->cmd == P_ERR && parse("lock num on")->cmd == P_ERR &&
          parse("lock caps maybe")->cmd == P_ERR && parse("lock caps on now")->cmd == P_ERR, "bad locks");
    CHECK(parse("case swap")->cmd == P_CASE && p.on, "case swap");
    CHECK(parse("case normal")->cmd == P_CASE && !p.on, "case normal");
    CHECK(parse("case upper")->cmd == P_ERR, "case upper");
    parse("speed 60 40");
    CHECK(p.cmd == P_SPEED && p.hold_ms == 60 && p.gap_ms == 40, "speed 60 40");
    CHECK(parse("speed 10 40")->cmd == P_ERR && parse("speed 60")->cmd == P_ERR &&
          parse("speed 60 40 x")->cmd == P_ERR && parse("speed")->cmd == P_ERR, "bad speeds");
}

static void test_wifi(void)
{
    parse("wifi");
    CHECK(p.cmd == P_WIFI && !p.ssid && !p.pass, "wifi alone shows");
    parse("wifi off");
    CHECK(p.cmd == P_WIFI && p.ssid && !*p.ssid, "wifi off forgets");
    parse("wifi homenet hunter22secret");
    CHECK(p.cmd == P_WIFI && strcmp(p.ssid, "homenet") == 0 && strcmp(p.pass, "hunter22secret") == 0, "wifi ssid pass");
    parse("wifi \"my home net\" \"pass with spaces\"");
    CHECK(p.cmd == P_WIFI && strcmp(p.ssid, "my home net") == 0 && strcmp(p.pass, "pass with spaces") == 0,
          "quoted: '%s' '%s'", p.ssid ? p.ssid : "", p.pass ? p.pass : "");
    parse("wifi HomeNet CaseMatters1");         // names and passwords keep their case
    CHECK(p.cmd == P_WIFI && strcmp(p.ssid, "HomeNet") == 0 && strcmp(p.pass, "CaseMatters1") == 0, "case kept");
    CHECK(parse("wifi net short")->cmd == P_ERR, "a password under 8 characters");
    CHECK(parse("wifi net")->cmd == P_ERR, "no password");
    CHECK(parse("wifi a b c")->cmd == P_ERR, "three words");
    CHECK(parse("wifi \"unclosed pass12345")->cmd == P_ERR, "unclosed quote");
}

int main(void)
{
    test_simple_commands();
    test_type();
    test_keys();
    test_settings();
    test_wifi();
    CHECK(parse("token")->cmd == P_TOKEN && !p.on, "token");
    CHECK(parse("token new")->cmd == P_TOKEN && p.on, "token new");
    CHECK(parse("token old")->cmd == P_ERR, "token old");
    CHECK(parse("update check")->cmd == P_UPDATE && strcmp(p.text, "check") == 0, "update check");
    CHECK(parse("update")->cmd == P_UPDATE && strcmp(p.text, "") == 0, "update");
    CHECK(parse("map")->cmd == P_MAP && strcmp(p.text, "") == 0, "map");
    CHECK(parse("MAP  F9 Help ")->cmd == P_MAP && strcmp(p.text, "F9 Help") == 0, "map f9 help: \"%s\"", p.text);
    printf("proto: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
