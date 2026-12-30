# Spacebar gap covers

Fill the bare plate at each end of a **6.25u** spacebar, where the C128's 9u bar would be.
You need the dual plate (`plate-dual`) or the 9u one: the covers clip into its 9u stabilizer slots.

![preview](preview.png)

(The preview looks up at the right-hand cover from under the plate.)

Each cover lies on the plate, its top level with the printed case's bezel (3.9 mm above the
plate).  Two spring legs hook under the edges of the slot, so there are no screws, and it can
go on or come off a finished keyboard from above.

The board's own 9u stabilizer holes aren't used.  They sit just past the ends of the plate's
slot, under the plate, so nothing put in from above reaches them.

## Files

| File | What |
|---|---|
| `stl/gap_cover_test.stl` | the clip alone, 11 mm wide: **print this first** |
| `stl/gap_cover_left.stl`, `stl/gap_cover_right.stl` | the covers, mirror images |
| `cover.scad` | the model; every dimension is a named constant at the top |

`make gapcovers` at the repository root rebuilds the STLs and the preview.

## Printing

PETG, 0.2 mm layers, 100% infill, with a brim.  **Print them as the STLs lie, standing on the
front edge**, without supports.  That way the layers run along the legs; printed flat, the
legs would snap off at a layer.

## Fitting

1. Take out any 9u stabilizers: the covers use their slots.
2. Push the test piece into a slot.  It should click in, sit flat and not rattle.
   - Won't go in, or cracks: lower `hook` (0.45).
   - Pulls out too easily: raise `hook`.
   - Rattles up and down: raise `hook_z` toward zero.
3. Fit both covers, then press the spacebar at each end and check that it doesn't rub.  If it
   does, raise `bar_gap` (0.6).

To take a cover off, pry it up from the end next to the spacebar.

**Not test-printed yet.**  The dimensions come from `plate-dual.kicad_pcb` and the case model.
A flat C128's case opening hasn't been measured; adjust `key_clear` and `height` to suit.
