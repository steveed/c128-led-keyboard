#include "hidmap.h"
#include <stdio.h>
#include <string.h>
#include "keymap.h"
#include "proto.h"
#include "typist.h"

// the US layout: what each usage types, unshifted and shifted (0x04 A ... 0x38 /)
static const char US[][2] = {
    [0x04] = {'a', 'A'}, {'b', 'B'}, {'c', 'C'}, {'d', 'D'}, {'e', 'E'}, {'f', 'F'}, {'g', 'G'},
    {'h', 'H'}, {'i', 'I'}, {'j', 'J'}, {'k', 'K'}, {'l', 'L'}, {'m', 'M'}, {'n', 'N'}, {'o', 'O'},
    {'p', 'P'}, {'q', 'Q'}, {'r', 'R'}, {'s', 'S'}, {'t', 'T'}, {'u', 'U'}, {'v', 'V'}, {'w', 'W'},
    {'x', 'X'}, {'y', 'Y'}, {'z', 'Z'},
    [0x1E] = {'1', '!'}, {'2', '@'}, {'3', '#'}, {'4', '$'}, {'5', '%'}, {'6', '^'}, {'7', '&'},
    {'8', '*'}, {'9', '('}, {'0', ')'},
    [0x2D] = {'-', '_'}, {'=', '+'}, {'[', '{'}, {']', '}'}, {'\\', '|'}, {'\\', '|'}, {';', ':'},
    {'\'', '"'}, {'`', '~'}, {',', '<'}, {'.', '>'}, {'/', '?'},
};
#define US_N (sizeof US / sizeof US[0])

static uint8_t key(const char *name)
{
    uint8_t r, c;
    return typist_key(name, &r, &c) ? HOST(r, c) : HOST_NONE;
}

static void set(hm_map_t *m, int usage, const char *name, uint8_t mods_unshifted, uint8_t mods_shifted)
{
    m->e[usage][0] = (hm_entry_t){key(name), mods_unshifted};
    m->e[usage][1] = (hm_entry_t){key(name), mods_shifted};
}
// a key that passes SHIFT
static void pass(hm_map_t *m, int usage, const char *name) { set(m, usage, name, 0, 0); }
static void special(hm_map_t *m, int usage, uint8_t what)
{
    m->e[usage][0] = m->e[usage][1] = (hm_entry_t){what, 0};
}

// a character through the typist's map: its key and modifiers, or false if it has none
static bool typed(char ch, hm_entry_t *out)
{
    typist_t t;
    typist_init(&t);
    ty_event_t ev[TY_MAX_EVENTS];
    int n = typist_feed(&t, (uint8_t)ch, ev);
    if (n != 1 || ev[0].kind != TY_STROKE) return false;
    out->key = HOST(ev[0].row, ev[0].col);
    out->mods = ev[0].mods & (HM_SHIFT | HM_CTRL | HM_CBM);
    if (!(out->mods & HM_SHIFT)) out->mods |= HM_NOSHIFT;
    return true;
}

static void characters(hm_map_t *m)
{
    for (unsigned u = 0; u < US_N; u++) {
        if (!US[u][0]) continue;
        hm_entry_t lo, hi;
        bool has_lo = typed(US[u][0], &lo), has_hi = typed(US[u][1], &hi);
        if (has_lo && has_hi && lo.key == hi.key && lo.mods == HM_NOSHIFT && hi.mods == HM_SHIFT) {
            // a C128 key that has both: a, A; 1, !; , < ...  SHIFT passes, so C= and CTRL chords work
            m->e[u][0] = m->e[u][1] = (hm_entry_t){lo.key, 0};
            continue;
        }
        m->e[u][0] = has_lo ? lo : (hm_entry_t){HOST_NONE, 0};
        if (has_hi) m->e[u][1] = hi;
        // no C128 character for the shifted one (| for \): the key with SHIFT, a graphic
        else if (has_lo && lo.mods == HM_NOSHIFT) m->e[u][1] = (hm_entry_t){lo.key, HM_SHIFT};
        else m->e[u][1] = (hm_entry_t){HOST_NONE, 0};
    }
}

// the keys that aren't characters, the same in both maps
static void others(hm_map_t *m)
{
    pass(m, 0x28, "Return");
    pass(m, 0x29, "Run/Stop");
    pass(m, 0x2A, "Inst/Del");
    pass(m, 0x2B, "Tab");
    pass(m, 0x2C, "Space");
    pass(m, 0x35, "LeftArrow");                     // ` and ~
    special(m, 0x39, HOST_LOCK_CAPS);
    static const char *const F[] = {"F1", "F3", "F5", "F7"};
    for (int i = 0; i < 8; i++) set(m, 0x3A + i, F[i / 2], i & 1 ? HM_SHIFT : HM_NOSHIFT, i & 1 ? HM_SHIFT : HM_NOSHIFT);
    pass(m, 0x42, "Esc");                           // F9
    pass(m, 0x43, "Help");                          // F10
    special(m, 0x44, HM_RUNSTOP_RESTORE);           // F11
    special(m, 0x45, HM_RESTORE);                   // F12
    special(m, 0x46, HOST_LOCK_4080);               // Print Screen
    pass(m, 0x47, "NoScroll");                      // Scroll Lock
    special(m, 0x48, HM_MAP_TOGGLE);                // Pause
    set(m, 0x49, "Inst/Del", HM_SHIFT, HM_SHIFT);   // Insert
    set(m, 0x4A, "Clr/Home", HM_NOSHIFT, HM_SHIFT); // Home (SHIFT: clear)
    pass(m, 0x4C, "Inst/Del");                      // Delete
    set(m, 0x4D, "Clr/Home", HM_SHIFT, HM_SHIFT);   // End: clear
    pass(m, 0x4E, "LineFeed");                      // Page Down
    pass(m, 0x4F, "Crsr-Right");
    pass(m, 0x50, "Crsr-Left");
    pass(m, 0x51, "Crsr-Down");
    pass(m, 0x52, "Crsr-Up");
    // keypad: / and * are the main keys'; the rest the C128's keypad
    hm_entry_t e;
    if (typed('/', &e)) m->e[0x54][0] = m->e[0x54][1] = e;
    if (typed('*', &e)) m->e[0x55][0] = m->e[0x55][1] = e;
    pass(m, 0x56, "Num-");
    pass(m, 0x57, "Num+");
    pass(m, 0x58, "NumEnter");
    static const char *const NUM[] = {"Num1", "Num2", "Num3", "Num4", "Num5", "Num6", "Num7", "Num8", "Num9", "Num0"};
    for (int i = 0; i < 10; i++) pass(m, 0x59 + i, NUM[i]);
    pass(m, 0x63, "Num.");
    // modifiers: left and right Ctrl, SHIFT, Alt, GUI
    static const char *const MODS[] = {"Ctrl", "R-Shift", "Alt", "C="};
    for (int i = 0; i < 8; i++) pass(m, 0xE0 + i, MODS[i % 4]);
}

static void positional(hm_map_t *m)
{
    pass(m, 0x2D, "+");
    pass(m, 0x2E, "-");
    pass(m, 0x2F, "@");
    pass(m, 0x30, "*");
    pass(m, 0x31, "UpArrow");
    pass(m, 0x32, "UpArrow");
    pass(m, 0x33, ":");
    pass(m, 0x34, ";");
    pass(m, 0x4C, "\xc2\xa3");                      // Delete: pound
    pass(m, 0x4B, "=");                             // Page Up
    // digits pass SHIFT too: SHIFT+2 is the C128's "
    static const char *const D[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"};
    for (int i = 0; i < 10; i++) pass(m, 0x1E + i, D[i]);
}

void hidmap_default(hm_map_t *m, hm_layout_t which)
{
    for (int u = 0; u < 256; u++) m->e[u][0] = m->e[u][1] = (hm_entry_t){HOST_NONE, 0};
    characters(m);
    others(m);
    if (which == HM_POSITIONAL) positional(m);
}

const char *hidmap_layout_name(hm_layout_t which)
{
    return which == HM_POSITIONAL ? "positional" : "symbolic";
}

void hidmap_init(hidmap_t *h, const hm_map_t *map)
{
    memset(h, 0, sizeof *h);
    h->map = map;
}

static void close_key(uint16_t m[8], uint8_t k)
{
    if (k < 0x80 && (k >> 4) < 8 && (k & 15) < HOST_COLS) m[k >> 4] |= 1u << (k & 15);
}
static void open_key(uint16_t m[8], uint8_t k)
{
    if (k < 0x80 && (k >> 4) < 8 && (k & 15) < HOST_COLS) m[k >> 4] &= ~(1u << (k & 15));
}

static void entry_keys(uint16_t m[8], hm_entry_t e)
{
    close_key(m, e.key);
    if (e.mods & HM_CTRL) close_key(m, key("Ctrl"));
    if (e.mods & HM_CBM) close_key(m, key("C="));
}

void hidmap_matrix(const hidmap_t *h, uint16_t m[8])
{
    memset(m, 0, 8 * sizeof m[0]);
    for (int i = 0; i < 8; i++)
        if (h->modifiers & (1 << i)) entry_keys(m, h->map->e[0xE0 + i][0]);
    for (int i = 0; i < h->n; i++) entry_keys(m, h->entry[i]);
    // SHIFT is the newest key's to decide, when it says
    if (h->n) {
        uint8_t mods = h->entry[h->n - 1].mods;
        if (mods & HM_SHIFT) close_key(m, key("R-Shift"));
        else if (mods & HM_NOSHIFT) { open_key(m, key("R-Shift")); open_key(m, key("L-Shift")); }
    }
}

static bool in(const uint8_t *keys, uint8_t u)
{
    for (int i = 0; i < HM_MAX_HELD; i++)
        if (keys[i] == u) return true;
    return false;
}

static int act(hm_entry_t e, hm_action_t *a, int n)
{
    if (n == HM_MAX_ACTIONS) return n;
    switch (e.key) {
    case HOST_LOCK_SHIFT: case HOST_LOCK_CAPS: case HOST_LOCK_4080:
        a[n++] = (hm_action_t){HM_ACT_LOCK, e.key};
        break;
    case HM_RESTORE: a[n++] = (hm_action_t){HM_ACT_RESTORE, 0}; break;
    case HM_RUNSTOP_RESTORE: a[n++] = (hm_action_t){HM_ACT_RUNSTOP_RESTORE, 0}; break;
    case HM_MAP_TOGGLE: a[n++] = (hm_action_t){HM_ACT_MAP_TOGGLE, 0}; break;
    default: break;
    }
    return n;
}

int hidmap_report(hidmap_t *h, const uint8_t *report, int len, uint16_t matrix[8], hm_action_t *actions)
{
    if (len < 8) return -1;
    const uint8_t *keys = report + 2;
    if (keys[0] >= 0x01 && keys[0] <= 0x03) return -1;   // rollover / error: keep what we had
    int na = 0;

    // keys let go, oldest first so the order holds
    int k = 0;
    for (int i = 0; i < h->n; i++) {
        if (!in(keys, h->usage[i])) continue;
        h->usage[k] = h->usage[i];
        h->entry[k++] = h->entry[i];
    }
    h->n = k;

    // modifiers down
    uint8_t down = report[0] & ~h->modifiers;
    for (int i = 0; i < 8; i++)
        if (down & (1 << i)) {
            na = act(h->map->e[0xE0 + i][0], actions, na);
            h->last = 0xE0 + i;
        }
    h->modifiers = report[0];

    // keys down: the entry for the SHIFT state now
    bool shifted = report[0] & 0x22;
    for (int i = 0; i < HM_MAX_HELD; i++) {
        uint8_t u = keys[i];
        if (u < 0x04) continue;
        bool held = false;
        for (int j = 0; j < h->n; j++)
            if (h->usage[j] == u) held = true;
        if (held || h->n == HM_MAX_HELD) continue;
        hm_entry_t e = h->map->e[u][shifted];
        h->usage[h->n] = u;
        h->entry[h->n++] = e;
        h->last = u;
        na = act(e, actions, na);
    }
    hidmap_matrix(h, matrix);
    return na;
}

/* ---------------------------------------------------------------- names and editing */

static const char *const NAMES[256] = {
    [0x04] = "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q",
    "r", "s", "t", "u", "v", "w", "x", "y", "z",
    [0x1E] = "1", "2", "3", "4", "5", "6", "7", "8", "9", "0",
    [0x28] = "enter", "esc", "backspace", "tab", "space", "minus", "equal", "lbracket", "rbracket",
    "backslash", "nonushash", "semicolon", "quote", "grave", "comma", "period", "slash", "capslock",
    [0x3A] = "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "f11", "f12",
    [0x46] = "printscreen", "scrolllock", "pause", "insert", "home", "pageup", "delete", "end",
    "pagedown", "right", "left", "down", "up", "numlock", "kpslash", "kpstar", "kpminus", "kpplus",
    "kpenter", "kp1", "kp2", "kp3", "kp4", "kp5", "kp6", "kp7", "kp8", "kp9", "kp0", "kpdot",
    "nonusbackslash", "menu",
    [0xE0] = "lctrl", "lshift", "lalt", "lgui", "rctrl", "rshift", "ralt", "rgui",
};

const char *hidmap_usage_name(uint8_t usage) { return NAMES[usage]; }

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

// lower case, without spaces and - / _ (a one-character name kept as it is), as proto.c folds
static void fold(const char *in, char *out, size_t n)
{
    size_t j = 0;
    if (in[0] && !in[1]) out[j++] = (char)lower((unsigned char)in[0]);
    else
        for (; *in && j < n - 1; in++)
            if (!strchr(" -/_", *in)) out[j++] = (char)lower((unsigned char)*in);
    out[j] = 0;
}

int hidmap_usage(const char *name)
{
    char f[24];
    fold(name, f, sizeof f);
    if (f[0] == '0' && f[1] == 'x' && f[2]) {
        int v = 0;
        for (const char *c = f + 2; *c; c++) {
            int d = *c >= '0' && *c <= '9' ? *c - '0' : *c >= 'a' && *c <= 'f' ? *c - 'a' + 10 : -1;
            if (d < 0 || v > 0x0F) return -1;
            v = v * 16 + d;
        }
        return v;
    }
    for (int u = 0; u < 256; u++)
        if (NAMES[u] && strcmp(NAMES[u], f) == 0) return u;
    return -1;
}

static const struct { uint8_t key; const char *name; } SPECIALS[] = {
    {HOST_NONE, "none"}, {HM_RESTORE, "restore"}, {HM_RUNSTOP_RESTORE, "runstop-restore"},
    {HM_MAP_TOGGLE, "map-toggle"}, {HOST_LOCK_SHIFT, "shift-lock"}, {HOST_LOCK_CAPS, "caps-lock"},
    {HOST_LOCK_4080, "40/80"},
};
#define N_SPECIALS (sizeof SPECIALS / sizeof SPECIALS[0])

// a C128 key's name that the protocol reads back: its legend, folded; + is "plus"
static void key_name(uint8_t k, char *buf, size_t n)
{
    for (unsigned i = 0; i < N_SPECIALS; i++)
        if (SPECIALS[i].key == k) { snprintf(buf, n, "%s", SPECIALS[i].name); return; }
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++)
            if (KEY_NAMES[r][c] && KEY_HOST[r][c] == k) {
                fold(KEY_NAMES[r][c], buf, n);
                char *plus = strchr(buf, '+');        // + joins an entry's parts: "+" and "Num+" spell it out
                if (plus && (size_t)(plus - buf) + 5 <= n) strcpy(plus, "plus");
                return;
            }
    snprintf(buf, n, "0x%02x", k);
}

void hidmap_format(hm_entry_t e, char *buf, size_t n)
{
    char k[24];
    key_name(e.key, k, sizeof k);
    snprintf(buf, n, "%s%s%s%s%s", e.mods & HM_SHIFT ? "shift+" : "", e.mods & HM_NOSHIFT ? "noshift+" : "",
             e.mods & HM_CTRL ? "ctrl+" : "", e.mods & HM_CBM ? "cbm+" : "", k);
}

bool hidmap_parse(const char *s, hm_entry_t *e)
{
    char buf[64];
    snprintf(buf, sizeof buf, "%s", s);
    // split on +, but a + standing alone (or last, as in "shift++") is the + key
    char *part[6];
    int np = 0;
    for (char *p = buf; *p && np < 6;) {
        char *q = strchr(p, '+');
        if (q == p) { part[np++] = "plus"; p++; if (*p == '+') p++; continue; }
        if (q) *q = 0;
        part[np++] = p;
        if (!q) break;
        p = q + 1;
    }
    if (!np) return false;
    uint8_t mods = 0;
    const char *key = NULL;
    for (int i = 0; i < np; i++) {
        char f[24];
        fold(part[i], f, sizeof f);
        // the last part is the key, so "shift" alone is the right SHIFT key and "shift+c=" is C=
        bool mod = i < np - 1;
        if (mod && strcmp(f, "shift") == 0) mods |= HM_SHIFT;
        else if (mod && strcmp(f, "noshift") == 0) mods |= HM_NOSHIFT;
        else if (mod && (strcmp(f, "ctrl") == 0 || strcmp(f, "control") == 0)) mods |= HM_CTRL;
        else if (mod && (strcmp(f, "cbm") == 0 || strcmp(f, "commodore") == 0 || strcmp(f, "c=") == 0)) mods |= HM_CBM;
        else if (key) return false;                  // two keys
        else key = part[i];
    }
    if (!key || (mods & HM_SHIFT && mods & HM_NOSHIFT)) return false;
    char f[24];
    fold(key, f, sizeof f);
    for (unsigned i = 0; i < N_SPECIALS; i++) {
        char g[24];
        fold(SPECIALS[i].name, g, sizeof g);
        if (strcmp(f, g) == 0) {
            if (mods) return false;                  // modifiers only go with a key
            *e = (hm_entry_t){SPECIALS[i].key, 0};
            return true;
        }
    }
    uint8_t r, c;
    size_t fl = strlen(f);
    if (!proto_key(key, &r, &c)) {
        if (fl <= 4 || strcmp(f + fl - 4, "plus") != 0) return false;
        strcpy(f + fl - 4, "+");                     // numplus: Num+
        if (!proto_key(f, &r, &c)) return false;
    }
    *e = (hm_entry_t){HOST(r, c), mods};
    return true;
}

static bool same(hm_entry_t a, hm_entry_t b) { return a.key == b.key && a.mods == b.mods; }
static bool is_modifier(int u) { return u >= 0xE0 && u <= 0xE7; }

static void describe(const hm_map_t *m, const hm_map_t *def, int u, char *reply, size_t n)
{
    char a[40], b[40];
    hidmap_format(m->e[u][0], a, sizeof a);
    hidmap_format(m->e[u][1], b, sizeof b);
    bool changed = !same(m->e[u][0], def->e[u][0]) || (!is_modifier(u) && !same(m->e[u][1], def->e[u][1]));
    if (is_modifier(u)) snprintf(reply, n, "ok %s %s%s", NAMES[u], a, changed ? " changed" : "");
    else snprintf(reply, n, "ok %s %s %s%s", NAMES[u] ? NAMES[u] : "?", a, b, changed ? " changed" : "");
}

static char *word(char **s)
{
    while (**s == ' ') (*s)++;
    if (!**s) return NULL;
    char *w = *s;
    while (**s && **s != ' ') (*s)++;
    if (**s) *(*s)++ = 0;
    return w;
}

bool hidmap_edit(hm_map_t *m, const hm_map_t *def, char *args, char *reply, size_t n)
{
    char *k = word(&args), *a = word(&args), *b = word(&args);
    if (!k) { snprintf(reply, n, "err no key given"); return false; }
    int u = hidmap_usage(k);
    if (u < 0) { snprintf(reply, n, "err no such PC key (map pckeys lists them)"); return false; }
    if (word(&args)) { snprintf(reply, n, "err usage: map <pckey> [<entry> [<shifted entry>]] | default"); return false; }
    if (!a) { describe(m, def, u, reply, n); return false; }
    hm_entry_t e0, e1;
    char f[24];
    fold(a, f, sizeof f);
    if (strcmp(f, "default") == 0 && !b) {
        e0 = def->e[u][0];
        e1 = def->e[u][1];
    } else {
        if (!hidmap_parse(a, &e0) || (b && !hidmap_parse(b, &e1))) {
            snprintf(reply, n, "err not an entry: a C128 key with shift+, noshift+, ctrl+, cbm+ before it, or none, restore, runstop-restore, map-toggle, shift-lock, caps-lock, 40/80");
            return false;
        }
        if (!b) e1 = e0;
        if (b && is_modifier(u)) { snprintf(reply, n, "err a modifier key has one entry"); return false; }
    }
    bool changed = !same(m->e[u][0], e0) || !same(m->e[u][1], e1);
    m->e[u][0] = e0;
    m->e[u][1] = e1;
    describe(m, def, u, reply, n);
    return changed;
}

int hidmap_changes(const hm_map_t *m, const hm_map_t *def, char *list, size_t n)
{
    int count = 0;
    size_t len = 0;
    if (list && n) list[0] = 0;
    for (int u = 0; u < 256; u++) {
        bool diff = !same(m->e[u][0], def->e[u][0]) || (!is_modifier(u) && !same(m->e[u][1], def->e[u][1]));
        if (!diff) continue;
        count++;
        if (!list) continue;
        char a[40], b[40], item[100];
        hidmap_format(m->e[u][0], a, sizeof a);
        hidmap_format(m->e[u][1], b, sizeof b);
        int il = NAMES[u] ? snprintf(item, sizeof item, "%s%s=%s,%s", len ? " " : "", NAMES[u], a, b)
                          : snprintf(item, sizeof item, "%s0x%02x=%s,%s", len ? " " : "", u, a, b);
        if (len + (size_t)il < n) { memcpy(list + len, item, (size_t)il + 1); len += (size_t)il; }
    }
    return count;
}
