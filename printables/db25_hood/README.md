# Right-angle hood for the keyboard cable's D-sub plug

The keyboard cable ([docs/cable](../../docs/cable), drawing C128-KBC-001) comes from the
cable maker with a bare 25-pin D-sub plug and no hood. Right-angle hoods for these are hard to
find now, so this one is printed. It follows the hood on Commodore's own 128D keyboard cable:
58.1 x 18 x 30.6 mm behind the flange, the cable leaving from one end through a ribbed boot near
the back, three grooves round the back edges, and the C= logo pressed into one face.

![the hood on the plug](preview.png)

![from the other side: the logo and the boot](preview_back.png)

## How it goes together

- **Two parts**, split through the cable's centre line, parallel to the flange: `front`, the
  body, whose front face sits against the back of the plug's flange, and `cover`, the back
  panel. Each holds half of the boot and its ribbed bore, so they close around a cable that is
  already terminated at both ends.
- **Two front screws**, M3 (self-tapping) or 4-40, about 8 mm, go in from the front through
  the flange's two holes into the body, as on the original. There are no jackscrews.
- **Three M2.5 x 10 self-tapping screws** from the back hold the cover on: two beside the
  cable at the boot end and one at the other end.
- **The cable leaves from one end.** `exit = 1` (the default) is the right-hand end
  facing the pins with the D's wide edge up, away from contact 1, as on the original;
  `exit = -1` is the other end.

## Before printing

The parameters at the top of [`hood.scad`](hood.scad):

- `rear_body` and `rear_depth` are for a standard B-size D-sub: the insulator behind the
  flange, width x height, and how far it reaches back with its solder cups and heat-shrink.
  They differ between makers, so measure the plug when the cables arrive.
- `cable_d` is the cable's real outside diameter (the drawing allows 6.5-7.5 mm).

`boot_d`, `boot_d2` and `boot_l` (11, 9 and 14 mm) are the boot's size at the hood, at its tip,
and its length, estimated from a photo of the original.

Print `fit_test` first. It is the first 4 mm of the body, a few minutes to print: the plug's
rear body should drop into it, and the screw holes should line up with the flange's holes.

## Printing

| part | orientation |
|---|---|
| front | as exported: front face down, the split face and half the boot on top |
| cover | as exported: back face down, the split face and half the boot on top |
| fit_test | as exported |

No supports. 0.2 mm layers, 4 walls, PETG or PLA. Beige filament matches the computer.

## Assembly

1. Lay the cable in the body's half of the boot, with the plug's rear body in the body and the
   flange against its front face. Fold the wires into the body.
2. Put the cover on and fit its three screws.
3. Fit the two front screws through the flange.

Run `make` here, or `make hood` at the top of the repo, to rebuild the STLs and previews after
changing a parameter. It runs OpenSCAD in the repo's container.
