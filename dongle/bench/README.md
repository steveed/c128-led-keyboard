# Breadboard dongle: a devkit and a CH446Q on the 128D's keyboard port

The dongle's core on a breadboard, from the bench parts: an ESP32-S3 devkit drives a CH446Q
whose switches sit across the 128D's keyboard rows and columns, and types whatever is sent to
it over the devkit's USB console from a terminal on the Mac.

```
Mac (screen) ──USB──► ESP32-S3 devkit ──IO12/38/39/40──► CH446Q ──► 2 x 13 socket ──ribbon──► IDC DB25 male ──► 128D
```

**Stage 1 (this page):** that chain, to prove the matrix and the key combinations: every
key, SHIFT, CTRL and C= chords, RUN/STOP, the cursor and function keys, and the CH446Q's
on-resistance against a live 128D's scan (plan proof 3, on the machine the dongle is for).
Three 2N7000s add CAPS LOCK, 40/80 and RESTORE.  **Stage 2, later:** the 128D's own keyboard
passed through on the same ribbon, and RESTORE sense; see the end of this page.

It uses the bench rig's pins (`firmware/main/pins.h`, bench block; the same CH446Q wiring as
[pcb/bench/README.md](../../pcb/bench/README.md)), so the breadboard can grow into the full
bench rig later.

## Parts

One ESP32-S3-DevKitC-1, one CH446Q on its LQFP-44 adapter (Adafruit 1162), 10k x2, 100 nF x1,
an 830-point breadboard and jumpers; for the cable, the 26-way ribbon, the IDC DB25 male and
one 2 x 13 IDC socket.

## The cable

About 50 cm of ribbon with the IDC DB25 male at one end and the 2 x 13 IDC socket at the
other, both with the red stripe (conductor 1) at pin 1.

- The IDC DB25 takes 25 conductors: split conductor 26 back from the ribbon where it is
  crimped.
- An IDC DB25 puts conductor n on D-sub pin (n + 1) / 2 for odd n and 13 + n / 2 for even n.
  Conductor n is socket pin n, so the socket's pinout is the rev 3 board's J2 (`HOST_PINS` in
  `pcb/tools/gen_sch.py`) and the table below.
- **Meter it before it meets the 128D:** each DB25 pin to its socket pin from the table, then
  each pin to its neighbours for shorts.
- At the breadboard end, push male-to-male jumpers straight into the socket's holes.  (A box
  header in the breadboard would short: its two rows are 2.54 mm apart and would share strips.)

## Layout

An 830-point breadboard, rows numbered along its length, columns a-e and f-j across.  The
rails are named by the side they run along, so it doesn't matter which way up the board is:
the a-side minus and j-side minus rails are GND (bridge them), the j-side plus rail is the
devkit's 3V3, and the a-side plus rail is unused.  The devkit sits off the breadboard or on its own; six
wires go to it.

**The CH446Q adapter** straddles the channel in rows 10-31, pins 1 and 44 at the row 10 end:
pins 1-22 in column c (pin 1 at row 10), pins 23-44 in column h (pin 23 at row 31, pin 44 at
row 10), so chip pin p is in row 9 + p (column c) or 54 - p (column h).  Seen from above with
row 10 at the top and column a on the left, that is pin 1 top left and pin 44 top right.  Its board covers columns d-g, so every jumper goes into a-b or i-j.

Every table below names the CH446Q end by **chip pin number**; the hole column is only where
that pin lands with the adapter placed as above.

**Power and ground**

| From | To | Hole | |
|---|---|---|---|
| socket 7 (+5 V from the 128D) | CH446Q 38 (VDD) | row 16 i | the CH446Q's only supply |
| 100 nF | CH446Q 38 (VDD) to j-side minus | row 16 j | VDD decoupling |
| socket 1 (GND) | a-side minus rail | | |
| a-side minus rail | j-side minus rail | | bridge the two GND rails |
| devkit 3V3 | j-side plus rail | | |
| devkit GND | j-side minus rail | | |

**CH446Q strapping** (serial mode)

| CH446Q pin | Signal | To | Hole |
|---|---|---|---|
| 10 | P/S | GND (a-side minus) | row 19 a |
| 12 | GND | GND (a-side minus) | row 21 a |
| 16 | VEE | GND (a-side minus) | row 25 a |
| 18 | AX1 | GND (a-side minus) | row 27 a |
| 19 | AX2 | GND (a-side minus) | row 28 a |
| 20 | AY0 | GND (a-side minus) | row 29 a |
| 21 | AY1 | GND (a-side minus) | row 30 a |
| 40 | AY2 | GND (j-side minus) | row 14 j |
| 42 | AX3 | GND (j-side minus) | row 12 j |
| 43 | AX0 | GND (j-side minus) | row 11 j |
| 14 | STB | 10k to GND (a-side minus) | row 23 a |
| 41 | RST | 10k to 3V3 (j-side plus) | row 13 j |

X11-X15 (pins 8, 25, 24, 1, 2) and NC (9, 22, 23, 32, 44) stay open.

**ESP32 control**

| Devkit | CH446Q pin | Signal | Hole |
|---|---|---|---|
| IO12 | 34 | CS/CK | row 20 i |
| IO38 | 36 | DAT | row 18 i |
| IO39 | 14 | STB | row 23 b |
| IO40 | 41 | RST | row 13 i |

The ESP32's 3.3 V levels clear the CH446Q's 2.0 V VIH at a 5 V supply, so nothing needs
shifting.

**Socket to the CH446Q**

| Socket pin | D-sub pin | Signal | CH446Q pin | Hole |
|---|---|---|---|---|
| 25 | 13 | COL0 | 31 (X0) | row 23 i |
| 12 | 19 | COL1 | 30 (X1) | row 24 i |
| 10 | 18 | COL2 | 29 (X2) | row 25 i |
| 8 | 17 | COL3 | 28 (X3) | row 26 i |
| 6 | 16 | COL4 | 27 (X4) | row 27 i |
| 4 | 15 | COL5 | 26 (X5) | row 28 i |
| 2 | 14 | COL6 | 3 (X6) | row 12 b |
| 14 | 20 | COL7 | 4 (X7) | row 13 b |
| 16 | 21 | K0 (COL8) | 5 (X8) | row 14 b |
| 18 | 22 | K1 (COL9) | 6 (X9) | row 15 b |
| 20 | 23 | K2 (COL10) | 7 (X10) | row 16 b |
| 23 | 12 | ROW0 | 33 (Y0) | row 21 i |
| 21 | 11 | ROW1 | 35 (Y1) | row 19 i |
| 19 | 10 | ROW2 | 37 (Y2) | row 17 i |
| 9 | 5 | ROW3 | 39 (Y3) | row 15 i |
| 15 | 8 | ROW4 | 17 (Y4) | row 26 b |
| 13 | 7 | ROW5 | 15 (Y5) | row 24 b |
| 11 | 6 | ROW6 | 13 (Y6) | row 22 b |
| 17 | 9 | ROW7 | 11 (Y7) | row 20 b |
| 7 | 4 | +5 V | 38 (VDD) | row 16 i (above) |
| 1 | 1 | GND | | a-side minus |

Socket pins 5 (RESTORE), 22 (40/80) and 24 (CAPS LOCK) go to the FETs below; 3 (D-sub 2, no
pin on the C128) and 26 stay unconnected.

**Lock lines and RESTORE**

A 2N7000 each, legs in rows r, r+1, r+2 of column c.  With the flat face toward column a the
legs read S, G, D from the lower row number.  Each pulls its C128 line to GND, as holding the
key down would; the gate pull-down (100k, or a 20k) keeps it off while the ESP32 boots.

| FET | Line | Source (row r a) | Gate (row r+1) | Drain (row r+2 b) |
|---|---|---|---|---|
| Q1, rows 33-35 | 40/80 | a-side minus | IO42 to e; pull-down from a to a-side minus | socket 22 (D-sub 24) |
| Q2, rows 37-39 | CAPS LOCK | a-side minus | IO2 to e; pull-down from a to a-side minus | socket 24 (D-sub 25) |
| Q3, rows 41-43 | RESTORE | a-side minus | IO13 to e; pull-down from a to a-side minus | socket 5 (D-sub 3) |

The two GND rails are bridged at row 44, past Q3.

## Power

The 128D's +5 V (socket pin 7) feeds the CH446Q only.  The devkit runs from the Mac through its
**USB** port (not the UART port), which also carries the console.  Do **not** connect the
devkit's 5V pin to the 128D's +5 V.  Plug the devkit in before turning the 128D on, so the
CH446Q's RST is held by the pull-up (and then by the ESP32) while the 128D boots.

## Firmware

From `firmware/`:

```
make build-dongle
make flash BUILD=build-dongle
make monitor
```

After that, updates can go over Wi-Fi: `make ota TOKEN=<key>`, the web page's *Firmware*
panel, or the latest GitHub release with `update` ([docs/dongle-ota.md](../../docs/dongle-ota.md)).

The console is then the 128D's keyboard: each character typed in `screen` (or pasted) is typed
on the C128.  Lower-case letters type the key alone and upper case types SHIFT with it, as on
the C128 in its lower/upper case mode.  BASIC keywords need the unshifted keys, so type or
paste them in lower case, or turn on `ctrl-] u` for a listing written in capitals.  Symbols go to the key that carries them; `\` is £, `^`
the up arrow, `_` the left arrow.  Return, backspace (INST/DEL), Tab, the arrow keys, Home,
F1-F8 and Esc work; ctrl-C is RUN/STOP; other ctrl-letters are CTRL+letter.  `} | ~` and
the backquote have no C128 key and are reported on the console.  The arrows (the terminal's, the page's, `{UP}` and
the like, `press up`) are the C64's two cursor keys, with SHIFT for up and left, so they work in
C64 mode and in cartridge menus such as the Ultimate's; the C128's own four arrow keys sit on the
extra K lines, which only 128 mode scans (`press crsr-up` still reaches them).

Listing tokens in braces type the key that makes the character, so a listing printed for
magazines or by petcat pastes as it is: `{CLR}` `{HOME}` `{UP}` `{DOWN}` `{LEFT}` `{RIGHT}`
`{INST}` `{DEL}`, `{RVS ON}` `{RVS OFF}`, the colors `{BLK}` `{WHT}` `{RED}` `{CYN}` `{PUR}`
`{GRN}` `{BLU}` `{YEL}` (CTRL+1-8) and `{ORNG}` `{BRN}` `{LRED}` `{GRY1}` `{GRY2}` `{LGRN}`
`{LBLU}` `{GRY3}` (C=+1-8), `{SPACE}` `{PI}` `{POUND}` `{ESC}`, and graphics as `{CBM-A}` or
`{SHIFT-*}`.  A count repeats it: `{3 DOWN}`, `{8 SHIFT-*}`.  Case and spaces inside the braces
don't matter.  `{F1}` and the other function keys aren't tokens: the C128's F keys type their
KEY strings, not the codes a C64 listing means.  An unknown token is reported and skipped.
`make c128 ARGS='file ../dongle/bench/tokens.bas'` types a sample with colors, reverse,
cursor moves and a box of line graphics.  `screen` keeps ctrl-A for
itself: type ctrl-A then `a` to send CTRL+A to the C128.

`ctrl-]` then one character is a command for the dongle:

| Key | Does |
|---|---|
| `?` | list commands |
| `d` | lock state and typing speed |
| `x` | release every key, then re-apply SHIFT LOCK |
| `S` | toggle SHIFT LOCK (left SHIFT held through the crosspoint; saved) |
| `k` `c` | hold C= / CTRL with the next key (CTRL+digit has no terminal key) |
| `u` | swap case: capitals type without SHIFT and lower case with it, so a listing written in capitals pastes as it is (off at boot) |
| `T` | type the test line (below) |
| `+` `-` | type slower / faster (each key held 40 ms and released 30 ms by default) |
| `C` | toggle CAPS LOCK (Q2; saved) |
| `8` | toggle 40/80 (Q1; saved, applies at the next reset; off at the dongle's first boot) |
| `R` `r` | press RESTORE for 100 ms (Q3); RUN/STOP + RESTORE |
| `p` | switch to the line protocol for programs (below) |

### The line protocol, for programs

`ctrl-] p` switches the console to one command per line, each answered with one `ok` or `err`
line once it has finished, so a program knows when the C128 is done typing.  Sending
`ctrl-] p` again while in it starts over, so a program can always open with it; `raw` goes back.
`firmware/main/proto.h` has the full list:

| Command | Does |
|---|---|
| `type <text>` | types the text with the console's mapping; `\n` Return, `\t` Tab, `\e` Esc, `\\`, `\xHH` |
| `press shift+home` | holds every key but the last and taps the last |
| `hold <keys>` / `release <keys>` / `release all` | keys left down, for chords and games |
| `lock shift\|caps\|4080 on\|off` | the saved locks |
| `restore`, `runstop-restore` | RESTORE, RUN/STOP + RESTORE |
| `case normal\|swap`, `speed <hold> <gap>` | `type`'s case mapping and speed |
| `status`, `keys`, `ping`, `raw` | state, every key name, a no-op, back to raw mode |
| `cancel` | stop what is typing, at once (see below) |

Key names are the legends in `firmware/main/keymap.h`, matched ignoring case, spaces and `- /
_`, with aliases such as `shift`, `ctrl`, `cbm`, `home`, `del`, `up`, `runstop` and `plus`.

From the Mac, `make c128` runs `firmware/tools/c128.py`, which speaks it:

```
make c128 ARGS='file game.bas --swap-case'      # a listing written in capitals
make c128 ARGS='text "print 1+1"'
make c128 ARGS='cmd "press shift+home" status'
```

It waits for each line's `ok` before sending the next, so a listing of any length goes in
without filling the dongle's buffer, and it leaves the dongle in raw mode for `make monitor`.

### Stopping it

Typing can always be stopped mid-run, from anywhere: **ctrl-X** on the USB console (in raw mode
and in the protocol; it never reaches the C128, and it drops the input queued behind it), ctrl-C
in `make c128`, the page's **Cancel** button (`POST /api/cancel`), or MCP's `cancel` tool.  The
key down is let go at once, the rest is dropped, and the command answers `err cancelled`; web
and MCP requests still waiting their turn answer the same.  This matters because a client that
gives up (an MCP call that times out) doesn't stop the dongle, which would otherwise type to
the end.  The web server answers status and cancel while it types: requests that type run in a
worker task, one at a time.

### Wi-Fi and the web page

The dongle joins your network and serves a page for typing without a terminal.

**Setup mode, from a phone.**  A dongle with no network saved starts it by itself; holding PAIR
(BOOT on the devkit) for 3 seconds starts it any time, and `ctrl-] W` on the console too.  The
dongle then runs an open network of its own, `C128-Dongle-XXXX`.  Join it and the phone opens
the setup page (every DNS name answers with the dongle, at 192.168.4.1): pick your network, give
its password and a password for the dongle (8 characters or more), and *Join*.  The page shows
the dongle's address once it is on your network.  A join is tried first and saved only once it
works, so a wrong password leaves the old network in place.  Setup mode ends 10 minutes after it
starts, or a minute after a join works; its pages answer only on its own network.

Or set the network from the protocol (the password goes to the dongle only; it keeps it in its
own flash):

```
make c128 ARGS='cmd "wifi MyNetwork mypassword"'      # quote a name with spaces: "\"My Net\""
make c128 ARGS='cmd wifi'                              # ok 192.168.1.20 MyNetwork
```

Then open `http://c128-dongle.local/` (or the address).  The page pastes a listing (tokens
work, and a box for listings written in capitals), has buttons for RETURN, RUN/STOP, RUN/STOP
+ RESTORE, CLR, the cursor and F keys, the three locks, the typing speed, and a line for any
protocol command.  Behind it, `POST /api/cmd` takes protocol lines in its body and streams back
one `ok`/`err` line per command as each finishes; `GET /api/status` is the status line, now with
`wifi=`.  `wifi off` forgets the network.

**Signing in.**  The page asks for the dongle's password and the browser stays signed in.  A
wrong one waits a second, and five in a row lock sign-in for a minute.  The page's *Access* panel
changes the password and shows the **key** that MCP and scripts send (`Authorization: Bearer
<key>`); setting or changing the password makes a new key, which signs out every browser and
client.  The console shows the key too (`make c128 ARGS='cmd token'`, `ctrl-] d`), and `token
new` replaces it.  Forgotten the password?  Setup mode sets a new one.

### MCP: an AI types on the C128

`POST /mcp` speaks MCP (JSON-RPC over HTTP, one JSON response per request), so an AI client
talks to the dongle with no computer program in between.  For Claude Code:

```
claude mcp add --transport http c128 http://c128-dongle.local/mcp --header "Authorization: Bearer <key>"
```

| Tool | Does |
|---|---|
| `type_text` | types text; `\n` is RETURN, tokens work, `capitals` for a listing in upper case |
| `press_keys`, `hold_keys`, `release_keys` | keys by name, joined with `+` (`shift+home`, `all`) |
| `set_lock` | SHIFT LOCK, CAPS LOCK, 40/80 on or off |
| `restore`, `runstop_restore` | RESTORE; RUN/STOP + RESTORE |
| `status`, `list_keys` | the dongle's state; every key name |
| `cancel` | stop whatever is typing, and what is queued behind it |

With an Ultimate-II+ (or II+L, or an Ultimate 64) in the expansion port, a second server lets the AI
load programs and see the 40-column screen, so it can check its own typing.
`firmware/tools/ultimate_mcp.py` speaks to the Ultimate's REST API (firmware 3.11+; tested on a
II+L with 3.15a, in 128 mode) and needs only Python's standard library:

```
claude mcp add ultimate --env ULTIMATE_HOST=10.0.0.23 --env 'ULTIMATE_PASSWORD=...' \
    -- python3 /path/to/firmware/tools/ultimate_mcp.py
```

Its tools: `read_screen` (the VIC-II screen as text, found through $D018 and $DD00, decoded
for the character set in use; `colors=true` marks colour changes with the typist's tokens,
`{YEL}X{WHT}`, and gives the border and background), `menu_screen` and `menu_button` (the Ultimate's menu),
`run_prg`, `mount_disk`, `drives`, `reset`, `read_memory`, `write_memory` and `info`.  The
80-column VDC screen sits in the VDC's own RAM, which a cartridge can't reach.  Single-quote the
password in zsh if it has a `!` in it.

Each call returns when the C128 has finished typing, at about 14 keys a second, so a long
listing is a long call: split it if the client times out.  The AI cannot see the screen; the
server's instructions tell it to ask you.

The character map is tested on the host: `make test` runs `test/test_typist.c`, which checks it
against the C128's matrix, and `test/test_proto.c` for the protocol's parsing and key names.

### A USB keyboard

The devkit can host a USB keyboard that types live on the C128: `ctrl-] U` on the console
switches the S3's USB port to host mode (saved; it restarts).  The port then belongs to the
keyboard, so the console is on the **UART port** (`make monitor`, and `make flash`, find it when
the USB port isn't plugged into the Mac).  `ctrl-] U` again goes back.

```
Mac ──USB──► devkit UART port (console, flashing, power)
devkit USB port ──OTG adapter──► powered hub ──► USB keyboard
               ▲
devkit 5V pin ─┘ jumper to the OTG adapter's VBUS
```

The devkit's USB port gives no 5 V, and a hub waits for 5 V on its upstream cable before it
switches on, so jumper the devkit's **5V** pin (J1 pin 21) to VBUS of the OTG adapter (USB-A
pin 1, an outer pin: meter it).  The hub's own supply powers the keyboard; the dongle board
switches 5 V to its USB-A itself.

The keyboard types what its keys say (the **symbolic** map): shift-2 is @, shift-' is ", \\ is £.
**Pause** (or `ctrl-] M`) switches to the **positional** map, the C128 key in the same place with
SHIFT passed through, for games and C= graphics; the choice is saved.  The other keys, in both:

| PC | C128 | PC | C128 |
|---|---|---|---|
| Esc | RUN/STOP | F1-F8 | F1-F7, the even ones with SHIFT |
| F9 | ESC | F10 | HELP |
| F11 | RUN/STOP + RESTORE | F12 | RESTORE |
| Backspace, Delete | INST/DEL | Insert | SHIFT + INST/DEL |
| Home | CLR/HOME | End | SHIFT + CLR/HOME |
| Page Down | LINE FEED | arrows | the cursor keys |
| Caps Lock | CAPS LOCK | Scroll Lock | NO SCROLL |
| Print Screen | 40/80 (saved) | ` ~ | left arrow |
| Ctrl | CTRL | Windows / Command | C= |
| Alt | ALT | keypad | the C128's keypad |

Both maps are tables in `main/hidmap.c` (one entry per key, unshifted and shifted, each a C128
key and whether it wants SHIFT), checked by `test/test_hidmap.c`.

**Remapping.** `http://c128-dongle.local/keymap` draws both keyboards: keys held on the USB
keyboard light on each, live, and clicking (or pressing) a PC key shows what it types; click a
C128 key to change it, set SHIFT, CTRL and C=, and *Save*.  The main page's *USB keyboard*
panel does the same by name.  The protocol's `map` command does the same (`main/proto.h`): `map f9 help`,
`map 2 noshift+2 noshift+@`, `map f9 default`, `map changed`, `map reset`.  Each map keeps its
own changes, saved on the dongle; the maps can be edited in either USB mode.

## Tests

Do them in order; each one rules out something the next would hide.  Record the results in the
table at the end.

1. **Cable.**  Meter it as above, before anything else.
2. **Crosspoint, no 128D.**  Feed the CH446Q's VDD from the devkit's 5V pin for this test only
   (a jumper to row 16 i instead of socket 7; take it off before the 128D is connected).  Flash
   and open the monitor; `ctrl-] d` answers.  `ctrl-] S` turns SHIFT LOCK on, which holds ROW7
   to COL1 closed: meter socket pins 17 and 12, expect roughly 100 to 200 ohms (the datasheet
   gives 120 to 185 ohms at 5 V); `ctrl-] S` again, open.
3. **First power-up on the 128D.**  Devkit on, then the 128D.  It should come up at READY with
   no keys stuck; if it doesn't, power off and check that RST is pulled up.
4. **Typing.**  Type `print "hello"` and Return: HELLO.  Then `ctrl-] T`, which types
   `?"abcdefghijklmnopqrstuvwxyz 0123456789 !#$%&'()*+,-./:;<=>?@[]^_\"` and Return.  The
   128D should print `ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 !#$%&'()*+,-./:;<=>?@[]↑←£`.
   A missing or wrong character points at one row or column wire: find its key's row and
   column in `firmware/main/keymap.h` (bench block) and that line in the socket table.
5. **SHIFT.**  Type `print chr$(14)` and Return to switch to lower/upper case, then `Hello World`:
   it should show in mixed case.  `print chr$(142)` switches back.
6. **CTRL and C=.**  The color keys: `ctrl-] c` then `3` (CTRL+3) turns the text red,
   `ctrl-] k` then `1` (C=+1) orange; type a few letters after each.  `ctrl-] c` `9` turns
   reverse on and `ctrl-] c` `0` off.  CTRL+letter straight from the terminal: ctrl-R
   (CTRL+R, code 18, the same as CTRL+9) also turns reverse on.
7. **Cursor and function keys.**  The arrow keys move the cursor; Home homes it.  F3 types
   DIRECTORY (with a drive attached) and F7 types LIST, the C128's defaults.  The arrows use the
   C128's separate cursor keys, which sit on the K0-K2 lines: this checks those three columns.
8. **RUN/STOP.**  `10 goto 10`, `run`, then ctrl-C: BREAK IN 10.
9. **Paste.**  Paste a short BASIC program (a dozen lines) into the terminal, then `list` it and
   compare.  If characters go missing, `ctrl-] +` and paste again; note the speed that works.
10. **On-resistance on a live 128D.**  `ctrl-] S` (SHIFT LOCK on, the 128D sees left SHIFT
    held).  With a scope on socket pin 17 (ROW7), read the low level while COL1 is driven low by
    the scan.  It should be well under the CIA's 0.8 V input low.
11. **CAPS LOCK.**  `print chr$(14)` (lower case set), type a few lower-case letters, then
    `ctrl-] C`: the same letters now come out as capitals.  `ctrl-] C` again, back to lower case.
12. **40/80.**  `ctrl-] 8`, then reset the 128D: it boots on the 80-column screen.  On a
    40-column monitor, Esc then `x` swaps back and `print rwindow(2)` answers 80.  `ctrl-] 8`
    and reset again to return to 40.  `ctrl-] d` shows the saved state, which survives a
    power cycle of the devkit.
13. **RESTORE.**  `10 goto 10`, `run`, then `ctrl-] r` (RUN/STOP + RESTORE): READY, with the
    screen and colors reset.

Results on 2026-11-28:

| Test | Result | Notes |
|---|---|---|
| 1 cable | partly | conductors spot-checked against the CH446Q pins |
| 2 crosspoint, ohms | pass | Y7-X1: 125 ohms closed, open otherwise |
| 3 power-up | pass | boots to READY, CH446Q stays cold |
| 4 typing, test line | pass |  |
| 5 SHIFT | pass | mixed case after `print chr$(14)` |
| 6 CTRL, C= | pass | |
| 7 cursor, F keys (K0-K2) | pass | |
| 8 RUN/STOP | pass | |
| 9 paste, hold/gap that works | pass | default 40/30 ms; a 15-line listing in one paste (needs the 16 KB receive buffer) |
| 10 ROW7 low level | pass | idles at 5.2 V, dips to 0.0 V (within the scope's ~0.1 V resolution at 2 V/div) while the scan drives COL1 |
| 11 CAPS LOCK | pass |  |
| 12 40/80 | pass | saved: boots in 80 columns until toggled back |
| 13 RESTORE | pass |  |

## Stage 2: pass-through and RESTORE sense

- **Pass-through:** crimp an IDC DB25 female about 15 cm along the same ribbon, red stripe at
  pin 1.  An IDC DB25 maps conductors to pins the same way male or female, so the two are wired
  pin for pin and the 128D's own keyboard plugs into it, in parallel with the crosspoint.
- **Locks with the keyboard in:** the dongle build defaults 40/80 off, so the 128D's own 40/80
  key still decides; the FETs can only pull a line low, so a key latched down on the keyboard
  cannot be released by them.
- **RESTORE sense:** a 1N4148 from IO1 (anode) to socket pin 5 (cathode) lets the firmware see
  the keyboard's RESTORE; without the keyboard plugged in there is nothing for it to see.
- Tests then: both keyboards typing in turn without stuck keys; the locks from both sides; the
  keyboard's RESTORE printed on the console.
