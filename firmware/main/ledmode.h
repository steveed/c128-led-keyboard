// LED mode, the keyboard's own command layer: CTRL + C= + L enters it, and while it is on no
// key reaches the C128 or the PC; the keys set the LEDs instead.
//   cursor up / down          master brightness        cursor left / right   pattern
//   + / - (either)            animation speed          F1                    next key action
//   F5 / F7                   key-action brightness    RETURN, ENTER, RUN/STOP, or 8 s idle: leave
// CTRL + C= + W turns Wi-Fi setup mode on and off (setup.h).
// The number row shows the setting last changed as a 16-step bar.
#pragma once
#include <stdbool.h>

// A debounced key change, before anything else sees it.  True when LED mode took it.
bool ledmode_key(int r, int c, bool down);

// From the scan task each pass: leave LED mode after the idle timeout.
void ledmode_tick(void);
