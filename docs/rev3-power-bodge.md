# Rev 3: no 5 V from the host, and the bodge

Found 2026-12-15 while bringing up the C128 WiFiKey, which shares this board's crosspoint sheet
(its `pcb/README.md`, *Power: USB-C only*).

## The problem

Rev 3 assumes the host gives the keyboard 5 V on D-sub pin 4 (J2 pin 7, `+5V_KB` in
`HOST_PINS`).  The flat C128's internal keyboard connector does carry +5 V on pin 4, and the
128D (the plastic desktop) has the same mainboard.  The 128DCR (the metal desktop, with its own
mainboard) leaves its DB25's pin 4 empty:

- **A 128DCR, on, with nothing plugged in:** D-sub 1, 2 and 4 at 0 V, D-sub 20 (COL7, held
  low by the scan) at 0.02 V, D-sub 21-23 (COL8-10) at 3.8 V, and every other line at 5 V
  through the DCR's pull-ups, which can't power anything.
- **The same DCR, off:** D-sub 1 to 4 measures open, so pin 4 isn't connected inside.

Whether the plastic 128D carries the mainboard's 5 V through to its DB25 hasn't been checked.
If it does, rev 3 works on a 128D as designed, and only a DCR needs the bodge below.

What that does to rev 3 (from `pcb/C128-keyboard-rev3.kicad_pcb`):

- `+5V_KB` (J2 pin 7) feeds U3 pin 38 (the CH446Q's VDD) and C8, and goes through F1 and D1
  into `+5V_SYS`.  The USB-C joins `+5V_SYS` through D2.
- With the USB-C plugged in, the ESP32 and the LEDs run, but **the CH446Q has no supply**: D1
  blocks the USB-C's 5 V from reaching `+5V_KB`.  It runs off whatever the DCR's pull-ups leak
  into it through its input diodes (the WiFiKey's rev 1 read about 1 V on its VDD and 1.7 V on
  the lines), so keys reach the C128 by luck, if at all.
- With no USB-C, nothing runs.

## The fix: split the power off at the cable

Decided 2026-12-16 (replacing a battery pack, whose run time wasn't worth it): the board stays
exactly as designed, and its 5 V input, J2 pin 7 (`+5V_KB`), is fed from a **USB-C power port
on the case** instead of from the computer.  The cable carries D-sub 4 to J2 pin 7 nowhere: the
DB25's pin 4 is left unconnected, and J2 pin 7 gets the case port's 5 V.  The CH446Q is fed
directly, as the host would have fed it; everything else goes through F1 and D1, as designed.

**The case port.**  Adafruit #6153, a USB-C screw panel mount on a 6-pin JST-PH lead: 5.1 k
pull-downs on both CC pins, so any C-to-C or A-to-C charger gives 5 V, and it needs a round
11 to 13.5 mm hole in the rear wall.  A USB-C port gives 5 V unless the device asks for more,
so the wrong adapter can't reach the board, which a barrel jack couldn't promise.  Use its red
(5 V) and black (GND) wires; leave D+, D-, CC1 and CC2 unconnected.

**Wiring, with the DB25 pigtail** (case/README.md, *DB25 pigtail insert*; J2's pins in the
Dupont housing):

1. Leave the pigtail's DB25 pin 4 wire out of the housing; insulate its end.
2. Crimp the port's red wire into housing position 7 (J2 pin 7).
3. Join the port's black wire to the DB25 pin 1 wire before the crimp in position 1 (J2 pin 1,
   GND), or take it to J3 pin 3 or J4 pin 3 on the board.

**With an IDC ribbon instead:** cut conductor 7 between the two connectors, splice the red wire
onto the keyboard-side end, and splice the black wire into conductor 1 (a window in its
insulation, without cutting it) or take it to J3 pin 3.

**Current.**  The board's whole draw now runs on J2 pins 7 and 1: one Dupont pin or ribbon
conductor each, good for about 1 A.  The firmware's 500 mA LED cap plus about 50 mA for the
ESP32 stays well inside that; keep the cap under about 800 mA.  F1 (1.1 A) is the backstop.

**Check before the first power-up**, with the DCR unplugged: about 5 V on U3 pin 38 and on
J2 pin 7, about 4.6 V on `+5V_SYS` (after D1), and nothing on DB25 pin 4.

What each source then does:

- **Case port:** everything, including the CH446Q, so keys reach the DCR.
- **Case port and the keyboard's USB-C** (a PC for the console, flashing or USB mode): D1 and D2
  keep the two apart, and D2 keeps the case port from feeding the PC.  Plug the case port in
  first, or both together: the firmware clears the CH446Q only at boot, so a CH446Q powered
  after the ESP32 can start with stray switches closed (`x` in the console clears them).
- **The keyboard's USB-C alone:** the ESP32, the LEDs and USB keyboard mode run, but the CH446Q
  has no supply, so keys don't reach a C128.

**The first board (2026-12-15)** was tested before this, with J2 pin 7 pulled from its header
and a charger lead on F1's outer pad (the `+5V_KB` end, away from D1; both pads beep to U3
pin 38 through the polyfuse, so tell them apart by the layout) and ground on J2 pin 1.  It
worked on the DCR.  To convert it, solder a header pin back into J2 pin 7 and take the lead
off F1.

## Or: put 5 V on the DCR's pin 4

The other way round: change the DCR, not the keyboard.  With 5 V on its DB25's pin 4, a DCR
behaves like the flat C128, and rev 3 runs as designed on a plain DB25 cable with no case port.

- **Free pin 4.**  Inside the DCR, cut pin 4's leg at the DB25's board-side, bend it clear of
  its pad, and solder the new lead to it.  Pin 4 measures open, but cutting it means not having
  to trust that its pad goes nowhere.
- **Take 5 V straight from the power supply**, at its connector to the mainboard, not from a
  trace on the board.  Ground needs no new wire: the DB25's pin 1 already is.
- **Fuse the lead**: an inline fuse holder in the wire, close to the supply end, with a 1 A
  fuse.  The lead now runs from the supply out through the keyboard cable, so a short anywhere
  past it would otherwise go straight across the DCR's 5 V; the keyboard's F1 only protects
  the keyboard.  The board draws about 0.6 A with the 500 mA LED cap.
- **Check before plugging in a keyboard**: DCR on, nothing plugged in, about 5 V between DB25
  pins 4 and 1, and no other DB25 pin at 5 V from a stray bridge.

Other keyboards don't mind: the flat C128 has 5 V on the same pin for its own keyboard, and a
rev 3 board with the case port also works, since D1 keeps the two supplies apart.

## The next revision

Planned in [power-next-rev.md](power-next-rev.md): the CH446Q moves to `+5V_SYS`, so the
keyboard's own USB-C runs everything on an unmodified DCR, and J2 pin 7 stays connected
through F1 and D1, so a flat C128 (and a modified DCR) powers the board through its cable.
