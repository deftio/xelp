# xelp C++ example: two consoles on an ESP32 (USB serial and BLE)

Two `XelpArduino` consoles, one on USB serial and one on BLE (Nordic UART Service), share one command table. This is the reference for running xelp over two transports at once, for example a USB console beside a phone app talking over BLE. The shared commands come from `commands.cpp`, byte-identical in every example under `examples/cpp/`.

## What it shows

* **Per-console context** - each console carries its own `Console` struct through `setAppPtr()`. `whoami` reports which console ran it, and `admin` is allowed only where the application's policy (`trusted`) says so, here USB.
* **One owner task** - `loop()` makes every xelp call. NimBLE delivers writes in its own task, so the BLE callback only hands the bytes to `loop()` through a bounded ring (`ble_link.h`) under a short critical section. Connect and disconnect events go through the same lock, and `loop()` reads the connection state only as `gLink.connected()`, taken when it drains the ring, so no flag is shared across tasks and a quick reconnect is seen as a reset, then the new session.
* **Clean recovery** - when the ring is full, the whole receive chunk is dropped and the loss is recorded. `loop()` then discards the partial line already inside xelp (`discardInput()`) and skips input through the next line ending, so a damaged command never runs and the next complete one does. A disconnect drops old-session input and output the same way. `ble_link.h` has host tests (`tests/cpp/ble_link_tests.cpp`).
* **Paced output** - BLE notifications go out one 20-byte chunk per `loop()` pass, from a buffer only `loop()` touches.
* **Line protocol (`stream on|off`)** - the console goes quiet (echo off, output off) while `loop()` writes JSON lines straight to the transport. Diagnostics use the error channel, which goes to USB serial for both consoles, so they never land in the JSON stream. This is the pattern for a console that also carries machine-readable data: stay in CLI mode with echo and output off. For raw binary data, use pass-through (THR) mode instead (see `examples/posix-simple`).

## What to copy

The whole folder: `esp32-arduino-ble.ino`, `ble_link.h`, `commands.cpp`, `commands.h`, and `web/index.html` (a Web Bluetooth terminal; open it in Chrome or Edge). Install xelp and NimBLE-Arduino 2.x from the Library Manager.

## What to change

Lines marked `PORT:`: the USB serial speed, the advertised BLE name, the receive ring size, the notification chunk size, and `led_set()`.

## Build

Arduino ESP32 core 2.x or 3.x, any ESP32 with BLE. In the Arduino IDE choose your board, and on boards with a small default app partition choose Tools > Partition Scheme > "Huge APP". Or:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3 --upload -p <port> .
```

## What you should see

On USB serial (115200 baud):

```
xelp>whoami
usb
xelp>admin
admin ok, uptime 42 s
xelp>info
xelp 0.4.0
```

Over BLE, the same commands, except:

```
xelp>whoami
ble
xelp>admin
admin: not allowed on this console
xelp>stream on
{"t":61500,"console":"ble"}
{"t":62000,"console":"ble"}
```

`stream on` also prints `ble: stream on` on USB serial (the error channel). Type `stream off` (no echo while streaming) to return.

Hardware checks before a release: interleave USB and BLE commands, paste a long burst over BLE to force an overflow and confirm only the next complete command runs, disconnect mid-line and reconnect, disconnect and reconnect quickly while output is streaming (no old-session output may reach the new client), and run `stream on`.

## Rules

* **One owner** - only `loop()` calls xelp. Callbacks in other tasks or interrupts hand bytes over through a queue or ring.
* **Init first** - `begin()` resets everything, including the application pointer, so attach the context after it.
* **Long-lived context** - the `Console` structs are static; the consoles only borrow them.
* **Commands stay portable** - commands take `XelpCLI&`, so the same handlers build on every platform.
