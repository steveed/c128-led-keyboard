// Gap covers for a 6.25u spacebar: they fill the plate left bare at each end of the bar,
// where the C128's 9u bar would be.
//
// Each cover lies on the plate, flush with the printed case's bezel, and two spring legs
// clip into the dual plate's unused 9u stabilizer slot.  The PCB's own 9u stabilizer holes
// can't be used: they are under the plate, just past the ends of that slot.
//
// Coordinates: x along the bar from its center, +y toward the rear, z = 0 the plate's top.
// Everything is drawn for the right-hand cover; the left one is its mirror image.

part = "right";         // "right", "left", "test" (the clip alone), "assembly", "clash"

u        = 19.05;
bar_u    = 6.25;        // the spacebar fitted
space_u  = 9;           // the width the case leaves for it
key_clear = 1.2;        // the case's gap around the caps (case/c128d_case.scad)

height    = 3.9;        // bezel top above the plate (main_top in the case)
bar_gap   = 0.6;        // to the end of the bar, which moves
case_gap  = 0.4;        // to the bezel, at the outer end and the front
rear_gap  = 0.5;        // to the nominal edge of the keys behind
edge      = 0.6;        // chamfer on the top edges

// the 9u stabilizer slot in plate-dual, narrowed to what both sides share
slot_x0 = 63.34; slot_x1 = 70.01;
slot_y0 = -6.73; slot_y1 = 5.57;
plate_t = 1.5;
pcb_z   = -5;           // top of the PCB

fit      = 0.15;        // leg to slot edge, in x
fit_y    = 0.2;         // the same in y
leg_t    = 0.9;         // spring thickness
hook     = 0.45;        // how far each hook reaches under the plate
hook_z   = -1.35;       // where the hook starts: its 45 deg face meets the plate's lower edge with no play
leg_z    = -3.3;        // tip of the legs
skin     = 1.0;         // left above the pocket the legs flex in
relief   = 0.5;         // pocket outside each leg

x0 = bar_u * u / 2 + bar_gap;
x1 = space_u * u / 2 + key_clear - case_gap;
y0 = -u / 2 - key_clear + case_gap;
y1 = u / 2 - rear_gap;
ly0 = slot_y0 + fit_y; ly1 = slot_y1 - fit_y;
lx0 = slot_x0 + fit;   lx1 = slot_x1 - fit;
eps = 0.01;

module slab(a, b) {
    translate([a, y0, 0]) cube([b - a, y1 - y0, height - edge]);
    hull() {
        translate([a, y0, height - edge - eps]) cube([b - a, y1 - y0, eps]);
        translate([a + edge, y0 + edge, height - eps]) cube([b - a - 2 * edge, y1 - y0 - 2 * edge, eps]);
    }
}
// one leg's section in x-z, outer face at x = 0, hook toward -x
module leg2d() {
    r = hook + fit;
    polygon([[0, height - skin + eps], [0, hook_z], [-r, hook_z - r], [-r, hook_z - r - 0.2],
             [0.25, leg_z], [leg_t, leg_z], [leg_t, height - skin + eps]]);
}
module leg() {
    translate([0, ly1, 0]) rotate([90, 0, 0]) linear_extrude(ly1 - ly0) leg2d();
}
module legs() {
    // below the plate's top the front end slopes back 45 deg, so the part prints standing on
    // its front edge without supports
    intersection() {
        union() {
            translate([lx0, 0, 0]) leg();
            translate([lx1, 0, 0]) mirror([1, 0, 0]) leg();
        }
        rotate([90, 0, 90]) linear_extrude(200)
            polygon([[ly0, height], [ly0, 0], [ly0 - leg_z + 0.1, leg_z - 0.1], [ly1 + 1, leg_z - 0.1], [ly1 + 1, height]]);
    }
}
module cover(a = x0, b = x1) {
    difference() {
        slab(a, b);
        translate([lx0 - relief, ly0 - 0.4, -1])
            cube([lx1 - lx0 + 2 * relief, ly1 - ly0 + 0.8, height - skin + 1]);
    }
    legs();
}
// the plate around the 9u slot, for the assembly view and the clash check
module plate() {
    translate([0, 0, -plate_t]) linear_extrude(plate_t) difference() {
        translate([40, -11.89]) square([60, 23]);
        polygon([[40, 2.34], [46.58, 2.34], [46.58, 5.57], [48.31, 5.57], [48.31, 6.77], [51.61, 6.77],
                 [51.61, 5.57], [53.33, 5.57], [53.33, 2.34], [63.26, 2.34], [63.26, 5.57], [64.98, 5.57],
                 [64.98, 6.77], [68.28, 6.77], [68.28, 5.57], [70.01, 5.57], [70.01, 2.34], [70.84, 2.34],
                 [70.84, -0.46], [70.01, -0.46], [70.01, -6.73], [63.26, -6.73], [63.26, -2.26],
                 [53.33, -2.26], [53.33, -6.73], [46.58, -6.73], [46.58, -2.26], [40, -2.26]]);
    }
}
// standing on the front edge, as printed
module upright() { translate([-(x0 + x1) / 2, 0, -y0]) rotate([90, 0, 0]) children(); }

if (part == "right") upright() cover();
if (part == "left")  mirror([1, 0, 0]) upright() cover();
if (part == "test")  upright() cover(lx0 - 2.4, lx1 + 2.4);
if (part == "clash") intersection() { translate([0, 0, 0.001]) cover(); plate(); }
if (part == "assembly") { color("#c9c9c9") plate(); color("#e8e0c8") cover(); }
