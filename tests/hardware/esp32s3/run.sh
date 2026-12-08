#!/usr/bin/env bash
# run.sh -- build examples/cpp/esp32-arduino-ble for an ESP32-S3 board, flash
# it, and run the USB serial and BLE checks against it.  See README.md.
#
# Usage: bash tests/hardware/esp32s3/run.sh [options]
#   --port PORT     USB serial port (default: the only /dev/cu.usbmodem* or /dev/ttyACM*)
#   --fqbn FQBN     board (default: esp32:esp32:adafruit_qtpy_esp32s3_nopsram;
#                   any ESP32-S3 board with native USB, e.g. esp32:esp32:esp32s3)
#   --no-flash      test what is already on the board
#   --no-ble        USB serial checks only
#
# Uses the pinned esp32 core from tools/arduino-matrix.txt (env esp32-3.3.8),
# installed under build/arduino by `make arduino`; it is installed here if
# missing.  bleak goes into build/hw-venv from requirements.txt.

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
ENV_NAME="esp32-3.3.8"
CFG="$REPO/build/arduino/$ENV_NAME/arduino-cli.yaml"
SKETCH="$REPO/examples/cpp/esp32-arduino-ble"
OUT="$REPO/build/hardware/esp32s3"
VENV="$REPO/build/hw-venv"

FQBN="esp32:esp32:adafruit_qtpy_esp32s3_nopsram"
PORT=""
FLASH=1
BLE=1
while [ $# -gt 0 ]; do
    case "$1" in
        --port) PORT="$2"; shift 2 ;;
        --fqbn) FQBN="$2"; shift 2 ;;
        --no-flash) FLASH=0; shift ;;
        --no-ble) BLE=0; shift ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) echo "run.sh: unknown option $1" >&2; exit 2 ;;
    esac
done

detect_port() { python3 -I -c "import sys; sys.path.insert(0, sys.argv[1]); import hwterm; print(hwterm.find_port())" "$HERE"; }
[ -n "$PORT" ] || PORT="$(detect_port)"
mkdir -p "$OUT"
echo "board: $FQBN on $PORT"

if [ "$FLASH" = 1 ]; then
    command -v arduino-cli >/dev/null 2>&1 || { echo "run.sh: arduino-cli not found (brew install arduino-cli)" >&2; exit 1; }
    if [ ! -f "$CFG" ]; then
        echo "--- installing the pinned $ENV_NAME core (first run only; make arduino does the same) ---"
        bash "$REPO/tools/arduino-check.sh" "$ENV_NAME"
    fi
    echo "--- build ---"
    arduino-cli --config-file "$CFG" compile --fqbn "$FQBN" --warnings all \
        --library "$REPO" --build-path "$OUT/build" "$SKETCH" > "$OUT/build.log" 2>&1 \
        || { tail -30 "$OUT/build.log"; echo "run.sh: build failed (log: $OUT/build.log)" >&2; exit 1; }
    grep -E "^Sketch uses|^Global variables" "$OUT/build.log" || true
    echo "--- flash ---"
    if ! arduino-cli --config-file "$CFG" upload --fqbn "$FQBN" -p "$PORT" --input-dir "$OUT/build" > "$OUT/flash.log" 2>&1; then
        tail -5 "$OUT/flash.log"
        echo "run.sh: flashing failed.  Put the board in download mode (hold BOOT, press and" >&2
        echo "  release RESET, release BOOT), then run again; the port may change." >&2
        exit 1
    fi
    echo "flashed; waiting for the board to boot"
    sleep 4
    [ -e "$PORT" ] || PORT="$(detect_port)"      # the port can change after a reset
fi

rc=0
python3 -I "$HERE/serial_check.py" --port "$PORT" || rc=1

if [ "$BLE" = 1 ]; then
    if [ ! -x "$VENV/bin/python" ]; then
        python3 -m venv "$VENV"
    fi
    "$VENV/bin/pip" install -q -r "$HERE/requirements.txt"
    "$VENV/bin/python" -I "$HERE/ble_check.py" --port "$PORT" || rc=1
fi

if [ $rc -eq 0 ]; then echo "=== esp32s3 hardware checks passed ==="; else echo "=== esp32s3 hardware checks FAILED ==="; fi
exit $rc
