# ESP32-S3 hardware checks

These scripts flash `examples/cpp/esp32-arduino-ble` to an ESP32-S3 board and check its two consoles from this computer: USB serial and BLE (Nordic UART Service). They cover what the host tests cannot: real USB CDC and BLE transports, packet timing, reconnects, and the bytes a terminal actually receives. Each check prints `PASS` or `FAIL` with the terminal rule it covers ([docs/terminal.md](../../../docs/terminal.md)), and the run exits nonzero if any check fails.

## Run it

Plug in the board, then from the repository root:

```bash
bash tests/hardware/esp32s3/run.sh            # build, flash, USB and BLE checks
make hw-esp32s3                                # the same
bash tests/hardware/esp32s3/run.sh --no-flash # test what is already on the board
bash tests/hardware/esp32s3/run.sh --no-ble   # USB serial only
bash tests/hardware/esp32s3/run.sh --fqbn esp32:esp32:esp32s3 --port /dev/cu.usbmodem1101
```

The default board is the Adafruit QT Py ESP32-S3 (no PSRAM), `esp32:esp32:adafruit_qtpy_esp32s3_nopsram`. Any ESP32-S3 with native USB works with `--fqbn`. The port is found automatically when exactly one USB serial device is attached.

## What it needs

These are installed on first use, under `build/` (git-ignored).

- **arduino-cli** - `brew install arduino-cli`. The script uses the pinned esp32 core from `tools/arduino-matrix.txt` (env `esp32-3.3.8`), installed under `build/arduino` by `make arduino`, or by the first run of this script.
- **bleak** - the Python BLE client, pinned in `requirements.txt` and installed into `build/hw-venv`. On macOS the terminal app needs Bluetooth permission the first time (System Settings > Privacy & Security > Bluetooth).
- **Python 3** - the serial checks use only the standard library.

## If flashing fails

If the board does not come back after the upload tool resets it, put it in download mode by hand: hold BOOT, press and release RESET, release BOOT. Then run again. The serial port name can change after a reset.

## What it checks

`serial_check.py` types into the USB console byte by byte. The USB console uses `crlf(true)`, so every line ends in CR LF.

- **Commands and context** - `info`, `whoami`, `admin` (allowed on USB), an unknown command.
- **Editing** - Backspace at the tail, mid-line insert (no byte past the end of the line), Home and forward Delete, SS3 cursor keys, Up and Down, Ctrl+U.
- **Enter** - CR LF runs once, LF alone is Enter.
- **Recovery** - a 70-character line stops echoing at the buffer, never runs, and the next command runs.
- **Modes and output** - Esc then Ctrl+P is silent, and `stream on` puts its diagnostic on USB with CR LF, then JSON lines.

`ble_check.py` connects over BLE and watches USB at the same time. The BLE console has no `crlf()`, so its lines end in LF.

- **Packets** - a command split across writes, and a CR and LF in separate writes, run once.
- **Editing** - mid-line insert and End over BLE.
- **Two consoles** - USB and BLE commands interleaved, each answered on its own transport.
- **A new peer gets a fresh console** - after a reconnect, Up recalls nothing and a half-typed line is gone.
- **Long burst** - 1500 bytes and a command in large writes: the overlong line never runs, and the next command runs once. Whether the receive ring overflowed (reported on USB) depends on timing; both paths must give the same result.
- **Reconnect while streaming** - after `stream on`, a disconnect and reconnect: no JSON line from the old session reaches the new peer, and the new console has normal echo.

## Limits

- **Timing races** - the checks cannot force a disconnect to land between two passes of `loop()`; the host tests in `tests/cpp/ble_link_tests.cpp` cover that ordering. These checks confirm the behaviour on the real stack.
- **Rendering** - they compare bytes, not what a terminal draws. A look at a real terminal (for example `screen` or `tio`) is still worth doing before a release.
- **Flashing replaces whatever is on the board.**

## Files

| File | Purpose |
|------|---------|
| `run.sh` | build, flash, then run both checks |
| `serial_check.py` | USB serial checks (standard library) |
| `ble_check.py` | BLE checks (bleak), with USB watched alongside |
| `hwterm.py` | shared serial port and PASS/FAIL reporting |
| `requirements.txt` | pinned bleak and its macOS dependencies |
