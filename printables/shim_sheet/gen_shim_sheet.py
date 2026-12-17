#!/usr/bin/env python3
"""Generate the one-piece switch shim sheet for the rev 3 board as an OpenSCAD file.

The Outemu mid-height switch's lower housing is 1 mm shorter than a standard MX switch's, so
with the plate at the standard 5 mm above the PCB every switch needs a 1 mm shim between its
housing and the board.  On rev 3 the shim also gives the per-key SK6812 MINI room: the LED is
3.5 mm square but the switch's LED opening is only 2 mm front to back, so the front 1.5 mm of
the LED sits under the housing, which stands just 1 mm off the board without a shim.

Ported from the rev 2.3 sheet (the-c128-keyboard-project, printable_parts/shim_sheet).  Every
opening comes from the board file, nothing is typed in by hand:
  * switch holes: center post, the two pegs, the two MX pins;
  * an LED window on every key, over the LED body and its pads, in the LED's own rotation;
  * stabilizers: one rectangle round each stabilized key's PCB-mount stabilizer holes (the
    housings sit on the board), which also takes the sheet out from under that switch;
    use the loose "single" shim there;
  * windows over the through-hole pins of every other part (connectors, headers), which come
    through to the switch side;
  * the board's own holes, and the plate's holes that land on the board.

Run:  make -C printables/shim_sheet   (or `make shim` at the top)
"""
import json
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
PCB = os.path.join(ROOT, "pcb", "C128-keyboard-rev3.kicad_pcb")
LAYOUT = os.path.join(ROOT, "layout", "switches.json")            # rev 2.3 frame
PLATE = os.path.join(ROOT, "pcb", "plate", "plate_features.json")  # rev 2.3 frame
OUT = os.path.join(HERE, "shim_sheet.scad")

# --- clearances (mm) -------------------------------------------------------------------
THICKNESS   = 1.0      # the shim height: mid-height switch shortfall
INSET       = 1.5      # sheet edge inside the PCB edge
HOLE_CLEAR  = 1.2      # added to every switch drill: room for the pin and any solder that wicks up
LED_BODY    = 3.5      # SK6812 MINI, square
LED_CLEAR   = 0.4      # all round the LED body and its pads
PIN_CLEAR   = 1.5      # round the pads of other through-hole parts (solder fillets on this side)
STAB_SIDE   = 5.2      # stabilizer window reaches this far outside each stabilizer hole center (housing + 1)
STAB_MARGIN = 1.0      # and this far beyond the stabilizer holes front and back
STAB_KEEP_TILE = False # True: keep the 14 mm square under a stabilized switch, tied on by a bridge.  Off: the
                       # keypad Enter's window runs off the board edge, so its square would float; use singles
STAB_BRIDGE = 8.0      # width of that bridge, on the side away from the LED, between the stabilizer housings
STAB_HOUSING = 3.4     # half the width of a stabilizer housing, for the clearance check
TILE        = 14.0     # switch footprint under the housing
PLATE_HOLE_CLEAR = 1.0 # plate holes that fall on the board (case pegs) get this much more
EDGE_HOLE_CLEAR  = 0.75
BED         = 250.0    # usable print width; every panel must be narrower
PANELS      = 3        # the sheet is printed in this many pieces, cut between keys
# the test piece: the keypad's 0 and Enter (both stabilized, one turned) and the row above
TEST_KEYS   = ("SW22", "SW54")
TEST_MARGIN = 2.0
SINGLE_REF  = "SW1"    # the loose shim is cut from this key's footprint


def rot_pt(px, py, deg):
    """KiCad footprint rotation: counter-clockwise on screen in its y-down frame."""
    a = math.radians(deg)
    return (px * math.cos(a) + py * math.sin(a), -px * math.sin(a) + py * math.cos(a))


def load_board():
    s = open(PCB, encoding="utf-8").read()
    parts = []
    for b in re.split(r"\n\t\(footprint ", s)[1:]:
        ref = re.search(r'\(property "Reference" "([^"]+)"', b).group(1)
        layer = re.search(r'\(layer "([^"]+)"', b).group(1)
        at = re.search(r"\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)", b)
        pads = []
        for chunk in re.split(r"\(pad ", b)[1:]:
            m = re.match(r'"([^"]*)" (\w+) (\w+)', chunk)
            pat = re.search(r"\(at ([-\d.]+) ([-\d.]+)", chunk)
            size = re.search(r"\(size ([-\d.]+) ([-\d.]+)\)", chunk)
            # only through-hole pads have a drill (the last footprint's text also runs on
            # into the board's vias, which carry drills of their own)
            drill = m.group(2).endswith("thru_hole") and re.search(r"\(drill (?:oval )?([-\d.]+)", chunk)
            pads.append(dict(name=m.group(1), kind=m.group(2), x=float(pat.group(1)), y=float(pat.group(2)),
                             w=float(size.group(1)), h=float(size.group(2)),
                             drill=float(drill.group(1)) if drill else None))
        parts.append(dict(ref=ref, layer=layer, x=float(at.group(1)), y=float(at.group(2)),
                          rot=float(at.group(3) or 0), pads=pads))
    return s, parts


def board_outline(s):
    """Edge.Cuts lines chained into one polygon, plus any Edge.Cuts circles (holes)."""
    segs, circles = [], []
    for g in re.findall(r"\n\t\(gr_\w+\n?(?:[^\n]*\n)*?\t\)", s):
        if '"Edge.Cuts"' not in g:
            continue
        if g.lstrip().startswith("(gr_line"):
            a = re.search(r"\(start ([-\d.]+) ([-\d.]+)\)", g)
            e = re.search(r"\(end ([-\d.]+) ([-\d.]+)\)", g)
            segs.append(((float(a.group(1)), float(a.group(2))), (float(e.group(1)), float(e.group(2)))))
        elif g.lstrip().startswith("(gr_circle"):
            c = re.search(r"\(center ([-\d.]+) ([-\d.]+)\)", g)
            e = re.search(r"\(end ([-\d.]+) ([-\d.]+)\)", g)
            cx, cy = float(c.group(1)), float(c.group(2))
            circles.append((cx, cy, 2 * math.hypot(float(e.group(1)) - cx, float(e.group(2)) - cy)))
        else:
            raise SystemExit(f"unhandled Edge.Cuts shape: {g.split()[0]}")
    near = lambda p, q: abs(p[0] - q[0]) < 0.02 and abs(p[1] - q[1]) < 0.02
    poly = [segs[0][0], segs[0][1]]
    rest = segs[1:]
    while rest:
        for i, (a, b) in enumerate(rest):
            if near(a, poly[-1]) or near(b, poly[-1]):
                poly.append(b if near(a, poly[-1]) else a)
                rest.pop(i)
                break
        else:
            raise SystemExit("Edge.Cuts outline does not close")
    assert near(poly[0], poly[-1]), "outline open"
    return poly[:-1], circles


def place(part, pts):
    return [(part["x"] + rot_pt(x, y, part["rot"])[0], part["y"] + rot_pt(x, y, part["rot"])[1]) for x, y in pts]


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def fmt(p):
    return f"[{p[0]:.4f}, {-p[1]:.4f}]"       # PCB y-down -> OpenSCAD y-up


def main():
    s, parts = load_board()
    outline, edge_holes = board_outline(s)
    switches = [p for p in parts if re.fullmatch(r"SW\d+", p["ref"]) and p["layer"] == "F.Cu"]
    leds = {p["ref"]: p for p in parts if p["ref"].startswith("LED")}
    assert len(switches) == 92 and len(leds) == 92, (len(switches), len(leds))
    by_ref = {p["ref"]: p for p in parts}

    # the layout and plate data are in the rev 2.3 board's frame; the rev 3 board was moved,
    # so find the shift from the switch centers and check it is a pure translation
    lay = {s_["ref"]: s_ for s_ in json.load(open(LAYOUT))["switches"]}
    d = [(by_ref[r]["x"] - v["x"], by_ref[r]["y"] - v["y"]) for r, v in lay.items() if r in by_ref]
    dx, dy = sum(a for a, _ in d) / len(d), sum(b for _, b in d) / len(d)
    rms = math.sqrt(sum((a - dx) ** 2 + (b - dy) ** 2 for a, b in d) / len(d))
    assert rms < 0.01, f"layout frame is not a pure shift of the board (RMS {rms:.3f})"

    holes, windows, stab_windows, tiles, keeps = [], [], [], {}, []
    for sw in switches:
        stab = []
        for p in sw["pads"]:
            if p["drill"] is None:
                continue
            if abs(p["x"]) > 8 or abs(p["y"]) > 8:
                stab.append(p)                     # stabilizer holes: covered by the window below
                continue
            gx, gy = rot_pt(p["x"], p["y"], sw["rot"])
            holes.append((sw["x"] + gx, sw["y"] + gy, p["drill"] + HOLE_CLEAR))
        h = TILE / 2
        tiles[sw["ref"]] = place(sw, box(-h, -h, h, h))
        if stab:
            x0 = min(p["x"] for p in stab) - STAB_SIDE
            x1 = max(p["x"] for p in stab) + STAB_SIDE
            y0 = min(p["y"] - p["drill"] / 2 for p in stab) - STAB_MARGIN
            y1 = max(p["y"] + p["drill"] / 2 for p in stab) + STAB_MARGIN
            stab_windows.append((sw["ref"], place(sw, box(x0, y0, x1, y1))))
            # the switch sits in the middle, so the square under it is clear of the stabilizer
            # housings and of the wire (which runs over the plate, not down at the board)
            inner = min(abs(p["x"]) for p in stab) - STAB_HOUSING
            assert inner >= max(h, STAB_BRIDGE / 2) + 0.5, (sw["ref"], inner)
            b = STAB_BRIDGE / 2
            keeps.append((sw["ref"], tiles[sw["ref"]]))
            keeps.append((sw["ref"], place(sw, box(-b, y0 - 1, b, -h + 0.5))))

    for led in leds.values():
        hx = max(LED_BODY / 2, max(abs(p["x"]) + p["w"] / 2 for p in led["pads"])) + LED_CLEAR
        hy = max(LED_BODY / 2, max(abs(p["y"]) + p["h"] / 2 for p in led["pads"])) + LED_CLEAR
        windows.append(place(led, box(-hx, -hy, hx, hy)))

    # through-hole pins of everything else poke through to the switch side
    pin_windows = []
    for p in parts:
        if re.fullmatch(r"SW\d+", p["ref"]) and p["layer"] == "F.Cu":
            continue
        th = [q for q in p["pads"] if q["drill"] is not None]
        if not th:
            continue
        pts = []
        for q in th:
            r = max(q["w"], q["h"]) / 2 + PIN_CLEAR
            pts += place(p, [(q["x"] - r, q["y"] - r), (q["x"] + r, q["y"] + r)])
        xs, ys = [a for a, _ in pts], [b for _, b in pts]
        pin_windows.append((p["ref"], box(min(xs), min(ys), max(xs), max(ys))))

    # holes: the board's own, and plate holes that land on the board (pegs through the plate)
    def inside(x, y, poly=outline):
        c = False
        for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
            if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
                c = not c
        return c
    extra = [(x, y, dia + EDGE_HOLE_CLEAR) for x, y, dia in edge_holes]
    for f in json.load(open(PLATE))["features"]:
        if f["kind"] == "hole" and inside(f["x"] + dx, f["y"] + dy):
            extra.append((f["x"] + dx, f["y"] + dy, f["d"] + PLATE_HOLE_CLEAR))

    # panel split.  The rows are staggered, so no straight vertical line misses every switch
    # tile; each cut jogs between rows instead: in each row it runs through the gap between two
    # tiles nearest its target, and it steps sideways in the band between rows.
    xs = [p[0] for p in outline]
    bx0, bx1 = min(xs), max(xs)
    rows = {}
    for sw in switches:
        rows.setdefault(round(sw["y"] * 2) / 2, []).append(sw)
    row_ys = sorted(rows)

    def stepped_cut(target):
        bands, x_prev = [], None
        for i, ry in enumerate(row_ys):
            tiles_x = sorted(sw["x"] for sw in rows[ry])
            clear = lambda x: min(abs(x - t) for t in tiles_x) >= TILE / 2 + 1.5
            gaps = [((a + b) / 2, b - a - TILE) for a, b in zip(tiles_x, tiles_x[1:])]
            gaps = [g for g in gaps if g[1] >= 3.0 and abs(g[0] - target) < 40]
            if x_prev is not None and clear(x_prev):
                x_cut = x_prev                       # keep the cut straight where it can be
            elif gaps:
                x_cut = min(gaps, key=lambda g: abs(g[0] - target))[0]
            else:                                    # no gap near the target in this row
                x_cut = min((target + k for k in range(-40, 41)), key=lambda x: (not clear(x), abs(x - target)))
            assert clear(x_cut), (ry, x_cut)
            x_prev = x_cut
            y_from = -1000 if i == 0 else (row_ys[i - 1] + ry) / 2
            y_to = 1000 if i == len(row_ys) - 1 else (ry + row_ys[i + 1]) / 2
            bands.append((x_cut, y_from, y_to))
        return bands

    cut_lines = [stepped_cut(bx0 + k * (bx1 - bx0) / PANELS) for k in range(1, PANELS)]
    edges = [[(bx0 + INSET, None)] * len(row_ys)] + [[(b[0], None) for b in c] for c in cut_lines] \
        + [[(bx1 - INSET, None)] * len(row_ys)]
    widths = []
    for a, b in zip(edges, edges[1:]):
        assert all(x1[0] - x0[0] > 20 for x0, x1 in zip(a, b)), "cuts cross"
        widths.append(max(x1[0] for x1 in b) - min(x0[0] for x0 in a))
    assert max(widths) < BED, widths

    # test piece: round the two test keys' stabilizer windows, extended up one row
    tw = [p for r, w in stab_windows if r in TEST_KEYS for p in w]
    tx0, tx1 = min(p[0] for p in tw) - TEST_MARGIN, max(p[0] for p in tw) + TEST_MARGIN
    ty0, ty1 = min(p[1] for p in tw) - 19.05, max(p[1] for p in tw) + TEST_MARGIN
    test_box = box(tx0, ty0, tx1, ty1)

    # the loose shim: one key's tile with its holes and LED window, centered on the origin
    one = by_ref[SINGLE_REF]
    one_led = leds["LED" + SINGLE_REF[2:]]
    assert one["rot"] == 0 and one_led["rot"] == 0
    shift = lambda pts: [(x - one["x"], y - one["y"]) for x, y in pts]
    single_holes = [(x - one["x"], y - one["y"], dia) for x, y, dia in holes
                    if abs(x - one["x"]) < TILE / 2 and abs(y - one["y"]) < TILE / 2]
    single_window = shift(windows[list(leds).index(one_led["ref"])])

    L = []
    L.append(f"""// GENERATED by printables/shim_sheet/gen_shim_sheet.py from pcb/C128-keyboard-rev3.kicad_pcb
// (and plate holes from pcb/plate/plate_features.json).  Do not edit; edit the generator.
//
// One-piece {THICKNESS} mm shim sheet for Outemu mid-height switches on the rev 3 board.
// Coordinates are PCB millimeters with y flipped, so the sheet prints as seen from above.
//
//   part = "panel1" .. "panel{PANELS}" | "full" | "test" | "single"
//     panelN      the {PANELS} panels, left to right, cut between keys
//     full        the whole sheet, for beds over {bx1 - bx0 - 2 * INSET:.0f} mm
//     test        a small piece over the keypad's 0 and Enter and the row above, for a fit check
//     single      one loose 14 mm shim, for the stabilized keys the sheet leaves bare
part = "full";
thickness = {THICKNESS};
stab_keep_tile = {"true" if STAB_KEEP_TILE else "false"};
$fn = 32;

pcb_outline = [{", ".join(fmt(p) for p in outline)}];
// stepped cuts, west to east: [x, y_top, y_bottom] per row band (OpenSCAD y-up)
cuts = [{", ".join("[" + ", ".join(f"[{x:.3f}, {-yf:.3f}, {-yt:.3f}]" for x, yf, yt in c) + "]" for c in cut_lines)}];
test_box = [{", ".join(fmt(p) for p in test_box)}];
""")
    L.append("holes = [  // x, y, diameter\n" + "\n".join(f"  [{x:.4f}, {-y:.4f}, {dd:.3f}]," for x, y, dd in holes + extra) + "\n];\n")
    L.append("led_windows = [\n" + "\n".join("  [" + ", ".join(fmt(p) for p in w) + "]," for w in windows) + "\n];\n")
    L.append("pin_windows = [\n" + "\n".join(f"  [{', '.join(fmt(p) for p in w)}],  // {r}" for r, w in pin_windows) + "\n];\n")
    L.append("stab_windows = [\n" + "\n".join(f"  [{', '.join(fmt(p) for p in w)}],  // {r}" for r, w in stab_windows) + "\n];\n")
    L.append("stab_keeps = [  // the square under each stabilized switch and its bridge\n" + "\n".join(f"  [{', '.join(fmt(p) for p in w)}],  // {r}" for r, w in keeps) + "\n];\n")
    L.append("single_holes = [\n" + "\n".join(f"  [{x:.4f}, {-y:.4f}, {dd:.3f}]," for x, y, dd in single_holes) + "\n];\n")
    L.append(f"single_led = [{', '.join(fmt(p) for p in single_window)}];\n")
    L.append(f"""
module sheet_2d() {{
    difference() {{
        offset(delta = -{INSET}) polygon(pcb_outline);
        for (h = holes) translate([h[0], h[1]]) circle(d = h[2]);
        for (w = led_windows) polygon(w);
        for (w = pin_windows) polygon(w);
        // stabilizers: a plain rectangle round each one, optionally keeping shim under its switch
        difference() {{
            for (w = stab_windows) polygon(w);
            if (stab_keep_tile) for (t = stab_keeps) polygon(t);
        }}
    }}
}}

module single_2d() {{
    difference() {{
        square({TILE}, center = true);
        for (h = single_holes) translate([h[0], h[1]]) circle(d = h[2]);
        polygon(single_led);
    }}
}}

// everything east of cut k (k = 0 is everything; k = len(cuts) + 1 is nothing)
module east_of(k) {{
    if (k == 0) translate([-1000, -1000]) square(3000);
    else if (k <= len(cuts))
        for (b = cuts[k - 1]) translate([b[0], min(b[1], b[2])]) square([1000, abs(b[1] - b[2])]);
}}

module panel_2d(which) {{
    if (which == "full")   sheet_2d();
    for (k = [1 : len(cuts) + 1]) if (which == str("panel", k))
        difference() {{ intersection() {{ sheet_2d(); east_of(k - 1); }} east_of(k); }}
    if (which == "test")   intersection() {{ sheet_2d(); polygon(test_box); }}
    if (which == "single") single_2d();
}}

linear_extrude(thickness) panel_2d(part);
""")
    open(OUT, "w").write("".join(L))
    print(f"wrote {OUT}: {len(holes)} switch holes, {len(windows)} LED windows, {len(stab_windows)} stabilizer "
          f"windows, {len(pin_windows)} pin windows ({', '.join(r for r, _ in pin_windows)}), {len(extra)} other holes")
    print(f"  layout frame shift ({dx:.3f}, {dy:.3f}), RMS {rms:.4f} mm")
    print(f"  {PANELS} panels, widths " + ", ".join(f"{w:.0f}" for w in widths) + f" mm (bed {BED:.0f})")
    print(f"  test piece {tx1 - tx0:.0f} x {ty1 - ty0:.0f} mm")


if __name__ == "__main__":
    main()
