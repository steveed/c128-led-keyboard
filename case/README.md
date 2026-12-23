# Printable case for the C128D / DCR external keyboard

A four-piece printed enclosure that turns the rev 3 board and plate into a stand-alone
keyboard for a 128D/DCR whose original keyboard has gone missing.  It is a functional case,
not a replica of the Commodore housing.

It started as the case for [the-c128-keyboard-project](https://github.com/steveed/the-c128-keyboard-project)'s plate and PCB
(its `add_case_stl_generator` branch).
The rev 3 board has the same outline, plate holes and key positions, so the original case is
a direct fit; this version adds what the LED keyboard needs:

* **USB-C openings** in the rear wall.  One lines up with J1, the board's USB-C, which sits on
  the board's underside 12 mm inside the wall: the opening (12.6 x 7.2 mm) lets a cable's
  overmold through to reach it, so use a cable whose plug overmold is at least ~15 mm long
  (most are).
* **A power port**: a 12.2 mm round hole in the rear wall for a USB-C screw panel mount
  (Adafruit #6153, which has the 5.1 k CC pull-downs a C-to-C charger needs).  Rev 3 needs it on
  a 128DCR, whose port has no 5 V: the case port feeds J2 pin 7 instead of DB25 pin 4
  ([docs/rev3-power-bodge.md](../docs/rev3-power-bodge.md)).  It sits 57 mm from the DB25's
  center, west of the tray joint (from behind: 9 mm to the right of the tray seam, on the far
  side from the DB25), 2.75 mm below the DB25's center, so the nut clears the floor, the bezel
  column and the joint, and the connector body clears the board's underside; the model checks
  each and prints the clearances.  `power_port = false` leaves it out.  **Drilling a case
  already printed:** mark the center 9 mm from the seam and 9.15 mm below the top edge of the
  DB25 cutout, drill a 3 mm pilot, then open it to 12 mm with a step drill at low speed (PETG
  melts and grabs if it gets hot), with a block behind the wall.
* **A power bay** (off since 2026-12-16; `battery = true` brings it back) in the rear-left corner for the wireless setup in
  the C128 WiFiKey's [`docs/design.md`](https://github.com/steveed/c128-wifikey/blob/main/docs/design.md): four standoffs for a battery board, its
  outside USB-C at the lower opening and a short cable from its inside port up to J1, and a
  low tray for a flat LiPo cell in front of it.  The battery board isn't designed yet, so the
  board size and hole positions (`bat_board`, `bat_holes`) are a stand-in for an Adafruit
  PowerBoost 1000C class board: set them to the real board, or print a bracket that screws
  to the standoffs.  The corner is clear of the board's tall underside parts (J1, J4, the
  ESP32 module, the buttons); the model checks the cell and the battery board against them and
  prints the clearance.  `battery = false` leaves the bay out.
* **Finger holes for BOOT and RESET.**  Both buttons face down under the board; a paperclip
  through the two 3.2 mm floor holes presses them, so the ESP32 can be put into download mode
  without opening the case.
* **A lit C= logo** at the lower left, in front of the main block: a separate translucent
  part with two LEDs under it.  See *Lit logo* below.  The front of the case is 18 mm deeper
  than the original to make room for it, which also makes room for six more screws along the
  front.
* **Badges.**  "C128 LEDBoard" sits at the lower right, under the keypad, on the same line as
  the logo, printed in colour as part of the bezel with an AMS: a 1.2 mm pocket in the
  letters' shape on the bezel's face, filled by `badge_letters.stl`, exported in
  `bezel_right.stl`'s position.  Load the bezel half and the letters at once, say yes when
  Bambu Studio asks to load them as one object with multiple parts, and give each part its
  filament.  With `logo_light = false` the logo goes back to an unlit inlay the same way
  (`part="logo_blue"` and `"logo_red"` with `bezel_left`).  Without an AMS: `logo_ams = false`
  gives an unlit logo a pocket with `inlay_clear`
  around it and `part="logo_inserts"` glue-in pieces, and `text_ams = false` gives the name
  a rounded pocket and `part="badge_plate"`, a glue-in plate with raised letters (change
  filament at 1.2 mm).  `badge_inlay = false` gives plain 0.7 mm engravings instead.
  `badge_text`, `badge_size`, `badge_font` and `logo_d` change them; `badges = false` leaves
  them out.  The text is Michroma, a Microgramma-style face like the C128's own badge, from
  `fonts/Michroma-Regular.ttf` (SIL OFL, `fonts/OFL.txt`); the source loads it with `use <>`,
  so neither the container nor a desktop OpenSCAD needs it installed.  Its strokes are about
  0.5 mm at `badge_size = 6`, fine for a 0.4 mm nozzle.
* **Softer edges.**  The vertical corners are 12 mm instead of 6, the cavity's corners are
  rounded to 6 mm to match (the most that clears the plate's square corners), and the walls
  thicken by about 1 mm so the corners keep the full wall thickness; the footprint is about
  412 x 149 mm before the lit logo's extension (412 x 167 with it).  The bezel's top edge
  and the tray's bottom edge are rounded instead of chamfered.  Both rounds are on the bed
  side of their prints, so they turn into a 45 deg chamfer where a quarter round would
  overhang more than that: rounded to the eye, still printable without supports.

Everything is generated from [`c128d_case.scad`](c128d_case.scad).  Ready-to-slice STLs
are in [`stl/`](stl/); run `make` here, or `make case` at the top of the repo, to regenerate
them after changing parameters.  Both run OpenSCAD in the repo's container.

![the case from the front](preview.png)

![from behind, without the plate: the DB25 cutout, the power port and J1's USB-C opening](preview_rear.png)

## How it goes together

```
                 bezel (top frame, 2 halves, half lap at x=30)
   ┌──────────────────────────────────────────-──────────────┐
   │  ┌──────────────── keycaps ────────────────┐            │
   │  │  plate (1.5 mm steel, sits on bosses)   │  4 plate   │  <- wafer-head screws sit in
   │  │  switches / PCB                         │  screws    │     pockets under the bezel
   └──┴─────────────────────────────────────────┴────────────┘
                 tray (bottom, 2 halves, lap joint at x=-5)
```

* The plate rests on six 7 mm bosses (its four rear M3 holes and two front-corner M3 holes)
  plus thin ledges under its front and side edges.  Two 4.6 mm pins at the rear corners drop
  into the plate's Ø5 locating holes.  Only the four rear holes get screws; the front corners
  sit on pins and are clamped by the bezel.
* Four snap tabs on the bezel's front skirt click into pockets in the tray's front wall (see
  *Front snap hooks* below); press the front edge down until they click, lift firmly to release.
* The bezel has thirteen columns hanging from its underside.  Five pass through the slots and
  notches already cut in the plate's rear edge and two pass through the Ø6.5 holes in the
  front corners.  Six more stand in front of the plate, in the strip the lit logo's extension
  adds (`front_screws_x`), so the front is held down along its length, not only at the
  corners and by the snap tabs.  All thirteen are screwed from underneath through the floor,
  so no fasteners are visible from above.
* The four plate screws use wafer / ultra-low-profile heads (≤ 0.9 mm tall) which sit in
  0.9 mm pockets in the bezel underside, so the bezel top is one flat plane and prints
  face-down without supports.  A 1.2 mm skirt drops into the 2 mm gap between the plate edge
  and the wall to register the bezel to the tray.
* The tray halves interlock with a lap joint (outer half of the front/rear walls + upper half
  of the floor).  The bezel halves meet on a flat half lap: for 8 mm past the split the left
  half keeps the upper half of the 3.6 mm slab and slides over the right half's lower half,
  with 0.15 mm (`joint_clear`) under the lap for the glue.  The bezel prints face down, so the
  left half's lap is on the bed, but the right half's is a 1.8 mm-high shelf: give it support
  (a support interface material lifts off cleanly).  The two split lines are staggered by 35 mm so
  each bezel half bridges the tray joint.  Once the plate is screwed down the
  steel plate is the structural spine — the printed parts just hang off it.
* The floor is tilted 5° relative to the plate, so the case is 19.5 mm tall at the front and
  34 mm at the rear (32.5 without the lit logo's extension: the floor keeps its slope from the
  new front wall).  Overall footprint is 412 x 167 mm (412 x 149 without it).
* The rear wall has a standard DB25 panel-connector cutout (47.04 mm hole spacing) at
  x ≈ 43 mm, directly behind the FFC connector on the PCB.  Set `rear_port = "cable"` for a
  plain 9 mm grommet hole instead, or `"none"`.
* Six Ø12.5 x 1 mm recesses in the underside take common rubber bumper feet.

## Printing

All four parts fit a 256 x 256 mm bed (Bambu P2S / P1S / X1C) with room to spare:

| part | size (mm) | orientation |
|---|---|---|
| tray_left | 198 x 169 x 30 | as exported (floor down) |
| tray_right | 222 x 169 x 30 | as exported (floor down) |
| bezel_left | 233 x 167 x 28 | as exported (top face down) |
| bezel_right | 187 x 167 x 28 | as exported (top face down); support under the lap shelf at the split |
| bezel_joint_test | 44 x 167 x 5 (both pieces) | as exported; a slice across the bezel joint (support the lap shelf) |
| tray_joint_test | 42 x 168 x 9 (both pieces) | as exported; a slice across the tray joint |
| logo_light | 19 x 17 x 3.6 | as exported (face down), translucent white or natural PETG |
| logo_light_blue, logo_light_red | 0.6 thick | with logo_light, as one object (AMS); the logo's two colours |
| badge_letters | 1.2 thick | with bezel_right, as one object (AMS); the name's colour |
| badge_test | 100 x 18 x 3.6 | as exported (face down); the bezel around the name's pocket |
| badge_test_letters | 1.2 thick | with badge_test, as one object (AMS) |
| corner_test_tray, corner_test_bezel | 31 x 38 x 19, 31 x 37 x 5 | as exported; the front-left corner around the light box and the logo |
| usb_plug, power_plug | 16.6 x 11.2 x 4.7, Ø16.2 x 4.7 | as exported (flange down); blanks for J1's opening or the power port's hole, glued from inside |

Print the two joint tests, `badge_test` and the corner tests first (a few minutes each).  Both halves of each test slice come on
one plate, 20 mm apart: push them together.  The laps should seat by hand with no force
and no visible play.  If they're tight, raise `joint_clear` (0.15 -> 0.2).  If they're loose,
lower it (0.1).  Then rebuild and print the halves.

The STLs are already in their print orientation.  Suggested settings: 0.2 mm layers,
4-5 walls, 25 % infill, PETG or ABS/ASA preferred over PLA for the tray (warping over a
220 mm part is the main risk — use a brim). I printed with PLA support material and PETG filament
on a textured plate, mostly because I don't have a smooth PETG plate.

## Hardware

| qty | item | where |
|---|---|---|
| 4 | M3 x 6 **wafer / ultra-low-profile head**, head ≤ 0.9 mm tall, ≤ 6 mm dia | plate → rear tray bosses.  A normal button/pan head is too tall; see `plate_screw_head_h` |
| 4 | M3 heat-set insert, Ø4 hole | rear tray bosses |
| 5 | M3 x 8 socket cap | floor → rear bezel columns.  Heads sit 0.5 mm inside the underside; for button heads set `case_screw_head_h = 1.65` |
| 5 | M3 heat-set insert, Ø4 hole | rear bezel columns |
| 2 | M3 x 8 socket cap | floor → front bezel columns (self-tapping into a 2.6 mm hole; the columns are only 6 mm dia) |
| 6 | M3 x 8 socket cap + M3 heat-set insert, Ø4 hole | floor → the extension's front columns, in front of the plate |
| 1 | SK6812 or WS2812B strip, 144 LEDs/m (≤ 12 mm wide), 2 LEDs cut off it | the logo's light box, on its floor |
| 1 | three-wire lead, ~25 cm, and a 3-pin socket for J3 | J3 (5 V, data, GND) to the strip's input end |
| 1 | DB25 panel-mount connector + 2 x 4-40 jack screws | rear wall |
| *or* 1 | DB25 pigtail (molded plug, bare wires), `port_insert.stl`, 2 x M2 x 3 heat-set inserts, 2 x M2 x 5 screws, a zip tie, a 2 x 13 Dupont housing and 25 crimp pins | rear wall, to J2 |
| *or* 1 | the custom keyboard cable (docs/cable), `port_insert_split.stl`, 2 x M2 x 3 heat-set inserts, 2 x M2 x 5 screws, a zip tie | rear wall, to J2 |
| 6 | rubber bumper feet, ≤ 12 mm | underside |
| 1 | USB-C cable, plug overmold ≥ 15 mm | rear wall to J1 (wired use) |
| 1 | USB-C screw panel mount on a JST-PH lead with 5.1 k CC pull-downs (Adafruit #6153) | rear wall power port, red to J2 pin 7, black to GND |
| 1 | 2.4 GHz adhesive flex antenna with a **W.FL / MHF III (MHF3, IPEX3)** plug, not U.FL, e.g. [Pants for Birds 050240003](https://pantsforbirds.com/product/2-4ghz-flex-wifi-antenna/) (5 cm lead) | for WiFi: inside of the left side wall, low and level with the ESP32, plugged into U1 before the plate goes down |
| 4 | M2.5 x 6 screw (self-tapping into the standoffs) | battery board, if the bay is turned on |
| 1 | short USB-C cable or right-angle adapter | battery board's inside port to J1, if the bay is turned on |
| 1 | foam strip or hook-and-loop tape | holds the cell in its tray, if the bay is turned on |

Assembly order: fit inserts → join tray halves (drop the left half's tongue into the right
half's pocket; a drop of CA glue on the lap is optional) → lower the plate/PCB onto the pins
and bosses, fit the four rear wafer-head screws → route the cable → glue the two bezel halves
(a thin bead on the right half's lap, lay both halves face-down on a flat surface and slide
the left half's lap over it so the tops are flush, and wipe the squeeze-out before it sets) → stick the logo's LED strip in its box and run its lead to J3 →
drop the logo insert into its recess in the bezel's underside (the bezel face down) → lay the
bezel on, columns through the plate slots, press the front until the four hooks click →
thirteen screws from below → feet.

## Lit logo

The C= logo is its own part, `logo_light.stl`, lit from below by two LEDs on J3, the external
LED header at the end of the board's LED chain.

* **Why the case is deeper.**  Under the old logo position is the plate, 0.3 mm below the
  bezel, so no light could reach it.  `logo_light = true` moves the front wall 18 mm forward
  (`front_ext`, derived from the logo's size), so the logo sits in front of the plate's edge
  over open tray, 13 mm above the floor.
* **The light box.**  Under the logo, walls rise from the floor to the bezel: the case's own
  front and left walls, a rear wall 0.4 mm in front of the plate's edge, and a right wall.
  The inside is about 20 x 18 mm.  The plate's front ledge and left side ledge stop short of
  it.  A 6 x 4 mm notch at the floor in its rear wall, at the right end, lets the strip's
  wires in from under the board.  A white or light filament for the tray, or a strip of white
  tape inside the box, makes it brighter.
* **The insert.**  A flange the size of the box's top, 1.2 mm thick, sits in a recess in the
  bezel's underside, and the logo stands up from it through a hole in the bezel (0.1 mm
  clear all round), flush with the top.  Drop it in with the bezel face down; the box's rear
  and right walls hold it up once the bezel is on, so it needs no glue.  Print it face down
  in a translucent white or natural PETG.  The top 0.6 mm is colour: load `logo_light.stl`,
  `logo_light_blue.stl` and `logo_light_red.stl` as one object and give the two colour parts
  blue and red.  Thin coats of colour let the light through; the gap between the two flags
  stays white and lights up as a line.  `light_skin = 0` leaves the colour out, for an
  insert in one filament.
* **The LEDs.**  Two LEDs cut from a 144/m SK6812 or WS2812B strip (14 mm long, ≤ 12 mm
  wide), stuck on the box's floor under the logo with the strip's own tape, data arrow
  pointing away from the notch.  Wire the strip's input end to J3: pin 1 5 V, pin 2 data
  (out of the last key LED), pin 3 GND.  The lead runs under the board from J3 (rear right
  of the main block) to the front-left corner and in through the notch.  J3's 5 V is
  switched with the rest of the LEDs, so the logo turns off with them.
* **Firmware.**  The two LEDs are pixels 93 and 94 of the chain.  The LED count
  defaults to 94, which includes them; a board with 92 saved from older firmware needs `N`
  twice on the serial console.  The firmware keeps those two
  steady white, at the pattern's brightness, whatever the keys do; they go dark when the
  pattern is off.  The 500 mA current cap covers them too.
* **Trying it first.**  `corner_test_tray.stl` and `corner_test_bezel.stl` are the case's
  front-left corner around the box and the logo, about 31 x 38 mm: print them with the
  insert to check the insert's fit, the strip's fit and how even the light is, before
  printing the whole case.

## DB25 pigtail insert

Instead of a DB25 panel connector, the rear port can take a **pigtail**: a cable with a molded
DB25 plug on the outside end and bare wires inside.  [`stl/port_insert.stl`](stl/port_insert.stl)
plugs the DB25 cutout from outside, flush with the wall's inside face, with a flange over the
cutout; the cable runs through its middle, and a collar on the inside has a groove for a zip
tie, so a pull on the cable stops at the insert rather than the wires.  It fits a tray already
printed for a panel connector:

* **Two M2 heat-set inserts** (M2 x 3 mm, for a 3.2 mm hole) press into the cutout's two
  jack-screw holes from outside, flush with the wall's outside face.
* **Two M2 x 5 screws** go through the flange into them.
* Print the insert flange-down (as exported), so the visible face is the bed side.
* **For a cable with both ends already on** (the custom cable in [docs/cable](../docs/cable),
  whose 2 x 13 housing won't pass the 7.4 mm cable hole), print
  [`stl/port_insert_split.stl`](stl/port_insert_split.stl) instead: the same insert cut in two
  through the cable hole.  Feed the housing in through the empty DB25 cutout and plug it onto
  J2, close the two halves round the cable from outside with one M2 screw each, then pull a zip
  tie tight in the collar's groove.  Each cut face is 0.2 mm short, so the closed hole is the
  cable's diameter and grips it.  Print both halves flange-down, as exported.
* Set `pi_cable_d` to your cable's diameter (default 7.0 mm; up to about 8.3 mm fits, set by the collar clearing the board above it, and the model checks it)
  and `make` to regenerate it.

Inside, the bare wires go to J2 on the board.  J2 is a 2 x 13 shrouded header, so the easy
termination is a 2 x 13 Dupont housing with a crimped female pin on each wire, plugged onto J2.
J2's pin *n* is the same as conductor *n* of an IDC ribbon (see
the C128 WiFiKey's [`bench/README.md`](https://github.com/steveed/c128-wifikey/blob/main/bench/README.md)), so the wiring is:

| DB25 pin | J2 pin | signal |
|---|---|---|
| 1 | 1 | GND |
| 2 | 3 | (not used) |
| 3 | 5 | RESTORE |
| 4 | 7 | +5 V: leave the DB25 pin 4 wire out, and crimp the case's USB-C power port here instead (rev 3 on a 128DCR, [docs/rev3-power-bodge.md](../docs/rev3-power-bodge.md)) |
| 5 | 9 | ROW3 |
| 6 | 11 | ROW6 |
| 7 | 13 | ROW5 |
| 8 | 15 | ROW4 |
| 9 | 17 | ROW7 |
| 10 | 19 | ROW2 |
| 11 | 21 | ROW1 |
| 12 | 23 | ROW0 |
| 13 | 25 | COL0 |
| 14 | 2 | COL6 |
| 15 | 4 | COL5 |
| 16 | 6 | COL4 |
| 17 | 8 | COL3 |
| 18 | 10 | COL2 |
| 19 | 12 | COL1 |
| 20 | 14 | COL7 |
| 21 | 16 | K0 |
| 22 | 18 | K1 |
| 23 | 20 | K2 |
| 24 | 22 | 40/80 |
| 25 | 24 | CAPS LOCK |

J2 pin 26 is unused.  Pigtail wire colors aren't standard: meter each wire to its DB25 pin
before crimping, and check +5 V (J2 pin 7, from the case's USB-C port) and GND (J2 pin 1)
before the first power-up.

## Things to measure before you print

The bezel has one opening per key group, like the original C128 top case: the four top-row
groups, the main block (with the spacebar notch) and the numeric keypad.  Their outlines are
derived from the switch positions in the PCB, assuming caps are 19.05 mm per unit, with the
spacebar at 9u (`space_cap_w`).  `key_clear` (1.2 mm) is the gap between every cap edge and the
bezel.  Set `group_openings = false` for a single large opening instead.

The bezel top sits 3.9 mm above the plate.  Measured on a built
keyboard with original C128 caps on Outemu mid-low switches, the keycap skirts sit 6.3-7.2 mm
above the plate at rest and 3.8-4.6 mm when pressed, so pressed caps reach about level with
the bezel top, inside the openings, which have `key_clear` around every cap.  If you
use different caps or switches, check that and adjust `bezel_t` / `bezel_gap`.

## Parameters worth knowing

Everything is at the top of the `.scad`.  The ones you're most likely to touch:

* `tilt` — typing angle (0 works too).
* `under_pcb` — clearance under the PCB at the front wall; raise it if you need room for
  a cable adapter board.
* `tray_split_x`, `bezel_split_x` — move the joints; keep every half under ~250 mm (the
  left bezel half is `bezel_lap` longer than the split position suggests).
* `joint_clear`, `bezel_lap`, `lap`, `lap_w` — the joints' clearance and lap lengths.  Print the
  joint tests after changing them.
* `rear_port`, `port_x` — connector style and position.
* `insert_d` — set to 2.6 to skip heat-set inserts and self-tap everything.

Preview a region of the assembled case with e.g.
`openscad -D 'crop=[-195,40,-130,90]' -D 'show=["tray"]' c128d_case.scad`.

## Front snap hooks

Nothing else fastens the bezel to the tray along the front edge between the two corner
columns, and the tray is only 18 mm tall there, so four snap hooks do it (`front_hooks`).
The bezel skirt grows into four cantilever tabs (10 x 1.2 mm, 11 mm long) that hang down
inside the front wall; a 45° catch on each tab's outer face snaps into a 1 mm blind pocket in
the wall, and the front ledge is relieved behind each tab so it can flex inward on the way in.
Two tabs sit either side of the tray lap joint on the same bezel half, so the bezel also pins
the two tray halves together.  Nothing shows on the outside, and a firm lift at the front
releases them (the catch's top face is set by `hook_release`).  Estimated bending strain is about 0.9 %, fine
for PETG and ASA; for PLA drop `hook_bump` to 0.6.

If the fit needs adjusting, the knobs are in the `.scad`; change, `make`, reprint the front
bezel half:

* won't snap in or needs too much force: raise `hook_clear` (0.25 -> 0.35) or lower `hook_bump`;
* loose or rattles: raise `hook_preload` (0.1 -> 0.2), or raise `hook_bump` by 0.1;
* clicks but the front edge won't seat flat: lower `hook_preload` toward 0;
* tab feels stiff or whitens: lengthen `hook_len` (up to ~11.5; the floor is 12.6 below the
  plate) or thin `hook_t` to 1.0;
* catch shears off: thicken `hook_t` to 1.4 and raise `hook_len` to keep the strain down;
* engages but never clicks, and holding force is marginal: two knobs, in this order.
  `hook_release` steepens the catch's top face (45 is symmetric and lifts off easily; 55 is
  the current setting; 60-70 holds much harder and still lifts off; 90 is permanent).
  `hook_guide = true` adds a rib behind each tab that only leaves it the room the catch
  needs, so the tab has to bend and snaps back instead of leaning away into the open cavity.
  The rib makes disassembly harder, so try the release angle first. I have not tried the hook_guide
  version as I feel like it would break when trying to disassemble.

Tab positions are `hook_x`; keep them off the tray lap joint (x -6..4) and the bezel split
(x = 30), and away from the front corner columns.


## Roadmap: toward the original look

I like the look of the original keyboard case, this one is a bit square. It does the job but I think
we could make it look a lot nicer. OG 128D keyboard (`docs/c128d-keyboard-reference.jpg`):

1. **Big soft edges.**  *Done:* 12 mm vertical corners and rounded top and bottom edges
   (`corner_r`, `edge_r`, `base_r`).  The bezel is only 3.6 mm thick, which caps its top round
   at about 2 mm; a thicker, softer top edge comes with item 2's deeper front deck.
2. **Wide, sloped front deck.**  The original has a broad front bezel that falls away to a
   thin lip; ours is a narrow rim.  Extend tray and bezel forward 20 to 25 mm and slope the
   deck.  Footprint grows to about 435 x 170 mm, still fits the 256 mm bed.
3. **Rear brow.**  The case rises behind the function-key row and carries the model badge.
   Our plate is flat, so this is a taller rear bezel region that rises *behind* the top row,
   not over it, with a sloped transition (keep it under 45° so it still prints face down) and
   a recess on the right for a "commodore 128D" label. The we need badgeman to make us a badge.
4. **Shell seam.**  Turn the tray/bezel joint into a deliberate parting line: a small step
   at the seam and the tray walls drafted inward a few degrees below it, like the molded
   bottom shell. I am on the fence about this? Probably not worth it.
5. **Rear fold-out legs.**  The 128D keyboard's legs are at the rear and lift the back, like
   most keyboard feet, but they are mounted on the *sides* of the case rather than
   underneath, so they stay visible when folded.  They pivot up and down about a
   cross-axis pin like any keyboard foot.  Two printed legs on pin hinges in recesses in
   the rear side walls, with a detent.  New parts; the tilt parameter then becomes the
   "legs folded" angle. Currently this case is angled up because it has the db25 slot, so legs
   that lift it up would be a bit off.
6. **Color and finish.**  Warm beige or light gray filament. Polar filament has a nice retro shade:
   [Retro Platinum](https://polarfilament.com/products/open-beta-experimental-retro-platinum-petg-1kg-1-75mm)
