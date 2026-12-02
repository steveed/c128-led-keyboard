// dongle_case.scad
//
// Printable two-piece case for the wireless dongle (dongle/pcb): a lid with the top and all
// four walls, and a base plate held to it by four M2 screws in heat-set inserts.  The board
// with both DB25s soldered on drops into the upside-down lid: each connector's flange slides
// down a slot in the lid's end wall, and the base closes the slots.
//
// Frame: board coordinates in mm.  X east (KiCad x - 100), Y north (125 - KiCad y), so the
// board is X 0..65, Y 0..45; Z = 0 is the board's top face, the board is 1.6 thick.  West DB25
// (J2, male) to the 128D, east DB25 (J3, female) for the keyboard, USB-C (J1) and USB-A (J4)
// on the north edge, buttons and the status LED near the south edge, the ESP32's antenna over
// the south edge.
//
//   part = "lid"   the lid, upside down (its top on the bed)
//   part = "inlay" the lid's lettering and logo, a second colour (AMS) part in the lid's print
//                  frame: load both into the slicer as one object's parts
//   part = "led_plug"  the light pipe over the status LED, top down (print it in a clear or
//                  white filament)
//   part = "base"  the base plate, as printed
//   part = "assembly"  both in place, for looking at
//   part = "check" the case intersected with the assembled board's 3D models, which should be
//                  empty (needs ../../build/dongle-case/full.stl, see README)
//
// Hardware: 4 x M2 x 3 heat-set inserts and 4 x M2 x 5 screws; for J3, two 4-40 hex standoffs
// (female-male, 3/16" hex, the usual D-sub jackscrew kind) and two 4-40 hex nuts (3/16").

part = "assembly";
show_board = false;      // with part = "assembly": the board's 3D models from full.stl

$fn = 40;

use <../../case/fonts/Michroma-Regular.ttf>   // the labels' face, as on the keyboard's badge
use <../../case/c128d_case.scad>              // cbm_logo2d, the keyboard badge's C= logo
eps = 0.01;

/* ------------------------------------------------ the board */

board_w  = 65;           // X
board_d  = 45;           // Y
board_t  = 1.6;
mid_z    = -board_t / 2; // the DB25s straddle the board, centered on its mid-plane

// DB25 (FCI C-DSUB-0064, size 25), along the west and east edges, centered at Y = 22.5
db_y     = 22.5;
fl_w     = 52.65;        // flange, along Y
fl_h     = 12.17;        // flange, along Z
fl_hole  = 47.04;        // between its holes
ins_w    = 41.02;        // the insulator body behind the flange
ins_h    = 10.46;
// west J2, plug: insulator 5.85 from the board edge, flange 1.0 thick
j2_fl_x1 = -5.85;  j2_fl_t = 1.0;
// east J3, socket: insulator 6.05, flange 0.8
j3_fl_x0 = board_w + 6.05;  j3_fl_t = 0.8;
shell_open = [40.4, 9.8];   // opening for the D shell, Y x Z (the shell is ~39.3 x 8.6)

// parts that the walls and the top work around (from the board's 3D models)
usbc   = [51.0, 1.82];   // J1 centre X, Z (its shell face is X 46.5..55.5, Z 0.24..3.40)
usba   = [23.0, 4.22];   // J4 (face X 15.7..30.3, Z 0.59..7.85)
usbc_open = [12.8, 7.2]; // plug overmolds pass the wall, so the plugs seat fully
usba_open = [16.4, 8.6];
sw     = [[12.5, 6], [52.5, 6]];   // SW2 MODE, SW1 BOOT / PAIR (tops at 4.38)
sw_top = 4.38;
led    = [19, 3];        // LED1 (SK6812 MINI, facing up)
led_top = 1.0;           // its top face (check against the real part)
antenna_y = -5.05;       // the ESP32 module's antenna overhangs the south edge to here
top_z  = 7.85;           // the tallest part (J4)

/* ------------------------------------------------ the case */

wall    = 1.6;
lid_t   = 1.6;
gap     = 0.3;           // around the board and the parts
slot_c  = 0.15;          // each side of a flange in its slot
lip_w   = 0.85;          // in front of J2's flange: keep it thin, the 128D's face is close
lip_e   = 1.2;           // in front of J3's flange (the standoffs clamp it)

cx0 = j2_fl_x1 - j2_fl_t - slot_c - lip_w;   // west face
cx1 = j3_fl_x0 + j3_fl_t + slot_c + lip_e;   // east face
cy0 = antenna_y - 0.55 - wall;               // south face
cy1 = 51.6;                                  // north face: the wall holds the two north inserts
in_y1 = board_d + 0.5;                       // north wall's inner face
z1  = top_z + 0.35 + lid_t;                  // top
zb  = mid_z - fl_h / 2 - 0.2;                // the lid's open side = the base's top
z0  = zb - 1.6;                              // bottom
corner_r = 3;

// the four screws, beside the board's south and north edges
screws = [[6, -3.1], [59, -3.1], [6, 48.3], [61.5, 48.3]];
insert_d = 3.2;  insert_l = 4.0;  pilot_d = 1.9;
screw_d  = 2.4;  head_d   = 4.2;  head_sink = 0.6;
col_r    = 2.9;

// the lettering and logo: a second colour inlaid in the top, printed in its first layers
inlay_d    = 0.6;                    // depth (3 layers at 0.2)
label_size = 4;                      // MODE / PAIR, Michroma (the strokes are about 0.35 mm)
label_dy   = 7.5;                    // above each button's centre
badge_text = "C128 WIFIKey";
badge_size = 4;
badge_w    = 53.54;                  // the text's width at badge_size (OpenSCAD textmetrics)
logo_d     = 9.3;                    // the C= logo, in proportion to the text as on the keyboard
logo_gap   = 2.5;
badge_y    = 33;
badge_x0   = (cx0 + cx1) / 2 - (1.029 * logo_d + logo_gap + badge_w) / 2;   // the logo's left edge

// the LED's light pipe: a shaft through the top, flush with it, on a wider body that rests on
// the LED, so the LED holds it up against the top's underside
pipe_d  = 4.0;   pipe_hole = 4.1;    // shaft, and its hole through the top
pipe_bd = 4.8;   pipe_bore = 5.2;    // body, and the shroud's bore
shroud_d = 6.6;                      // a part beside the LED stands 3.5 mm tall at X 15.5

// J3's standoffs and nuts
nut_af  = 4.76;  nut_t = 2.4;
so_hole = 3.3;
hole_y  = [db_y - fl_hole / 2, db_y + fl_hole / 2];   // -1.02 and 46.02
// J2's face: room for the 128D's own standoffs (3/16" hex) to sit in
so_clear_d = 6.2;

echo(str("dongle case ", cx1 - cx0, " x ", cy1 - cy0, " x ", z1 - z0, " mm"));

module rbox(x0, y0, x1, y1, za, zb_, r) {
    translate([0, 0, za]) linear_extrude(zb_ - za)
        offset(r = r) offset(delta = -r) translate([x0, y0]) square([x1 - x0, y1 - y0]);
}

module board_space() {
    // the board, its edges and every part above it, as one block
    translate([-gap, -gap, -board_t - gap]) cube([board_w + 2 * gap, board_d + 2 * gap, z1 - lid_t + board_t + gap]);
    // the antenna's overhang
    translate([20.5, antenna_y - 0.5, -board_t - gap]) cube([19, 6, 2.49 + board_t + gap + 0.5]);
}

// the cavity between the two flanges, the lid's inside; the north wall stays solid
// it runs 0.05 into each flange slot: ending on the slot's face leaves a zero-thickness sheet
module cavity() { rbox(j2_fl_x1 + slot_c - 0.05, cy0 + wall, j3_fl_x0 - slot_c + 0.05, in_y1, zb - eps, z1 - lid_t, 1); }

// the insulators behind the flanges
module insulators() {
    translate([j2_fl_x1 - eps, db_y - ins_w / 2 - 0.3, mid_z - ins_h / 2 - 0.3]) cube([-j2_fl_x1 + 2 * eps, ins_w + 0.6, ins_h + 0.6]);
    translate([board_w - eps, db_y - ins_w / 2 - 0.3, mid_z - ins_h / 2 - 0.3]) cube([j3_fl_x0 - board_w + 2 * eps, ins_w + 0.6, ins_h + 0.6]);
}

// solid behind J3's flange round each hole, to hold its nut
module nut_blocks() {
    translate([j3_fl_x0 - slot_c - 4.4, cy0 + wall - eps, zb]) cube([4.4 + eps, db_y - ins_w / 2 - 0.3 - (cy0 + wall) + eps, z1 - zb - eps]);
    translate([j3_fl_x0 - slot_c - 4.4, db_y + ins_w / 2 + 0.3, zb]) cube([4.4 + eps, in_y1 - (db_y + ins_w / 2 + 0.3) + eps, z1 - zb - eps]);
}

// a flange's slot, from the open side up past its top edge
module slot(x0, t) {
    translate([x0 - slot_c, db_y - fl_w / 2 - 0.25, zb - eps])
        cube([t + 2 * slot_c, fl_w + 0.5, mid_z + fl_h / 2 + 0.15 - zb + eps]);
}

// the D shell's opening through the end wall, open at the bottom (the base closes it)
module shell_opening(xa, xb) {
    translate([xa, db_y - shell_open[0] / 2, zb - eps]) cube([xb - xa, shell_open[0], mid_z + shell_open[1] / 2 - zb + eps]);
}

module usb_opening(c, s) {
    translate([c[0], in_y1 - 1, c[1]]) rotate([-90, 0, 0])
        linear_extrude(cy1 - in_y1 + 2) offset(r = 1.5) offset(delta = -1.5) square(s, center = true);
}

flex_l = 10;
// the button flexures: a tab cut free on three sides, hinged at its far end, with a plunger
module flexure_cut(p, dir) {
    l = flex_l; w = 6.4; s = 0.6;
    x0 = dir > 0 ? p[0] - 2.5 : p[0] + 2.5 - l;
    translate([dir > 0 ? x0 - s : x0, p[1] - w / 2 - s, z1 - lid_t - 1]) difference() {
        cube([l + s, w + 2 * s, lid_t + 2]);
        translate([dir > 0 ? s : 0, s, -1]) cube([l, w, lid_t + 4]);
        // leave the hinge end attached
        translate([dir > 0 ? l : -1, -1, -1]) cube([s + 1, w + 2 * s + 2, lid_t + 4]);
    }
}
module flexure_thin(p, dir) {
    // thin the tab from inside to 1.0 mm, so it bends; the pad over the switch stays full
    l = flex_l; w = 6.4;
    x0 = dir > 0 ? p[0] - 2.5 : p[0] + 2.5 - l;
    difference() {
        translate([x0, p[1] - w / 2, z1 - lid_t - eps]) cube([l, w, lid_t - 1.0 + eps]);
        translate([p[0], p[1], z1 - lid_t - 1]) cylinder(d = 5, h = 2);
    }
}
module plunger(p) {
    translate([p[0], p[1], sw_top + 0.3]) cylinder(d = 3, h = z1 - lid_t - sw_top - 0.3 + eps);
}

// everything inlaid in the top, in plan
module inlay2d() {
    for (i = [0, 1]) translate([sw[i][0], sw[i][1] + label_dy])
        text(["MODE", "PAIR"][i], size = label_size, font = "Michroma", halign = "center", valign = "center");
    translate([badge_x0 + logo_d / 2, badge_y]) cbm_logo2d(logo_d);
    translate([badge_x0 + 1.029 * logo_d + logo_gap, badge_y])
        text(badge_text, size = badge_size, font = "Michroma", halign = "left", valign = "center");
}
// the inlay in place: its pocket in the lid is exactly this shape
module inlay() { translate([0, 0, z1 - inlay_d]) linear_extrude(inlay_d + eps) inlay2d(); }

module led_plug() {
    translate([led[0], led[1], 0]) {
        translate([0, 0, led_top]) cylinder(d = pipe_bd, h = z1 - lid_t - led_top);
        translate([0, 0, z1 - lid_t - eps]) cylinder(d = pipe_d, h = lid_t + eps);
    }
}

module lid() {
    difference() {
        union() {
            difference() {
                rbox(cx0, cy0, cx1, cy1, zb, z1, corner_r);
                cavity();
                shell_opening(cx0 - 1, j2_fl_x1);
                shell_opening(j3_fl_x0, cx1 + 1);
                board_space();
            }
            // the screw columns
            for (s = screws) translate([s[0], s[1], zb]) cylinder(r = col_r, h = z1 - zb - eps);
            // posts that hold the board down at its corners
            for (p = [[2.5, 2.5], [62.5, 2.5], [2.5, 42.5], [62.5, 42.5]])
                translate([p[0] - 1.5, p[1] - 1.5, 0]) cube([3, 3, z1 - lid_t + eps]);
            // the light shroud round the LED
            translate([led[0], led[1], 2.0]) cylinder(d = shroud_d, h = z1 - lid_t - 2.0 + eps);
            for (i = [0, 1]) plunger(sw[i]);
            nut_blocks();
        }
        slot(j2_fl_x1 - j2_fl_t, j2_fl_t);
        slot(j3_fl_x0, j3_fl_t);
        insulators();
        for (s = screws) translate([s[0], s[1], zb - eps]) {
            cylinder(d = insert_d, h = insert_l + eps);
            cylinder(d = pilot_d, h = insert_l + 3);
        }
        // J3: the standoffs' threads through the lip and the flange, a nut behind each
        for (y = hole_y) {
            translate([j3_fl_x0 - 4, y, mid_z]) rotate([0, 90, 0]) cylinder(d = so_hole, h = 20);
            translate([j3_fl_x0 - nut_t - 0.2, y - nut_af / 2 - 0.1, zb - eps])
                cube([nut_t + 0.2 + eps, nut_af + 0.2, mid_z + nut_af / 2 / cos(30) + 0.2 - zb]);
        }
        // J2: clearance for the 128D's standoffs, run into the shell opening so each is part of
        // the notch that is open on the print's top side (a round hole here needs supports)
        for (s = [-1, 1]) hull() {
            y  = db_y + s * fl_hole / 2;
            ye = db_y + s * (shell_open[0] / 2 - 0.2);   // just inside the shell opening
            translate([cx0 - 1, y, mid_z]) rotate([0, 90, 0]) cylinder(d = so_clear_d, h = j2_fl_x1 - j2_fl_t + eps - cx0 + 1);
            translate([cx0 - 1, min(ye, ye - s * 0.2), zb - eps]) cube([j2_fl_x1 - j2_fl_t + eps - cx0 + 1, 0.2, mid_z + so_clear_d / 2 - zb + eps]);
        }
        usb_opening(usbc, usbc_open);
        usb_opening(usba, usba_open);
        // the light pipe's hole through the top, and the shroud's bore for its body
        translate([led[0], led[1], z1 - lid_t - 1]) cylinder(d = pipe_hole, h = lid_t + 2);
        translate([led[0], led[1], 1]) cylinder(d = pipe_bore, h = z1 - lid_t - 1);
        flexure_cut(sw[0], -1);   // MODE: hinged to the west
        flexure_cut(sw[1], 1);    // PAIR: hinged to the east
        flexure_thin(sw[0], -1);
        flexure_thin(sw[1], 1);
        inlay();
    }
}

module base() {
    difference() {
        union() {
            rbox(cx0, cy0, cx1, cy1, z0, zb, corner_r);
            // below each D shell, the bottom bar of the end wall's opening
            translate([cx0, db_y - shell_open[0] / 2 + 0.2, zb - eps]) cube([lip_w, shell_open[0] - 0.4, mid_z - shell_open[1] / 2 - zb + eps]);
            translate([cx1 - lip_e, db_y - shell_open[0] / 2 + 0.2, zb - eps]) cube([lip_e, shell_open[0] - 0.4, mid_z - shell_open[1] / 2 - zb + eps]);
            // posts under the board: its corners, and under each button
            for (p = [[2.5, 2.5], [62.5, 2.5], [2.5, 42.5], [62.5, 42.5], [12.5, 6], [51.5, 3.5]])
                translate([p[0] - 1.5, p[1] - 1.5, zb - eps]) cube([3, 3, -board_t - zb + eps]);
        }
        for (s = screws) translate([s[0], s[1], z0 - eps]) {
            cylinder(d = screw_d, h = zb - z0 + 1);
            cylinder(d = head_d, h = head_sink + eps);
        }
    }
}

module board_models() { translate([-100, 125, -1.51]) import("../../build/dongle-case/full.stl"); }

if (part == "lid") translate([0, 0, z1]) rotate([180, 0, 0]) lid();
else if (part == "inlay") translate([0, 0, z1]) rotate([180, 0, 0]) intersection() { inlay(); translate([cx0, cy0, z1 - inlay_d]) cube([cx1 - cx0, cy1 - cy0, inlay_d]); }
else if (part == "led_plug") translate([0, 0, z1]) rotate([180, 0, 0]) led_plug();
else if (part == "base") translate([0, 0, -z0]) base();
else if (part == "assembly") {
    color("lightsteelblue") lid();
    color("white") inlay();
    color("white") led_plug();
    color("slategray") base();
    if (show_board) color("green") board_models();
}
else if (part == "check") intersection() { union() { lid(); base(); } board_models(); }
