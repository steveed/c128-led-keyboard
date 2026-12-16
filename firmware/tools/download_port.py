"""Print the serial port to flash on (run by `make flash` with the venv's python).

The firmware's USB-C is a TinyUSB keyboard + console (main/usbkbd.c), which esptool cannot
reset into download mode.  If the keyboard is running, send its console the B command, which
restarts it into the ROM's download mode on the USB Serial/JTAG, and wait for that port.
"""
import sys
import time

import serial
from serial.tools import list_ports

ESPRESSIF = 0x303A
PID_JTAG = 0x1001      # the chip's USB Serial/JTAG: ROM download mode, or older firmware
PID_KEYBOARD = 0x4005  # this firmware: HID keyboard + CDC console


def ports(pid):
    return [p.device for p in list_ports.comports() if p.vid == ESPRESSIF and p.pid == pid]


def main():
    jtag = ports(PID_JTAG)
    if jtag:
        print(jtag[0])
        return
    app = ports(PID_KEYBOARD)
    if not app:
        sys.exit("no keyboard on USB: plug it in, or hold BOOT, tap RESET and run make flash again")
    with serial.Serial(app[0], 115200, timeout=0.2) as s:
        s.write(b"B")
    for _ in range(50):
        time.sleep(0.2)
        jtag = ports(PID_JTAG)
        if jtag:
            time.sleep(0.5)
            print(jtag[0])
            return
    sys.exit("the keyboard did not come back in download mode: hold BOOT, tap RESET and run make flash again")


if __name__ == "__main__":
    main()
