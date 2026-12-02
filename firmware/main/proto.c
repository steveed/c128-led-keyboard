#include "proto.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "keymap.h"
#include "typist.h"

// a name folded for matching: lower case, without spaces and - / _ (a one-character name is
// kept as it is, so "/" and "-" stay keys)
static void fold(const char *in, char *out, size_t n)
{
    size_t j = 0;
    if (in[0] && !in[1]) {
        out[j++] = (char)tolower((unsigned char)in[0]);
    } else {
        for (; *in && j < n - 1; in++)
            if (!strchr(" -/_", *in)) out[j++] = (char)tolower((unsigned char)*in);
    }
    out[j] = 0;
}

static const struct { const char *alias, *key; } ALIASES[] = {
    {"shift", "R-Shift"}, {"rshift", "R-Shift"}, {"lshift", "L-Shift"}, {"ctrl", "Ctrl"},
    {"control", "Ctrl"}, {"cbm", "C="}, {"commodore", "C="}, {"home", "Clr/Home"},
    {"clr", "Clr/Home"}, {"del", "Inst/Del"}, {"inst", "Inst/Del"}, {"delete", "Inst/Del"},
    {"down", "Crsr Vert"}, {"right", "Crsr Horiz"},
    {"runstop", "Run/Stop"}, {"stop", "Run/Stop"}, {"enter", "Return"}, {"pound", "£"},
    {"plus", "+"}, {"escape", "Esc"},
};

bool proto_key(const char *name, uint8_t *row, uint8_t *col)
{
    char want[24], have[24];
    fold(name, want, sizeof want);
    if (!want[0]) return false;
    for (unsigned i = 0; i < sizeof ALIASES / sizeof ALIASES[0]; i++)
        if (strcmp(want, ALIASES[i].alias) == 0) return typist_key(ALIASES[i].key, row, col);
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            const char *n = KEY_NAMES[r][c];
            if (!n || KEY_HOST[r][c] >= HOST_LOCK_SHIFT) continue;
            fold(n, have, sizeof have);
            if (strcmp(want, have) == 0) return typist_key(n, row, col);
        }
    return false;
}

const char *proto_key_name(int i)
{
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            if (!KEY_NAMES[r][c] || KEY_HOST[r][c] >= HOST_LOCK_SHIFT) continue;
            if (i-- == 0) return KEY_NAMES[r][c];
        }
    return NULL;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)tolower((unsigned char)c);
    return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

// unescape s in place; false on a bad escape
static bool unescape(char *s, size_t *len)
{
    char *start = s, *out = s;
    for (; *s; s++) {
        if (*s != '\\') { *out++ = *s; continue; }
        switch (*++s) {
        case 'n': *out++ = '\n'; break;
        case 'r': *out++ = '\r'; break;
        case 't': *out++ = '\t'; break;
        case 'e': *out++ = 0x1B; break;
        case '\\': *out++ = '\\'; break;
        case 'x': {
            int hi = hexval(s[1]), lo = hi < 0 ? -1 : hexval(s[2]);
            if (lo < 0) return false;
            *out++ = (char)(hi << 4 | lo);
            s += 2;
            break;
        }
        default: return false;            // includes a trailing lone backslash
        }
    }
    *out = 0;
    *len = (size_t)(out - start);
    return true;
}

// up and left are SHIFT with the C64's cursor keys (see main/typist.c's arrows), so they are
// two keys: right SHIFT, then the key
static const struct { const char *alias, *key; } SHIFTED[] = {{"up", "Crsr Vert"}, {"left", "Crsr Horiz"}};

static bool add_key(proto_t *p, const char *name)
{
    if (p->nkeys == PROTO_MAX_KEYS) { p->err = "too many keys"; return false; }
    if (!proto_key(name, &p->row[p->nkeys], &p->col[p->nkeys])) { p->err = "no such key"; return false; }
    p->nkeys++;
    return true;
}

static bool keys(char *list, proto_t *p)
{
    p->nkeys = 0;
    char *save = NULL;
    for (char *k = strtok_r(list, "+", &save); k; k = strtok_r(NULL, "+", &save)) {
        while (*k == ' ') k++;
        char *e = k + strlen(k);
        while (e > k && e[-1] == ' ') *--e = 0;
        char f[24];
        fold(k, f, sizeof f);
        const char *shifted = NULL;
        for (unsigned i = 0; i < sizeof SHIFTED / sizeof SHIFTED[0]; i++)
            if (strcmp(f, SHIFTED[i].alias) == 0) shifted = SHIFTED[i].key;
        if (shifted) {
            if (!add_key(p, "R-Shift") || !add_key(p, shifted)) return false;
        } else if (!add_key(p, k)) {
            return false;
        }
    }
    if (!p->nkeys) { p->err = "no key given"; return false; }
    return true;
}

static int word_is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// the next word of *s, or a "quoted string"; NULL at the end or on an unclosed quote
static char *next_word(char **s)
{
    char *p = *s;
    while (*p == ' ') p++;
    if (!*p) return NULL;
    char *w = p;
    if (*p == '"') {
        w = ++p;
        while (*p && *p != '"') p++;
        if (!*p) return NULL;
    } else {
        while (*p && *p != ' ') p++;
    }
    if (*p) *p++ = 0;
    *s = p;
    return w;
}

void proto_parse(char *line, proto_t *p)
{
    memset(p, 0, sizeof *p);
    size_t n = strlen(line);
    while (n && line[n - 1] == '\r') line[--n] = 0;
    while (*line == ' ') line++;
    char *arg = strchr(line, ' ');
    if (arg) *arg++ = 0;
    else arg = line + strlen(line);
    for (char *c = line; *c; c++) *c = (char)tolower((unsigned char)*c);
    if (!*line) { p->cmd = P_EMPTY; return; }
    if (strcmp(line, "type") != 0) {           // only type's text keeps its trailing spaces
        n = strlen(arg);
        while (n && arg[n - 1] == ' ') arg[--n] = 0;
    }

    p->cmd = P_ERR;
    if (word_is(line, "ping")) p->cmd = P_PING;
    else if (word_is(line, "cancel")) p->cmd = P_CANCEL;
    else if (word_is(line, "status")) p->cmd = P_STATUS;
    else if (word_is(line, "keys")) p->cmd = P_KEYS;
    else if (word_is(line, "raw")) p->cmd = P_RAW;
    else if (word_is(line, "restore")) p->cmd = P_RESTORE;
    else if (word_is(line, "runstop-restore")) p->cmd = P_RUNSTOP_RESTORE;
    else if (word_is(line, "type")) {
        // the text is everything after "type " as sent, spaces included
        if (!unescape(arg, &p->len)) { p->err = "bad escape"; return; }
        p->text = arg;
        p->cmd = P_TYPE;
    } else if (word_is(line, "press") || word_is(line, "hold") || word_is(line, "release")) {
        proto_cmd_t c = line[0] == 'p' ? P_PRESS : line[0] == 'h' ? P_HOLD : P_RELEASE;
        while (*arg == ' ') arg++;
        if (c == P_RELEASE && strcasecmp(arg, "all") == 0) { p->cmd = P_RELEASE_ALL; return; }
        if (keys(arg, p)) p->cmd = c;
        else p->cmd = P_ERR;
    } else if (word_is(line, "lock")) {
        char *save = NULL, *what = strtok_r(arg, " ", &save), *state = strtok_r(NULL, " ", &save);
        if (!what || !state || strtok_r(NULL, " ", &save)) { p->err = "usage: lock shift|caps|4080 on|off"; return; }
        if (strcasecmp(what, "shift") == 0) p->lock = PROTO_LOCK_SHIFT;
        else if (strcasecmp(what, "caps") == 0) p->lock = PROTO_LOCK_CAPS;
        else if (strcmp(what, "4080") == 0 || strcmp(what, "40/80") == 0) p->lock = PROTO_LOCK_4080;
        else { p->err = "no such lock"; return; }
        if (strcasecmp(state, "on") == 0) p->on = true;
        else if (strcasecmp(state, "off") != 0) { p->err = "on or off"; return; }
        p->cmd = P_LOCK;
    } else if (word_is(line, "case")) {
        while (*arg == ' ') arg++;
        if (strcasecmp(arg, "swap") == 0) p->on = true;
        else if (strcasecmp(arg, "normal") != 0) { p->err = "usage: case normal|swap"; return; }
        p->cmd = P_CASE;
    } else if (word_is(line, "token")) {
        while (*arg == ' ') arg++;
        if (strcasecmp(arg, "new") == 0) p->on = true;
        else if (*arg) { p->err = "usage: token, or token new"; return; }
        p->cmd = P_TOKEN;
    } else if (word_is(line, "wifi")) {
        int quotes = 0;
        for (const char *c = arg; *c; c++) quotes += *c == '"';
        if (quotes % 2) { p->err = "unclosed quote"; return; }
        p->cmd = P_WIFI;
        char *ssid = next_word(&arg), *pass = ssid ? next_word(&arg) : NULL;
        if (!ssid) return;                      // show
        if (strcasecmp(ssid, "off") == 0 && !pass) { p->ssid = ""; return; }
        if (!pass || next_word(&arg) || !*ssid || strlen(ssid) > 32 || strlen(pass) < 8 || strlen(pass) > 63) {
            p->cmd = P_ERR;
            p->err = "usage: wifi <ssid> <password> (8-63 characters), wifi off, or wifi";
            return;
        }
        p->ssid = ssid;
        p->pass = pass;
    } else if (word_is(line, "map")) {
        while (*arg == ' ') arg++;
        p->text = arg;
        p->len = strlen(arg);
        p->cmd = P_MAP;
    } else if (word_is(line, "update")) {
        while (*arg == ' ') arg++;
        p->text = arg;
        p->len = strlen(arg);
        p->cmd = P_UPDATE;
    } else if (word_is(line, "speed")) {
        char *end;
        long h = strtol(arg, &end, 10), g = strtol(end, &end, 10);
        while (*end == ' ') end++;
        if (*end || h < 20 || h > 500 || g < 10 || g > 500) { p->err = "usage: speed <hold 20-500> <gap 10-500>"; return; }
        p->hold_ms = (int)h;
        p->gap_ms = (int)g;
        p->cmd = P_SPEED;
    } else {
        p->err = "unknown command";
    }
}
