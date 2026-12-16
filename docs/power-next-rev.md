# Power for the next revision

Status: revised 2026-12-16, nothing drawn yet.  Rev 3 as built is covered by
[rev3-power-bodge.md](rev3-power-bodge.md); this is what replaces it on the next board.

## The hosts

There are three C128s, and they differ on the one pin that matters, D-sub / header pin 4:

| Machine | Keyboard | Pin 4 |
|---|---|---|
| C128 (flat) | internal, on a ribbon to a header | +5 V |
| C128D (plastic desktop) | external, DB25; same mainboard as the flat C128 | probably +5 V; not yet checked at the DB25 |
| C128DCR (metal desktop) | external, DB25; its own mainboard | nothing (measured open) |

A DCR can be given 5 V on pin 4 with a fused lead from its power supply
([rev3-power-bodge.md](rev3-power-bodge.md), *Or: put 5 V on the DCR's pin 4*), after which it
behaves like the flat C128.

## The setups

| # | Setup | 5 V comes from |
|---|---|---|
| 1 | Flat C128, internal ribbon | the ribbon (J2 pin 7) |
| 2 | 128D over its DB25 | the DB25 (J2 pin 7), if the 128D carries it; else as setup 3 |
| 3 | Unmodified 128DCR over its DB25 | the keyboard's USB-C (J1): a wall adapter or a PC |
| 4 | 128DCR with the pin 4 mod | the DB25 (J2 pin 7) |
| 5 | USB keyboard on a PC | J1 |

So the board needs two inputs, both already on rev 3: the host's 5 V on J2 pin 7 and J1's VBUS.
What changes is that either one alone runs the whole board, the CH446Q included.  On rev 3 the
CH446Q is fed only from J2 pin 7, which is why an unmodified DCR needs the case port.

An earlier version of this plan (2026-12-15) left J2 pin 7 unconnected and gave the flat C128
a separate 5 V lead into a new J5 header.  That was before it was known that the flat C128
carries 5 V on pin 4 and that only the DCR lacks it: keeping pin 7 means the flat C128 (and
probably the 128D) needs no extra wire.

## Circuit changes from rev 3

1. **U3 (CH446Q) VDD and C8 on `+5V_SYS`**, changed in the shared `crosspoint_core()` in
   `pcb/tools/gen_sch.py`.  `+5V_KB` is then only J2 pin 7 to F1.  (The C128 WiFiKey's
   revision 2 does the same by remapping around the call.)
2. **J2 pin 7 stays `+5V_KB`**, through F1 and D1 into `+5V_SYS`, as on rev 3.  D1 also keeps a
   USB-C-powered keyboard from feeding 5 V back into a switched-off C128's pin 4.
3. **Host 5 V sense**: a resistor divider from `+5V_KB` (ahead of D1, so it reads the host
   alone) to a free GPIO (IO39-42 are free).  It tells the firmware the host is powering the
   board, and that a host is there at all.
4. **VBUS sense**: the same from VBUS (ahead of D2), so USB device mode attaches only when a
   PC or charger is on J1.
5. **A TVS (SMBJ5.0A) on `+5V_KB`**, for a long DCR lead and hot-plugging the DB25.

Kept from rev 3: F1 (1.1 A), the SS34 OR-ing of the two inputs (about 0.4 V drop, so `+5V_SYS`
is about 4.6 V, fine for the LDO, the AHCT buffer and the SK6812s), D2 keeping VBUS from being
driven back into a PC, and the Q4 LED switch.

No J5.  Every setup above is covered by J2 pin 7 or J1.  If a separate lead is ever wanted
(a flat C128 whose ribbon pin sags under the LEDs), J2 pin 7 can take it at the connector, as
the rev 3 case port does.

## To check before drawing it

- **The CH446Q's VDD under its signals.**  On `+5V_SYS` the CH446Q sits about 0.3-0.4 V below
  the host's 5 V pull-ups on the lines it switches.  Check the datasheet's analog signal range
  against VDD, and how the WiFiKey's revision 2 behaves with the same arrangement.  If it
  matters, an ideal-diode OR (LM66200 class) instead of the two SS34s removes the drop.
- **The plastic 128D's DB25 pin 4**: 5 V or not, with the 128D on and nothing plugged in.

## Behaviour

- **Host and USB-C both live** (a C128 plus a PC for the console, flashing or USB mode): D1 and
  D2 keep the supplies apart.
- **Power-up order no longer matters** for the CH446Q: it shares `+5V_SYS` with the ESP32, so
  the boot-time clear always reaches it (rev 3 needs the host's 5 V first or together).
- **Keyboard unpowered, host on**: the CH446Q only joins lines, and the lock-line and RESTORE
  FETs only pull low, so nothing is driven into the host; no keys reach it either.
- **Keyboard powered from USB-C, host off**: D1 keeps 5 V off the host's pin 4.  The CH446Q
  can join the host's unpowered lines, which carries nothing.

## Current

On the host's 5 V the whole board runs through one pin (J2 pin 7, D-sub 4) and its ground: one
ribbon conductor or DB25 contact each, good for about 1 A.  The firmware's 500 mA LED cap plus
about 50 mA for the ESP32 stays inside that, with F1 as the backstop.  The flat C128's supply
is fairly strong and many owners run modern replacements; if an original or tired supply sags,
the symptom is flaky behaviour and the fix is to turn the LEDs down or off (LED mode,
CTRL + C= + L, does it from the keyboard).

## Firmware follow-ups

- Read both sense lines at boot and on change.
- USB device mode attaches only when VBUS is present.
- On the host's 5 V alone, keep the LED cap at 500 mA or less; maybe lower it by default on
  that supply.  J1's CC pins only have 5.1 k pull-downs, so the board cannot tell a 500 mA
  port from a 3 A charger either; the firmware cap covers both.

## No battery

Dropped 2026-12-16: a pack in the case lasts a few hours lit or about a day dark, not worth the
board and the cell.  Rev 3 boards on a DCR get a USB-C power port on the case instead, or the
DCR pin 4 mod ([rev3-power-bodge.md](rev3-power-bodge.md)).  On this revision the keyboard's
own USB-C does the case port's job, since the CH446Q is on `+5V_SYS`, so the case needs only
J1's opening.
