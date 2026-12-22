// hood.scad
//
// A printed right-angle hood for a bare 25-pin D-sub plug (male, B-size shell): the computer
// end of the keyboard cable in docs/cable (drawing C128-KBC-001), which comes from the cable
// maker with no hood.  It follows the hood on Commodore's own 128D keyboard cable: a box about
// 58 x 30.6 mm behind the flange, the cable leaving from one end near the back, a few grooves
// along the back edges, and the C= logo pressed into one face.  In place of the original's ribbed
// boot, a Heyco SR 5P-4 strain relief bushing (part 1147) grips the cable in the end wall.
//
// Two parts, split through the cable's centre line (parallel to the flange), so they close
// around a cable that is already terminated at both ends:
//
//   front   the body: its front face sits against the back of the plug's flange, and the plug's
//           insulator and solder cups go into it
//   cover   the back panel, with the other half of the bushing's hole
//
// Two short screws go in from the front, through the flange's two holes, into the body (as on
// the original, which has no jackscrews).  Three screws from the back hold the cover on.
//
// Coordinates: the plug's mating axis is +Z (toward the computer), z = 0 is the back face of the
// flange (= the hood's front face), X is the flange's long axis, +Y the D's wide edge (contacts
// 1-13).  Facing the plug's pins with the wide edge up, contact 1 is at the left, which is -X.
//
// Render a part:  openscad -o front.stl -D 'part="front"' hood.scad

part = "assembly"; // ["assembly","front","cover","fit_test","bushing_test"]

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

// The bushing: Heyco SR 5P-4.  The first three are the catalog's; the rest are scaled from its
// generic drawing, so measure a real one.
bush_hole   = 12.7;             // A, the mounting hole's diameter
bush_flat   = 11.4;             // B, across its two flats (a double D), which stop it turning
bush_len    = 11.1;             // C, the whole length, head included
bush_head_d = 16.0;             // ESTIMATE: the head outside the wall
bush_head_t = 4.6;              // ESTIMATE: how far the head stands out
bush_pocket = 14.0;             // ESTIMATE: room for the catches behind the wall, across
hole_clear  = 0.2;              // added to the hole, for printing
web         = 2.4;              // the end wall at the bushing: its maximum is 2.5

wall        = 2.0;
body_clear  = 0.4;              // gap around the rear body, each side
corner_r    = 2.0;              // the hood's edges along Z
edge_r      = 1.0;              // the front and back edges (chamfered)
front_screw = 2.5;              // pilot for the two front screws (M3 self-tapping; 2.4 for 4-40)
front_depth = 9;                // and its depth
cover_screw = 1.7;              // M2 self-tapping pilot in the body; the cover gets 2.3 and a counterbore
cover_clear = 2.3;
cover_head  = 4.2;
cover_bite  = 7;                // the pilot's depth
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
zc  = -D + bush_head_d / 2 + 0.3;                  // the cable's centre line, and the split
xe  = exit * W / 2;                                // the exit end's outer face
behind = bush_len - bush_head_t - web;             // how far the bushing reaches behind the end wall
// the cover's three screws: two either side of the wires, in bosses on the interior's walls just
// inside the bushing's pocket, and one in the other end's block
boss_x = exit * (iw - 3);
boss_y = 6.1;
boss_in = boss_y - cover_clear / 2 - 1.1;          // the bosses' inner faces, each side of the wires
cover_screws = [[boss_x, boss_y], [boss_x, -boss_y], [-exit * (iw + 4), 0]];

echo(str("hood: ", W, " x ", H, " x ", D, " mm; interior ", 2 * iw, " x ", 2 * ih, "; cable centre ", -zc,
         " mm behind the flange; front screws: M3 or 4-40, about ", front_depth - 1 + flange_t, " mm"));
assert(hole_dx / 2 - front_screw / 2 - iw >= 0.6, "the front screw holes break into the interior: rear_body is too wide");
assert(rear_body[1] / 2 + body_clear <= ih, "the rear body is taller than the interior: raise H");
assert(bush_head_d <= H, "the bushing's head is wider than the hood");
assert(web <= 2.5, "the end wall is too thick for the bushing");
assert(W / 2 - web - behind >= iw, "the bushing reaches past its pocket, into the cover screws' bosses");
assert(zc + bush_pocket / 2 <= -front_depth - 1, "the bushing's pocket meets the front screw");
assert(2 * boss_in >= cable_d, "the cover screws crowd the wires");
assert(boss_top(rear_depth) <= ih - rear_body[1] / 2, "the cover screws' bosses meet the plug's rear body");

// how far a boss stands out from the wall, at a depth behind the flange (45 degree taper to print)
function boss_top(depth) = max(0, min(ih - boss_in, ih - boss_in + depth + zc + cover_bite + 0.6));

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

// the bushing's double-D hole, flats facing +-Y, so the halves close along its long axis
module bush_hole2d(clear = 0) {
    intersection() {
        circle(d = bush_hole + clear);
        square([bush_hole + 2, bush_flat + clear], center = true);
    }
}

// the hole in the end wall, and the pocket behind it, opening into the interior
module bushing_cut() {
    along_cable(xe - exit * (web + 0.01)) linear_extrude(web + 1) bush_hole2d(hole_clear);
    along_cable(exit * (iw - 1)) cylinder(d = bush_pocket, h = W / 2 - web - iw + 1);
}

// the bosses for the two cover screws by the bushing, tapering into the wall to print unsupported
module bosses() {
    t = ih - boss_in;
    top = zc + cover_bite + 0.6;
    for (s = [1, -1]) scale([1, s, 1]) translate([boss_x, 0, 0]) hull() {
        translate([-2.4, boss_in, -D + 1]) cube([4.8, t + 0.5, top + D - 1]);
        translate([-2.4, ih, -D + 1]) cube([4.8, 0.5, top + D - 1 + t]);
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
        outside();
        // the interior, open at the front, less the bosses
        difference() {
            translate([-iw, -ih, -D + wall]) cube([2 * iw, 2 * ih, D]);
            bosses();
        }
        bushing_cut();
        // front screws through the flange's holes
        for (sx = [-1, 1]) translate([sx * hole_dx / 2, 0, -front_depth]) cylinder(d = front_screw, h = front_depth + 1);
        // cover screws: pilot in the body, clearance and counterbore in the cover
        for (c = cover_screws) translate([c[0], c[1], 0]) {
            translate([0, 0, zc - 0.01]) cylinder(d = cover_screw, h = cover_bite);
            translate([0, 0, -D - 1]) cylinder(d = cover_clear, h = D + zc + 1.01);
            translate([0, 0, -D - 1]) cylinder(d = cover_head, h = 1 + 1.6);
        }
        // grooves along the back of the two big faces, and around the plain end
        // (the exit end stays flat and full thickness under the bushing's head)
        for (i = [0 : grooves - 1]) let(z = -D + edge_r + 1.6 + i * 1.8)
            translate([0, 0, z - groove_w / 2]) linear_extrude(groove_w) difference() {
                translate([-exit * (corner_r + 1), 0]) square([W + 2, H + 2], center = true);
                rrect(W - 2 * groove_d, H - 2 * groove_d, max(0.1, corner_r - groove_d));
            }
        // the logo on the +Y face, toward the end the cable doesn't leave from
        if (logo) translate([-exit * W / 4, H / 2 + 0.01, -D / 2 - 1]) rotate([90, 0, 0])
            linear_extrude(logo_depth + 0.01) mirror([1, 0]) cbm_logo2d(logo_d);   // mirrored, so it reads from outside
    }
}

module front() { intersection() { hood(); translate([-100, -100, zc]) cube([200, 200, 100]); } }
module cover() { intersection() { hood(); translate([-100, -100, -100]) cube([200, 200, 100 + zc]); } }

// the exit end of both halves, from the bosses out
module exit_end() { intersection() { children(); translate([exit > 0 ? iw - 6 : -100 - iw + 6, -100, -100]) cube([100, 200, 100 - 10.5]); } }

/* ---------------------------------------------------------------- reference: the plug */

module plug() {
    color("silver") difference() {
        linear_extrude(flange_t) rrect(flange[0], flange[1], 1);
        for (sx = [-1, 1]) translate([sx * hole_dx / 2, 0, -1]) cylinder(d = 3.1, h = 3);
    }
    color("silver") translate([0, 0, flange_t]) linear_extrude(6) rrect(d_front[0], d_front[1], 1.5);
    color("ivory") translate([0, 0, -rear_depth]) linear_extrude(rear_depth) rrect(rear_body[0], rear_body[1], 1);
    color("tan") along_cable(xe) cylinder(d = cable_d, h = 54);
}

module bushing() {
    color("#333333") {
        along_cable(xe) cylinder(d1 = bush_head_d, d2 = bush_head_d - 2, h = bush_head_t);
        along_cable(xe - exit * (web + behind)) linear_extrude(web + behind) bush_hole2d();
    }
}

/* ---------------------------------------------------------------- output */

// print orientation: the body on its front face, the cover on its back face, both with the
// split face on top
if (part == "assembly") { color("beige") { front(); translate([0, 0, -0.01]) cover(); } plug(); bushing(); }
else if (part == "front")    rotate([180, 0, 0]) front();
else if (part == "cover")    translate([0, 0, D]) cover();
// the first 4 mm of the body, to check the flange's holes and the rear body
else if (part == "fit_test") rotate([180, 0, 0]) intersection() { front(); translate([-100, -100, -4]) cube([200, 200, 4.01]); }
// the exit end of both halves, to try the bushing, the cable and the two screws
else if (part == "bushing_test") {
    translate([-exit * iw, 0, -10.5]) rotate([180, 0, 0]) exit_end() front();
    translate([-exit * iw, H + 4, D]) exit_end() cover();
}
