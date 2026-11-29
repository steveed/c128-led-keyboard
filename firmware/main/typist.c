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

// escape sequences after ESC, VT100 and xterm forms (screen sends "[A", application mode "OA").
// The arrows are the C64's two cursor keys, with SHIFT for up and left: the C128's own four
// arrow keys are on the extra K lines, which C64 mode and cartridge menus (the Ultimate's)
// never scan, while these work everywhere.
static const struct { const char *seq; const char *key; uint8_t mods; } ESCAPES[] = {
    {"[A", "Crsr Vert", TY_MOD_SHIFT}, {"[B", "Crsr Vert", 0}, {"[C", "Crsr Horiz", 0},
    {"[D", "Crsr Horiz", TY_MOD_SHIFT}, {"OA", "Crsr Vert", TY_MOD_SHIFT}, {"OB", "Crsr Vert", 0},
    {"OC", "Crsr Horiz", 0}, {"OD", "Crsr Horiz", TY_MOD_SHIFT},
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
    e->count = 1;
    e->byte = 0;
    if (!typist_key(key, &e->row, &e->col))   // keymap.h lacks the key: a table bug, tested
        e->kind = TY_UNMAPPED;
    return 1;
}

static int unmapped(ty_event_t *e, uint8_t b)
{
    e->kind = TY_UNMAPPED;
    e->row = e->col = e->mods = 0;
    e->count = 1;
    e->byte = b;
    return 1;
}

void typist_init(typist_t *t) { memset(t, 0, sizeof *t); }

// ---- {tokens} -------------------------------------------------------------------------------

static const struct { const char *name, *key; uint8_t mods; } TOKENS[] = {
    {"clr", "Clr/Home", TY_MOD_SHIFT}, {"clear", "Clr/Home", TY_MOD_SHIFT},
    {"sc", "Clr/Home", TY_MOD_SHIFT}, {"home", "Clr/Home", 0}, {"hom", "Clr/Home", 0},
    {"up", "Crsr Vert", TY_MOD_SHIFT}, {"down", "Crsr Vert", 0}, {"dn", "Crsr Vert", 0},
    {"left", "Crsr Horiz", TY_MOD_SHIFT}, {"lft", "Crsr Horiz", TY_MOD_SHIFT}, {"right", "Crsr Horiz", 0},
    {"rght", "Crsr Horiz", 0}, {"rt", "Crsr Horiz", 0},
    {"inst", "Inst/Del", TY_MOD_SHIFT}, {"insert", "Inst/Del", TY_MOD_SHIFT},
    {"del", "Inst/Del", 0}, {"delete", "Inst/Del", 0},
    {"rvson", "9", TY_MOD_CTRL}, {"rvs", "9", TY_MOD_CTRL}, {"rvon", "9", TY_MOD_CTRL},
    {"reverseon", "9", TY_MOD_CTRL}, {"rvsoff", "0", TY_MOD_CTRL}, {"rvof", "0", TY_MOD_CTRL},
    {"rvoff", "0", TY_MOD_CTRL}, {"off", "0", TY_MOD_CTRL}, {"reverseoff", "0", TY_MOD_CTRL},
    {"blk", "1", TY_MOD_CTRL}, {"black", "1", TY_MOD_CTRL}, {"wht", "2", TY_MOD_CTRL},
    {"white", "2", TY_MOD_CTRL}, {"red", "3", TY_MOD_CTRL}, {"cyn", "4", TY_MOD_CTRL},
    {"cyan", "4", TY_MOD_CTRL}, {"pur", "5", TY_MOD_CTRL}, {"purple", "5", TY_MOD_CTRL},
    {"grn", "6", TY_MOD_CTRL}, {"green", "6", TY_MOD_CTRL}, {"blu", "7", TY_MOD_CTRL},
    {"blue", "7", TY_MOD_CTRL}, {"yel", "8", TY_MOD_CTRL}, {"yellow", "8", TY_MOD_CTRL},
    {"orng", "1", TY_MOD_CBM}, {"orange", "1", TY_MOD_CBM}, {"org", "1", TY_MOD_CBM},
    {"brn", "2", TY_MOD_CBM}, {"brown", "2", TY_MOD_CBM}, {"lred", "3", TY_MOD_CBM},
    {"lightred", "3", TY_MOD_CBM}, {"pink", "3", TY_MOD_CBM}, {"gry1", "4", TY_MOD_CBM},
    {"grey1", "4", TY_MOD_CBM}, {"gray1", "4", TY_MOD_CBM}, {"dkgray", "4", TY_MOD_CBM},
    {"darkgray", "4", TY_MOD_CBM}, {"darkgrey", "4", TY_MOD_CBM}, {"gry2", "5", TY_MOD_CBM},
    {"grey2", "5", TY_MOD_CBM}, {"gray2", "5", TY_MOD_CBM}, {"gray", "5", TY_MOD_CBM},
    {"grey", "5", TY_MOD_CBM}, {"lgrn", "6", TY_MOD_CBM}, {"lightgreen", "6", TY_MOD_CBM},
    {"lblu", "7", TY_MOD_CBM}, {"lightblue", "7", TY_MOD_CBM}, {"gry3", "8", TY_MOD_CBM},
    {"grey3", "8", TY_MOD_CBM}, {"gray3", "8", TY_MOD_CBM}, {"ltgray", "8", TY_MOD_CBM},
    {"lightgray", "8", TY_MOD_CBM}, {"lightgrey", "8", TY_MOD_CBM},
    {"space", "Space", 0}, {"spc", "Space", 0}, {"pi", "UpArrow", TY_MOD_SHIFT},
    {"pound", "£", 0}, {"esc", "Esc", 0}, {"bell", "G", TY_MOD_CTRL},
    {"return", "Return", 0}, {"ret", "Return", 0},
};

// the key a {CBM-x} or {SHIFT-x} names: one character as typed (letters either case), or a
// key word (space, pound, uparrow, leftarrow, or any keymap legend without its spaces)
static bool token_key(const char *rest, uint8_t *row, uint8_t *col)
{
    static const struct { const char *word, *key; } WORDS[] = {
        {"space", "Space"}, {"spc", "Space"}, {"pound", "£"}, {"uparrow", "UpArrow"},
        {"^", "UpArrow"}, {"leftarrow", "LeftArrow"}, {"_", "LeftArrow"},
    };
    if (rest[0] && !rest[1]) {
        char name[2] = {(char)(rest[0] >= 'a' && rest[0] <= 'z' ? rest[0] - 32 : rest[0]), 0};
        if (typist_key(name, row, col)) return true;
    }
    for (unsigned i = 0; i < sizeof WORDS / sizeof WORDS[0]; i++)
        if (strcmp(rest, WORDS[i].word) == 0) return typist_key(WORDS[i].key, row, col);
    return typist_key(rest, row, col);         // "£" and the like, as the legend has it
}

static int token(const char *raw, ty_event_t *e)
{
    // fold: lower case, no spaces; keep - so "cbm-a" and "shift--" read right
    char s[sizeof ((typist_t *)0)->tok];
    int n = 0;
    for (const char *c = raw; *c && n < (int)sizeof s - 1; c++)
        if (*c != ' ') s[n++] = (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
    s[n] = 0;

    int count = 0;
    const char *name = s;
    while (*name >= '0' && *name <= '9') count = count * 10 + (*name++ - '0');
    if (count == 0) count = 1;
    if (count > 255) count = 255;

    static const struct { const char *prefix; uint8_t mods; } GRAPHIC[] = {
        {"commodore", TY_MOD_CBM}, {"cbm", TY_MOD_CBM}, {"c=", TY_MOD_CBM},
        {"shift", TY_MOD_SHIFT}, {"shft", TY_MOD_SHIFT},
    };
    for (unsigned i = 0; i < sizeof GRAPHIC / sizeof GRAPHIC[0]; i++) {
        size_t pl = strlen(GRAPHIC[i].prefix);
        if (strncmp(name, GRAPHIC[i].prefix, pl) != 0) continue;
        const char *rest = name + pl;
        if (*rest == '-' && rest[1]) rest++;   // "cbm-a"; "shift--" keeps the second -
        if (!*rest) break;
        e->kind = TY_STROKE;
        e->mods = GRAPHIC[i].mods;
        e->count = (uint8_t)count;
        e->byte = 0;
        if (!token_key(rest, &e->row, &e->col)) break;
        return 1;
    }

    // plain names ignore - as well; a plural ("spaces", "downs") is the name
    char plain[sizeof s];
    int m = 0;
    for (const char *c = name; *c; c++)
        if (*c != '-') plain[m++] = *c;
    plain[m] = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (unsigned i = 0; i < sizeof TOKENS / sizeof TOKENS[0]; i++)
            if (strcmp(plain, TOKENS[i].name) == 0) {
                stroke(e, TOKENS[i].key, TOKENS[i].mods);
                e->count = (uint8_t)count;
                return 1;
            }
        if (m > 1 && plain[m - 1] == 's') plain[--m] = 0;
        else break;
    }
    return unmapped(e, '{');
}

// one byte outside any sequence
static int plain(typist_t *t, uint8_t b, ty_event_t *e)
{
    if (b == '{') {
        t->in_tok = true;
        t->tn = 0;
        return 0;
    }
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
    if (t->in_tok && !t->command) {
        if (b == '}') {
            t->in_tok = false;
            t->tok[t->tn] = 0;
            return token(t->tok, out);
        }
        if (b >= 0x20 && b != 0x7F && b != '{' && t->tn < (int)sizeof t->tok - 1) {
            t->tok[t->tn++] = (char)b;
            return 0;
        }
        t->in_tok = false;                     // cut off: '{' unmapped, then the byte itself
        int k = unmapped(out, '{');
        return k + typist_feed(t, b, out + k);
    }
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
