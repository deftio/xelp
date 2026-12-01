#!/usr/bin/env bash
# get-arduino-lint.sh -- install the pinned official arduino-lint release
# into build/tools/, verified against the SHA-256 published with it.
#
# Source: https://github.com/arduino/arduino-lint/releases/tag/1.3.0
# The checksums below are copied from that release's 1.3.0-checksums.txt.

set -euo pipefail

VERSION="1.3.0"
REPO="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$REPO/build/tools"

case "$(uname -s)-$(uname -m)" in
    Darwin-arm64)   ASSET="arduino-lint_${VERSION}_macOS_ARM64.tar.gz"
                    SHA="0ff89984523d597aa0dda4149ff0fa8d72afe0c7aa848587721b9d0f2983d3e9" ;;
    Darwin-x86_64)  ASSET="arduino-lint_${VERSION}_macOS_64bit.tar.gz"
                    SHA="18fc05451c52b8ea5dc48a022cab667c7af5ea1aeace2e2c7b7a2cc2e6387386" ;;
    Linux-x86_64)   ASSET="arduino-lint_${VERSION}_Linux_64bit.tar.gz"
                    SHA="181671ca174988f2601e1cdf2b40a552682db8eaa047de33117e67e70338b63e" ;;
    Linux-aarch64)  ASSET="arduino-lint_${VERSION}_Linux_ARM64.tar.gz"
                    SHA="d886fd734762f43b90990ff0ec12d65e088f74516db1a1a9c3c2de6b7fffdada" ;;
    *) echo "get-arduino-lint: no pinned asset for $(uname -s)-$(uname -m)" >&2; exit 1 ;;
esac

URL="https://github.com/arduino/arduino-lint/releases/download/${VERSION}/${ASSET}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "Downloading $URL"
curl -fsSL -o "$TMP/$ASSET" "$URL"
if command -v sha256sum >/dev/null 2>&1; then
    GOT="$(sha256sum "$TMP/$ASSET" | awk '{print $1}')"
else
    GOT="$(shasum -a 256 "$TMP/$ASSET" | awk '{print $1}')"
fi
if [ "$GOT" != "$SHA" ]; then
    echo "get-arduino-lint: SHA-256 mismatch for $ASSET" >&2
    echo "  expected $SHA" >&2
    echo "  got      $GOT" >&2
    exit 1
fi
mkdir -p "$TMP/x" "$DEST"
tar -xzf "$TMP/$ASSET" -C "$TMP/x"
install -m 0755 "$TMP/x/arduino-lint" "$DEST/arduino-lint"
cp "$TMP/x/LICENSE.txt" "$DEST/arduino-lint.LICENSE.txt"
"$DEST/arduino-lint" --version
