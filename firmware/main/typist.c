#include "typist.h"
#include <string.h>
#include "keymap.h"

#define ESC 0x1B

bool typist_key(const char *name, uint8_t *row, uint8_t *col)
{
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            const char *n = KEY_NAMES[r][c];
            uint8_t h = KEY_HOST[r][c];
            if (n && h < HOST_LOCK_SHIFT && strcmp(n, name) == 0) {
                *row = h >> 4;
                *col = h & 0x0F;
                return true;
            }
        }
    return false;
}

// printable ASCII that is a key of its own, or that key with SHIFT
static const struct { char ch; const char *key; uint8_t mods; } SYMBOLS[] = {
    {' ', "Space", 0},
    {'!', "1", TY_MOD_SHIFT}, {'"', "2", TY_MOD_SHIFT}, {'#', "3", TY_MOD_SHIFT},
    {'$', "4", TY_MOD_SHIFT}, {'%', "5", TY_MOD_SHIFT}, {'&', "6", TY_MOD_SHIFT},
    {'\'', "7", TY_MOD_SHIFT}, {'(', "8", TY_MOD_SHIFT}, {')', "9", TY_MOD_SHIFT},
    {'[', ":", TY_MOD_SHIFT}, {']', ";", TY_MOD_SHIFT},
    {'<', ",", TY_MOD_SHIFT}, {'>', ".", TY_MOD_SHIFT}, {'?', "/", TY_MOD_SHIFT},
    {'+', "+", 0}, {'-', "-", 0}, {'*', "*", 0}, {'@', "@", 0}, {'=', "=", 0},
    {':', ":", 0}, {';', ";", 0}, {',', ",", 0}, {'.', ".", 0}, {'/', "/", 0},
    {'^', "UpArrow", 0}, {'_', "LeftArrow", 0}, {'\\', "£", 0},
};

// escape sequences after ESC, VT100 and xterm forms (screen sends "[A", application mode "OA")
static const struct { const char *seq; const char *key; uint8_t mods; } ESCAPES[] = {
    {"[A", "Crsr-Up", 0}, {"[B", "Crsr-Down", 0}, {"[C", "Crsr-Right", 0}, {"[D", "Crsr-Left", 0},
    {"OA", "Crsr-Up", 0}, {"OB", "Crsr-Down", 0}, {"OC", "Crsr-Right", 0}, {"OD", "Crsr-Left", 0},
    {"[H", "Clr/Home", 0}, {"OH", "Clr/Home", 0}, {"[1~", "Clr/Home", 0},
    {"[F", "Clr/Home", TY_MOD_SHIFT}, {"OF", "Clr/Home", TY_MOD_SHIFT}, {"[4~", "Clr/Home", TY_MOD_SHIFT},
    {"[2~", "Inst/Del", TY_MOD_SHIFT}, {"[3~", "Inst/Del", 0},
    {"OP", "F1", 0}, {"OQ", "F1", TY_MOD_SHIFT}, {"OR", "F3", 0}, {"OS", "F3", TY_MOD_SHIFT},
    {"[15~", "F5", 0}, {"[17~", "F5", TY_MOD_SHIFT}, {"[18~", "F7", 0}, {"[19~", "F7", TY_MOD_SHIFT},
};

// two-byte UTF-8 characters with a C128 key
static const struct { uint8_t b0, b1; const char *key; uint8_t mods; } UTF8[] = {
    {0xC2, 0xA3, "£", 0},                      // £
    {0xCF, 0x80, "UpArrow", TY_MOD_SHIFT},     // π
};

static int stroke(ty_event_t *e, const char *key, uint8_t mods)
{
    e->kind = TY_STROKE;
    e->mods = mods;
    e->byte = 0;
    if (!typist_key(key, &e->row, &e->col))   // keymap.h lacks the key: a table bug, tested
        e->kind = TY_UNMAPPED;
    return 1;
}

static int unmapped(ty_event_t *e, uint8_t b)
{
    e->kind = TY_UNMAPPED;
    e->row = e->col = e->mods = 0;
    e->byte = b;
    return 1;
}

void typist_init(typist_t *t) { memset(t, 0, sizeof *t); }

// one byte outside any sequence
static int plain(typist_t *t, uint8_t b, ty_event_t *e)
{
    bool after_cr = t->after_cr;
    t->after_cr = (b == '\r');
    if (b == '\n' && after_cr) return 0;       // \r\n is one Return
    if (b == '\r' || b == '\n') return stroke(e, "Return", 0);
    if (b == 0x08 || b == 0x7F) return stroke(e, "Inst/Del", 0);
    if (b == '\t') return stroke(e, "Tab", 0);
    if (b == 0x03) return stroke(e, "Run/Stop", 0);
    if (b == TY_COMMAND_KEY) { t->command = true; return 0; }
    if (b == ESC || b == 0xC2 || b == 0xCF) {  // start of an escape or UTF-8 sequence
        t->seq[0] = b;
        t->n = 1;
        return 0;
    }
    if (b >= 0x01 && b <= 0x1A) {              // other ctrl-letters
        char name[2] = {(char)('A' + b - 1), 0};
        return stroke(e, name, TY_MOD_CTRL);
    }
    if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z')) {
        bool upper = b <= 'Z';
        char name[2] = {(char)(upper ? b : b - 'a' + 'A'), 0};
        return stroke(e, name, upper != t->swap_case ? TY_MOD_SHIFT : 0);
    }
    if (b >= '0' && b <= '9') {
        char name[2] = {(char)b, 0};
        return stroke(e, name, 0);
    }
    for (unsigned i = 0; i < sizeof SYMBOLS / sizeof SYMBOLS[0]; i++)
        if (SYMBOLS[i].ch == (char)b) return stroke(e, SYMBOLS[i].key, SYMBOLS[i].mods);
    return unmapped(e, b);
}

int typist_feed(typist_t *t, uint8_t b, ty_event_t *out)
{
    if (t->command) {
        t->command = false;
        t->after_cr = false;
        out[0] = (ty_event_t){.kind = TY_COMMAND, .byte = b};
        return 1;
    }
    if (t->n == 0) return plain(t, b, out);

    if (t->seq[0] != ESC) {                    // UTF-8: the second byte decides
        uint8_t b0 = t->seq[0];
        t->n = 0;
        for (unsigned i = 0; i < sizeof UTF8 / sizeof UTF8[0]; i++)
            if (UTF8[i].b0 == b0 && UTF8[i].b1 == b) return stroke(out, UTF8[i].key, UTF8[i].mods);
        int k = unmapped(out, b0);             // not one we know; an ASCII byte after it still types
        return b < 0x80 ? k + plain(t, b, out + k) : k;
    }

    if (t->n == 1) {                           // ESC then: '[' or 'O' starts a sequence
        if (b == '[' || b == 'O') {
            t->seq[t->n++] = b;
            return 0;
        }
        t->n = 0;                              // anything else: ESC was the ESC key
        int k = stroke(out, "Esc", 0);
        return k + plain(t, b, out + k);
    }

    t->seq[t->n++] = b;
    bool final = (b >= 0x40 && b <= 0x7E);     // a sequence ends on a letter or ~
    if (!final && t->n < (int)sizeof t->seq - 1) return 0;
    t->seq[t->n] = 0;
    t->n = 0;
    for (unsigned i = 0; i < sizeof ESCAPES / sizeof ESCAPES[0]; i++)
        if (strcmp((const char *)t->seq + 1, ESCAPES[i].seq) == 0)
            return stroke(out, ESCAPES[i].key, ESCAPES[i].mods);
    return unmapped(out, ESC);
}

int typist_idle(typist_t *t, ty_event_t *out)
{
    if (t->n == 0) return 0;
    uint8_t b0 = t->seq[0];
    int had = t->n;
    t->n = 0;
    if (b0 == ESC && had == 1) return stroke(out, "Esc", 0);
    return unmapped(out, b0);                  // a sequence that never finished
}
