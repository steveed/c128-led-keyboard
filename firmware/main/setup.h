// Setup mode: getting the keyboard on Wi-Fi, with a password for its owner, with no cable.
//
// CTRL + C= + W turns it on and off, and BOOT (SW1, IO0) held for 3 s turns it on.  It also starts
// by itself at power-up when no network is saved, unless it was last turned off by hand.  The keyboard then also runs its own open
// network, "C128-Keyboard-XXXX", and its W key blinks blue; a phone or laptop that joins it is
// sent to the setup page (http://192.168.4.1/setup, main/web/setup.html) by answering every DNS
// name with the keyboard.  The page lists the networks in range, joins the one picked, sets the
// keyboard's password, and once the join works shows the keyboard's address, where any browser
// signs in with that password.  Being on the setup network is the proof of being there, so its
// pages answer only there.
//
// It ends 10 minutes after it starts (sooner once a join has worked and the page has had a
// minute to show it), and a restart ends it too.  From the C128 WiFiKey's firmware.
#pragma once
#include <stdbool.h>

void setup_init(void);        // after wifi_start: the BOOT button, and setup now if no network
void setup_toggle(void);      // on or off, soon; from any task (the scan task must not wait)
bool setup_active(void);
int setup_seconds_left(void);
