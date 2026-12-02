# Examples

There are two starting points. For C++, start from `cpp/<platform>`. For C,
start from `bare-metal` (one console) or `multi-instance` (several ports).
The other examples each show a feature or a platform.

## cpp

Copy-ready C++ consoles for POSIX, Arduino, ESP32 with USB serial and BLE,
ESP-IDF, the Pico SDK and bare metal, built on the portable wrapper
(`XelpCLI.h`, or `XelpArduino.h` on Arduino). Copy one directory, change the
lines marked `PORT:`, and add your commands to `commands.cpp`, which is the
same file in every directory. See [cpp/README.md](cpp/README.md) and
[docs/cpp-guide.md](../docs/cpp-guide.md).

```bash
cd cpp/posix && make run
```

## bare-metal

Minimal template for porting xelp to a new microcontroller. Shows all
three modes (CLI, KEY, THR), the mode change callback, and the platform
abstraction layer stubs you need to fill in. No dependencies beyond a
UART.

## multi-instance

Two independent xelp instances on separate UARTs, with one output function
and one const command table. Each instance carries a pointer to its port in
`mpAppPtr` (`XELP_SET_APP_PTR`), so the output function and the commands
find the right UART. Demonstrates that xelp uses no globals.

## posix-simple

Interactive CLI demo using ncurses for terminal handling on Linux/macOS.
Demonstrates CLI commands, KEY mode, THR mode, command history (UP/DOWN
arrow recall), line editing, number output, math operations, and token
parsing.

```bash
cd posix-simple && make
```

Requires ncurses: `sudo apt-get install libncurses5-dev` (Linux).

## posix-argv

Non-interactive demo of `XelpBuf2Argv` argc/argv parsing and the `XelpArgs`
iterator, side by side.

## scripting

Demonstrates the difference between **scripting mode** (`XelpParse` /
`XelpParseXB`, which execute a buffer of commands at once) and **interactive
mode** (`XelpParseKey`, character-by-character terminal input). Shows
startup scripts, one-liner macros with semicolons, and the `XelpBuf` API.

```bash
cd scripting && make
```

## arduino

Raw C API with XelpBuf2Argv for argc/argv-style argument parsing.
Demonstrates echo (argv iteration), LED control (`XelpArgvNum`), and
divmod with register returns (R1/R2). Includes a startup script via
`XelpParse`. Works on any Arduino board with a Serial port. For the C++
version, see `cpp/arduino-serial`.

## arduino-live-cli

Hardware CLI using the C API: GPIO, ADC, PWM, tone, pulse measurement and
pin scanning. Works on any Arduino-compatible board.

## esp32-wifi

ESP32 WiFi example using `XelpArduino` (`begin()` with `Serial`, `poll()` in
`loop()`). Configure WiFi credentials over the serial CLI, then fetch the
current time and weather from free APIs (worldtimeapi.org and
open-meteo.com). No API keys needed.

Requires an ESP32 board and the ESP32 Arduino core.

## esp32c6-wifi

Two consoles on a Seeed XIAO ESP32-C6, one on USB serial and one on BLE,
sharing one command table, with WiFi, LED and ADC commands. BLE input
reaches `loop()` through the same handoff as `cpp/esp32-arduino-ble`
(`ble_link.h`). Includes a Web Bluetooth terminal in `web/index.html`.

## pico-cli

Pure C example for Raspberry Pi Pico / Pico W / Pico 2 using the
Pico SDK. Controls GPIO, ADC, and PWM over USB CDC serial. Automatically
handles Pico W LED (CYW43 driver). See `pico-cli/README.md` for build
instructions. For C++ on the Pico SDK, see `cpp/pico-sdk`.
