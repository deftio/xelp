"""hwterm.py -- shared helpers for the ESP32-S3 hardware checks.

A USB serial port opened with termios (standard library only), and a small
check reporter: each check prints PASS or FAIL with a label, and the run
exits nonzero if any failed.
"""

import glob
import os
import select
import sys
import termios
import time


def find_port(port=None):
    """The board's USB serial port: the one given, or the only USB modem."""
    if port:
        return port
    found = sorted(glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*"))
    if len(found) != 1:
        sys.exit(f"hwterm: found {found or 'no USB serial ports'}; pass --port")
    return found[0]


class Serial:
    """Raw 8N1 USB serial; the baud rate does not matter for USB CDC."""

    def __init__(self, port):
        self.port = port
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        a = termios.tcgetattr(self.fd)
        a[0] = 0                                        # iflag: raw
        a[1] = 0                                        # oflag: raw
        a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        a[3] = 0                                        # lflag: no echo, no canonical mode
        a[4] = a[5] = termios.B115200
        termios.tcsetattr(self.fd, termios.TCSANOW, a)

    def read(self, quiet=0.4, limit=5.0):
        """Read until nothing arrives for `quiet` seconds (or `limit` passes)."""
        out = b""
        end = time.time() + limit
        last = time.time()
        while time.time() < end and time.time() - last < quiet:
            r, _, _ = select.select([self.fd], [], [], 0.05)
            if r:
                try:
                    chunk = os.read(self.fd, 4096)
                except BlockingIOError:
                    chunk = b""
                if chunk:
                    out += chunk
                    last = time.time()
        return out

    def send(self, data, gap=0.01):
        """Send one byte at a time, as a person typing would."""
        for b in data:
            os.write(self.fd, bytes([b]))
            time.sleep(gap)

    def talk(self, data, quiet=0.4):
        self.send(data)
        return self.read(quiet)

    def close(self):
        os.close(self.fd)


class Report:
    """PASS/FAIL lines and a final count."""

    def __init__(self, title):
        self.title = title
        self.passed = 0
        self.failed = 0
        print(f"--- {title} ---")

    def check(self, ok, label, got=None):
        if ok:
            self.passed += 1
            print(f"PASS {label}")
        else:
            self.failed += 1
            print(f"FAIL {label}")
            if got is not None:
                print(f"     got {got!r}")
        return ok

    def note(self, text):
        print(f"     {text}")

    def done(self):
        print(f"--- {self.title}: {self.passed} passed, {self.failed} failed ---")
        return 1 if self.failed else 0
