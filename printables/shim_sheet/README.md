# Shim sheet for mid-height switches

One printed 1 mm sheet that lies on the rev 3 board under all the switches, in place of 92
loose shims.

![preview](preview.png)

## What it is for

The board is built around **Outemu mid-height switches**. Their lower housing is about 1 mm
shorter than a standard MX switch's, but the screw-in stabilizers and the plate expect
standard MX height (plate 5 mm above the board). Without a shim the switches float 1 mm above
the board, held only by the plate clips.

On rev 3 the shim also makes room for the LEDs. Every key has an SK6812 MINI (3.5 x 3.5 mm)
on the board under the switch. The switch's LED opening is 3.5 mm side to side but only 2 mm
front to back, so the front 1.5 mm of the LED sits under the housing. Without a shim the
housing is only 1 mm above the board there, and the LED would hold the switch up. With the
sheet it's about 2 mm, enough to clear the LED (measured 2026-12-05; see issue 4 in
[docs/pcb-issues-and-plans.md](../../docs/pcb-issues-and-plans.md)).

So for this board with mid-height switches, **use the sheet**, whatever keycaps go on top. You
don't need it with full-height MX switches.

## Files

| File | What |
|---|---|
| `stl/shim_sheet_test.stl` | a 78 x 59 mm piece over the keypad's 0 and Enter and the row above: **print this first** |
| `stl/shim_sheet_panel1.stl` .. `panel3.stl` | the sheet in three panels, left to right, 132, 148 and 136 mm wide |
| `stl/shim_sheet_full.stl` | the sheet in one piece, 392 x 123 mm, for beds over 400 mm |
| `stl/shim_sheet_single.stl` | one loose 14 mm shim, for each of the four stabilized keys (see below) |
| `gen_shim_sheet.py` | reads the rev 3 board file and writes `shim_sheet.scad` |
| `shim_sheet.scad` | generated; `part = "panel1" \| "panel2" \| "panel3" \| "full" \| "test" \| "single"` |

## Printing

1. **Print the test piece first.** When the boards are in, lay it on the keypad corner of a
   board and press a few switches through the plate onto it. Check that:
   - the switch pins and pegs drop through their holes without the piece shifting;
   - each switch sits flat and doesn't rock on its LED;
   - the stabilizer housings for keypad 0 and Enter sit in their openings without touching
     the sheet.
2. Measure the printed thickness with calipers. It should be 1.0 mm; if your printer runs
   thick or thin, adjust `THICKNESS` in the generator and rebuild.
3. Then print the three panels, or the full sheet, and four singles.

Print flat, 0.2 mm layers, 100% infill, no supports. A rigid filament (PETG, ABS, ASA) keeps
it from creeping under the switches over time; PLA works too. A well-levelled first layer
matters more than usual: 0.1 mm of error is 10% of the part.

## Fitting

Lay the panels on the board before any switch goes in. Each cut between panels jogs between
the rows so it never crosses a switch; `PANELS` in the generator sets how many there are. The switch holes locate them: a switch pressed
into any position pins its panel. Then fit the stabilizers and the plate as usual and clip the
switches in through the plate; each one lands on the sheet.

**Stabilized keys.** Return, keypad 0, keypad Enter and the spacebar get one large opening
each around their stabilizers. The housings sit on the board, and the wire swings between
them, so nothing of the sheet may be there. That also leaves those four switches with nothing
under them: drop a `single` shim under each. If it gets in the way of the wire, trim it or
leave it out.

## What it clears

Nothing is typed in by hand; every opening comes from `pcb/C128-keyboard-rev3.kicad_pcb`:

- **Switch holes:** the center post, both pegs and both MX pins, each 1.2 mm over its drill
  (`HOLE_CLEAR`).
- **LED windows:** one per key over the LED body and its pads, 0.4 mm all round
  (`LED_CLEAR`), in the LED's own rotation.
- **Stabilizers:** a rectangle over each stabilized key's stabilizer holes, reaching 5.2 mm to
  the outside of each housing (`STAB_SIDE`). The spacebar's covers both the 6.25u and 9u hole
  sets.
- **Other through-hole parts:** the host connector, the USB-C shell legs and the two 3-pin
  headers are mounted on the back, so their pins and solder come through on this side. Each
  gets a window over its pads plus 1.5 mm (`PIN_CLEAR`).
- **Holes:** the board's own hole, and the plate's holes that land on the board, from
  `pcb/plate/plate_features.json`.

The sheet stops 1.5 mm inside the board edge (`INSET`).

## Rebuilding

`make` here, or `make shim` at the top of the repository. It runs the generator in the kicad
container (for its Python) and OpenSCAD in the openscad container. Every clearance is a
constant at the top of `gen_shim_sheet.py`; change it and run `make` again.

## History

Ported from the rev 2.3 sheet (2026-09-23), which lives in a local copy of
[the-c128-keyboard-project](https://codeberg.org/jflitton/the-c128-keyboard-project) under
`printable_parts/shim_sheet` and is still the one to print for a rev 2.3 board. Rev 3 differs:
an LED window on every key instead of 8 x 3 mm windows on the four lock-key footprints, no
Alps pin holes, PCB-mount stabilizers sized from the board's holes rather than the plate's
cutouts, and windows for the rear connectors in place of the FFC connector.

The first rev 2.3 print came out wrong, and the cause wasn't recorded. One bug is known: an
early generator missed the MX pin holes, so the hole pattern was skewed by one hole per pin
and a panel looked "angled" against a switch. That is fixed in both versions. If a print looks
off, check that first.
