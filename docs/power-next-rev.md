# Power for the next revision

Status: agreed 2026-12-15, nothing drawn yet.  Rev 3 as built is covered by
[rev3-power-bodge.md](rev3-power-bodge.md); this is what replaces it on the next board.

## The four setups

| # | Setup | 5 V comes from | USB data on J1 |
|---|---|---|---|
| 1 | 128D / 128DCR over its DB25 | the keyboard's USB-C (J1): a wall adapter or a PC | none, or USB mode if it's a PC |
| 2 | 128D / 128DCR over its DB25, battery in the case | 5V IN (J5), from the battery board | free: flashing, USB mode |
| 3 | Flat C128, internal ribbon | 5V IN (J5), a wire from the flat C128's mainboard | free |
| 4 | USB keyboard on a PC | J1 | USB keyboard, flashing |

The board has two power inputs, J1's VBUS and J5.  The host connector J2 carries no power in
any setup, so the keyboard is wired the same way on every host and no 5 V ever runs on the ribbon.

## Circuit changes from rev 3

1. **J2 pin 7 (D-sub 4) unconnected**: `HOST_PINS[7] = None`.  The flat C128's internal
   connector has 5 V on that pin; it goes unused.
2. **J5, 5V IN**: a 2-pin JST-XH (+5V, GND), with its own ground rather than relying on the
   ribbon's.  Place it so a lead reaches the case's power bay (rear left) and so it is reachable
   inside a flat C128.
3. **Power path**: `J5 -> F1 -> D1 -> +5V_SYS <- D2 <- VBUS`.  F1 and D1 move from J2 to J5;
   D1 also stops a reversed hand-made lead.  Add an SMBJ5.0A TVS across J5 for long leads and
   hot-plugging.
4. **U3 (CH446Q) VDD and C8 on `+5V_SYS`**, changed in the shared `crosspoint_core()` in
   `pcb/tools/gen_sch.py`.  The `+5V_KB` net goes away.  (The C128 WiFiKey's revision 2 does
   the same by remapping around the call.)
5. **Power-source sense**: resistor dividers from VBUS and from J5's 5 V (ahead of D1, so it reads
   J5 alone) to two free GPIOs (IO39-42 are free).  VBUS sense lets a self-powered board
   connect to a PC only while VBUS is there (setup 4 while running from J5); 5V IN sense
   tells the firmware it may be on a battery or the C128's supply.

Kept from rev 3: the SS34 OR-ing (about 0.4 V drop, so `+5V_SYS` is about 4.6 V, fine for the
LDO, the AHCT buffer and the SK6812s), D2 keeping VBUS from being driven back into a PC, and
the Q4 LED switch.  A dual ideal diode (LM66200 class) would remove the drop, but J5 would
then need separate reverse-polarity protection; not worth it while the LED current stays under
F1's 1.1 A.

## Behaviour

- **Both inputs live** (a flat C128 plus a PC for flashing): the diodes keep the supplies
  apart.
- **Keyboard unpowered, host on**: the CH446Q only joins lines, and the lock-line and RESTORE
  FETs only pull low, so nothing is driven into the host; no keys reach it either.
- **Battery and host**: with J2 pin 7 unconnected, the battery cannot feed the 128D's port.

## Setup 3: the flat C128's 5 V

The flat C128's mainboard has power connections at the rear meant for the original, separate-
keyboard 128D (not the 128DCR).  Take J5's lead from there.  The flat C128's supply is fairly
strong and many owners run modern replacements, so this is the recommended source.  If an
original or tired supply sags, the symptom is flaky behaviour; the fix is to turn the LEDs off
(or down), which the firmware should make easy and which the 5V IN sense lets it suggest.

## Firmware follow-ups

- Read both sense lines at boot and on change.
- USB device mode attaches only when VBUS is present.
- On J5 alone: apply the LED current cap; on a battery the LED command layer's off / dim
  matters most.  J1's CC pins only have 5.1 k pull-downs, so the board cannot tell a 500 mA
  port from a 3 A charger; the firmware cap covers both.

## Battery board, simplified

This replaces the earlier plan of feeding the keyboard through J1 with USB data passed through
a second USB-C:

- one USB-C on the outside of the case, for charging only;
- a charger that keeps powering the load while charging (BQ24074 / MCP73871 class);
- a 5 V boost of about 2 A, and the case power switch;
- a 2-wire lead to J5.

J1 stays free for setup 4 and flashing.  In the case, the battery board's inside USB-C cable to
J1 becomes the J5 lead, and the lower USB-C opening becomes the charge port.
