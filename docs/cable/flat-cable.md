# Internal keyboard cable for a flat C128

How to make the cable that joins J2 on the keyboard to the motherboard of a flat (all-in-one)
C128. One end is an IDC socket pressed onto a ribbon. The other end is 24 crimped contacts in a
3D-printed connector.

This cable hasn't been built yet. Things still to check are marked **check**.

## Wiring

![Wiring diagram: J2 pin n is ribbon wire n; odd wires go to motherboard pins 1 to 13, even wires to pins 14 to 25](flat-cable-wiring.svg)

Ribbon wire *n* is J2 pin *n*, with the red stripe on wire 1. The motherboard header has D-sub
spacing, so the wires reach it in order and none of them cross.

| Wire / J2 | Motherboard | Signal | | Wire / J2 | Motherboard | Signal |
|---|---|---|---|---|---|---|
| **1** | **1** | **GND** | | 2 | 14 | COL6 |
| 3 | 2 (key) | cut back, not used | | 4 | 15 | COL5 |
| 5 | 3 | RESTORE | | 6 | 16 | COL4 |
| **7** | **4** | **+5 V** | | 8 | 17 | COL3 |
| 9 | 5 | ROW3 | | 10 | 18 | COL2 |
| 11 | 6 | ROW6 | | 12 | 19 | COL1 |
| 13 | 7 | ROW5 | | 14 | 20 | COL7 |
| 15 | 8 | ROW4 | | 16 | 21 | COL8 (K0) |
| 17 | 9 | ROW7 | | 18 | 22 | COL9 (K1) |
| 19 | 10 | ROW2 | | 20 | 23 | COL10 (K2) |
| 21 | 11 | ROW1 | | 22 | 24 | 40/80 |
| 23 | 12 | ROW0 | | 24 | 25 | CAPS LOCK |
| 25 | 13 | COL0 | | 26 | none | cut back, not used |

## Parts

| Qty | Part | Example |
|---|---|---|
| 1 | 2 x 13, 2.54 mm IDC socket with strain relief | Amphenol 71600-026LF |
| 1 | 26-way ribbon, 1.27 mm pitch, 28 AWG stranded | 3M 3365/26 |
| 24 + 15 spare | female KK-style crimp contact with a locking tang, 28 AWG | Molex 08-50-0114 |
| 1 | printed motherboard connector | [`connector_motherboard_side.stl`](https://github.com/jflitton/the-c128-keyboard-project/blob/HEAD/printable_parts/connector_motherboard_side.stl) |

**Check** one contact before crimping them all: it has to slide into the printed connector
(pockets about 1.7 x 1.8 mm), lock in the side window, and grip a motherboard pin.

Tools: an open-barrel crimper that handles 28 AWG (such as an Engineer PA-09), a small vise with
flat jaws, a 28 AWG stripper, flush cutters and a multimeter.

## 1. Find pin 1 on the motherboard

Do this first, because the diagram can't tell you which way round your header sits.

1. With the computer off and unplugged, find the row of 13. Pin 2 is the key position, so pin 1
   should be the end pin next to it.
2. Check that pin 1 has continuity to ground, for example the RF modulator's metal case.
3. Turn the computer on and measure from pin 1 to pin 4. It should read about +5 V. Don't let the
   probe bridge two pins.
4. Turn it off. Mark pin 1 on the motherboard and take a photo.

If the readings don't match, stop and work out the header's pinout before going on.

## 2. Measure and cut the ribbon

Route the ribbon from J2 to the motherboard header with the keyboard in place. Leave enough slack
to lift the keyboard out and turn it over while it's plugged in, plus about 50 mm for the crimped
end. Cut it square.

**Check** the height: a mated IDC socket needs about 9 mm under the keyboard. If there's no room
and J2's header isn't fitted, the ribbon can be soldered straight into J2's pads instead, wire
*n* to pad *n*.

## 3. Press on the IDC socket

1. Slide the ribbon into the socket with the **red stripe at the pin 1 triangle**. Look for a
   polarizing bump on the socket, and check that it will meet the notch in J2.
2. Line the wires up with the contacts, square to the socket, with the cut end flush.
3. Squeeze it in the vise slowly and evenly until the cover clicks down at both ends. Don't use
   ordinary pliers, which press one end first.
4. Fold the ribbon back over the cover and snap on the strain relief.

## 4. Prepare the other end

1. Split the last 40 to 50 mm into single wires. Cut along the grooves, not into the insulation.
2. Cut wires **3** and **26** back to where the split starts, and cover their ends with
   heat-shrink or tape.
3. Label the wires, or work in order from the red stripe. All the others are the same color.

## 5. Crimp the contacts

![A contact before and after crimping: the inner wings grip bare copper, the outer wings grip insulation](flat-cable-crimp.svg)

Practice on scrap ribbon until three in a row pass the tug test. Then, for each wire:

1. Strip about 2.5 to 3 mm, enough to fill the inner wings. If any strands are cut, trim the wire
   and strip it again. Twist the strands lightly and don't tin them: solder makes a crimp loosen.
2. Lay the wire in the contact, with bare copper in the inner wings and insulation in the outer
   wings.
3. Crimp the **inner wings** with the open side facing the tool's curled (M-shaped) die, so the
   wings roll down into the copper. Start one die size too big, then go down until it's tight.
4. Crimp the **outer wings** the same way, usually in a bigger die. They should hold the
   insulation without cutting through it.
5. Check that no strands stick out, the contact is straight, and the socket and locking tang
   aren't crushed.
6. Tug gently. If the wire moves, cut the contact off and use a new one.

## 6. Fill the printed connector

1. Hold the connector with the **wire side** toward you: the larger openings, where the contacts
   go in. The numbering here is a mirror image of the side that meets the motherboard.
2. Hold it over the motherboard header the way it will plug in, and mark pin 1 on the connector to
   match your mark on the board.
3. Push each contact in with its tang toward the side window, until it clicks. Pull back lightly
   to check.
4. Follow the table: **odd wires in the row of 13, even wires in the row of 12**. Leave position
   2 empty.

To remove a contact, press its tang in through the window with a needle and pull the wire.

## 7. Test before connecting the keyboard

With both ends unplugged:

- [ ] All 24 wires in the table beep from end to end.
- [ ] No wire beeps to either of its ribbon neighbors.
- [ ] Wire 1 (GND) and wire 7 (+5 V) aren't shorted to each other or to any other wire.

Then, with the computer off, plug in the **motherboard end only**. Turn the computer on and
measure at the loose IDC socket:

- [ ] Position 7 reads about +5 V, with the black probe in position 1.

Turn the computer off, plug the socket into J2, and turn it on again. If the picture doesn't come
up or anything gets warm, turn it off straight away and repeat the checks.

**Current:** wires 1 and 7 carry the whole keyboard's supply, and each is good for about 1 A. The
firmware's 500 mA LED limit keeps it well inside that.
