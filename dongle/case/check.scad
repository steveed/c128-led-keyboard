// check.scad: what of the dongle case overlaps the board's parts.  Every part's 3D model,
// exported one by one from KiCad (see README), hulled, and intersected with the lid and the
// base; the result should be empty.  -D 'which="lid"' or "base" checks one.
use <dongle_case.scad>

which = "both";
dir = "../../build/dongle-case/parts/";
refs = ["C1", "C10", "C11", "C2", "C3", "C4", "C5", "C6", "C7", "C8", "C9", "D1", "D2", "D3", "J1", "J4", "Q1", "Q2", "Q3", "R1", "R10", "R11", "R12", "R13", "R14", "R2", "R3", "R4", "R5", "R6", "R7", "R8", "R9", "SW1", "SW2", "U1", "U2", "U3", "U4", "U5", "U6", "U7", "U8"];

module parts() {
    for (r = refs) hull() translate([-100, 125, -1.51]) import(str(dir, r, ".stl"));
    // no 3D model in the library for these two
    translate([19 - 1.75, 3 - 1.75, 0]) cube([3.5, 3.5, 1.0]);             // LED1, SK6812 MINI
    translate([51.05 - 1.6, 25.57 - 2.25, -1.6 - 1.9]) cube([3.2, 4.5, 1.9]); // F1, 1812 fuse
    // the DB25s (no models), from FCI C-DSUB-0064: insulator, flange, D shell
    db25(-5.85, 0, -1, 1.0, 8.23, 38.84);        // J2 plug, hanging west
    db25(65, 71.05, 1, 0.8, 7.77, 38.25);        // J3 socket, hanging east
}
module db25(xa, xb, dir, fl_t, shell_l, shell_w) {
    translate([xa, 22.5 - 41.02 / 2, -0.8 - 10.46 / 2]) cube([xb - xa, 41.02, 10.46]);
    fx = dir < 0 ? xa - fl_t : xb;
    translate([fx, 22.5 - 52.65 / 2, -0.8 - 12.17 / 2]) cube([fl_t, 52.65, 12.17]);
    sx = dir < 0 ? fx - shell_l : fx + fl_t;
    translate([sx, 22.5 - shell_w / 2, -0.8 - 4.1]) cube([shell_l, shell_w, 8.2]);
}
module board() { translate([0, 0, -1.6]) cube([65, 45, 1.6]); }

if (which == "exploded") {
    color("slategray") base();
    translate([0, 0, 14]) { color("darkgreen") board(); color("goldenrod") parts(); }
    translate([0, 0, 34]) color("lightsteelblue") lid();
}
else intersection() {
    union() { if (which != "base") { lid(); led_plug(); } if (which != "lid") base(); }
    union() { parts(); board(); }
}
