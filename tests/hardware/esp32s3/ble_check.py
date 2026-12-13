#!/usr/bin/env python3
"""ble_check.py -- the BLE console of examples/cpp/esp32-arduino-ble.

Connects to the board's Nordic UART Service with bleak, types into the BLE
console, and checks what comes back, including the session rules in the
example's README: a new peer gets a fresh console, old output never reaches
a new peer, and a lost or damaged command never runs.  The USB console is
watched at the same time for the error channel and for interleaving.

The BLE console keeps XelpArduino's default, crlf(true): its lines end in CR LF,
like the USB console and println().

Usage: build/hw-venv/bin/python -I ble_check.py [--port /dev/cu.usbmodemXXXX]
"""

import argparse
import asyncio
import sys
import time
from pathlib import Path

from bleak import BleakClient, BleakScanner

sys.path.insert(0, str(Path(__file__).resolve().parent))
from hwterm import Report, Serial, find_port, help_aligned, xelp_version  # noqa: E402

INFO = b"xelp " + xelp_version()

NUS = "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"     # we write here
TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"     # the board notifies here
P = b"xelp>"


class Link:
    """One BLE session: writes, and the notifications collected since the last read."""

    def __init__(self, device):
        self.device = device
        self.client = None
        self.buf = bytearray()

    async def open(self):
        self.client = BleakClient(self.device)
        await self.client.connect()
        self.buf.clear()
        await self.client.start_notify(TX, lambda _s, data: self.buf.extend(data))

    async def close(self):
        if self.client and self.client.is_connected:
            await self.client.disconnect()

    async def write(self, data, chunk=20, response=True):
        for i in range(0, len(data), chunk):
            await self.client.write_gatt_char(RX, data[i:i + chunk], response=response)

    async def read(self, quiet=0.6, limit=8.0):
        """Notifications until none arrive for `quiet` seconds."""
        end = time.time() + limit
        last_len, last_t = len(self.buf), time.time()
        while time.time() < end:
            await asyncio.sleep(0.05)
            if len(self.buf) != last_len:
                last_len, last_t = len(self.buf), time.time()
            elif time.time() - last_t >= quiet:
                break
        out = bytes(self.buf)
        self.buf.clear()
        return out

    async def talk(self, data, quiet=0.6):
        await self.write(data)
        return await self.read(quiet)


async def find_board(timeout):
    dev = await BleakScanner.find_device_by_filter(
        lambda d, adv: NUS in [u.lower() for u in adv.service_uuids] or (d.name or "") == "xelp-ble",
        timeout=timeout)
    if dev is None:
        sys.exit("ble_check: no board advertising the Nordic UART Service (is the sketch running?)")
    return dev


async def run(usb, r):
    dev = await find_board(15.0)
    r.note(f"board {dev.address}")
    link = Link(dev)
    await link.open()
    usb.read(quiet=0.3)

    got = await link.talk(b"\r")
    r.check(got == b"\r\n" + P, "TIO-12 empty Enter over BLE: CR LF and the prompt", got)
    got = await link.talk(b"help\r", quiet=1.0)
    r.check(help_aligned(got, "\r\n") and got.endswith(b"\r\n" + P),
            "TIO-20 help over BLE: descriptions line up past the longest name", got)
    got = await link.talk(b"whoami\r")
    r.check(got == b"whoami\r\nble\r\n" + P, "whoami over BLE reads the BLE context", got)
    got = await link.talk(b"admin\r")
    r.check(got == b"admin\r\nadmin: not allowed on this console\r\n" + P, "admin refused on BLE (application policy)", got)

    # TIO-06: input split across packets behaves as one stream; CR and LF in separate packets are one Enter
    await link.write(b"who")
    await link.write(b"ami\r")
    await link.write(b"\n")
    got = await link.read()
    r.check(got == b"whoami\r\nble\r\n" + P, "TIO-03/06 split packets and a split CR LF: one command, once", got)

    # editing over BLE (same editor bytes as serial, CR LF endings)
    await link.write(b"echo hllo\x1b[D\x1b[D\x1b[D")
    await link.read()
    got = await link.talk(b"e\x1b[F\r")
    r.check(got == b"ello\b\b\bllo\r\nhello\r\n" + P, "TIO-07 insert and End over BLE", got)

    # USB and BLE interleaved: each console answers on its own transport
    usb.send(b"whoami\r")
    await link.write(b"whoami\r")
    got_ble = await link.read()
    got_usb = usb.read()
    r.check(got_ble == b"whoami\r\nble\r\n" + P and got_usb == b"whoami\r\nusb\r\nxelp>",
            "TIO-15 USB and BLE interleaved: each console on its own transport", (got_usb, got_ble))

    # a positive control for the history check below
    await link.talk(b"echo secret\r")
    got = await link.talk(b"\x1b[A")
    r.check(got == b"echo secret", "TIO-10 Up recalls within one BLE session", got)
    await link.talk(b"\x15")

    # a new peer gets a fresh console: no history, draft or settings from the last one
    await link.write(b"echo half typ")
    await link.read()
    await link.close()
    await asyncio.sleep(1.0)
    await link.open()
    got = await link.talk(b"\x1b[A")
    r.check(got == b"", "new BLE session: Up recalls nothing (fresh console)", got)
    got = await link.talk(b"\r")
    r.check(got == b"\r\n" + P, "new BLE session: the old half-typed line is gone", got)

    # a long burst: the overlong line never runs, the next command runs once
    usb.read(quiet=0.2)
    burst = b"echo " + b"y" * 1500 + b"\rinfo\r"
    await link.write(burst, chunk=180, response=False)
    got = await link.read(quiet=1.5, limit=15.0)
    diag = usb.read(quiet=0.5)
    ran_info = got.count(INFO + b"\r\n")
    r.check(b"\nyyy" not in got and ran_info == 1,
            "TIO-06/19 long burst: the overlong line never runs, the next command runs once", got[-120:])
    r.note("ring overflowed, loss reported on USB" if b"ble: input lost" in diag
           else "no ring overflow this time (the line overflowed xelp's buffer instead)")

    # rapid reconnect while streaming: no output from the old session reaches the new one
    got = await link.talk(b"stream on\r", quiet=1.2)
    r.check(b'"console":"ble"}\r\n' in got, "stream on over BLE: JSON lines arrive, CR LF from println (control for the next check)", got)
    await link.close()
    await link.open()
    got = await link.read(quiet=2.0, limit=4.0)
    r.check(b'"console":"ble"' not in got, "reconnect while streaming: no old-session output reaches the new peer", got)
    got = await link.talk(b"whoami\r")
    r.check(got == b"whoami\r\nble\r\n" + P, "reconnect while streaming: new session has normal echo", got)

    # mode keys are silent
    got = await link.talk(b"\x1b\x10")
    r.check(got == b"", "TIO-04 Esc then Ctrl+P over BLE: no output", got)

    await link.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port")
    args = ap.parse_args()
    usb = Serial(find_port(args.port))
    usb.read(quiet=0.5)
    usb.talk(b"\x15stream off\r")
    r = Report(f"BLE (USB console on {usb.port})")
    asyncio.run(run(usb, r))
    usb.close()
    return r.done()


if __name__ == "__main__":
    sys.exit(main())
