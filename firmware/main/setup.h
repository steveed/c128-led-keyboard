// Setup mode: getting a new dongle on Wi-Fi, with a password for its owner, with no cable.
//
// It starts by itself when no network is saved, and when PAIR (the BOOT button, IO0) is held
// for 3 s while the dongle runs.  The dongle then also runs its own open network,
// "C128-Dongle-XXXX"; a phone or laptop that joins it is sent to the setup page
// (http://192.168.4.1/setup, main/web/setup.html) by answering every DNS name with the dongle.
// The page lists the networks in range, joins the one picked, sets the dongle's password, and
// once the join works shows the dongle's address, where any browser signs in with that password.
// Being on the setup network is the proof of being there that the USB console is otherwise, so
// its pages answer only there.
//
// It ends 10 minutes after it starts (sooner once a join has worked and the page has had a
// minute to show it), and a restart ends it too.
#pragma once
#include <stdbool.h>

void setup_init(void);        // after wifi_start: the PAIR button, and setup now if no network
void setup_start(void);
bool setup_active(void);
int setup_seconds_left(void);
