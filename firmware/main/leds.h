// The LED engine's task: per-key lighting on the SK6812 chain, settings saved to NVS.
#pragma once
#include <stdbool.h>

void leds_init(void);                    // after locks_init (it opens NVS)
void leds_key(int row, int col, bool down);   // from the scan task: a scanned key changed
void leds_restore(bool down);            // RESTORE (its own line, but it has an LED)
// Console: handles the LED commands, returns false for any other character.
bool leds_console(int ch);
void leds_dump(void);

// LED mode (the command layer, ledmode.c): while it is on, the number row is a 16-step bar for
// the setting last changed and the cursor keys are lit.  leds_menu_cmd takes a console command
// character (* / p o > < a ] [) and makes its setting the one the bar shows.
void leds_menu(bool on);
void leds_menu_cmd(int ch);
