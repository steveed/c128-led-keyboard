// c128d_case.scad
//
// Printable external keyboard enclosure for the c128-led-keyboard rev 3 board and plate,
// a replacement housing for the detached C128D / C128DCR keyboard.  It started as the case for
// the-c128-keyboard-project's plate + PCB, which has the same outline, holes and key positions;
// this version adds the rev 3 board's USB-C (J1) opening, a power bay for a battery board and
// cell (the C128 WiFiKey's docs/design.md), finger holes for the BOOT and RESET buttons under the board,
// and softer edges.
//
// Everything is modeled in *plate coordinates*: the same X/Y as plate/plate.step,
// Z = 0 is the top surface of the steel plate, +Y points toward the rear of the
// keyboard (away from the typist).  The floor of the case is tilted by `tilt`
// degrees relative to the plate so the finished keyboard has a typing angle while
// still printing flat.
//
// The case is four printed parts so that each one fits a 256 x 256 mm bed
// (Bambu P2S in my setup):
//
//   tray_left / tray_right    bottom tray, joined by a lap joint at `tray_split_x`
//   bezel_left / bezel_right  top frame, joined by a half lap at `bezel_split_x`
//   bezel_joint_test / tray_joint_test   short slices across each joint, to test the fit
//
// The two split lines are staggered so each bezel half straddles the tray joint.
//
// Fixings (all M3):
//   4x  M3x6 wafer / ultra-low-profile head (<= 0.9 mm tall)
//                               plate -> rear tray bosses (heat-set inserts).  The heads sit in shallow
//                               pockets in the bezel underside, so the bezel top stays one flat plane
//                               and prints face-down with no supports.
//   5x  M3x8                    floor -> rear bezel columns (heat-set inserts), through the plate's rear slots
//   2x  M3x8                    floor -> front bezel columns (self-tapping), through the plate's 6.5 mm holes
//
// Render a single part with e.g.:  openscad -o tray_left.stl -D 'part="tray_left"' c128d_case.scad
//
// How the file is organized:
//   parameters          everything you might tune, with units and why
//   geometry            plate/PCB features copied from plate.step and the KiCad board
//   derived             positions and heights computed from the above (no tuning here)
//   helpers             2D outlines, the tilted floor frame, posts
//   key opening         the bezel's keycap windows
//   tray                bottom shell: shell, features (bosses, ledges), cuts, hooks' pockets, split
//   bezel               top frame: slab, cuts, columns, skirt, hook tabs, split
//   reference geometry  a plate and PCB stand-in for the assembly view
//   output              print orientation and the part selector
//
// Conventions: modules named *2d() return 2D outlines meant for linear_extrude();
// *_cuts() modules are always subtracted; anything with "floorf" in it works in the
// tilted floor frame (see helpers).

part = "assembly"; // ["assembly","tray","bezel","tray_left","tray_right","bezel_left","bezel_right","bezel_joint_test","tray_joint_test","logo_inserts","badge_plate","badge_test","logo_blue","logo_red","badge_test_blue","badge_test_red","badge_letters","badge_test_letters","logo_light","logo_light_blue","logo_light_red","corner_test_tray","corner_test_bezel","usb_plug","power_plug","port_insert","port_insert_split"]
crop = [];         // optional [x0, y0, x1, y1] (plate coords) to show only a region of the assembly
show = ["tray", "bezel", "plate"];  // what to include in the assembly view

/* ---------------------------------------------------------------- parameters */

tilt          = 5;      // typing angle, degrees.  0 = flat.
wall          = 2.4;    // side wall thickness (6 perimeters at 0.4 mm)
floor_t       = 3.0;    // floor thickness
plate_gap     = 2.0;    // plate edge -> inside of wall.  Also houses the bezel skirt.
corner_r      = 12;     // outer vertical corner radius
cav_r         = 6;      // the cavity's corner radius.  The plate's corners are square and sit plate_gap
                        // inside the cavity, so this can't go much over plate_gap / (1 - 1/sqrt(2)) = 6.8
                        // before they touch.  The walls thicken by corner_grow to keep `wall` at the corners.
edge_r        = 2.0;    // rounded top edge of the bezel (must stay under bezel_t)
base_r        = 3.0;    // rounded bottom edge of the tray
// Both rounded edges are on the bed side of their print (the bezel prints face down, the tray
// floor down), so their profile is a quarter round that turns into a 45 deg chamfer where it
// would overhang more than that: rounded to the eye, printable without supports.

plate_t       = 1.5;    // steel plate thickness
plate_to_pcb  = 3.5;    // plate underside -> PCB top (MX plate mount: 5.0 - plate_t)
pcb_t         = 1.6;
under_pcb     = 6.0;    // clearance under the PCB at the front wall (rear is deeper because of the tilt)

bezel_gap     = 0.3;    // bezel underside sits this far above the plate top (= tray wall top)
bezel_t       = 3.6;    // bezel top plate thickness.  Top sits 3.9 mm above the plate; measured pressed keycap skirts sit >= 3.8 mm (they're inside the openings)
bezel_cham    = 1.2;    // 45 deg chamfer on a raised rear deck's edge (only with tall plate screws)
open_cham     = 0.8;    // 45 deg chamfer on the key opening edge
key_clear     = 1.2;    // gap between keycap envelope and bezel opening
skirt_t       = 1.2;    // bezel skirt that drops into plate_gap for alignment
skirt_h       = 1.6;
group_openings = true;  // one opening per key group (like the original C128 top case) instead of one big hole

// Keycap envelope.  Derived from the PCB switch positions (19.05 mm pitch caps).
// Spacebar cap is 9u on the C128.  Erring large only exposes a little plate next to it,
// erring small will make the bar rub on the bezel.
space_cap_w   = 9 * 19.05;  // the C128 spacebar is 9u
space_cap_d   = 19.05;

plate_screw_head_h = 0.9;  // head height of the plate screws.  Wafer/ultra-low-profile M3 = 0.5-0.8; 0.9 gives a deeper pocket
plate_screw_head_d = 6.0;  // head diameter.  Taller heads than the bezel can pocket force a raised rear
                           // deck, which then needs supports when printing the bezel face-down.

insert_d      = 4.0;    // hole for M3 heat-set inserts
insert_depth  = 6.0;
tap_d         = 2.6;    // self-tapping M3 hole (front bezel columns are only 6 mm dia, so we can't use the heat-set inserts here)
screw_clear_d = 3.4;
cbore_d       = 6.5;
case_screw_head_h = 3.0;  // head height of the M3x8 case screws (socket cap 3.0, button head 1.65)
screw_recess  = 0.5;    // how far the case screw heads sit inside the underside
cbore_floor   = 1.5;    // material left under the screw head (floor + column pad); sets thread engagement

tray_split_x  = -5;     // tray lap joint position (plate X)
bezel_split_x = 30;     // bezel joint position (plate X), where the underside's seam is
lap           = 8;      // tray floor lap length
lap_w         = 6;      // tray wall lap length
joint_clear   = 0.15;
// Bezel joint: a flat half lap.  The left half keeps the upper half of the slab for bezel_lap
// mm past the split, and it lies over the right half's lower half; glue goes on the flat lap.
// The bezel prints face down, so the left half's lap is on the bed, but the right half's is a
// shelf bezel_t / 2 above it: give that shelf support.
bezel_lap     = 8;

rear_port     = "db25"; // ["db25","cable","none"]
port_x        = 43;     // center of the rear port (plate X).  Keep clear of the columns/bosses.
cable_d       = 9;      // for rear_port = "cable"
db25_cut      = [41.6, 12.8];   // the DB25 panel cutout, w x h
db25_hole_x   = 23.52;          // its two jack-screw holes, either side of center (47.04 apart)
db25_hole_d   = 3.2;            // also the hole an M2 heat-set insert wants (e.g. M2 x 3 mm)

// Pigtail insert (part="port_insert"): instead of a DB25 panel connector, a DB25 cable with a
// molded plug on the outside end and bare wires inside.  The insert plugs the DB25 cutout from
// outside, flush with the wall's inside face, with a flange over the cutout.  Two M2 screws go
// through the flange into M2 heat-set inserts pressed into the cutout's jack-screw holes, so it
// fits a tray that was printed for a panel connector.  The cable runs through the middle; a
// collar on the inside has a groove for a zip tie, so a pull on the cable stops at the insert.
pi_cable_d    = 7.0;    // the cable's outside diameter: measure yours
pi_cable_clear = 0.4;
pi_clear      = 0.2;    // plug -> cutout, each side
pi_flange_t   = 2.0;
pi_flange_m   = 3.0;    // flange margin around the cutout, top and bottom
pi_flange_r   = 3.0;
pi_screw_d    = 2.4;    // M2 clearance
pi_collar_t   = 2.0;    // collar wall around the cable
pi_collar_l   = 10;     // how far the collar reaches into the case
pi_tie_w      = 4.0;    // zip-tie groove width
pi_tie_d      = 0.8;    // and depth
pi_split      = true;   // the assembly shows the split insert (part="port_insert_split")

foot_d        = 12.5;   // rubber bumper recesses in the underside
foot_depth    = 1.0;
foot_side     = 16;     // outer side edge -> end feet centers
foot_front    = 13;     // front wall inner face -> front row centers
foot_rear     = 18;     // rear wall inner face -> rear row centers.  Deeper than the front so the
                        // recesses clear the rear column counterbores (y ~72.7-79.2)

front_ledge   = true;   // rest strip under the plate's front edge
side_ledge    = true;   // rest strips under the plate's side edges
clamp_bump    = 0.35;   // bump on the bezel underside around the front columns that presses the plate down

// Front snap hooks. These sort of work, but not really.
front_hooks   = true;
hook_x        = [-110, -14, 14, 120];  // tab centers along the front wall (plate X)
hook_w        = 10;     // tab width
hook_t        = 1.2;    // tab thickness (= skirt_t; the tab is a taller piece of skirt)
hook_len      = 11;     // tab length below the bezel underside (floor is ~12.6 below the plate at the front)
hook_bump     = 0.8;    // catch protrusion beyond the tab face; it sits 0.2 from the wall, so 0.6 engages
hook_catch_h  = 2.0;    // catch height, 45 deg lead-in below and 45 deg release above
hook_clear    = 0.25;   // pocket clearance around the catch (bottom and sides; the roof is set by hook_preload)
hook_preload  = 0.1;    // how far the pocket roof sits below the catch's release face at the wall plane, so
                        // the tab's spring pulls the bezel down onto the wall.  0 = just touching, no play.
                        // Must be <= 0 with hook_release = 90 (a flat top face can't ride onto the roof).
hook_pocket_d = 1.0;    // pocket depth into the wall inner face (leaves wall - 1.0 outside)
hook_release  = 55;     // angle of the catch's top (release) face, degrees from horizontal.
                        // 45 = symmetric, lifts off easily; 60-70 holds harder; 90 = permanent
hook_guide    = false;  // rib behind each tab that only allows the deflection the catch needs,
                        // so the tab bends and snaps instead of leaning away.  Harder to open.
hook_guide_t  = 1.2;    // rib thickness (ends 0.4 mm short of the PCB edge)

// Rev 3 board: USB-C (J1).  A right-angle receptacle on the board's underside, opening flush
// with the board's rear edge, which is 12 mm inside the rear wall (the plate overhangs the board
// there), so the opening is sized for a cable's overmold to pass the wall and reach it.
usb_port      = true;
usb_x         = -106.52;          // J1's center (plate X)
usb_hole      = [12.6, 7.2];      // opening, w x h: most USB-C overmolds are under 12 x 6.5
// J1 is 3.26 mm tall under the PCB; its center sits 1.63 below the PCB's underside
usb_z         = -(plate_t + plate_to_pcb + pcb_t) - 1.63;

// Rev 3 board: BOOT (SW93) and RESET (SW94) face down under the board.  A paperclip through
// these floor holes presses them, for flashing without opening the case.
button_holes  = true;
buttons       = [[-107.02, 47.98], [-96.02, 47.98]];
button_hole_d = 3.2;

// Power port (rev 3, docs/rev3-power-bodge.md): a round hole for a USB-C screw panel mount
// (Adafruit #6153: 5.1 k on both CC pins, 11-13.5 mm hole, ~14 mm nut, walls up to 7 mm) whose
// lead feeds J2 pin 7 in place of DB25 pin 4.  Beside the DB25, beyond the bezel column at x
// 10.87 and the tray's lap joint (the plate boss at 75.87 is ribbed to the wall on the other
// side), and low enough that the connector body clears the board's underside parts.
power_port    = true;
power_port_x  = -14;              // plate X: 57 mm from the DB25's center, west of the tray joint
power_port_z  = -16;              // 2.75 mm below the DB25's center
power_port_d  = 12.2;             // the hole
power_port_nut = 14.5;            // the nut's diameter, for the clearance checks

// Power bay (the C128 WiFiKey's docs/design.md): a battery board on standoffs in the rear-left corner, its
// outside USB-C facing a second rear-wall opening, a short cable from its inside port up to
// J1; and a tray for a flat LiPo cell in front of it.  The battery board isn't designed yet, so
// the board size and holes are a stand-in for an Adafruit PowerBoost 1000C class board: set
// them to the real board, or print a bracket for the standoffs later.  The corner is free of
// the rev 3 board's tall underside parts (J1, J4, U1, the buttons): see the clearance echoes.
// Off since 2026-12-16: rev 3 is powered from the power port above, not a battery.
battery       = false;
bat_board     = [36.2, 22.9];     // board w (x) x d (y)
bat_board_x   = -126;             // board center (plate X)
bat_board_gap = 1.0;              // board rear edge -> rear wall inner face
bat_board_h   = 7.0;              // tallest part on the board above its top face (a USB-A socket on a PowerBoost)
bat_holes     = [[2.5, 2.5], [33.7, 2.5], [2.5, 20.4], [33.7, 20.4]];  // from the board's front-left corner: PLACEHOLDER, measure yours
bat_standoff_h = 3.0;             // standoff height above the floor
bat_standoff_d = 5.5;
bat_tap_d     = 2.2;              // M2.5 self-tapping
bat_port_x    = -126;             // the board's outside USB-C (plate X)
bat_port_hole = [12.6, 7.2];
// The cell: a flat pouch, e.g. 2500 mAh at about 60 x 50 x 7.5.  Its tray is a low rim on the
// floor; a strip of foam or hook-and-loop tape holds the cell (pouches must not be squeezed).
bat_cell      = [64, 52, 8.0];    // pocket inside the rim, x by y, and the thickest cell it is for
bat_cell_x0   = -184;             // pocket front-left corner (plate X, Y)
bat_cell_y0   = -3;
bat_rim_t     = 1.6;
bat_rim_h     = 4.0;
bat_rim_gap   = 14;               // a gap in the middle of each side of the rim, for the wires

// Badges engraved into the bezel top, in the strip in front of the keys: the Commodore C= logo
// at the lower left (its left edge on the main block's opening) and the name at the lower right
// (right-aligned with the keypad's opening), like the AMIGA lettering on the a1200kb case.  The
// bezel prints face down, so the engravings are open to the bed and the layer above bridges
// them; fill them with paint, or use a filament change, for contrast.
//
// badge_inlay = true turns them into pockets for separately printed, glued-in parts, in
// whatever colours: the logo's C and two flags drop into one pocket the logo's shape
// (part="logo_inserts"), and the name goes on a plate with raised letters that drops into a
// rounded pocket (part="badge_plate").  part="badge_test" is the bezel around both pockets,
// to try the fit.
//
// logo_ams = true (with badge_inlay) prints the logo in colour as part of the bezel, for an
// AMS, instead of glued-in pieces: the pocket is the logo's exact shape, and logo_blue (the C
// and the upper flag) and logo_red (the lower flag) are exported in bezel_left's print frame
// (badge_test_blue / badge_test_red in badge_test's).  Load them with the bezel as one object
// with three parts and give each part its filament.
// text_ams = true does the same for the name, in one colour: the pocket is the letters' exact
// shape, and badge_letters (badge_test_letters) fills it, in bezel_right's (badge_test's) frame.
badges        = true;
badge_depth   = 0.7;    // engraving depth (badge_inlay = false)
badge_inlay   = true;
logo_ams      = true;   // the logo as colour parts printed with the bezel (else glued-in pieces)
text_ams      = true;   // the name as a colour part printed with the bezel (else a glued-in plate)
inlay_depth   = 1.2;    // pocket depth = insert and plate thickness, so they sit flush
inlay_clear   = 0.1;    // gap around each insert and the plate
badge_margin  = 1.6;    // plate border around the letters (also its corner radius)
badge_relief  = 0.6;    // how far the letters stand above the plate (and the bezel top)
badge_text    = "C128 LEDBoard";
badge_font    = "Michroma";                 // fonts/Michroma-Regular.ttf (OFL), loaded by the use<> below, so the
                                            // container needs nothing installed; the original's Microgramma look
badge_size    = 6.0;                        // text size (cap height is about 0.73 of this)
logo_d        = 14;                         // the C's outer diameter; the flags reach 0.53 of it past the center

// Lit logo.  logo_light = true moves the case's front wall forward by front_ext (derived below,
// about 18 mm) so the logo sits in front of the plate's edge, over open tray instead of over the
// plate.  Under it a light box stands on the floor: the front and side walls, a rear wall just in
// front of the plate's edge and a right wall, open at the top, white inside if you can.  A short
// piece of LED strip (two SK6812 / WS2812B at 144 per metre) lies on its floor, wired to J3, and
// shines about 10 mm up into the insert.  The insert (part="logo_light") is a translucent
// flange that fills the box's top, with the logo standing up from it through a hole in the
// bezel, flush with the top; it drops into a recess in the bezel's underside before the bezel
// goes on, and the box's walls hold it there.  Its face is light_skin of colour, printed with
// the AMS as logo_light_blue (the C and the upper flag) and logo_light_red (the lower flag), in
// the insert's frame: load the three as one object.  The gap between the flags stays white.
// The name's badge moves to the same line.  logo_light = false is
// the case as before: the logo inlaid in the bezel (badge_inlay, logo_ams) and no extension.
logo_light    = true;
light_margin  = 1.5;    // light box interior beyond the logo, front and rear
light_wall    = 1.2;    // the box's rear and right walls
light_flange_t = 1.2;   // the insert's flange, in a recess in the bezel's underside
light_skin    = 0.6;    // colour on the insert's face (0 for an insert in one filament)
light_clear   = 0.1;    // gap around the insert's logo in the bezel's hole, and its flange in the recess
light_notch   = [6, 4]; // wire notch at the floor in the box's rear wall and the plate ledge, w x h
// The extension also leaves room in front of the plate for more bezel columns, screwed from
// below like the rear ones (M3x8 into heat-set inserts), so the front closes as firmly as the
// rear.  Placed clear of the light box, the feet, the tray's lap joint and the bezel's half lap.
front_screws_x = [-130, -80, -30, 60, 120, 180];

$fn = 48;

use <fonts/Michroma-Regular.ttf>

/* ------------------------------------------------ geometry from plate.step / kicad */

// plate outline (square corners)
PX0 = -189.905; PX1 = 211.581; PY0 = -57.839; PY1 = 80.0;

// PCB outline in plate coords (KiCad -> plate: x - 295.52, 150.02 - y)
PCBX0 = -186.62; PCBX1 = 208.53; PCBY0 = -55.98; PCBY1 = 69.95;

// M3 plate holes
rear_hole_y  = 75.46;
rear_holes_x = [-161.0, -54.24, 75.87, 182.63];
front_holes  = [[-178.9, -49.32], [200.53, -49.32]];

// 6.5 mm holes in the front corners (bezel columns pass through these)
front_cols   = [[-161.65, -49.82], [183.28, -49.82]];

// slots / notches in the rear edge (bezel columns pass through these)
// [x, column diameter]
rear_cols    = [[-170.0, 8], [10.87, 8], [128.43, 7.4], [167.63, 8], [191.63, 8]];
rear_col_y   = rear_hole_y + 0.5;

// 5 mm locating holes at the rear corners
pin_holes    = [[-182.0, 74.96], [203.63, 74.96]];
pin_d        = 4.6;

// keycap envelope (switch centers +/- 19.05/2 per unit)
KX0 = -186.79; KX1 = 208.47; KY0 = -36.385; KY1 = 69.375;
space_cx = -34.23; space_cy = -45.91;

// key groups as keycap envelopes [x0, y0, x1, y1], from the switch positions in the PCB
hu = 19.05 / 2;
top_y0 = 59.85 - hu;  top_y1 = 59.85 + hu;
main_y0 = -26.86 - hu; main_y1 = 30.29 + hu;
groups = group_openings ? [
    [-177.26 - hu, top_y0,  -120.11 + hu, top_y1],   // ESC TAB ALT CAPS LOCK
    [ -62.96 - hu, top_y0,    -5.81 + hu, top_y1],   // HELP LINE FEED 40/80 NO SCROLL
    [  51.34 - hu, top_y0,   108.49 + hu, top_y1],   // cursor keys
    [ 141.79 - hu, top_y0,   198.94 + hu, top_y1],   // F1 F3 F5 F7
    [-177.26 - hu, main_y0,  108.49 + hu, main_y1],  // main block (Inst/Del, Restore, Return and Crsr all end at 118.0)
    [ 141.79 - hu, main_y0,  198.94 + hu, main_y1],  // numeric keypad
] : [[KX0, KY0, KX1, KY1]];

/* ---------------------------------------------------------------- derived */

// lit logo: the light box's interior rear face (its rear wall stands 0.4 in front of the plate's
// edge), and how far the front wall moves forward so the box's interior, from the bezel skirt's
// inner face to that rear face, is the logo plus light_margin front and rear
light_y1  = PY0 - 0.4 - light_wall;
skirt_in  = 0.2 + skirt_t;                     // the skirt's inner face, in from the cavity wall
front_ext = logo_light ? logo_d + 2 * light_margin + skirt_in - (light_y1 - (PY0 - plate_gap)) : 0;

cav_x0 = PX0 - plate_gap; cav_x1 = PX1 + plate_gap;
cav_y0 = PY0 - plate_gap - front_ext; cav_y1 = PY1 + plate_gap;
// the plate's front ledge starts here; with a lit logo it and the side ledges stop short of the
// light box, so they block no light
ledge_y0 = logo_light ? PY0 - 1.2 : cav_y0 - 1;
// how much thicker the walls get so the rounded corners keep `wall` of material outside the
// cavity's corners: the outer and cavity corner arcs are corner_r and cav_r, and their centers
// sit diagonal to each other
corner_grow = max(0, (corner_r - wall - cav_r) * (1 - 1 / sqrt(2)));
out_x0 = cav_x0 - wall - corner_grow; out_x1 = cav_x1 + wall + corner_grow;
out_y0 = cav_y0 - wall - corner_grow; out_y1 = cav_y1 + wall + corner_grow;
assert(sqrt(2) * (cav_r - plate_gap) <= cav_r - 0.3, "cav_r is too big: the plate's square corners hit the cavity's");

// Bezel underside and top.  The plate screws' heads stand above the plate; if they are
// taller than bezel_gap they are pocketed into the bezel underside (head_pocket), and only
// if even that is not enough does the rear of the bezel rise (deck_raise) - which costs
// support-free printing, hence the warning below.  With wafer heads deck_raise is 0.
z_top       = bezel_gap;                       // tray wall top / bezel underside
main_top    = z_top + bezel_t;                 // bezel top surface
head_need   = plate_screw_head_h + 0.3 - bezel_gap;         // extra clearance needed above the plate for the screw heads
head_pocket = max(0, min(head_need, bezel_t - 1.2));         // how much of that we pocket into the bezel underside
deck_raise  = max(0, head_need - head_pocket);               // remainder becomes a raised rear deck (0 with wafer heads)
deck_under  = z_top + deck_raise;                            // rear bezel underside / column top
deck_top    = main_top + deck_raise;
depth_front = plate_t + plate_to_pcb + pcb_t + under_pcb;  // floor (inside) below plate top at the front wall

open_y1  = KY1 + key_clear;                    // rear edge of key opening
y_deck0  = open_y1;                            // deck slope starts here
y_pocket0 = y_deck0 + 1.4;

// The floor is tilted by `tilt` about the front wall, so its height depends on y.
// zfl(y): z (plate frame) of the floor's inside surface at plate-y.  Front wall: -depth_front.
// yf(y):  distance along the tilted floor from the front wall to plate-y; use it to place
//         things in the floor frame (floorf) that were measured in plate y.
function zfl(y) = -depth_front - (y - cav_y0) * tan(tilt);
function yf(y)  = (y - cav_y0) / cos(tilt);    // plate y -> floor-frame y'

// Case screw counterbores.  A recessed head needs a deeper counterbore than the floor allows,
// so the tray grows a pad on the floor under each bezel column and the column is shortened
// to match; the screw's grip (and so its length) stays the same.
cbore_depth = case_screw_head_h + screw_recess;
col_pad_h   = max(0, cbore_depth + cbore_floor - floor_t);
col_pad_d   = 10;
// the extension's front columns, centred between the bezel skirt and the plate's front ledge
front_screw_y = (cav_y0 + skirt_in + ledge_y0) / 2;
front_screws  = logo_light ? [for (x = front_screws_x) [x, front_screw_y]] : [];
col_xy      = concat([for (r = rear_cols) [r[0], rear_col_y]], front_cols, front_screws);  // all the bezel columns

port_z = (zfl(cav_y1) - plate_t) / 2;

// Six feet: two rows of three, at the ends and the middle of the case.
feet = [for (y = [cav_y0 + foot_front, cav_y1 - foot_rear])
            for (x = [out_x0 + foot_side, (out_x0 + out_x1) / 2, out_x1 - foot_side]) [x, y]];

// Every foot recess must keep at least 1 mm of floor between it and the column screw
// counterbores, and stay off the tray lap joint, whose underside seam is at tray_split_x
// and whose thinned floor runs to tray_split_x + lap.
for (f = feet) {
    for (c = col_xy)
        assert(norm(f - c) >= (foot_d + cbore_d) / 2 + 1,
               str("foot at ", f, " runs into the column screw at ", c));
    assert(f[0] + foot_d / 2 + 1 <= tray_split_x || f[0] - foot_d / 2 - 1 >= tray_split_x + lap + joint_clear,
           str("foot at ", f, " sits on the tray lap joint"));
}

echo(str("case footprint: ", out_x1 - out_x0, " x ", out_y1 - out_y0, " mm"));
echo(str("height front ", main_top + depth_front + floor_t, " mm, rear ~",
         main_top + depth_front + floor_t + (out_y1 - out_y0) * tan(tilt), " mm"));
if (deck_raise > 0) echo(str("WARNING: plate screw heads too tall to pocket; rear deck raised ", deck_raise,
                             " mm.  The bezel will need supports.  Use wafer-head screws or raise bezel_t."));
if (front_hooks) echo(str("hook tab bending strain ~", round(1000 * 1.5 * hook_t * (hook_bump - 0.2) / (hook_len * hook_len)) / 10,
                          " %  (keep under ~1 % for PETG/ASA)"));
echo(str("tray halves: ", tray_split_x - out_x0, " / ", out_x1 - tray_split_x,
         "   bezel halves: ", bezel_split_x + bezel_lap - out_x0, " / ", out_x1 - bezel_split_x));

// badges: centered in the strip between the openings and the bezel's rounded front edge, or
// with a lit logo, over the light box
badge_y  = logo_light ? (cav_y0 + skirt_in + light_y1) / 2 : (out_y0 + edge_r + main_y0 - key_clear) / 2;
logo_cx  = (group_openings ? groups[4][0] : KX0) - key_clear + logo_d / 2;   // main block opening's left edge
text_x1  = (group_openings ? groups[5][2] : KX1) + key_clear;                // keypad opening's right edge

// the light box's interior: from the cavity's front and left walls to light_y1 and light_x1
light_x1 = logo_cx + 0.529 * logo_d + light_margin;
if (logo_light) {
    echo(str("lit logo: front grows ", front_ext, " mm; light box ", light_x1 - cav_x0, " x ", light_y1 - cav_y0,
             " mm inside, ", -zfl(badge_y), " mm deep below the plate top under the logo"));
    assert(logo_cx - logo_d / 2 >= cav_x0 + skirt_in + 0.5, "the lit logo runs into the bezel skirt on the left");
    for (c = front_cols) assert(c[0] - 3 - 1 >= light_x1 + light_wall || c[0] + 3 + 1 <= cav_x0, "the light box runs into a front column");
}

// power bay
bat_y1 = cav_y1 - bat_board_gap;                 // board rear edge
bat_y0 = bat_y1 - bat_board[1];                  // board front edge
bat_x0 = bat_board_x - bat_board[0] / 2;
bat_top_z = zfl(bat_y0) + bat_standoff_h + pcb_t + bat_board_h;      // highest point of the board, at its front edge
bat_port_z = zfl(cav_y1) + bat_standoff_h + pcb_t + 1.63;            // the board's USB-C center at the wall
pcb_under = -(plate_t + plate_to_pcb + pcb_t);   // the PCB's underside
if (power_port) {
    pr = power_port_nut / 2;
    flange = rear_port == "db25" ? db25_hole_x + 3 : cable_d / 2;     // the DB25 shell's flange reaches ~3 mm past its screws
    echo(str("power port: ", abs(power_port_x - port_x) - pr - flange, " mm from the rear connector, ",
             power_port_z - pr - zfl(cav_y1), " mm above the floor, nut top ", pcb_under - (power_port_z + pr),
             " mm under the PCB's underside"));
    assert(abs(power_port_x - port_x) - pr - flange >= 1, "the power port's nut runs into the rear connector");
    assert(power_port_z - pr - zfl(cav_y1) >= 1, "the power port's nut runs into the floor");
    for (c = rear_cols) assert(abs(power_port_x - c[0]) - pr - c[1] / 2 >= 1, "the power port's nut runs into a bezel column");
    for (x = rear_holes_x) assert(abs(power_port_x - x) - pr - 3.5 >= 1, "the power port's nut runs into a plate boss rib");
    assert(power_port_x + pr + 1 <= tray_split_x || power_port_x - pr - 1 >= tray_split_x + lap + joint_clear,
           "the power port sits on the tray's lap joint");
}
if (battery) {
    // the cell is thickest at its front edge relative to the PCB, since the floor rises toward the front
    cell_top = zfl(bat_cell_y0) + bat_cell[2];
    echo(str("power bay: cell top ", cell_top, " vs PCB underside less 1.2 mm of diodes ", pcb_under - 1.2,
             " -> ", pcb_under - 1.2 - cell_top, " mm to spare"));
    echo(str("power bay: board's tallest part ", bat_top_z, " vs J1's underside ", pcb_under - 3.26,
             " -> ", pcb_under - 3.26 - bat_top_z, " mm to spare"));
    assert(pcb_under - 1.2 - cell_top >= 0.5, "the battery cell is too thick for where its tray is");
    assert(pcb_under - 3.26 - bat_top_z >= 0.5, "the battery board's parts reach J1");
    assert(bat_cell_y0 + bat_cell[1] + bat_rim_t < bat_y0, "the cell tray runs into the battery board");
}

/* ---------------------------------------------------------------- helpers */

// rrect: 2D rectangle from (x0,y0) to (x1,y1) with corner radius r.
module rrect(x0, y0, x1, y1, r) {
    translate([x0 + r, y0 + r]) offset(r = r) square([x1 - x0 - 2 * r, y1 - y0 - 2 * r]);
}
// outer2d: the case's outside outline; cav2d: the cavity inside the walls (plate + plate_gap).
// `inset` shrinks the outline by that much on every side (negative grows it); used for
// chamfers (outer2d(bezel_cham)) and for the skirt (cav2d(0.2) minus cav2d(0.2 + skirt_t)).
module outer2d(inset = 0) { rrect(out_x0 + inset, out_y0 + inset, out_x1 - inset, out_y1 - inset, corner_r - inset); }
module cav2d(inset = 0)   { rrect(cav_x0 + inset, cav_y0 + inset, cav_x1 - inset, cav_y1 - inset, max(cav_r - inset, 0.01)); }
// halfplane_y: everything with y >= y0, for intersecting "the rear part of" an outline.
// td_inset(r, d): the rounded edges' profile.  How far in the outline sits at depth d from the
// flat face: a quarter round of radius r, replaced by a 45 deg chamfer near the face where the
// round would overhang more than 45 deg (a teardrop), so the edge prints on the bed.
function td_inset(r, d) =
    let(d45 = r * (1 - 1 / sqrt(2)))
    d >= r ? 0
    : d >= d45 ? r - sqrt(r * r - (r - d) * (r - d))
    : d45 + (d45 - d);
edge_steps = 10;
module halfplane_y(y0)    { translate([-1000, y0]) square([2000, 2000]); }

// floorf: the tilted floor frame.  Children are drawn with the floor horizontal, then
// tilted and placed: the frame's origin is the front wall's inner face at the floor's inside
// surface, its y' axis runs up the floor toward the rear, and z' = 0 is the floor's inside
// surface (floor material occupies z' in [-floor_t, 0]).  Use yf() to convert plate y to y'.
module floorf() { translate([0, cav_y0, -depth_front]) rotate([-tilt, 0, 0]) children(); }
// Half-spaces bounded by the tilted floor, for trimming: above_floor_inside keeps what is
// above the floor's inside surface (the cavity); above_floor_outside keeps what is above the
// floor's underside (the whole case including the floor).  Intersect with these to give a
// vertical extrusion a tilted bottom.
module above_floor_inside()  { floorf() translate([-1000, -1000, 0])        cube([2000, 2000, 300]); }
module above_floor_outside() { floorf() translate([-1000, -1000, -floor_t]) cube([2000, 2000, 300]); }

// post: a cylinder of diameter d standing on the floor at (x, y), top at z1 (plate frame).
// It starts 0.6 mm below the floor's inside surface so it fuses with the floor regardless of
// the tilt.  Used for the plate bosses and corner rests.
module post(x, y, d, z1) {
    z0 = zfl(y) - floor_t + 0.6;
    translate([x, y, z0]) cylinder(d = d, h = z1 - z0);
}

/* ---------------------------------------------------------------- badges */

// cbm_logo2d: the Commodore C= symbol, d across the C, centered on the C.  Built from the
// logo's construction: a ring (outer radius 1, inner ellipse 0.550 x 0.529 offset 0.021 right)
// cut off by a vertical line at x = 0.305, and two flags, mirror images of each other, each a
// quadrilateral with its outer end slanted about 46 deg, reaching x = 1.058, 0.070 apart.
module cbm_logo2d(d) { cbm_c2d(d); cbm_flag2d(d, 1); cbm_flag2d(d, -1); }
module cbm_c2d(d) {
    scale(d / 2) difference() {
        circle(1, $fn = 96);
        translate([0.021, 0]) scale([0.550, 0.529]) circle(1, $fn = 96);
        translate([0.305, -2]) square([3, 4]);
    }
}
// the upper (s = 1) or lower (s = -1) flag
module cbm_flag2d(d, s) {
    scale(d / 2) scale([1, s]) polygon([[0.314, 0.380], [1.058, 0.380], [0.725, 0.035], [0.314, 0.035]]);
}

// the name, right-aligned on its anchor
module badge_text2d() { text(badge_text, size = badge_size, font = badge_font, halign = "right", valign = "center"); }
// the inlay pockets.  The C and the flags are only 0.06 mm apart (and the flags 0.5 mm), too
// little to print a rib between them, so the logo's pocket closes those gaps and the inserts
// keep them.  The name's pocket is the plate's outline: the text's hull grown by badge_margin.
module logo_pocket2d() {
    if (logo_ams) cbm_logo2d(logo_d);
    else offset(r = -0.3) offset(r = 0.3 + inlay_clear) cbm_logo2d(logo_d);
}
// the logo's two colours: 1 = the C and the upper flag, 2 = the lower flag
module logo_colour2d(i) {
    if (i == 1) { cbm_c2d(logo_d); cbm_flag2d(logo_d, 1); }
    else cbm_flag2d(logo_d, -1);
}
// a colour part in place in the bezel (plate coords), filling its share of the pocket
module logo_colour(i) { translate([logo_cx, badge_y, main_top - inlay_depth]) linear_extrude(inlay_depth) logo_colour2d(i); }
module badge_pocket2d() { if (text_ams) badge_text2d(); else badge_plate2d(); }
module badge_plate2d() { offset(r = badge_margin) hull() badge_text2d(); }
// the name's colour part in place in the bezel (plate coords)
module badge_letters() { translate([text_x1, badge_y, main_top - inlay_depth]) linear_extrude(inlay_depth) badge_text2d(); }

// badges2d: both badges in place (plate coords); a lit logo has its own cuts (light_cuts)
module badges2d() {
    if (!logo_light) translate([logo_cx, badge_y]) cbm_logo2d(logo_d);
    translate([text_x1, badge_y]) badge_text2d();
}
module badge_pockets2d() {
    if (!logo_light) translate([logo_cx, badge_y]) logo_pocket2d();
    translate([text_x1, badge_y]) badge_pocket2d();
}

// Lit logo (logo_light).  light_boss2d: the logo standing through the bezel, its gaps closed
// (the C and the flags are 0.06 apart, too little to print); the bezel's hole is that grown by
// light_clear.  light_flange2d: the insert's flange, the light box's top: from the skirt's
// inner faces at the front and left (0.2 clear of them) to the middle of the rear and right
// walls, which hold it up.
module light_boss2d() { translate([logo_cx, badge_y]) offset(r = -0.3) offset(r = 0.3) cbm_logo2d(logo_d); }
module light_flange2d() {
    x0 = cav_x0 + skirt_in + 0.2; y0 = cav_y0 + skirt_in + 0.2;
    intersection() {
        translate([x0, y0]) square([light_x1 + light_wall / 2 - x0, light_y1 + light_wall / 2 - y0]);
        cav2d(skirt_in + 0.2);
    }
}
// light_insert(i), in place (plate coords): 0 the translucent body, 1 the blue face (the C and
// the upper flag), 2 the red face (the lower flag).  The body is the flange and the logo, less
// the colour parts; the flags' gap stays body.
module light_face(i, extra = 0) {
    translate([logo_cx, badge_y, main_top - light_skin]) linear_extrude(light_skin + extra) logo_colour2d(i);
}
module light_insert(i) {
    if (i == 0) difference() {
        union() {
            translate([0, 0, z_top]) linear_extrude(light_flange_t) light_flange2d();
            translate([0, 0, z_top + light_flange_t - 0.01]) linear_extrude(bezel_t - light_flange_t + 0.01) light_boss2d();
        }
        if (light_skin > 0) for (c = [1, 2]) light_face(c, 1);
    }
    else if (light_skin > 0) intersection() {
        light_face(i);
        translate([0, 0, z_top]) linear_extrude(bezel_t) light_boss2d();
    }
}
// light_cuts: what the bezel gives up: the recess for the flange and the hole for the logo
module light_cuts() {
    translate([0, 0, z_top - 1]) linear_extrude(1 + light_flange_t) offset(delta = light_clear) light_flange2d();
    translate([0, 0, z_top]) linear_extrude(bezel_t + 1) offset(delta = light_clear) light_boss2d();
}
// light_box: the box's rear and right walls, from the floor to the wall top, with the front and
// left walls the cavity's own.  Where the bezel skirt hangs along the side wall the walls stop
// at the plate's underside.
module light_box() {
    difference() {
        intersection() {
            translate([0, 0, -120]) linear_extrude(120 + z_top) difference() {
                translate([cav_x0 - 1, cav_y0 - 1]) square([light_x1 + light_wall - cav_x0 + 1, light_y1 + light_wall - cav_y0 + 1]);
                translate([cav_x0 - 2, cav_y0 - 2]) square([light_x1 - cav_x0 + 2, light_y1 - cav_y0 + 2]);
            }
            above_floor_outside();
        }
        translate([0, 0, -plate_t]) linear_extrude(10) difference() { cav2d(-1); cav2d(skirt_in + 0.2); }
    }
}
// where the LED strip's wires come in: a notch at the floor through the box's rear wall and the
// plate's front ledge, at the box's right end
module light_notch() {
    floorf() translate([light_x1 - light_notch[0] - 1, yf(light_y1 - 1), -0.01])
        cube([light_notch[0], yf(PY0 + 2) - yf(light_y1 - 1), light_notch[1]]);
}

// logo_inserts: the C and the two flags, laid out to print face down (the bed side is the face,
// textured like the bezel top), inlay_depth thick
module logo_inserts() {
    mirror([1, 0, 0]) linear_extrude(inlay_depth) {
        cbm_c2d(logo_d);
        translate([4, 0]) { cbm_flag2d(logo_d, 1); translate([0, -2]) cbm_flag2d(logo_d, -1); }
    }
}
// badge_plate: the plate (the pocket less inlay_clear) with the letters standing badge_relief
// on top.  Prints face up; change filament at z = inlay_depth for two-colour letters.
module badge_plate() {
    linear_extrude(inlay_depth) offset(delta = -inlay_clear) badge_plate2d();
    translate([0, 0, inlay_depth - 0.01]) linear_extrude(badge_relief + 0.01) badge_text2d();
}

/* ---------------------------------------------------------------- key opening */

// opening_piece2d: one keycap window, grown by key_clear (+ grow) on every side.  Pieces
// 0..len(groups)-1 are the key groups (or the single big envelope when group_openings is
// off); piece len(groups) is the spacebar, which hangs below the main block.  Each piece
// is convex so bezel_cuts() can hull it on its own for the chamfer; hulling the union
// would fill the inside corners between groups.
module opening_piece2d(i, grow = 0) {
    c = key_clear + grow;
    if (i < len(groups)) {
        g = groups[i];
        translate([g[0] - c, g[1] - c]) square([g[2] - g[0] + 2 * c, g[3] - g[1] + 2 * c]);
    } else {
        translate([space_cx - space_cap_w / 2 - c, space_cy - space_cap_d / 2 - c])
            square([space_cap_w + 2 * c, main_y0 - (space_cy - space_cap_d / 2) + c + 1]);
    }
}
// opening2d: all the windows together.
module opening2d(grow = 0) { for (i = [0 : len(groups)]) opening_piece2d(i, grow); }

/* ---------------------------------------------------------------- tray */

// tray_shell: walls and floor.  Outer outline extruded up to the wall top and trimmed to the
// floor's underside, minus the cavity trimmed to the floor's inside surface.  The tilt comes
// entirely from the two above_floor_* trims, so the walls stay vertical and print cleanly.
module tray_shell() {
    difference() {
        tray_outer();
        intersection() {
            translate([0, 0, -120]) linear_extrude(240) cav2d();
            above_floor_inside();
        }
    }
}

// tray_outer: the tray's outside, a hull of outline slices: the wall top, and slices up from
// the floor's underside, inset by the rounded-edge profile.  The outline is convex, so the hull
// is exact.  The floor slices are drawn in the floor frame, where plate y maps to
// (y - cav_y0) / cos(tilt), so the walls stay vertical.
module floor2d(inset) { scale([1, 1 / cos(tilt)]) translate([0, -cav_y0]) outer2d(inset); }
module tray_outer() {
    hull() {
        translate([0, 0, z_top - 0.01]) linear_extrude(0.01) outer2d();
        for (i = [0 : edge_steps]) let(d = base_r * i / edge_steps)
            floorf() translate([0, 0, -floor_t + d]) linear_extrude(0.01) floor2d(td_inset(base_r, d));
    }
}

// tray_features: everything added to the shell inside the cavity.
//   * four rear bosses the plate screws into, each with a rib back to the rear wall;
//   * two rear-corner bosses carrying 4.6 mm pins into the plate's 5 mm locating holes;
//   * two front-corner rests carrying 3.1 mm pins into the plate's front M3 holes (no screws
//     there; the bezel's front columns clamp that corner down);
//   * thin ledges under the plate's front and side edges so it cannot sag between bosses;
//   * pads under the seven bezel columns, deep enough for the recessed case screw heads.
// Everything the plate rests on tops out at -plate_t, i.e. the plate's underside.
module tray_features() {
    // pads under the bezel columns, parallel to the floor like the column ends above them
    if (col_pad_h > 0) for (c = col_xy)
        floorf() translate([c[0], yf(c[1]), -0.6]) cylinder(d = col_pad_d, h = col_pad_h + 0.6);
    // rear plate bosses, ribbed to the rear wall
    for (x = rear_holes_x) hull() {
        post(x, rear_hole_y, 7, -plate_t);
        translate([x - 3.5, cav_y1 - 0.5, zfl(cav_y1) - floor_t + 0.6]) cube([7, 1, -plate_t - (zfl(cav_y1) - floor_t + 0.6)]);
    }
    // locating pin bosses at the rear corners
    for (p = pin_holes) {
        post(p[0], p[1], 7, -plate_t);
        translate([p[0], p[1], -plate_t - 0.1]) cylinder(d = pin_d, h = plate_t - 0.2);
    }
    // front corner rests with a pin through the plate's M3 holes
    for (p = front_holes) {
        post(p[0], p[1], 7, -plate_t);
        translate([p[0], p[1], -plate_t - 0.1]) cylinder(d = 3.1, h = plate_t - 0.2);
    }
    // ledges under the plate edges
    if (front_ledge) intersection() {
        translate([cav_x0, ledge_y0, zfl(cav_y0) - floor_t]) cube([cav_x1 - cav_x0, (PY0 + 1.24) - ledge_y0, -plate_t - (zfl(cav_y0) - floor_t)]);
        above_floor_outside();
    }
    // the lit logo's light box
    if (logo_light) light_box();
    // power bay: standoffs for the battery board, square to the floor, and the cell tray's rim
    if (battery) {
        for (h = bat_holes) floorf() translate([bat_x0 + h[0], yf(bat_y0 + h[1]), -0.6])
            cylinder(d = bat_standoff_d, h = bat_standoff_h + 0.6);
        floorf() translate([0, 0, -0.6]) linear_extrude(bat_rim_h + 0.6) difference() {
            x0 = bat_cell_x0; x1 = x0 + bat_cell[0]; y0 = yf(bat_cell_y0); y1 = yf(bat_cell_y0 + bat_cell[1]);
            translate([x0 - bat_rim_t, y0 - bat_rim_t]) square([x1 - x0 + 2 * bat_rim_t, y1 - y0 + 2 * bat_rim_t]);
            translate([x0, y0]) square([x1 - x0, y1 - y0]);
            // wire gaps in the middle of each side
            translate([(x0 + x1 - bat_rim_gap) / 2, y0 - 2 * bat_rim_t]) square([bat_rim_gap, y1 - y0 + 4 * bat_rim_t]);
            translate([x0 - 2 * bat_rim_t, (y0 + y1 - bat_rim_gap) / 2]) square([x1 - x0 + 4 * bat_rim_t, bat_rim_gap]);
        }
    }
    side_y0 = logo_light ? ledge_y0 : cav_y0;
    if (side_ledge) intersection() {
        union() {
            translate([cav_x0 - 1, side_y0, zfl(cav_y1) - floor_t]) cube([(PX0 + 2.0) - (cav_x0 - 1), cav_y1 - side_y0, -plate_t - (zfl(cav_y1) - floor_t)]);
            translate([PX1 - 2.0, side_y0, zfl(cav_y1) - floor_t]) cube([(cav_x1 + 1) - (PX1 - 2.0), cav_y1 - side_y0, -plate_t - (zfl(cav_y1) - floor_t)]);
        }
        above_floor_outside();
    }
}

// tray_cuts: everything subtracted from the tray.  Heat-set insert holes in the rear bosses,
// the seven counterbored screw holes through the floor for the bezel columns, the rubber-foot
// recesses, the rear connector opening (DB25 panel cutout or a plain cable hole), and the
// snap-hook pockets.
module tray_cuts() {
    // insert holes in the rear bosses
    for (x = rear_holes_x) translate([x, rear_hole_y, -plate_t - insert_depth]) cylinder(d = insert_d, h = insert_depth + 1);
    // bezel column screws through the floor, counterbored from below
    for (c = rear_cols) column_floor_hole(c[0], rear_col_y);
    for (c = front_cols) column_floor_hole(c[0], c[1]);
    for (c = front_screws) column_floor_hole(c[0], c[1]);
    // rubber feet
    for (f = feet) floorf() translate([f[0], yf(f[1]), -floor_t - 1]) cylinder(d = foot_d, h = 1 + foot_depth);
    // rear port
    if (rear_port == "db25") translate([port_x, out_y1 - wall / 2, port_z]) rotate([90, 0, 0]) {
        linear_extrude(wall + 4, center = true) square(db25_cut, center = true);
        for (sx = [-1, 1]) translate([sx * db25_hole_x, 0, 0]) cylinder(d = db25_hole_d, h = wall + 4, center = true, $fn = 24);
    }
    if (rear_port == "cable") translate([port_x, out_y1 - wall / 2, port_z]) rotate([90, 0, 0])
        cylinder(d = cable_d, h = wall + 4, center = true);
    // USB-C openings in the rear wall: J1, and the battery board's outside port
    if (usb_port) rear_opening(usb_x, usb_z, usb_hole);
    if (battery) rear_opening(bat_port_x, bat_port_z, bat_port_hole);
    if (power_port) translate([power_port_x, out_y1 - wall / 2, power_port_z]) rotate([90, 0, 0])
        cylinder(d = power_port_d, h = 2 * wall + 8, center = true, $fn = 64);
    // finger holes under BOOT and RESET, with a chamfer on the underside
    if (button_holes) for (b = buttons) {
        translate([b[0], b[1], -120]) cylinder(d = button_hole_d, h = 120 + zfl(b[1]) + 1);
        floorf() translate([b[0], yf(b[1]), -floor_t - 0.01]) cylinder(d1 = button_hole_d + 2, d2 = button_hole_d, h = 1);
    }
    // pilot holes in the battery board's standoffs
    if (battery) for (h = bat_holes) floorf() translate([bat_x0 + h[0], yf(bat_y0 + h[1]), 0])
        cylinder(d = bat_tap_d, h = bat_standoff_h + 1);
    // snap-hook pockets in the front wall and ledge relief behind the tabs
    if (front_hooks) for (x = hook_x) hook_pocket(x);
    // the LED strip's wires into the lit logo's light box
    if (logo_light) light_notch();
}

// rear_opening: a rounded-rectangle hole through the rear wall, w x h, centered on (x, z),
// with a 0.6 mm chamfer on the outside.
module rear_opening(x, z, size) {
    w = size[0]; h = size[1]; r = min(h / 2, 2.5);
    translate([x, out_y1 - wall / 2, z]) rotate([90, 0, 0])
        linear_extrude(wall + 4, center = true) rrect(-w / 2, -h / 2, w / 2, h / 2, r);
    translate([x, out_y1 + 0.01, z]) rotate([90, 0, 0])
        linear_extrude(0.6, scale = [w / (w + 1.2), h / (h + 1.2)]) rrect(-w / 2 - 0.6, -h / 2 - 0.6, w / 2 + 0.6, h / 2 + 0.6, r + 0.6);
}

// hook_pocket: what the tray gives up for one snap tab at plate-x.  A blind pocket in the
// front wall's inner face where the catch lands, and a relief in the front ledge behind the
// tab so the tab can hang down and flex inward.  The pocket's roof edge is what the catch's
// release face bears on, so it is placed where that face crosses the wall plane (the tab sits
// 0.2 off the wall), less hook_preload; a roof with clearance above the catch lets the bezel lift.
module hook_pocket(x) {
    zc = z_top - hook_len;                       // bottom of the catch
    rel = hook_bump / tan(hook_release);         // vertical run of the release face, as in bezel_hook()
    z_roof = zc + hook_catch_h - rel * 0.2 / hook_bump - hook_preload;
    // blind pocket in the wall's inner face
    translate([x - hook_w / 2 - hook_clear, cav_y0 - hook_pocket_d, zc - hook_clear])
        cube([hook_w + 2 * hook_clear, hook_pocket_d + 0.01, z_roof - (zc - hook_clear)]);
    // relieve the front ledge from the wall face to its inner edge so the tab can hang and flex
    // (with a lit logo the front wall is well in front of the ledge, so there is nothing to relieve)
    if (!logo_light) translate([x - hook_w / 2 - 1, cav_y0 - 0.01, zc - 1])
        cube([hook_w + 2, (PY0 + 1.24) - cav_y0 + 0.02, -plate_t - (zc - 1)]);
}

// hook_guide_rib: optional (hook_guide) rib standing on the floor behind a tab.  It leaves the
// tab exactly the room the catch needs to clear the wall top (bump - 0.2 standoff +
// clearance), so the tab has to bend and then snaps back instead of leaning away into the
// cavity.  Firmer click, harder to open.
module hook_guide_rib(x) {
    zc = z_top - hook_len;
    y0 = cav_y0 + 0.2 + hook_t + (hook_bump - 0.2) + hook_clear;   // rib face
    intersection() {
        translate([x - hook_w / 2 - 1, y0, zc - 1]) cube([hook_w + 2, hook_guide_t, -plate_t - 0.3 - (zc - 1)]);
        above_floor_inside();
    }
}

// column_floor_hole: a screw hole through the floor and column pad under a bezel column,
// counterbored from below so the screw head sits screw_recess inside the underside.
module column_floor_hole(x, y) {
    translate([x, y, -120]) cylinder(d = screw_clear_d, h = 120);
    translate([x, y, -120]) cylinder(d = cbore_d, h = 120 + zfl(y) - (floor_t - cbore_depth));
}

// tray: the complete bottom shell in one piece (shell + features - cuts, plus guide ribs).
module tray() {
    difference() {
        // the features are clipped to the outside, so nothing that runs into a wall (the plate
        // ledges do) can show through a rounded corner
        intersection() { union() { tray_shell(); tray_features(); } tray_outer(); }
        tray_cuts();
    }
    if (front_hooks && hook_guide) for (x = hook_x) hook_guide_rib(x);
}

// tray_joint: the lap-joint region at the tray split, used both ways.  It covers the upper
// half of the floor for `lap` mm past the split and the outer half of the front and rear
// walls for `lap_w` mm.  tray_left keeps this region shrunk by joint_clear (the tongue);
// tray_right has it grown by joint_clear removed (the pocket), so the halves slide together
// with 2 x joint_clear of clearance.
module tray_joint(c) {
    xs = tray_split_x;
    // upper half of the floor between the wall inner faces
    floorf() translate([xs - 1, -c, -floor_t / 2 - c])
        cube([lap + 1 + c, yf(cav_y1) + 2 * c, floor_t / 2 + c + 0.01]);
    // outer half of the front and rear walls, full height, including the floor beneath them
    translate([xs - 1, out_y0 - 1, -150]) cube([lap_w + 1 + c, wall / 2 + 1 + c, 300]);
    translate([xs - 1, out_y1 - wall / 2 - c, -150]) cube([lap_w + 1 + c, wall / 2 + 1 + c, 300]);
}

// tray_left / tray_right: the two printable halves.  Left is everything west of the split
// plus the tongue; right is everything east of the split minus the pocket.
module tray_left() {
    union() {
        intersection() { tray(); translate([-1000, -500, -200]) cube([1000 + tray_split_x, 1000, 400]); }
        intersection() { tray(); tray_joint(-joint_clear); }
    }
}
module tray_right() {
    difference() {
        intersection() { tray(); translate([tray_split_x, -500, -200]) cube([1000, 1000, 400]); }
        tray_joint(joint_clear);
    }
}

/* ---------------------------------------------------------------- bezel */

// bezel_slab: the top plate of the bezel, with a rounded outer top edge (td_inset).  If the plate screw heads cannot be fully pocketed (deck_raise > 0) a
// raised rear deck is hulled on with a 45 deg slope at its front; with wafer heads it is not.
module bezel_slab() {
    // main slab with a rounded outer top edge: a hull of outline slices down from the top face
    hull() {
        translate([0, 0, z_top]) linear_extrude(0.01) outer2d();
        for (i = [0 : edge_steps]) let(d = edge_r * i / edge_steps)
            translate([0, 0, main_top - d - 0.01]) linear_extrude(0.01) outer2d(td_inset(edge_r, d));
    }
    // raised rear deck with a 45 deg slope at its front (only if the screw heads can't be pocketed)
    if (deck_raise > 0) hull() {
        translate([0, 0, z_top]) linear_extrude(bezel_t - bezel_cham) intersection() { outer2d();           halfplane_y(y_deck0); }
        translate([0, 0, z_top]) linear_extrude(bezel_t)              intersection() { outer2d(bezel_cham); halfplane_y(y_deck0 + bezel_cham); }
        translate([0, 0, z_top]) linear_extrude(deck_top - z_top - bezel_cham) intersection() { outer2d();           halfplane_y(y_deck0 + deck_raise); }
        translate([0, 0, z_top]) linear_extrude(deck_top - z_top)              intersection() { outer2d(bezel_cham); halfplane_y(y_deck0 + deck_raise + bezel_cham); }
    }
}

// bezel_cuts: the keycap windows (straight through, plus a hull per piece for the small top
// chamfer), the hollow under a raised rear deck if there is one, and the shallow pockets in
// the underside over the four plate screw heads.
module bezel_cuts() {
    // key openings with a small chamfer on the top edge
    translate([0, 0, z_top - 1]) linear_extrude(10) opening2d();
    for (i = [0 : len(groups)]) hull() {
        translate([0, 0, main_top - open_cham]) linear_extrude(0.01) opening_piece2d(i);
        translate([0, 0, main_top]) linear_extrude(1) opening_piece2d(i, open_cham);
    }
    // hollow under the rear deck (only if raised)
    if (deck_raise > 0) translate([0, 0, z_top - 1]) linear_extrude(deck_under - z_top + 1)
        intersection() { cav2d(skirt_t + 0.2); halfplane_y(y_pocket0); }
    // the engraved badges
    if (badges && badge_inlay) translate([0, 0, main_top - inlay_depth]) linear_extrude(inlay_depth + 1) badge_pockets2d();
    if (badges && logo_light) light_cuts();
    if (badges && !badge_inlay) translate([0, 0, main_top - badge_depth]) linear_extrude(badge_depth + 1) badges2d();
    // shallow pockets over the plate screw heads
    if (head_pocket > 0) for (x = rear_holes_x)
        translate([x, rear_hole_y, deck_under - 1]) cylinder(d = plate_screw_head_d + 1.5, h = 1 + head_pocket);
}

// bezel_columns: the seven columns that hang from the bezel to the floor and take the screws
// from below.  Five rear columns pass through the plate's rear slots and notches (heat-set
// inserts); two front columns pass through the plate's 6.5 mm corner holes (self-tapping,
// they are only 6 mm across) and carry a small bump that presses the plate onto its rest.
module bezel_columns() {
    // rear columns through the plate's slots, heat-set inserts
    for (c = rear_cols) bezel_column(c[0], rear_col_y, c[1], deck_under, insert_d, insert_depth);
    // the extension's front columns, in front of the plate, heat-set inserts
    for (c = front_screws) bezel_column(c[0], c[1], 8, z_top, insert_d, insert_depth);
    // front columns through the 6.5 mm holes, self tapping
    for (c = front_cols) {
        bezel_column(c[0], c[1], 6.0, z_top, tap_d, 8);
        translate([c[0], c[1], z_top - clamp_bump]) cylinder(d = 11, h = clamp_bump + 0.01);
    }
}

// bezel_column: one column of diameter d from 0.2 mm above the tray's column pad up to ztop,
// with a screw hole of diameter hole_d and depth hole_h up from the pad.
module bezel_column(x, y, d, ztop, hole_d, hole_h) {
    difference() {
        intersection() {
            translate([x, y, -120]) cylinder(d = d, h = 120 + ztop);
            floorf() translate([-1000, -1000, col_pad_h + 0.2]) cube([2000, 2000, 300]);
        }
        translate([x, y, -120]) cylinder(d = hole_d, h = 120 + zfl(y) + col_pad_h + hole_h + 1);
    }
}

// bezel_skirt: a thin lip hanging from the bezel underside into the gap between the plate
// edge and the wall (plate_gap), 0.2 mm off the wall.  It registers the bezel to the tray.
// The plate's square corners reach into the cavity's rounded corners, so the skirt leaves the
// corners out: it runs along the straight walls only.
module bezel_skirt() {
    translate([0, 0, z_top - skirt_h]) linear_extrude(skirt_h + 0.01) difference() {
        cav2d(0.2);
        cav2d(0.2 + skirt_t);
        for (x = [cav_x0, cav_x1 - cav_r], y = [cav_y0, cav_y1 - cav_r]) translate([x - 1, y - 1]) square(cav_r + 2);
    }
}

// bezel_hook: one snap tab at plate-x.  A taller piece of skirt (hook_len long) with a catch
// on its wall-facing side: a (y, z) profile extruded along x, 45 deg lead-in on the bottom so
// it rides over the wall top, hook_release deg on the top so it can be lifted off again.
module bezel_hook(x) {
    y0 = cav_y0 + 0.2;                           // tab outer face, 0.2 off the wall like the skirt
    z0 = z_top - hook_len;
    translate([x - hook_w / 2, y0, z0]) cube([hook_w, hook_t, hook_len + 0.01]);
    // catch: (y, z) profile extruded along x; 45 deg lead-in below, `hook_release` above
    rel = hook_bump / tan(hook_release);        // vertical run of the release face
    translate([x - hook_w / 2 + 1, 0, 0]) rotate([90, 0, 90]) linear_extrude(hook_w - 2)
        polygon([[y0 + 0.01, z0], [y0 - hook_bump, z0 + hook_bump],
                 [y0 - hook_bump, z0 + hook_catch_h - rel], [y0 + 0.01, z0 + hook_catch_h]]);
}

// bezel: the complete top frame in one piece.
module bezel() {
    union() {
        difference() { bezel_slab(); bezel_cuts(); }
        bezel_columns();
        bezel_skirt();
        if (front_hooks) for (x = hook_x) bezel_hook(x);
    }
}

// bezel_left_region: the volume that belongs to the left bezel half, grown by c: everything
// west of the split, plus the upper half of the slab for bezel_lap mm past it.  bezel_left
// keeps it; bezel_right removes it grown by joint_clear, which leaves joint_clear under the
// lap and at its end.
module bezel_left_region(c = 0) {
    zl = z_top + bezel_t / 2;
    translate([-1000, -500, -200]) cube([1000 + bezel_split_x + c, 1000, 400]);
    translate([-1000, -500, zl - c]) cube([1000 + bezel_split_x + bezel_lap + c, 1000, 200]);
}
module bezel_left()  { intersection() { bezel(); bezel_left_region(0); } }
module bezel_right() { difference()   { bezel(); bezel_left_region(joint_clear); } }

/* ---------------------------------------------------------------- pigtail insert */

// port_insert: in its print frame, the flange's outside face on the bed (z = 0), x along the
// wall, y up the wall, z into the case.  Flange, then the plug that fills the cutout (flush with
// the wall's inside face), then the collar; a hole through all of it for the cable.
pi_wall_t = wall + corner_grow;                     // the rear wall's thickness
module port_insert() {
    fw = 2 * (db25_hole_x + 4.5);                   // wide enough to carry the screws
    fh = db25_cut[1] + 2 * pi_flange_m;
    cd = pi_cable_d + pi_cable_clear;
    co = pi_cable_d + 2 * pi_collar_t;
    difference() {
        union() {
            // flange, with a 0.8 mm chamfer on the outside edge (the bed side)
            hull() {
                linear_extrude(0.01) rrect(-fw / 2 + 0.8, -fh / 2 + 0.8, fw / 2 - 0.8, fh / 2 - 0.8, pi_flange_r - 0.8);
                translate([0, 0, 0.8]) linear_extrude(pi_flange_t - 0.8) rrect(-fw / 2, -fh / 2, fw / 2, fh / 2, pi_flange_r);
            }
            // plug: the cutout less the clearance, the wall's thickness deep
            translate([0, 0, pi_flange_t - 0.01]) linear_extrude(pi_wall_t + 0.01)
                square([db25_cut[0] - 2 * pi_clear, db25_cut[1] - 2 * pi_clear], center = true);
            // collar on the inside, with the zip-tie groove near its end
            translate([0, 0, pi_flange_t + pi_wall_t - 0.01]) difference() {
                cylinder(d = co, h = pi_collar_l + 0.01, $fn = 64);
                translate([0, 0, pi_collar_l - pi_tie_w - 1.5]) difference() {
                    cylinder(d = co + 1, h = pi_tie_w, $fn = 64);
                    cylinder(d = co - 2 * pi_tie_d, h = pi_tie_w, $fn = 64);
                }
            }
        }
        // the cable, with a small lead-in chamfer on the outside
        translate([0, 0, -1]) cylinder(d = cd, h = pi_flange_t + pi_wall_t + pi_collar_l + 2, $fn = 64);
        translate([0, 0, -0.01]) cylinder(d1 = cd + 1.2, d2 = cd, h = 0.6, $fn = 64);
        // M2 screws into the heat-set inserts in the wall
        for (sx = [-1, 1]) translate([sx * db25_hole_x, 0, -1]) cylinder(d = pi_screw_d, h = pi_flange_t + 2, $fn = 24);
    }
}
// port_insert_split: the same insert cut in two through the cable hole, for a cable that comes
// with both ends already on (the 2x13 housing passes the DB25 cutout, but not the 7.4 mm hole).
// Plug the housing onto J2 through the empty cutout, close the halves round the cable from
// outside, one M2 screw each, then a zip tie in the collar's groove holds them together.
// pis_kerf comes off each cut face, so the closed bore is pi_cable_clear smaller: it grips.
pis_kerf      = pi_cable_clear / 2;
pis_gap       = 6;      // between the two halves on the bed
module port_insert_half(s) {                        // s = -1 left, 1 right (looking from outside)
    translate([-s * pis_kerf, 0, 0]) intersection() {
        port_insert();
        translate([s > 0 ? pis_kerf : -100 - pis_kerf, -50, -1]) cube([100, 100, 100]);
    }
}
module port_insert_split() {
    for (s = [-1, 1]) translate([s * pis_gap / 2, 0, 0]) port_insert_half(s);
}
// in place on the case, for the assembly view: the print frame's z runs into the case (-y)
module port_insert_placed() {
    translate([port_x, out_y1 + pi_flange_t, port_z]) rotate([90, 0, 0])
        if (pi_split) for (s = [-1, 1]) port_insert_half(s); else port_insert();
}
// the collar must stay under the PCB and clear of the floor
pi_collar_r = (pi_cable_d + 2 * pi_collar_t) / 2;
if (rear_port == "db25") {
    assert(port_z + pi_collar_r <= -(plate_t + plate_to_pcb + pcb_t) - 0.5, "the pigtail insert's collar reaches the PCB");
    assert(port_z - pi_collar_r >= zfl(cav_y1 - pi_collar_l) + 0.5, "the pigtail insert's collar reaches the floor");
    assert(pi_cable_d + pi_cable_clear + 2 <= db25_cut[1] - 2 * pi_clear, "the cable is too thick for the DB25 cutout");
}

/* ---------------------------------------------------------------- hole plugs */

// usb_plug / power_plug: blanks for the rear wall's J1 opening and the power port's hole, for a
// case printed with an opening that ends up unused (the power port, with the cable's USB power
// branch).  A body that fills the hole, flush with the outside face, on a flange that is glued
// to the wall's inside face.  They print flange down, as exported.
plug_clear  = 0.15;     // gap around the body, each side
plug_flange = 1.2;      // flange thickness
plug_margin = 2.0;      // how far the flange reaches past the hole
rear_wall_t = out_y1 - cav_y1;
module usb_plug() {
    w = usb_hole[0]; h = usb_hole[1]; r = min(h / 2, 2.5);
    linear_extrude(plug_flange) rrect(-w / 2 - plug_margin, -h / 2 - plug_margin, w / 2 + plug_margin, h / 2 + plug_margin, r + plug_margin);
    translate([0, 0, plug_flange - 0.01]) linear_extrude(rear_wall_t + 0.01)
        rrect(-w / 2 + plug_clear, -h / 2 + plug_clear, w / 2 - plug_clear, h / 2 - plug_clear, r - plug_clear);
}
module power_plug() {
    cylinder(d = power_port_d + 2 * plug_margin, h = plug_flange, $fn = 64);
    translate([0, 0, plug_flange - 0.01]) cylinder(d = power_port_d - 2 * plug_clear, h = rear_wall_t + 0.01, $fn = 64);
}
// the flanges must clear the floor, the plate above and the bezel skirt inside the rear wall
assert(usb_z + usb_hole[1] / 2 + plug_margin <= -plate_t - 0.5, "the USB plug's flange reaches the plate");
assert(power_port_z - power_port_d / 2 - plug_margin >= zfl(cav_y1) + 0.5, "the power plug's flange reaches the floor");

/* ---------------------------------------------------------------- reference geometry */

// plate_ref: stand-ins for the steel plate (with its holes, slots and key openings) and the
// PCB, for the assembly view only.  Not printed.
module plate_ref() {
    color("silver") translate([0, 0, -plate_t]) linear_extrude(plate_t) difference() {
        translate([PX0, PY0]) square([PX1 - PX0, PY1 - PY0]);
        for (x = rear_holes_x) translate([x, rear_hole_y]) circle(d = 3.5);
        for (p = front_holes) translate(p) circle(d = 3.5);
        for (p = front_cols) translate(p) circle(d = 6.5);
        for (p = pin_holes) translate(p) circle(d = 5);
        for (c = rear_cols) hull() { translate([c[0], rear_hole_y]) circle(d = 9); translate([c[0] - 4.5, rear_hole_y]) square([9, 20]); }
        opening2d(-key_clear - 2);
    }
    color("darkgreen") translate([0, 0, -plate_t - plate_to_pcb - pcb_t]) linear_extrude(pcb_t) difference() {
        translate([PCBX0, PCBY0]) square([PCBX1 - PCBX0, PCBY1 - PCBY0]);
        translate([PCBX0 - 1, PCBY0 - 1]) square([(-167.62) - PCBX0 + 1, (-40.98) - PCBY0 + 1]);
        translate([PCBX0 - 1, PCBY0 - 1]) square([(-156.62) - PCBX0 + 1, (-44.53) - PCBY0 + 1]);
        translate([189.48, PCBY0 - 1]) square([PCBX1 - 189.48 + 1, (-40.98) - PCBY0 + 1]);
        translate([178.48, PCBY0 - 1]) square([PCBX1 - 178.48 + 1, (-44.53) - PCBY0 + 1]);
    }
    // J1 under the board's rear edge
    color("gray") translate([usb_x - 4.47, PCBY1 - 8.39, pcb_under - 3.26]) cube([8.94, 8.39, 3.26]);
    // the power bay's stand-ins: the battery board with a USB-A-height block, and the cell
    if (battery) {
        color("royalblue") floorf() translate([bat_x0, yf(bat_y0), bat_standoff_h]) {
            cube([bat_board[0], bat_board[1], pcb_t]);
            translate([bat_board[0] / 2 - 7, 2, pcb_t]) cube([14, 14, bat_board_h]);
        }
        color("orange") floorf() translate([bat_cell_x0 + 2, yf(bat_cell_y0) + 1, 0.2])
            cube([bat_cell[0] - 4, bat_cell[1] - 2, 7.5]);
    }
}

/* ---------------------------------------------------------------- output */

// print_tray: tray print orientation.  The floor is tilted in the model, so rotate the part
// by `tilt` to lay the floor flat and drop it onto z = 0.
module print_tray() {
    zoff = cav_y0 * sin(tilt) - depth_front * cos(tilt) - floor_t;
    translate([0, 0, -zoff]) rotate([tilt, 0, 0]) children();
}
// print_bezel: bezel print orientation, top face down on the bed.
module print_bezel() { translate([0, 0, deck_top]) rotate([180, 0, 0]) children(); }

// cropped: if `crop` is set, keep only that [x0, y0, x1, y1] region (plate coords) of the
// children, for looking closely at one area of the model.
module cropped() {
    if (len(crop) == 4) intersection() { children(); translate([crop[0], crop[1], -100]) cube([crop[2] - crop[0], crop[3] - crop[1], 200]); }
    else children();
}

// badge_test: the bezel slab around the two badge pockets, face down like the bezel.  The
// logo's piece is moved from the far left to sit beside the name's, centered under it.
badge_test_dx = text_x1 - 37 - logo_cx;
// the frames the printable parts are exported in, so the logo's colour parts line up
module bezel_left_frame() { translate([-(out_x0 + bezel_split_x) / 2, (out_y0 + out_y1) / 2, 0]) print_bezel() children(); }
module bezel_right_frame() { translate([-(out_x1 + bezel_split_x) / 2, (out_y0 + out_y1) / 2, 0]) print_bezel() children(); }
module badge_test_frame() { translate([-(text_x1 - 37), badge_y - 12, 0]) children(); }
module badge_test() {
    m = 4;
    print_bezel() {
        intersection() {
            bezel();
            translate([0, 0, z_top]) linear_extrude(10) offset(delta = m) translate([text_x1, badge_y]) badge_plate2d();
        }
        if (!logo_light) translate([badge_test_dx, -24, 0]) intersection() {
            bezel();
            translate([logo_cx - logo_d / 2 - m, badge_y - logo_d / 2 - m, z_top]) cube([1.06 * logo_d + 2 * m, logo_d + 2 * m, 10]);
        }
    }
}

// The lit logo's insert, face down (the bed side is its face), centered on the logo
module light_insert_frame() { translate([0, 0, main_top]) rotate([180, 0, 0]) translate([-logo_cx, -badge_y, 0]) children(); }
// corner_test_*: the front-left corner of the tray and the bezel, around the light box and the
// logo, to try the insert, the LED strip and the light before printing the whole case.  The
// tray's piece keeps the corner rest and its pin, so the plate's corner can sit on it.
corner_x1 = light_x1 + light_wall + 6;
corner_y1 = front_holes[0][1] + 4.5;
module corner_window() { translate([out_x0 - 1, out_y0 - 1, -200]) cube([corner_x1 - out_x0 + 1, corner_y1 - out_y0 + 1, 400]); }

// test_window: a slab of the model between plate x0 and x1, for the joint test slices
test_wall_h = 6;        // how much wall the tray test slice keeps above the floor
module test_window(x0, x1) { translate([x0, -500, -200]) cube([x1 - x0, 1000, 400]); }

// Part selector.  The assembly view shows the halves in place with the plate/PCB stand-in;
// the printable parts are moved to the print orientation and centerd on the bed.
if (part == "assembly") cropped() {
    if (search(["tray"], show)  != [[]]) { tray_left(); tray_right(); }
    if (search(["bezel"], show) != [[]]) color("lightsteelblue") { bezel_left(); bezel_right(); }
    if (search(["plate"], show) != [[]]) plate_ref();
    if (search(["insert"], show) != [[]] && rear_port == "db25") color("dimgray") port_insert_placed();
    if (search(["bezel"], show) != [[]] && logo_light && badges) {
        color("white") light_insert(0); color("royalblue") light_insert(1); color("red") light_insert(2);
    }
}
else if (part == "tray")        print_tray()  cropped() tray();
else if (part == "bezel")       print_bezel() cropped() bezel();
else if (part == "tray_left")   translate([-(out_x0 + tray_split_x) / 2, -(out_y0 + out_y1) / 2, 0]) print_tray()  cropped() tray_left();
else if (part == "tray_right")  translate([-(out_x1 + tray_split_x) / 2, -(out_y0 + out_y1) / 2, 0]) print_tray()  cropped() tray_right();
else if (part == "bezel_left")  bezel_left_frame() cropped() bezel_left();
else if (part == "logo_blue")   bezel_left_frame() logo_colour(1);
else if (part == "logo_red")    bezel_left_frame() logo_colour(2);
else if (part == "bezel_right") bezel_right_frame() cropped() bezel_right();
else if (part == "badge_letters") bezel_right_frame() badge_letters();
else if (part == "port_insert") port_insert();
else if (part == "port_insert_split") port_insert_split();
else if (part == "usb_plug")    usb_plug();
else if (part == "power_plug")  power_plug();
else if (part == "logo_inserts") logo_inserts();
else if (part == "logo_light")      light_insert_frame() light_insert(0);
else if (part == "logo_light_blue") light_insert_frame() light_insert(1);
else if (part == "logo_light_red")  light_insert_frame() light_insert(2);
else if (part == "corner_test_tray")  translate([-(out_x0 + corner_x1) / 2, -(out_y0 + corner_y1) / 2, 0]) print_tray() intersection() { tray_left(); corner_window(); }
else if (part == "corner_test_bezel") translate([-(out_x0 + corner_x1) / 2, (out_y0 + corner_y1) / 2, 0]) print_bezel() intersection() { bezel_left(); corner_window(); }
else if (part == "badge_plate")  badge_plate();
else if (part == "badge_test")   badge_test_frame() badge_test();
else if (part == "badge_test_blue") badge_test_frame() print_bezel() translate([badge_test_dx, -24, 0]) logo_colour(1);
else if (part == "badge_test_letters") badge_test_frame() print_bezel() badge_letters();
else if (part == "badge_test_red")  badge_test_frame() print_bezel() translate([badge_test_dx, -24, 0]) logo_colour(2);
// the joint test slices: both halves of a short slice across the joint, pulled 10 mm apart
else if (part == "bezel_joint_test") translate([-bezel_split_x, (out_y0 + out_y1) / 2, 0]) print_bezel() {
    translate([-10, 0, 0]) intersection() { bezel_left();  test_window(bezel_split_x - 10, bezel_split_x + bezel_lap + 6); }
    translate([ 10, 0, 0]) intersection() { bezel_right(); test_window(bezel_split_x - 10, bezel_split_x + bezel_lap + 6); }
}
else if (part == "tray_joint_test") translate([-tray_split_x, -(out_y0 + out_y1) / 2, 0]) intersection() {
    print_tray() {
        translate([-10, 0, 0]) intersection() { tray_left();  test_window(tray_split_x - 10, tray_split_x + lap_w + 6); }
        translate([ 10, 0, 0]) intersection() { tray_right(); test_window(tray_split_x - 10, tray_split_x + lap_w + 6); }
    }
    translate([-500, -500, 0]) cube([1000, 1000, floor_t + test_wall_h]);   // the floor and the bottom of the walls
}
