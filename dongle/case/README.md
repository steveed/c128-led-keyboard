# Dongle case

A two-piece printed case for the wireless dongle ([../pcb](../pcb)): a **lid** with the top and
all four walls, and a flat **base** held to it by four M2 screws.  About 81 x 59 x 18.5 mm, plus
the two D shells sticking out of the ends.

![the closed case](preview.png)

## How it goes together

The board with both DB25s soldered on drops into the lid, upside down: each connector's flange
slides down a slot in the lid's end wall, the board's corners rest on four posts, and the base
closes the slots and holds the board from underneath on six posts (its corners, and under each
button).

- **Keyboard end (J3, female):** two 4-40 hex standoffs (female-male, 3/16" hex, the usual
  D-sub jackscrew kind) go through the end wall and J3's flange into a 3/16" hex nut held in a
  pocket behind the flange.  The keyboard cable's thumbscrews screw into them, as on the 128D.
- **Computer end (J2, male):** nothing on the face.  J2's flange has to sit against the tips of
  the 128D's own standoffs, so the face has 6.2 mm clearance notches for them, which also stop
  the dongle twisting; the DB25's friction holds it in.  Each notch runs into the D-shell
  opening, which is open on the lid's print top, so nothing needs supports.  It doesn't screw
  in: jackscrew heads would fit behind the flange (about 0.25 mm from the insulator), but
  there's no way to turn them.  The keyboard end's standoffs sit on the same axis, a thumbwheel
  small enough to fit is out of finger reach, and a ball-end key through the base would mean
  moving the west case screws.  Friction was chosen over that.
- **USB:** the north wall's openings (12.8 x 7.2 for the USB-C, 16.4 x 8.6 for the USB-A) pass
  the plugs' overmolds, so the plugs seat fully.
- **Buttons:** a tab cut free on three sides over each button (MODE, and BOOT / PAIR), thinned
  to 1 mm to bend, with a plunger down to 0.3 mm above the switch.
- **Status light:** a separately printed light pipe (`led_plug`, in clear or white filament).
  Its 4.0 mm shaft goes up through a hole in the top and sits flush with it; its wider body
  rests on the LED inside a shroud.  The LED holds it up against the underside of the top, so
  it's trapped once the base is on.  Its length assumes the LED's top is 1.0 mm above the
  board: check that on the real part.
- **Lettering:** MODE and PAIR over the buttons, and the C= logo with "C128 WIFIKey", inlaid
  0.6 mm into the top as a second colour (`inlay`).  The text is Michroma, from the keyboard
  case's `case/fonts/`.
- **Antenna:** the ESP32 module's antenna overhangs the board's south edge by 5 mm; the case
  leaves 0.55 mm round it and keeps the screws away from it.

## Parts

| Part | Notes |
|---|---|
| [`stl/lid.stl`](stl/lid.stl) | top on the bed, as exported; no supports |
| [`stl/inlay.stl`](stl/inlay.stl) | the lettering and logo, in the lid's print frame: add it to the lid as a part of the same object and give it the second colour (AMS).  It's only the first three layers, so few filament changes |
| [`stl/led_plug.stl`](stl/led_plug.stl) | the light pipe, top down; clear or white filament |
| [`stl/base.stl`](stl/base.stl) | as exported; no supports |
| 4 x M2 x 3 heat-set inserts | into the lid's corner columns, from the open side |
| 4 x M2 x 5 screws | through the base |
| 2 x 4-40 hex standoffs, female-male, 3/16" hex | J3's end, from outside |
| 2 x 4-40 hex nuts, 3/16" | behind J3's flange, in the lid's pockets |

Assembly: press the inserts into the lid; put the nuts in their pockets; drop the light pipe
into its hole, shaft first; lower the board in, flanges into their slots; screw the standoffs in through J3's flange into the nuts; then the
base and its four screws.

## Building and checking

`make` here (or `make dongle-case` at the top) rebuilds the STLs and the preview in the
openscad container.  The lettering is Michroma, from the keyboard case's `case/fonts/`, and the
C= logo is the keyboard badge's (`cbm_logo2d` in `case/c128d_case.scad`).

The case is checked against the board's own parts: `make models` exports each part's 3D model
from KiCad (kicad container) into `build/dongle-case/parts/`, untracked, and `make check`
intersects the hulled models, the board and simple blocks for the DB25s (from FCI
C-DSUB-0064, which have no models) with the lid and the base.  It should come back empty, or a
few zero-volume contacts where the posts touch the board and the light pipe rests on the LED.
LED1 and F1 have no 3D model in the library; `check.scad` stands in a block for each.

Frame: X east, Y north, Z = 0 the board's top face (KiCad x - 100, 125 - KiCad y), so the board
is X 0..65, Y 0..45.
