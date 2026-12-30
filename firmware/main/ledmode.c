// LED mode (ledmode.h).  Runs in the scan task, the same task as on_key, so it needs no locks.
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "keymap.h"
#include "matrix.h"
#include "ch446q.h"
#include "locks.h"
#include "leds.h"
#include "ledmode.h"
#if USB_KEYBOARD
#include "usbkbd.h"
#endif
#if WIFI
#include "setup.h"
#endif

#define IDLE_MS 8000

static bool active;
static TickType_t last_tick;
// keys whose press LED mode took: their release is taken too, even after LED mode ends
static bool taken[MATRIX_ROWS][MATRIX_COLS];

static bool is(int r, int c, const char *name)
{
    return KEY_NAMES[r][c] && strcmp(KEY_NAMES[r][c], name) == 0;
}

static bool held(const char *name)
{
    const matrix_state_t *s = matrix_debounced();
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++)
            if (is(r, c, name) && matrix_key(s, r, c)) return true;
    return false;
}

static void enter(void)
{
    active = true;
    last_tick = xTaskGetTickCount();
    // CTRL and C= already reached the C128 and the PC: open everything, so nothing stays held
    ch446q_reset();
    locks_reapply();
#if USB_KEYBOARD
    usbkbd_pause(true);
#endif
    leds_menu(true);
}

static void leave(void)
{
    active = false;
    leds_menu(false);
#if USB_KEYBOARD
    usbkbd_pause(false);
#endif
    // keys still held from before LED mode (CTRL, C=) go back to the C128
    const matrix_state_t *s = matrix_debounced();
    for (int r = 0; r < MATRIX_ROWS; r++)
        for (int c = 0; c < MATRIX_COLS; c++) {
            uint8_t h = KEY_HOST[r][c];
            if (matrix_key(s, r, c) && !taken[r][c] && h < HOST_LOCK_SHIFT) ch446q_set(h >> 4, h & 0x0F, true);
        }
}

static void command(int r, int c)
{
    if (is(r, c, "Return") || is(r, c, "NumEnter") || is(r, c, "Run/Stop")) { leave(); return; }
    int ch = 0;
    if (is(r, c, "Crsr-Up")) ch = '*';
    else if (is(r, c, "Crsr-Down") || is(r, c, "Crsr Vert")) ch = '/';
    else if (is(r, c, "Crsr-Right") || is(r, c, "Crsr Horiz")) ch = 'p';
    else if (is(r, c, "Crsr-Left")) ch = 'o';
    else if (is(r, c, "+") || is(r, c, "Num+")) ch = '>';
    else if (is(r, c, "-") || is(r, c, "Num-")) ch = '<';
    else if (is(r, c, "F1")) ch = 'a';
    else if (is(r, c, "F5")) ch = ']';
    else if (is(r, c, "F7")) ch = '[';
    if (ch) leds_menu_cmd(ch);
}

bool ledmode_key(int r, int c, bool down)
{
    if (!down && taken[r][c]) { taken[r][c] = false; return true; }
    if (!active) {
        if (down && is(r, c, "L") && held("Ctrl") && held("C=")) {
            taken[r][c] = true;
            enter();
            return true;
        }
#if WIFI
        if (down && is(r, c, "W") && held("Ctrl") && held("C=")) {
            taken[r][c] = true;
            setup_toggle();
            return true;
        }
#endif
        return false;
    }
    if (!down) return false;             // a key held from before LED mode: let its release through
    taken[r][c] = true;
    last_tick = xTaskGetTickCount();
    command(r, c);
    return true;
}

void ledmode_tick(void)
{
    if (active && xTaskGetTickCount() - last_tick > pdMS_TO_TICKS(IDLE_MS)) leave();
}
