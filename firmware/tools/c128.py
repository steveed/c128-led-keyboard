#!/usr/bin/env python3
"""Type on the C128 through the dongle's line protocol (firmware/main/proto.h).

Runs on the Mac, like `make flash`: the USB port can't reach a container.  `make c128 ARGS=...`
runs it with the Makefile's venv, whose esptool brings pyserial.

    c128.py cmd "press shift+home" "type print 1+1\\n"    one protocol command each
    c128.py file listing.bas [--swap-case]               type a file, a line at a time
    c128.py text 'print "hi"' [--no-return]              type one line
    c128.py status

Every command waits for its "ok" (or stops at the first "err"), so the C128 has finished typing
when this returns.  The dongle goes back to raw mode at the end, ready for `make monitor`.
"""
import argparse
import glob
import sys
import time

import serial  # pyserial, from the esptool venv


class Dongle:
    def __init__(self, port, timeout=120.0):
        self.s = serial.Serial(port, 115200, timeout=0.2)
        self.timeout = timeout
        self.rx = b""                         # bytes read but not yet used, kept between waits
        self.s.reset_input_buffer()
        self.send_raw(b"\x1dp\n")               # into the protocol, or start over if in it
        self.wait("ok proto")

    def send_raw(self, data):
        self.s.write(data)
        self.s.flush()

    def wait(self, want=None):
        """Read reply lines until ok/err; print warn/evt lines; return the ok line."""
        end = time.monotonic() + self.timeout
        while time.monotonic() < end:
            while b"\n" in self.rx:
                raw, self.rx = self.rx.split(b"\n", 1)
                line = raw.decode("utf-8", "replace").strip()
                if line.startswith(("warn", "evt")):
                    print(line, file=sys.stderr)
                elif line.startswith("err"):
                    raise RuntimeError(line)
                elif line.startswith("ok") and (want is None or line.startswith(want)):
                    return line
            self.rx += self.s.read(256)
        raise TimeoutError("no reply from the dongle")

    def cmd(self, line):
        self.send_raw(line.encode("latin-1") + b"\n")
        return self.wait()

    def type(self, text):
        return self.cmd("type " + escape(text))

    def close(self):
        # Send "raw" once and wait for its own reply.  After a cancel, the cancelled command's
        # "err cancelled" can arrive first; sending raw again would be typed on the C128, since the
        # first one has already left the protocol.
        try:
            self.send_raw(b"raw\n")
            for _ in range(4):
                try:
                    if self.wait("ok raw"):
                        break
                except RuntimeError:
                    continue
        except TimeoutError:
            pass
        finally:
            self.s.close()


def escape(text):
    """Text to the type command's escapes: backslash, control bytes and non-ASCII (£, π as UTF-8)."""
    named = {"\\": "\\\\", "\n": "\\n", "\t": "\\t", "\x1b": "\\e"}
    out = []
    for ch in text:
        o = ord(ch)
        if ch in named:
            out.append(named[ch])
        elif o < 0x20 or o == 0x7F:
            out.append("\\x%02x" % o)
        elif o >= 0x80:
            out.append("".join("\\x%02x" % b for b in ch.encode()))
        else:
            out.append(ch)
    return "".join(out)


def find_port():
    ports = sorted(glob.glob("/dev/cu.usbmodem*"))
    if not ports:
        sys.exit("no /dev/cu.usbmodem* found; plug the devkit's USB port in, or pass --port")
    return ports[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", default=None)
    sub = ap.add_subparsers(dest="what", required=True)
    c = sub.add_parser("cmd", help="send protocol commands as they are")
    c.add_argument("lines", nargs="+")
    f = sub.add_parser("file", help="type a text file")
    f.add_argument("path")
    f.add_argument("--swap-case", action="store_true", help="for a listing written in capitals")
    t = sub.add_parser("text", help="type one line")
    t.add_argument("text")
    t.add_argument("--no-return", action="store_true")
    sub.add_parser("status")
    a = ap.parse_args()

    d = Dongle(a.port or find_port())
    try:
        run(d, a)
    except KeyboardInterrupt:                 # ctrl-C: stop the dongle typing, not just this script
        d.send_raw(b"\x18")
        print("\ncancelled", file=sys.stderr)
        time.sleep(0.5)
    finally:
        d.close()


def run(d, a):
    try:
        if a.what == "cmd":
            for line in a.lines:
                print(d.cmd(line))
        elif a.what == "status":
            print(d.cmd("status"))
        elif a.what == "text":
            d.type(a.text + ("" if a.no_return else "\n"))
        elif a.what == "file":
            state = d.cmd("status")
            for lock, what in (("shift=1", "SHIFT LOCK is on: every letter will be shifted"),
                               ("caps=1", "CAPS LOCK is on")):
                if lock in state.split():
                    print(f"warning: {what} (cmd \"lock {lock.split('=')[0]} off\" to clear it)", file=sys.stderr)
            d.cmd("case swap" if a.swap_case else "case normal")
            with open(a.path, encoding="utf-8") as fh:
                lines = fh.read().splitlines()
            for i, line in enumerate(lines, 1):
                d.type(line + "\n")
                print(f"\r{i}/{len(lines)}", end="", file=sys.stderr, flush=True)
            print(file=sys.stderr)
            if a.swap_case:
                d.cmd("case normal")
    except RuntimeError as e:
        sys.exit(str(e))


if __name__ == "__main__":
    main()
