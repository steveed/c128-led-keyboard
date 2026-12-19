// hood.scad
//
// A printed right-angle hood for a bare 25-pin D-sub plug (male, B-size shell): the computer
// end of the keyboard cable in docs/cable (drawing C128-KBC-001), which comes from the cable
// maker with no hood.  It follows the hood on Commodore's own 128D keyboard cable: a box about
// 58 x 30.6 mm behind the flange, the cable leaving from one end through a ribbed boot near the
// back, a few grooves along the back edges, and the C= logo pressed into one face.
//
// Two parts, split through the cable's centre line (parallel to the flange), so they close
// around a cable that is already terminated at both ends:
//
//   front   the body: its front face sits against the back of the plug's flange, and the plug's
//           insulator and solder cups go into it
//   cover   the back panel, with the other half of the boot
//
// Two short screws go in from the front, through the flange's two holes, into the body (as on
// the original, which has no jackscrews).  Three screws from the back hold the cover on.
//
// Coordinates: the plug's mating axis is +Z (toward the computer), z = 0 is the back face of the
// flange (= the hood's front face), X is the flange's long axis, +Y the D's wide edge (contacts
// 1-13).  Facing the plug's pins with the wide edge up, contact 1 is at the left, which is -X.
//
// Render a part:  openscad -o front.stl -D 'part="front"' hood.scad

part = "assembly"; // ["assembly","front","cover","fit_test"]

/* ---------------------------------------------------------------- parameters */

// The hood, from the original (measured 2026-12-17).
W           = 58.1;             // across the flange's long axis
D           = 30.6;             // behind the flange
H           = 18.0;             // across the D

// The plug: a standard B-size D-sub.  Measure yours, above all rear_body and rear_depth, which
// differ between makers: they are the insulator and the solder cups behind the flange, with
// their heat-shrink.
flange      = [53.04, 12.55];   // flange outline (assembly view only)
flange_t    = 1.0;
hole_dx     = 47.04;            // the flange's two mounting holes, centre to centre
rear_body   = [41.5, 10.8];     // what stands behind the flange, x by y
rear_depth  = 12.0;             // how far it reaches back from the flange
d_front     = [38.96, 8.36];    // the male shell in front of the flange (assembly view only)

cable_d     = 7.0;              // the cable's outside diameter: the drawing allows 6.5-7.5, use the real one
exit        = 1;                // which end the cable leaves from: 1 = +X, the right facing the pins with the
                                // wide edge up (away from contact 1), as on the original; -1 = -X

// The boot: a ribbed bend relief standing out from the end, its top flush with the back face.
boot_d      = 11.0;             // at the hood
boot_d2     = 9.0;              // at its tip
boot_l      = 14;
boot_grooves = 5;
grip        = 0.5;              // how far each rib in the bore bites into the jacket

wall        = 2.0;
body_clear  = 0.4;              // gap around the rear body, each side
corner_r    = 2.0;              // the hood's edges along Z
edge_r      = 1.0;              // the front and back edges (chamfered)
front_screw = 2.5;              // pilot for the two front screws (M3 self-tapping; 2.4 for 4-40)
front_depth = 9;                // and its depth
cover_screw = 2.2;              // M2.5 self-tapping pilot in the body; the cover gets 2.8 and a counterbore
cover_head  = 5.0;
grooves     = 3;                // decorative grooves along the back edges of the two big faces
groove_w    = 0.8;
groove_d    = 0.4;
logo        = true;             // the C= pressed into the +Y face
logo_d      = 10;
logo_depth  = 0.5;

$fn = 64;

/* ---------------------------------------------------------------- derived */

iw  = rear_body[0] / 2 + body_clear;               // interior half width
ih  = H / 2 - wall;                                // interior half height
zc  = -D + boot_d / 2;                             // the cable's centre line, and the split
xe  = exit * W / 2;                                // the exit end's outer face
// the cover's three screws: two beside the cable in the exit end's block, one in the other end
cover_screws = [[exit * (iw + 4), H / 2 - 2.6], [exit * (iw + 4), -(H / 2 - 2.6)], [-exit * (iw + 4), 0]];

echo(str("hood: ", W, " x ", H, " x ", D, " mm; interior ", 2 * iw, " x ", 2 * ih, "; cable centre ", -zc,
         " mm behind the flange; front screws: M3 or 4-40, about ", front_depth - 1 + flange_t, " mm"));
assert(hole_dx / 2 - front_screw / 2 - iw >= 0.6, "the front screw holes break into the interior: rear_body is too wide");
assert(rear_body[1] / 2 + body_clear <= ih, "the rear body is taller than the interior: raise H");
assert(boot_d / 2 + 0.6 <= H / 2, "the boot is wider than the hood");
assert(H / 2 - 2.6 - cover_head / 2 >= cable_d / 2 + 0.8 - 1.5, "the cover screws crowd the cable");

/* ---------------------------------------------------------------- shapes */

module rrect(w, h, r) { offset(r = r) square([w - 2 * r, h - 2 * r], center = true); }

module outside() {
    hull() {
        translate([0, 0, -D])            linear_extrude(0.01) rrect(W - 2 * edge_r, H - 2 * edge_r, corner_r - edge_r);
        translate([0, 0, -D + edge_r])   linear_extrude(D - 2 * edge_r) rrect(W, H, corner_r);
        translate([0, 0, -0.01])         linear_extrude(0.01) rrect(W - 2 * edge_r, H - 2 * edge_r, corner_r - edge_r);
    }
}

// along the cable's axis, from x = x0 outward through the exit end (local z = outward)
module along_cable(x0) { translate([x0, 0, zc]) rotate([0, exit * 90, 0]) children(); }

module boot() {
    along_cable(xe - 0.01) difference() {
        cylinder(d1 = boot_d, d2 = boot_d2, h = boot_l);
        for (i = [1 : boot_grooves]) translate([0, 0, i * boot_l / (boot_grooves + 1) - 0.6])
            difference() { cylinder(d = boot_d + 2, h = 1.2); cylinder(d = boot_d2 - 1.2, h = 1.2); }
    }
}

// the bore for the cable through the end block and the boot, with ribs biting into the jacket
module cable_bore() {
    along_cable(xe - (W / 2 - iw) - 1) difference() {
        cylinder(d = cable_d + 0.2, h = (W / 2 - iw) + boot_l + 2);
        for (i = [0 : 3]) translate([0, 0, 3 + i * ((W / 2 - iw) + boot_l - 6) / 3])
            difference() { cylinder(d = cable_d + 1, h = 1.0); cylinder(d = cable_d - 2 * grip, h = 1.0); }
    }
}

// the C= (from case/c128d_case.scad's cbm_logo2d), d across the C
module cbm_logo2d(d) {
    scale(d / 2) {
        difference() {
            circle(1, $fn = 96);
            translate([0.021, 0]) scale([0.550, 0.529]) circle(1, $fn = 96);
            translate([0.305, -2]) square([3, 4]);
        }
        for (s = [1, -1]) scale([1, s]) polygon([[0.314, 0.380], [1.058, 0.380], [0.725, 0.035], [0.314, 0.035]]);
    }
}

module hood() {
    difference() {
        union() { outside(); boot(); }
        // the interior, open at the front
        translate([-iw, -ih, -D + wall]) cube([2 * iw, 2 * ih, D]);
        // the cable through the exit end's block, opening into the interior
        cable_bore();
        // front screws through the flange's holes
        for (sx = [-1, 1]) translate([sx * hole_dx / 2, 0, -front_depth]) cylinder(d = front_screw, h = front_depth + 1);
        // cover screws: pilot in the body, clearance and counterbore in the cover
        for (c = cover_screws) translate([c[0], c[1], 0]) {
            translate([0, 0, zc - 0.01]) cylinder(d = cover_screw, h = 8);
            translate([0, 0, -D - 1]) cylinder(d = 2.8, h = D + zc + 1.01);
            translate([0, 0, -D - 1]) cylinder(d = cover_head, h = 1 + 1.6);
        }
        // grooves along the back of the two big faces, and around the ends
        for (i = [0 : grooves - 1]) let(z = -D + edge_r + 1.6 + i * 1.8)
            translate([0, 0, z - groove_w / 2]) linear_extrude(groove_w) difference() {
                rrect(W + 2, H + 2, corner_r);
                rrect(W - 2 * groove_d, H - 2 * groove_d, max(0.1, corner_r - groove_d));
            }
        // the logo on the +Y face, toward the end the cable doesn't leave from
        if (logo) translate([-exit * W / 4, H / 2 + 0.01, -D / 2 - 1]) rotate([90, 0, 0])
            linear_extrude(logo_depth + 0.01) mirror([1, 0]) cbm_logo2d(logo_d);   // mirrored, so it reads from outside
    }
}

module front() { intersection() { hood(); translate([-100, -100, zc]) cube([200, 200, 100]); } }
module cover() { intersection() { hood(); translate([-100, -100, -100]) cube([200, 200, 100 + zc]); } }

/* ---------------------------------------------------------------- reference: the plug */

module plug() {
    color("silver") difference() {
        linear_extrude(flange_t) rrect(flange[0], flange[1], 1);
        for (sx = [-1, 1]) translate([sx * hole_dx / 2, 0, -1]) cylinder(d = 3.1, h = 3);
    }
    color("silver") translate([0, 0, flange_t]) linear_extrude(6) rrect(d_front[0], d_front[1], 1.5);
    color("ivory") translate([0, 0, -rear_depth]) linear_extrude(rear_depth) rrect(rear_body[0], rear_body[1], 1);
    color("tan") along_cable(xe) cylinder(d = cable_d, h = boot_l + 40);
}

/* ---------------------------------------------------------------- output */

// print orientation: the body on its front face, the cover on its back face, both with the
// split face (and the open half of the boot) on top
if (part == "assembly") { color("beige") { front(); translate([0, 0, -0.01]) cover(); } plug(); }
else if (part == "front")    rotate([180, 0, 0]) front();
else if (part == "cover")    translate([0, 0, D]) cover();
// the first 4 mm of the body, to check the flange's holes and the rear body
else if (part == "fit_test") rotate([180, 0, 0]) intersection() { front(); translate([-100, -100, -4]) cube([200, 200, 4.01]); }
