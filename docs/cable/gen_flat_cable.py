#!/usr/bin/env python3
"""Draw the flat C128's internal keyboard cable: flat-cable-wiring.svg and flat-cable-crimp.svg.

Run through `make -C docs/cable flat-cable`.
"""
import pathlib

HERE = pathlib.Path(__file__).parent
# D-sub order: motherboard pin -> signal
SIG = dict(enumerate(
    ["GND", "key", "RESTORE", "+5 V", "ROW3", "ROW6", "ROW5", "ROW4", "ROW7", "ROW2", "ROW1",
     "ROW0", "COL0", "COL6", "COL5", "COL4", "COL3", "COL2", "COL1", "COL7", "COL8", "COL9",
     "COL10", "40/80", "CAPS LOCK"], 1))
UNUSED = (3, 26)
P, X0 = 38, 40


def mb_pin(wire):
    """Motherboard pin for a ribbon wire (= J2 pin); wire 26 has none."""
    if wire == 26:
        return None
    return (wire + 1) // 2 if wire % 2 else 13 + wire // 2


def color(w):
    if w in UNUSED:
        return "#999999"
    if w == 1:
        return "#111111"
    if w == 7:
        return "#c62828"
    return "#1565c0" if SIG[mb_pin(w)].startswith("ROW") else \
        "#2e7d32" if SIG[mb_pin(w)].startswith("COL") else "#b26a00"


def text(x, y, s, size=13, anchor="middle", fill="#111", extra=""):
    return (f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
            f'fill="{fill}" {extra}>{s}</text>')


def svg(name, w, h, body):
    (HERE / name).write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" '
        f'font-family="Helvetica, Arial, sans-serif">\n<rect width="{w}" height="{h}" '
        'fill="#fff"/>\n' + "\n".join(body) + "\n</svg>\n")


def wiring():
    x = lambda w: X0 + P * w
    mid = (x(1) + x(26)) / 2
    b = [text(mid, 28, "J2 on the keyboard (2 x 13 IDC)", 18, extra='font-weight="bold"'),
         f'<rect x="{x(1)-22}" y="62" width="{P*25+44}" height="94" rx="4" fill="#eee" stroke="#444"/>',
         f'<rect x="{mid-30}" y="55" width="60" height="9" fill="#fff" stroke="#444"/>',
         text(mid + 40, 52, "notch, on the odd-pin side", 12, "start")]
    # wires first, pins over them
    for w in range(1, 27):
        col = x(w + .5) if w % 2 else x(w - .5)
        y = 86 if w % 2 else 132
        dash = ' stroke-dasharray="5 4"' if w in UNUSED else ""
        end = 400 if w in UNUSED else (500 if w % 2 else 556)
        b.append(f'<path d="M{col} {y} L{x(w)} {y+14} V{end}" fill="none" stroke="{color(w)}" '
                 f'stroke-width="{4 if w in (1, 7) else 2.2}"{dash}/>')
        if w in UNUSED:
            b.append(text(x(w), 416, "cut", 12, fill="#777"))
    for w in range(1, 27):
        col = x(w + .5) if w % 2 else x(w - .5)
        y = 86 if w % 2 else 132
        b.append(f'<circle cx="{col}" cy="{y}" r="12" fill="#fff" stroke="{color(w)}" stroke-width="2"/>')
        b.append(text(col, y + 4.5, w))
        s = "not used" if w in UNUSED else SIG[mb_pin(w)]
        b.append(f'<rect x="{x(w)-9}" y="222" width="18" height="106" fill="#fff"/>')
        b.append(text(0, 0, s, 14, fill=color(w),
                      extra=f'transform="translate({x(w)+5} 275) rotate(-90)" font-weight="bold"'))
        b.append(f'<rect x="{x(w)-11}" y="186" width="22" height="18" fill="#fff"/>')
        b.append(text(x(w), 200, w, 13, fill=color(w)))
    b.append(text(x(1) - 14, 200, "wire", 12, "end"))
    b.append(f'<path d="M{x(1)-32} 472 H{x(25)+32} L{x(25)+8} 588 H{x(1)-8} Z" fill="none" '
             'stroke="#444" stroke-width="1.5"/>')
    for pin in range(1, 26):
        w = 2 * pin - 1 if pin <= 13 else 2 * (pin - 13)
        y = 506 if pin <= 13 else 556
        dash = ' stroke-dasharray="4 3"' if pin == 2 else ""
        b.append(f'<circle cx="{x(w)}" cy="{y}" r="13" fill="#fff" stroke="{color(w)}" stroke-width="2"{dash}/>')
        b.append(text(x(w), y + 4.5, pin, fill="#999" if pin == 2 else "#111"))
    b += [text(mid, 616, "Motherboard keyboard header (13 + 12 pins)", 18, extra='font-weight="bold"'),
          text(mid, 640, "Schematic: the real header may run the other way. Pin 1 is the end of the "
               "13-pin row next to the key (pin 2); pin 14 sits between pins 1 and 2.", 13)]
    svg("flat-cable-wiring.svg", X0 + P * 27 + 10, 660, b)


def crimp():
    b = [text(30, 30, "1. Before: conductor in the inner wings, insulation in the outer wings",
              16, "start", extra='font-weight="bold"')]

    def contact(y, done):
        s = [f'<rect x="60" y="{y}" width="190" height="44" rx="3" fill="#d9d9d9" stroke="#444"/>',
             f'<path d="M150 {y} l34 -14 v14 z" fill="#bbb" stroke="#444"/>',
             f'<rect x="250" y="{y+34}" width="300" height="10" fill="#d9d9d9" stroke="#444"/>',
             f'<rect x="452" y="{y+8}" width="330" height="26" fill="#90caf9" stroke="#1565c0"/>',
             f'<rect x="300" y="{y+16}" width="152" height="12" fill="#e0a060" stroke="#8a5a20"/>']
        for wx, ww in ((325, 90), (470, 70)):
            top, h = (y + 6, 38) if done else (y - 24, 68)
            s.append(f'<rect x="{wx}" y="{top}" width="{ww}" height="{h}" rx="{8 if done else 1}" '
                     f'fill="#d9d9d9" fill-opacity="{1 if done else .45}" stroke="#444"/>')
        return s

    b += contact(90, False)
    b += [text(155, 160, "socket end"), text(167, 66, "locking tang"),
          text(370, 160, "inner wings"), text(505, 160, "outer wings"),
          text(690, 160, "ribbon wire"),
          text(30, 215, "2. After: both pairs folded in, socket and tang untouched", 16, "start",
               extra='font-weight="bold"')]
    b += contact(265, True)
    b += [text(286, 340, "strands just", 12), text(286, 355, "showing", 12),
          text(370, 340, "grips copper only", 12), text(505, 340, "grips insulation", 12),
          text(420, 390, "Not to scale", 12, fill="#777")]
    svg("flat-cable-crimp.svg", 820, 405, b)


wiring()
crimp()
