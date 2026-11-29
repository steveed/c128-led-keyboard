#!/usr/bin/env python3
"""MCP server for an Ultimate-II+ / II+L / Ultimate 64: load programs, mount disks, reset, and
read the C128's (or C64's) 40-column screen, over the Ultimate's REST API (firmware 3.11+).

Claude Code starts it over stdio; it needs only the Python standard library:

    claude mcp add ultimate --env ULTIMATE_HOST=10.0.0.23 --env ULTIMATE_PASSWORD=... \\
        -- python3 /path/to/firmware/tools/ultimate_mcp.py

ULTIMATE_PASSWORD is the Ultimate's network password (sent as X-Password); leave it out if none
is set.  Typing on the machine is the dongle's MCP server (c128-dongle.local/mcp); this one loads
and looks.  `python3 ultimate_mcp.py --selftest` checks the screen decoding without a network.
"""
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

HOST = os.environ.get("ULTIMATE_HOST", "")
PASSWORD = os.environ.get("ULTIMATE_PASSWORD", "")
VERSIONS = ["2025-06-18", "2025-03-26", "2024-11-05"]

INSTRUCTIONS = (
    "These tools drive an Ultimate cartridge in a Commodore 128 or 64: load and run programs from "
    "this computer's files, mount disk images, reset, and read memory. read_screen shows the "
    "40-column (VIC-II) screen as text, which is how to see what the machine is doing; the C128's "
    "80-column screen is not readable here. To type, use the c128 dongle's tools.")


# ---- the REST API --------------------------------------------------------------------------

def api(method, path, query=None, body=None, raw=False):
    if not HOST:
        raise RuntimeError("ULTIMATE_HOST is not set")
    url = f"http://{HOST}/v1/{path}"
    if query:
        url += "?" + urllib.parse.urlencode(query)
    req = urllib.request.Request(url, data=body, method=method)
    if PASSWORD:
        req.add_header("X-Password", PASSWORD)
    if body is not None:
        req.add_header("Content-Type", "application/octet-stream")
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            data = r.read()
    except urllib.error.HTTPError as e:
        detail = e.read().decode("utf-8", "replace").strip()
        if e.code == 403:
            raise RuntimeError("the Ultimate refused the password (403); check ULTIMATE_PASSWORD")
        raise RuntimeError(f"the Ultimate answered {e.code}: {detail[:300]}")
    except urllib.error.URLError as e:
        raise RuntimeError(f"can't reach the Ultimate at {HOST}: {e.reason}")
    if raw:
        return data
    try:
        j = json.loads(data.decode("utf-8", "replace") or "{}")
    except ValueError:
        return {"text": data.decode("utf-8", "replace")}
    if j.get("errors"):
        raise RuntimeError("; ".join(j["errors"]))
    return j


def read_mem(address, length):
    return api("GET", "machine:readmem", {"address": f"{address:04X}", "length": str(length)}, raw=True)


# ---- screen codes to text ------------------------------------------------------------------

# graphics screen codes 64-127 in the upper case / graphics set, as the nearest Unicode
GRAPHICS = {
    64: "─", 66: "│", 67: "─", 68: "─", 69: "─", 70: "─", 71: "│", 72: "│", 73: "╮", 74: "╰",
    75: "╯", 76: "└", 77: "╲", 78: "╱", 79: "┌", 80: "┐", 81: "●", 82: "─", 83: "♥", 84: "│",
    85: "╭", 86: "╳", 87: "○", 88: "♣", 89: "│", 90: "♦", 91: "┼", 92: "▒", 93: "│", 94: "π",
    95: "◥", 96: " ", 97: "▌", 98: "▄", 99: "▔", 100: "▁", 101: "▏", 102: "▒", 103: "▕",
    104: "▒", 105: "◤", 106: "▕", 107: "├", 108: "▗", 109: "└", 110: "┐", 111: "▂", 112: "┌",
    113: "┴", 114: "┬", 115: "┤", 116: "▎", 117: "▍", 118: "▕", 119: "▔", 120: "▔", 121: "▃",
    122: "✓", 123: "▖", 124: "▝", 125: "┘", 126: "▘", 127: "▚", 65: "♠",
}


def screen_char(code, lower):
    """One screen code as text; reverse (128-255) reads as its normal character."""
    c = code & 0x7F
    if c == 0:
        return "@"
    if 1 <= c <= 26:
        return chr((0x60 if lower else 0x40) + c)
    if c == 27:
        return "["
    if c == 28:
        return "£"
    if c == 29:
        return "]"
    if c == 30:
        return "↑"
    if c == 31:
        return "←"
    if 32 <= c <= 63:
        return chr(c)
    if lower and 65 <= c <= 90:
        return chr(c)                       # capitals in the lower case set
    return GRAPHICS.get(c, "▒")


# the colour tokens the dongle's typist takes, by VIC-II colour number
COLOR_NAMES = ["BLK", "WHT", "RED", "CYN", "PUR", "GRN", "BLU", "YEL",
               "ORNG", "BRN", "LRED", "GRY1", "GRY2", "LGRN", "LBLU", "GRY3"]


def decode_screen(codes, lower, reverse_marks=False, colors=None):
    """25 lines of text.  With colors (1000 colour RAM values), a {YEL}-style token goes in front
    of each visible character whose colour differs from the last one on the line; plain spaces
    get none, since their colour doesn't show."""
    lines = []
    for row in range(25):
        out = []
        current = None
        for col in range(40):
            code = codes[row * 40 + col]
            ch = screen_char(code, lower)
            if reverse_marks and code & 0x80:
                ch = "█" if ch == " " else ch
            if colors is not None and (ch != " " or code & 0x80):
                c = colors[row * 40 + col] & 0x0F
                if c != current:
                    out.append("{" + COLOR_NAMES[c] + "}")
                    current = c
            out.append(ch)
        lines.append("".join(out).rstrip())
    while lines and not lines[-1]:
        lines.pop()
    return "\n".join(lines)


def steady(address, default):
    """A register read three times, the value seen most: in 128 mode a DMA read of $D000-$DFFF
    now and then lands while the MMU has RAM there, not I/O."""
    seen = [r[0] for r in (read_mem(address, 1) for _ in range(3)) if r]
    return max(set(seen), key=seen.count) if seen else default


def text_score(codes):
    """How much a block looks like a text screen: spaces, letters, digits and punctuation."""
    return sum(1 for c in codes if (c & 0x7F) <= 63)


def steady_block(address, length):
    """A block read until two reads agree (up to three), for colour RAM."""
    first = read_mem(address, length)
    second = read_mem(address, length)
    if first == second:
        return first
    third = read_mem(address, length)
    return bytes(max((a, b, c), key=(a, b, c).count) for a, b, c in zip(first, second, third))


def read_screen(colors=False):
    # $D018 says where the screen is, but in 128 mode a DMA read of it can land while the MMU has
    # RAM at $D000 (it does every time while BASIC waits in GETKEY).  So take every place the
    # screen could be (what $D018 says, the C128 screen editor's copy of it at $0A2C, the default
    # $0400) and use the one that reads most like text.
    dd00 = steady(0xDD00, 0x97)
    bank = (3 - (dd00 & 3)) * 0x4000
    candidates = {}
    d018_read = steady(0xD018, 0x15)
    for reg, vic_bank in ((d018_read, bank), (read_mem(0x0A2C, 1)[0], 0), (0x15, 0)):
        base = vic_bank + ((reg >> 4) & 0x0F) * 0x400
        if base not in candidates:
            codes = read_mem(base, 1000)
            if len(codes) == 1000:
                candidates[base] = (text_score(codes), reg, codes)
    if not candidates:
        raise RuntimeError("couldn't read screen memory")
    base, (_, d018, codes) = max(candidates.items(), key=lambda kv: kv[1][0])
    lower = bool(d018 & 0x02)
    head = f"40-column screen at ${base:04X}, {'lower' if lower else 'upper'} case set; reversed spaces show as █"
    color_ram = None
    if colors:
        # colour RAM and the border/background registers are I/O, at $D800 and $D020: they only
        # read true when $D018 just did (the screen was found where $D018 said)
        io_ok = bank + ((d018_read >> 4) & 0x0F) * 0x400 == base
        if io_ok:
            color_ram = steady_block(0xD800, 1000)
            border, background = steady(0xD020, 0) & 0x0F, steady(0xD021, 0) & 0x0F
            head += f"; border {{{COLOR_NAMES[border]}}}, background {{{COLOR_NAMES[background]}}}"
        else:
            head += "; colours can't be read right now (the C128 has RAM banked over I/O; try again)"
    return head + "\n" + decode_screen(codes, lower, reverse_marks=True, colors=color_ram)


# the Ultimate's menu writes ASCII into screen RAM, with codes 1-6 as box corners and edges
MENU_BOX = {1: "┌", 2: "─", 3: "┐", 4: "│", 5: "└", 6: "┘"}


def decode_menu(codes):
    lines = []
    for row in range(25):
        line = "".join(MENU_BOX.get(c, chr(c) if 32 <= c < 127 else " ") for c in codes[row * 40:row * 40 + 40])
        lines.append(line.rstrip())
    while lines and not lines[-1]:
        lines.pop()
    return "\n".join(lines)


def menu_screen():
    try:                                   # the Ultimate 64 has an endpoint for it
        data = api("GET", "machine:menu_screen", raw=True)
        if len(data) >= 1000:
            return decode_menu(data[:1000])
    except RuntimeError:
        pass
    # the II+ and II+L draw the menu in the machine's own screen RAM
    return decode_menu(read_mem(0x0400, 1000))


# ---- the tools -----------------------------------------------------------------------------

def file_bytes(path):
    path = os.path.expanduser(path)
    with open(path, "rb") as f:
        return f.read(), os.path.basename(path)


def t_info(a):
    return json.dumps(api("GET", "info"), indent=1)


def t_run_prg(a):
    data, name = file_bytes(a["path"])
    api("POST", "runners:run_prg" if a.get("run", True) else "runners:load_prg", body=data)
    return f"{'ran' if a.get('run', True) else 'loaded'} {name} ({len(data)} bytes)"


def t_mount(a):
    data, name = file_bytes(a["path"])
    drive = a.get("drive", "a")
    q = {"mode": a.get("mode", "readwrite")}
    ext = os.path.splitext(name)[1].lower().lstrip(".")
    if ext in ("d64", "g64", "d71", "g71", "d81"):
        q["type"] = ext
    api("POST", f"drives/{drive}:mount", q, body=data)
    return f"mounted {name} on drive {drive}"


def t_reset(a):
    api("PUT", "machine:reboot" if a.get("reboot") else "machine:reset")
    return "rebooted" if a.get("reboot") else "reset"


def t_read_memory(a):
    addr = int(str(a["address"]).lstrip("$"), 16)
    n = int(a.get("length", 64))
    if not 1 <= n <= 4096:
        raise RuntimeError("length is 1 to 4096")
    data = read_mem(addr, n)
    rows = []
    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        rows.append(f"{addr + i:04X}: " + " ".join(f"{b:02X}" for b in chunk))
    return "\n".join(rows)


def t_write_memory(a):
    addr = int(str(a["address"]).lstrip("$"), 16)
    data = bytes.fromhex(a["hex"].replace(" ", ""))
    if not data or len(data) > 4096:
        raise RuntimeError("1 to 4096 bytes")
    api("POST", "machine:writemem", {"address": f"{addr:04X}"}, body=data)
    return f"wrote {len(data)} bytes at ${addr:04X}"


def t_drives(a):
    return json.dumps(api("GET", "drives"), indent=1)


def t_menu_button(a):
    before = read_mem(0x0400, 40)
    api("PUT", "machine:menu_button")
    for _ in range(20):                    # the menu takes a moment to draw, or to give the screen back
        time.sleep(0.1)
        if read_mem(0x0400, 40) != before:
            break
    opened = b"Ultimate" in read_mem(0x0400, 40)
    return "the Ultimate's menu is open" if opened else "the Ultimate's menu is closed"


STR = {"type": "string"}
TOOLS = [
    ("info", "The Ultimate's product, firmware and network name.", {}, [], t_info),
    ("read_screen", "Read the 40-column (VIC-II) screen as text: 25 lines of up to 40 characters, "
     "decoded for the character set in use. Reversed spaces show as █. Use it after typing or running "
     "something to see the result. colors=true marks each change of text colour with the dongle's tokens "
     "({WHT}, {YEL}, {LRED} ...) and gives the border and background.",
     {"colors": {"type": "boolean", "default": False}}, [], lambda a: read_screen(bool(a.get("colors")))),
    ("menu_screen", "Read the Ultimate's own menu as text, while the menu is open (read_screen shows it garbled: "
     "the menu writes ASCII). An open context menu shows as a box beside the selected row.", {}, [], lambda a: menu_screen()),
    ("menu_button", "Open or close the Ultimate's menu (the cartridge's menu button).", {}, [], t_menu_button),
    ("run_prg", "Send a .prg file from this computer and run it (reset, load via DMA, RUN). "
     "run=false loads without running.", {"path": STR, "run": {"type": "boolean", "default": True}}, ["path"], t_run_prg),
    ("mount_disk", "Mount a disk image (.d64, .g64, .d71, .g71, .d81) from this computer on an emulated drive.",
     {"path": STR, "drive": {"type": "string", "default": "a"},
      "mode": {"type": "string", "enum": ["readwrite", "readonly", "unlinked"], "default": "readwrite"}},
     ["path"], t_mount),
    ("drives", "The emulated drives and what is mounted.", {}, [], t_drives),
    ("reset", "Reset the machine; reboot=true also re-initialises the cartridge.",
     {"reboot": {"type": "boolean", "default": False}}, [], t_reset),
    ("read_memory", "Hex dump of memory read over DMA (the C64 memory map). Address in hex.",
     {"address": STR, "length": {"type": "integer", "default": 64}}, ["address"], t_read_memory),
    ("write_memory", "Write bytes (hex) to memory over DMA.", {"address": STR, "hex": STR},
     ["address", "hex"], t_write_memory),
]


# ---- MCP over stdio ------------------------------------------------------------------------

def handle(req):
    method, rid, params = req.get("method"), req.get("id"), req.get("params") or {}
    if rid is None:
        return None                                   # a notification
    def ok(result):
        return {"jsonrpc": "2.0", "id": rid, "result": result}
    if method == "initialize":
        want = params.get("protocolVersion")
        return ok({"protocolVersion": want if want in VERSIONS else VERSIONS[0],
                   "capabilities": {"tools": {}},
                   "serverInfo": {"name": "ultimate", "version": "1"},
                   "instructions": INSTRUCTIONS})
    if method == "ping":
        return ok({})
    if method == "tools/list":
        return ok({"tools": [{"name": n, "description": d,
                              "inputSchema": {"type": "object", "properties": p, "required": r}}
                             for n, d, p, r, _ in TOOLS]})
    if method == "tools/call":
        fn = {n: f for n, _, _, _, f in TOOLS}.get(params.get("name"))
        if not fn:
            return ok({"content": [{"type": "text", "text": "no such tool"}], "isError": True})
        try:
            text, err = fn(params.get("arguments") or {}), False
        except (RuntimeError, OSError, ValueError, KeyError) as e:
            text, err = str(e), True
        return ok({"content": [{"type": "text", "text": text}], "isError": err})
    return {"jsonrpc": "2.0", "id": rid, "error": {"code": -32601, "message": "method not found"}}


def selftest():
    codes = bytearray([32] * 1000)
    for i, ch in enumerate("READY."):
        codes[i] = ord(ch) - 64 if ch.isalpha() else ord(ch)
    codes[40] = 160                                   # a reversed space: the cursor
    assert decode_screen(codes, False, True) == "READY.\n█", decode_screen(codes, False, True)
    assert screen_char(1, True) == "a" and screen_char(65, True) == "A" and screen_char(65, False) == "♠"
    assert screen_char(0x81, False) == "A"            # reversed A reads as A
    menu = bytearray([32] * 1000)
    menu[0:6] = b"Flash "
    menu[40], menu[41], menu[42] = 1, 2, 3
    assert decode_menu(menu) == "Flash\n┌─┐", decode_menu(menu)
    colors = bytearray([1] * 1000)                    # white, with a yellow A in the middle
    plain = bytearray([32] * 1000)
    plain[0], plain[1], plain[2] = 1, 2, 3            # ABC
    colors[1] = 7
    plain[40] = 160                                   # a reversed space in red
    colors[40] = 2
    assert decode_screen(plain, False, True, colors) == "{WHT}A{YEL}B{WHT}C\n{RED}█", decode_screen(plain, False, True, colors)
    junk = bytes([0x66] * 1000)                       # a bitmap or font, not text
    assert text_score(codes) > text_score(junk)
    assert handle({"jsonrpc": "2.0", "method": "notifications/initialized"}) is None
    r = handle({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})
    assert len(r["result"]["tools"]) == len(TOOLS)
    print("ultimate_mcp: ok")


def main():
    if "--selftest" in sys.argv:
        selftest()
        return
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            req = json.loads(line)
        except ValueError:
            resp = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
        else:
            resp = handle(req) if isinstance(req, dict) else \
                {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "one request at a time"}}
        if resp is not None:
            sys.stdout.write(json.dumps(resp) + "\n")
            sys.stdout.flush()


if __name__ == "__main__":
    main()
