# C++ platform examples

Each directory is a complete, copy-ready xelp console for one platform, built on the portable C++ wrapper (`XelpCLI.h`; `XelpArduino.h` on Arduino). Copy one, change the lines marked `PORT:`, and add your commands to `commands.cpp`. [Quick start by platform](../../docs/quickstart.md) shows the core of each in a few lines; the [terminal guide](../../docs/terminal.md) describes what the console does with each key.

| Platform | Directory | Console on |
|---|---|---|
| Linux, macOS, WSL | [`posix/`](posix/) | the terminal |
| Arduino (AVR, ESP32, RP2040, ...) | [`arduino-serial/`](arduino-serial/) | `Serial` |
| ESP32 with USB serial and BLE, two consoles | [`esp32-arduino-ble/`](esp32-arduino-ble/) | Serial and BLE (Nordic UART) |
| ESP-IDF | [`esp-idf/`](esp-idf/) | UART0 |
| Raspberry Pi Pico SDK | [`pico-sdk/`](pico-sdk/) | USB or UART stdio |
| Any MCU, no OS | [`bare-metal/`](bare-metal/) | your UART |

## The same shape everywhere

* **`commands.h`, `commands.cpp`** - the shared commands (`help` is built in, then `info`, `led`, `num`, `echo`). These two files are byte-identical in every directory, and `make validate` fails if they drift.
* **One platform file** - `platform.cpp` (the `.ino` on Arduino) holds the output function, the input loop, the per-port context and `led_set()`. Every line you may need to change is marked `PORT:`.

## How they are tested

* **Host transcript** - the shared commands run a scripted session on the host and must match `tests/cpp/commands_expected.txt`, with 100% line coverage of `commands.cpp`. The `posix/` example runs the same session end to end.
* **Real toolchains** - the Arduino examples build in the pinned Arduino matrix (`make arduino`); ESP-IDF, Pico SDK and bare metal build in pinned Docker images (`make sdk-examples`).
* **Hardware** - each README ends with the transcript to check on a board before a release.

See [docs/cpp-guide.md](../../docs/cpp-guide.md) for the wrapper API.
