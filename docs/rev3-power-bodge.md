# Rev 3: no 5 V from the host, and the bodge

Found 2026-12-15 while bringing up the C128 WiFiKey, which shares this board's crosspoint sheet
(its `pcb/README.md`, *Power: USB-C only*).

## The problem

Rev 3 assumes the host gives the keyboard 5 V on D-sub pin 4 (J2 pin 7, `+5V_KB` in
`HOST_PINS`).  The flat C128's internal keyboard connector does carry +5 V on pin 4.  The 128D's
DB25 doesn't:

- **A 128D, measured with nothing plugged in:** D-sub 1, 2 and 4 at 0 V, D-sub 20 (COL7, held
  low by the scan) at 0.02 V, D-sub 21-23 (COL8-10) at 3.8 V, and every other line at 5 V
  through the 128D's pull-ups, which can't power anything.
- **A 128DCR, 128D off:** D-sub 1 to 4 measures open, so pin 4 isn't connected inside.

What that does to rev 3 (from `pcb/C128-keyboard-rev3.kicad_pcb`):

- `+5V_KB` (J2 pin 7) feeds U3 pin 38 (the CH446Q's VDD) and C8, and goes through F1 and D1
  into `+5V_SYS`.  The USB-C joins `+5V_SYS` through D2.
- With the USB-C plugged in, the ESP32 and the LEDs run, but **the CH446Q has no supply**: D1
  blocks the USB-C's 5 V from reaching `+5V_KB`.  It runs off whatever the 128D's pull-ups leak
  into it through its input diodes (the WiFiKey's rev 1 read about 1 V on its VDD and 1.7 V on
  the lines), so keys reach the C128 by luck, if at all.
- With no USB-C, nothing runs.

## The bodge

Decided 2026-12-15: the five rev 3 boards are all built as external 128D / 128DCR keyboards
powered by a battery pack in the case.  The pack's 5 V goes in where the board already expects
the host's, on `+5V_KB`, and D-sub 4 is never connected to the host.  Nothing on the board is
cut and D1 stays.

1. **Cut conductor 7 of the ribbon** (J2 pin 7 to D-sub 4), so `+5V_KB` never reaches the
   host's pin 4.
2. **Solder the pack's 5 V to F1's `+5V_KB` pad.**  F1 is the 1812 polyfuse on B.Cu at about
   (204.5, 115.0); its pads are large.  The footprint is mirrored on the back, so find the
   right pad with a meter: it has continuity to U3 pin 38 and C8, the other pad goes to D1.
   Alternatively, splice onto the keyboard-side stub of the cut conductor 7.
3. **Solder the pack's ground** to J3 pin 3 (the external LED header, through-hole, GND), or
   to C8's ground pad.  Don't rely on the ribbon's ground alone.
4. **Check the polarity with a meter before connecting.**  U3 and C8 sit on `+5V_KB` ahead of
   D1, so a reversed lead goes straight into the CH446Q.
5. **Check with the pack only, before the host:** 5 V on U3 pin 38, about 4.6 V on `+5V_SYS`
   (after D1), and nothing on D-sub 4 at the far end of the ribbon.

What each power source then does:

- **Pack:** everything, including the CH446Q, so keys reach the 128D.
- **Pack and USB-C** (a PC for flashing or USB mode): D1 and D2 keep the two apart, and D2
  keeps the pack from feeding the PC.
- **USB-C alone:** the ESP32, the LEDs and USB keyboard mode run, but the CH446Q has no
  supply, so keys do not reliably reach a C128.  Fine for flashing and USB mode on a PC; not a
  way to run a 128D.  (Bridging D1 would fix that, at the cost of joining the pack straight to
  `+5V_SYS`; not done on these boards.)

## The next revision

The fix and the new 5V IN header are planned in [power-next-rev.md](power-next-rev.md): J2
pin 7 unconnected, the CH446Q on `+5V_SYS`, and F1 and D1 moved to the new header.
