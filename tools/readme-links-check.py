#!/usr/bin/env python3
"""
readme-links-check.py -- README.md links must work in an installed package.

The README ships inside the PlatformIO, Arduino and ESP-IDF packages, which
leave out docs/ and most of the repository, so a relative link such as
docs/quickstart.md is broken where many users read it.  Links into the
repository are therefore absolute and pinned to the release tag:
    https://github.com/deftio/xelp/blob/vX.Y.Z/docs/quickstart.md
tools/update_badges.py moves the pin at each release.  This check fails on a
relative link, or on a pinned link whose version differs from src/xelp.h.

Usage: python3 tools/readme-links-check.py [README.md]
"""
import re
import sys

path = sys.argv[1] if len(sys.argv) > 1 else "README.md"
with open(path) as f:
    text = f.read()

with open("src/xelp.h") as f:
    h = re.search(r'#define\s+XELP_VERSION\s+\(0x00(\w\w)(\w\w)(\w\w)UL\)', f.read())
want = "%d.%d.%d" % tuple(int(x, 16) for x in h.groups())

bad = []
for n, line in enumerate(text.splitlines(), 1):
    for t in re.findall(r'\]\(([^)\s]+)\)', line) + re.findall(r'href="([^"]+)"', line):
        if re.match(r'(https?:|mailto:|#)', t):
            pin = re.match(r'https://github\.com/deftio/xelp/(?:blob|tree)/v(\d+\.\d+\.\d+)/', t)
            if pin and pin.group(1) != want:
                bad.append("%s:%d: %s is pinned to v%s, expected v%s" % (path, n, t, pin.group(1), want))
            continue
        bad.append("%s:%d: relative link %s (use https://github.com/deftio/xelp/blob/v%s/%s)" % (path, n, t, want, t))

if bad:
    print("\n".join(bad))
    print("readme-links-check: %d link(s) would break in an installed package" % len(bad))
    sys.exit(1)
print("readme-links-check: README links are absolute and pinned to v%s" % want)
