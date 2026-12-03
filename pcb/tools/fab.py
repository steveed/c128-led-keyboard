#!/usr/bin/env python3
"""Make the JLCPCB order files for the rev 3 board, or the board given: gerbers + drills
(zipped), BOM and CPL.

    docker compose run --rm -e KICAD_CLI=kicad-cli kicad python3 pcb/tools/fab.py [BOARD]

BOARD defaults to pcb/C128-keyboard-rev3.kicad_pcb (the C128 WiFiKey's repository has a copy for
its board, and the corrections below still carry its parts).  Writes fab/ next to the board (not tracked), here pcb/fab/:
  C128-keyboard-rev3-gerbers.zip   copper (4 layers), mask, paste, silk, outline, drills
  C128-keyboard-rev3-bom.csv       Comment, Designator, Footprint, LCSC Part #
  C128-keyboard-rev3-cpl.csv       Designator, Mid X, Mid Y, Layer, Rotation

Settings follow JLCPCB's KiCad guide: Protel extensions, no X2 or netlist attributes, solder
mask subtracted from silk, Excellon drills in mm with PTH and NPTH in separate files, absolute
origin for gerbers, drills and positions alike.  The planes are refilled on a copy first.

The BOM comes from the schematic's LCSC fields.  A part with no LCSC number is not placed by
the fab (the key switches and J2-J4, which the builder solders, and JP1, which is copper only)
and is left out of both the BOM and the CPL; the script lists them, and refuses to write if an
SMD footprint on the board has no number (other than those in HAND, per board), or if DRC
finds an error or anything unconnected.

Rotations: JLCPCB's part models don't all share KiCad's zero orientation, and on the bottom
side they don't follow the maker's package drawing consistently either, so the corrections
are what the placement preview needed (first order, 2026-11-23).  ROT_ADD holds, per
footprint, the degrees added to KiCad's rotation on the bottom side; all parts of one
footprint there sit at the same KiCad rotation, so a correction found on one holds for the
rest.  ROT_ADD_TOP holds the top side's, per LCSC part number, since on the dongle two parts
on one footprint (U4 and U6, both SOT-23-5) needed different turns (the dongle's preview,
2026-11-27; its other top parts and its whole bottom side looked right).  A footprint not listed passes KiCad's rotation through: resistors, capacitors and
the tact switches (all symmetric), the SOT-23s (Q1-Q3, U4), the keyboard's U2 and the LEDs looked right.
A part turned or moved to the other side needs its correction checked again in the preview.
"""
import csv
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
BOARD = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(os.path.dirname(HERE), "C128-keyboard-rev3.kicad_pcb")
PCB = os.path.dirname(BOARD)
NAME = os.path.splitext(os.path.basename(BOARD))[0]
SCH = os.path.join(PCB, NAME + ".kicad_sch")
OUT = os.path.join(PCB, "fab")
# SMD footprints with no LCSC number on purpose: copper only, or soldered by the builder
HAND = {
    "C128-keyboard-rev3": ("JP1",),
    "c128-dongle": ("JP1", "J2", "J3"),       # the DB25s straddle the board edges
}.get(NAME, ())
KC = os.environ.get("KICAD_CLI", "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli")
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"
ROT_ADD = {                       # footprint -> degrees added to KiCad's rotation
    "USB_C_Receptacle_ShouHan_TYPE-C-16P-3MD-040": 180,     # J1: 0 -> 180
    "ESP32-S2-MINI-1U": 180,                                # U1: 180 -> 0
    "LQFP-44_10x10mm_P0.8mm": 90,                           # U3: 0 -> 90
    "SOIC-24W_7.5x15.4mm_P1.27mm": 270,                     # U6: 90 -> 0
    "SOT-23-6": 90,                                         # U7: 0 -> 90
    "CP_Elec_6.3x7.7": 180,                                 # C5: 0 -> 180
    "D_SOD-123": 180,                                       # band on the anode at 0
    "D_SMA": 180,
}
ROT_ADD_TOP = {                   # LCSC number -> degrees, for top-side parts; "right 90" in
    "C500795": 180,               # the preview (clockwise) is 270.  U2 AP7361C, SOT-223
    "C109471": 270,               # U3 CH446Q, LQFP-44
    "C7484": 180,                 # U4 74AHCT1G125, SOT-23-5
    "C150097": 270,               # U5 CH442E, MSOP-10
    "C55136": 270,                # U6 SY6280AAC, SOT-23-5
    "C7519": 270,                 # U7, U8 USBLC6-2SC6, SOT-23-6
}


def run(*args):
    r = subprocess.run([KC, *args], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"fab: kicad-cli {args[0]} {args[1]} failed:\n{r.stdout}{r.stderr}")
    return r.stdout


def copy_project(tmp):
    """The board, project, custom DRC rules and schematic in a scratch folder, planes refilled."""
    for f in (glob.glob(os.path.join(PCB, NAME + ".kicad_p*")) + glob.glob(os.path.join(PCB, NAME + ".kicad_dru"))
              + glob.glob(os.path.join(PCB, "*.kicad_sch"))):
        shutil.copy(f, tmp)
    b = os.path.join(tmp, NAME + ".kicad_pcb")
    board = pcbnew.LoadBoard(b)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(b)
    return b, board


def drc(b, tmp):
    rpt = os.path.join(tmp, "drc.json")
    run("pcb", "drc", "--schematic-parity", "--format", "json", "-o", rpt, b)
    d = json.load(open(rpt))
    errors = [v for v in d["violations"] if v["severity"] == "error"]
    bad = len(d["unconnected_items"]) + len(d.get("schematic_parity", [])) + len(errors)
    if bad:
        for v in errors[:20]:
            print("  ", v["type"], v["description"])
        sys.exit(f"fab: DRC: {len(errors)} errors, {len(d['unconnected_items'])} unconnected, "
                 f"{len(d.get('schematic_parity', []))} parity; fix first")


def bom(tmp):
    raw = os.path.join(tmp, "bom-raw.csv")
    run("sch", "export", "bom", "-o", raw, "--fields", "Reference,Value,Footprint,LCSC",
        "--group-by", "Value,Footprint,LCSC", "--ref-range-delimiter", "", SCH)
    rows, skipped, lcsc_of = [], [], {}
    by_lcsc = {}
    for r in csv.DictReader(open(raw, encoding="utf-8")):
        refs = [x.strip() for x in r["Reference"].split(",") if x.strip()]
        lcsc = r["LCSC"].strip()
        if not lcsc:
            skipped.extend(refs)
            continue
        fp = r["Footprint"].split(":", 1)[-1]
        # one line per LCSC number: JLCPCB rejects a BOM where two lines name the same part
        # (SW93 RESET and SW94 BOOT are both the PTS645)
        row = by_lcsc.get(lcsc)
        if row is None:
            row = by_lcsc[lcsc] = {"Comment": [], "Designator": [], "Footprint": fp, "LCSC Part #": lcsc}
            rows.append(row)
        elif row["Footprint"] != fp:
            sys.exit(f"fab: {lcsc} is on two footprints, {row['Footprint']} and {fp}")
        if r["Value"] not in row["Comment"]:
            row["Comment"].append(r["Value"])
        row["Designator"].extend(refs)
        for ref in refs:
            lcsc_of[ref] = lcsc
    for row in rows:
        row["Comment"] = "/".join(row["Comment"])
        row["Designator"] = ",".join(row["Designator"])
    return rows, skipped, lcsc_of


def pad_center(fp):
    bb = None
    for p in fp.Pads():
        pb = p.GetBoundingBox()
        if bb is None:
            bb = pcbnew.BOX2I(pb.GetPosition(), pb.GetSize())
        else:
            bb.Merge(pb)
    return bb.GetCenter()


def cpl(b, tmp, lcsc_of, board):
    raw = os.path.join(tmp, "pos-raw.csv")
    run("pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both", "-o", raw, b)
    fps = {f.GetReference(): f for f in board.GetFootprints()}
    rows = []
    for r in csv.DictReader(open(raw, encoding="utf-8")):
        ref = r["Ref"]
        if ref not in lcsc_of:
            continue
        fp = fps[ref]
        name = fp.GetFPID().GetLibItemName().wx_str()
        # each side has its own corrections: a footprint's model can be off on one side only
        add = ROT_ADD.get(name, 0) if r["Side"] == "bottom" else ROT_ADD_TOP.get(lcsc_of[ref], 0)
        rot = (float(r["Rot"]) + add) % 360
        x, y = float(r["PosX"]), float(r["PosY"])
        # the fab turns a part about the point given here, and its models sit on the middle of
        # their pads.  Most footprints have their origin there; J1's is at the pad row's edge,
        # 4.8 mm off, so a turn at the fab swings it off the board.  Give the pads' center.
        c = pad_center(fp)
        dx, dy = pcbnew.ToMM(c.x - fp.GetPosition().x), pcbnew.ToMM(c.y - fp.GetPosition().y)
        if abs(dx) > 0.01 or abs(dy) > 0.01:
            x, y = x + dx, y - dy                # the position file's y runs up
        rows.append({"Designator": ref, "Mid X": f"{x:.4f}mm", "Mid Y": f"{y:.4f}mm",
                     "Layer": "Top" if r["Side"] == "top" else "Bottom", "Rotation": f"{rot:g}"})
    return rows


def write_csv(path, rows, fields):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        w.writerows(rows)


def main():
    tmp = tempfile.mkdtemp()
    try:
        b, board = copy_project(tmp)
        drc(b, tmp)
        bom_rows, skipped, lcsc_of = bom(tmp)

        # every SMD part must have a number: the fab places them all
        missing = sorted(f.GetReference() for f in board.GetFootprints()
                         if f.GetAttributes() & pcbnew.FP_SMD and f.GetReference() not in lcsc_of
                         and f.GetReference() not in HAND)
        if missing:
            sys.exit(f"fab: SMD footprints with no LCSC number: {', '.join(missing)}")
        on_board = {f.GetReference() for f in board.GetFootprints()}
        lost = sorted(set(lcsc_of) - on_board)
        if lost:
            sys.exit(f"fab: in the BOM but not on the board: {', '.join(lost)}")

        cpl_rows = cpl(b, tmp, lcsc_of, board)
        if len(cpl_rows) != len(lcsc_of):
            sys.exit(f"fab: CPL has {len(cpl_rows)} parts, BOM {len(lcsc_of)}")

        if os.path.isdir(OUT):
            shutil.rmtree(OUT)
        ger = os.path.join(tmp, "gerbers")
        os.makedirs(ger)
        run("pcb", "export", "gerbers", "-o", ger + "/", "--layers", LAYERS, "--no-x2", "--no-netlist",
            "--subtract-soldermask", b)
        run("pcb", "export", "drill", "-o", ger + "/", "--format", "excellon", "--excellon-units", "mm",
            "--excellon-zeros-format", "decimal", "--excellon-oval-format", "alternate",
            "--excellon-separate-th", "--drill-origin", "absolute", b)
        os.makedirs(OUT)
        files = sorted(os.listdir(ger))
        z = os.path.join(OUT, NAME + "-gerbers.zip")
        # flat, and no macOS extended attributes: a Finder zip's __MACOSX twins confuse uploaders
        with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as zf:
            for f in files:
                zf.write(os.path.join(ger, f), f)
        write_csv(os.path.join(OUT, NAME + "-bom.csv"), bom_rows,
                  ["Comment", "Designator", "Footprint", "LCSC Part #"])
        write_csv(os.path.join(OUT, NAME + "-cpl.csv"), cpl_rows,
                  ["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    top = sum(1 for r in cpl_rows if r["Layer"] == "Top")
    print(f"fab: {len(files)} gerber/drill files -> {os.path.relpath(z)}")
    print(f"fab: BOM {len(bom_rows)} lines, {len(lcsc_of)} parts; CPL {top} top, {len(cpl_rows) - top} bottom")
    print(f"fab: not placed by the fab ({len(skipped)}): "
          + ", ".join(sorted(skipped, key=lambda s: (s.rstrip('0123456789'), int('0' + s[len(s.rstrip('0123456789')):]))))
          [:400])
    return 0


if __name__ == "__main__":
    sys.exit(main())
