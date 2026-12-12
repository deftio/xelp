#!/usr/bin/env python3
"""serial_check.py -- the USB serial console of examples/cpp/esp32-arduino-ble.

Types into the USB console byte by byte and compares what the board sends
back with the terminal contract (docs/terminal.md).  The USB console uses
crlf(true), so every line xelp ends is CR LF.

Usage: python3 -I serial_check.py [--port /dev/cu.usbmodemXXXX]
"""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from hwterm import Report, Serial, find_port, help_aligned, xelp_version  # noqa: E402

INFO = b"xelp " + xelp_version()

P = b"xelp>"


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port")
    args = ap.parse_args()
    s = Serial(find_port(args.port))
    r = Report(f"USB serial on {s.port}")
    s.read(quiet=1.0)                                  # boot text, first prompt
    s.talk(b"\x15stream off\r")                         # known state

    got = s.talk(b"\r")
    r.check(got == b"\r\n" + P, "TIO-12 empty Enter: CR LF and the prompt", got)
    got = s.talk(b"info\r")
    r.check(got == b"info\r\n" + INFO + b"\r\n" + P, "info runs; output is CR LF (crlf(true), TIO-14)", got)
    got = s.talk(b"help\r", quiet=0.8)
    r.check(help_aligned(got, "\r\n") and got.endswith(b"\r\n" + P),
            "TIO-20 help: descriptions line up past the longest name, CR LF line ends", got)
    got = s.talk(b"whoami\r")
    r.check(got == b"whoami\r\nusb\r\n" + P, "whoami reads the console's own context", got)
    got = s.talk(b"admin\r")
    r.check(got.startswith(b"admin\r\nadmin ok, uptime "), "admin allowed on USB (application policy)", got)

    # TIO-09: Backspace at the tail erases with \b \b
    got = s.talk(b"echo abx\x7f")
    r.check(got == b"echo abx\b \b", "TIO-09 Backspace at the tail sends \\b \\b", got)
    got = s.talk(b"c\r")
    r.check(got == b"c\r\nabc\r\n" + P, "the edited line runs", got)

    # TIO-07: insert mid-line redraws the tail with no byte past the end
    s.talk(b"echo hllo\x1b[D\x1b[D\x1b[D")
    got = s.talk(b"e")
    r.check(got == b"ello\b\b\b", "TIO-07 insert: tail redrawn, no trailing blank", got)
    got = s.talk(b"\x1b[F\r")
    r.check(got == b"llo\r\nhello\r\n" + P, "TIO-07 End, then Enter runs the edited line", got)

    # TIO-07: Home and forward Delete blank the freed cell
    got = s.talk(b"xecho hi\x1b[H\x1b[3~")
    r.check(got.endswith(b"echo hi \b\b\b\b\b\b\b\b"), "TIO-07 Home + Delete: tail redrawn, freed cell blanked", got)
    got = s.talk(b"\r")
    r.check(got == b"\r\nhi\r\n" + P, "the line after Delete runs", got)

    # TIO-02: SS3 cursor keys
    got = s.talk(b"echo ab\x1bOD\x1bOC\r")
    r.check(got == b"echo ab\bb\r\nab\r\n" + P, "TIO-02 SS3 Left and Right", got)

    # TIO-10: Up recalls, Down returns to the (empty) draft
    got = s.talk(b"\x1b[A")
    r.check(got == b"echo ab", "TIO-10 Up recalls the last line", got)
    got = s.talk(b"\x1b[B")
    r.check(got == b"\b" * 7 + b" " * 7 + b"\b" * 7, "TIO-10 Down returns to the empty draft", got)

    # TIO-16: Ctrl+U clears without running
    got = s.talk(b"echo junk\x15")
    r.check(got == b"echo junk" + b"\b" * 9 + b" " * 9 + b"\b" * 9, "TIO-16 Ctrl+U clears the line", got)
    got = s.talk(b"\r")
    r.check(got == b"\r\n" + P, "nothing ran after Ctrl+U", got)

    # TIO-03: CR LF is one Enter, LF alone is Enter
    got = s.talk(b"num 255\r\n")
    r.check(got == b"num 255\r\n255  0xff\r\n" + P, "TIO-03 CR LF runs once", got)
    got = s.talk(b"num 16\n")
    r.check(got == b"num 16\r\n16  0x10\r\n" + P, "TIO-03 LF alone is Enter", got)

    # TIO-19: a too-long line is discarded, the next command runs
    got = s.talk(b"echo " + b"x" * 70 + b"\r")
    r.check(got == b"echo " + b"x" * 58 + b"\r\n" + P, "TIO-19 overlong line: echo stops at the buffer, nothing runs", got)
    got = s.talk(b"info\r")
    r.check(got == b"info\r\n" + INFO + b"\r\n" + P, "TIO-19 the next command runs", got)

    # TIO-04: switches are silent (no key table on this console: Esc waits, then Ctrl+P)
    got = s.talk(b"\x1b\x10")
    r.check(got == b"", "TIO-04 Esc then Ctrl+P: no output", got)
    got = s.talk(b"bogus\r")
    r.check(got == b"bogus\r\nunknown command: bogus\r\n" + P, "unknown command goes to the default handler", got)

    # stream on: the console goes quiet, JSON lines, diagnostics on USB with CR LF
    got = s.talk(b"stream on\r", quiet=1.2)
    r.check(got.startswith(b"stream on\r\nusb: stream on\r\n") and b'"console":"usb"}\r\n' in got,
            "stream on: CR LF diagnostic, then JSON lines", got)
    got = s.talk(b"stream off\r", quiet=0.8)
    r.check(got.endswith(b"stream off\r\n" + P) and b"stream offstream" not in got,
            "stream off: typed silently, then the prompt returns", got)

    s.close()
    return r.done()


if __name__ == "__main__":
    sys.exit(main())
