# Quick start by platform

A working console on your platform in a few minutes: how to install xelp, the code to start from, and how to build it. Each section matches a copy-ready example under [`examples/cpp/`](../examples/cpp/) that CI builds, so the code here compiles. Once the console runs, the [terminal guide](terminal.md) explains what it does with each key, and the [porting guide](porting.md) covers a platform not listed here.

Every snippet registers one command, `hello`. Type `hello` and press Enter, or type `help` for the list.

The C++ snippets use `XELP_CMD_TABLE` and `XELP_CMD`, introduced in xelp 0.4.4.
The first argument, `kCmds`, is a name you choose for the array. The macro
appends the table terminator. Register the array with `cli.commands(kCmds)`
after initializing the console. For single-key bindings, see the
[C++ guide](cpp-guide.md#single-key-bindings).

| Platform | Install | Example to copy |
|----------|---------|-----------------|
| [Arduino](#arduino) (AVR, ESP32, RP2040, SAMD, ...) | Library Manager: **xelp** | [`examples/cpp/arduino-serial`](../examples/cpp/arduino-serial/) |
| [PlatformIO](#platformio) | `lib_deps = deftio/xelp` | the Arduino or ESP-IDF example |
| [ESP-IDF](#esp-idf) | `idf.py add-dependency "deftio/xelp"` | [`examples/cpp/esp-idf`](../examples/cpp/esp-idf/) |
| [Raspberry Pi Pico SDK](#raspberry-pi-pico-sdk) | add three files to CMake | [`examples/cpp/pico-sdk`](../examples/cpp/pico-sdk/) |
| [Bare metal (C)](#bare-metal-c) (STM32, nRF, MSP430, 8051, ...) | copy three files | [`examples/bare-metal`](../examples/bare-metal/) |
| [Bare metal (C++ wrapper)](#bare-metal-c-wrapper) | copy four files | [`examples/cpp/bare-metal`](../examples/cpp/bare-metal/) |
| [Linux, macOS, WSL](#linux-macos-wsl) | build from a clone | [`examples/cpp/posix`](../examples/cpp/posix/) |
| [USB and BLE together (ESP32)](#usb-and-ble-together-esp32) | Library Manager: **xelp**, **NimBLE-Arduino** | [`examples/cpp/esp32-arduino-ble`](../examples/cpp/esp32-arduino-ble/) |

## Arduino

Install **xelp** from the Library Manager (Sketch > Include Library > Manage Libraries). `XelpArduino` binds a console to any `Stream`, such as `Serial`, and is an Arduino `Print`, so `print()` takes floats and `String`.

```cpp
#include <XelpArduino.h>

XelpArduino cli;

static void cmd_hello(XelpArduino& c, int, const char**) { c.println("hello"); }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_hello, "hello", "say hello")
);

void setup() {
    Serial.begin(115200);
    cli.begin("My Device", Serial);   // begin() resets the console and binds Serial
    cli.commands(kCmds);
    cli.parseKey('\n');               // first prompt
}

void loop() { cli.poll(); }           // feed whatever Serial has received
```

`XELP_CMD` accepts a named handler returning `XELPRESULT` or `void` with
parameters `(XelpArduino&, int argc, const char** argv)`. Use `XelpCLI&` as
the first parameter to share a handler with the portable C++ wrapper.
`XelpArduino::begin(about, stream)` resets the console and binds a `Stream`.
The portable equivalent is `XelpCLI::init(about, out)`, which takes an output callback.

The default command buffer holds 63 input characters. To increase it, pass a
build flag such as `-DXELP_CMDBUFSZ=256` to both the C library and the sketch.
In PlatformIO, use `build_flags = -DXELP_CMDBUFSZ=256`. A larger buffer also
increases RAM for history and the default argv scratch buffer when enabled.
Enter on an overlong line discards it and sets `cli.r0()` to `XELP_E_CMDBUFFULL`.
[Buffer sizes](configuration.md#buffer-and-register-sizes) · [Terminal behavior](terminal.md#full-line)

- **Serial Monitor** - 115200 baud, line ending Newline (or Carriage return, or Both).
- **A raw terminal** (`screen`, PuTTY, `tio`) - add `cli.crlf(true);` after `begin()` so lines end in CR LF, and turn the terminal's local echo off. See [Connect a terminal](terminal.md#connect-a-terminal).

## PlatformIO

Add xelp to `platformio.ini`:

```ini
[env:esp32s3]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
lib_deps = deftio/xelp
```

With `framework = arduino`, use the [Arduino](#arduino) code above. With `framework = espidf`, use the [ESP-IDF](#esp-idf) code.

## ESP-IDF

Add the component to your project:

```bash
idf.py add-dependency "deftio/xelp"
```

Then drive a console from one task with the UART driver. This is the core of [`examples/cpp/esp-idf/main/platform.cpp`](../examples/cpp/esp-idf/main/platform.cpp):

```cpp
#include "driver/uart.h"
#include "XelpCLI.h"

static void out(XELP*, char c) { uart_write_bytes(UART_NUM_0, &c, 1); }

static void cmd_hello(XelpCLI& c, int, const char**) { c.println("hello"); }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_hello, "hello", "say hello")
);

static XelpCLI cli;

extern "C" void app_main(void)
{
    uart_driver_install(UART_NUM_0, 256, 0, 0, nullptr, 0);
    cli.init("My Device", &out);
    cli.commands(kCmds);
    cli.parseKey('\n');                                // first prompt
    for (;;) {                                         // this task owns the console
        uint8_t buf[32];
        int n = uart_read_bytes(UART_NUM_0, buf, sizeof(buf), pdMS_TO_TICKS(20));
        for (int i = 0; i < n; i++) cli.parseKey((char)buf[i]);
    }
}
```

Add `esp_driver_uart` to `PRIV_REQUIRES` in `main/CMakeLists.txt`, then `idf.py set-target esp32s3 && idf.py build flash monitor`. The example also sets the UART parameters and adds an LED command.

## Raspberry Pi Pico SDK

Add `xelp.c` and the `src` directory to your target in `CMakeLists.txt`:

```cmake
set(XELP_DIR ${CMAKE_CURRENT_LIST_DIR}/xelp)    # where you put xelp
add_executable(my_app main.cpp ${XELP_DIR}/src/xelp.c)
target_include_directories(my_app PRIVATE ${XELP_DIR}/src)
target_link_libraries(my_app pico_stdlib)
pico_enable_stdio_usb(my_app 1)                   # console on USB (or UART)
```

```cpp
#include "pico/stdlib.h"
#include "XelpCLI.h"

static void out(XELP*, char c) { putchar_raw(c); }

static void cmd_hello(XelpCLI& c, int, const char**) { c.println("hello"); }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_hello, "hello", "say hello")
);

static XelpCLI cli;

int main()
{
    stdio_init_all();
    cli.init("My Device", &out);
    cli.commands(kCmds);
    cli.parseKey('\n');                               // first prompt
    for (;;) {
        int c = getchar_timeout_us(10000);
        if (c != PICO_ERROR_TIMEOUT) cli.parseKey((char)c);
    }
}
```

Build with `cmake .. -DPICO_BOARD=pico && make`, then copy the `.uf2` to the board in BOOTSEL mode. For the C API on the Pico, see [`examples/pico-cli`](../examples/pico-cli/).

## Bare metal (C)

Copy `src/xelp.c`, `src/xelp.h` and `src/xelpcfg.h` into your project. xelp needs no OS and no C library; it needs one function that writes a character.

```c
#include "xelp.h"

static void uart_putc(XELP *ths, char c) { (void)ths; (void)c; /* write c to your UART */ }

static XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "hello\n", 0);
    return XELP_S_OK;
}

static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_hello, "hello", "say hello" },
    XELP_FUNC_ENTRY_LAST
};

static XELP cli;

int main(void) {
    XelpInit(&cli, "My Device");
    XELP_SET_FN_OUT(cli, &uart_putc);
    XELP_SET_FN_CLI(cli, commands);
    XelpParseKey(&cli, '\n');                        /* first prompt */
    for (;;) {
        if (uart_rx_ready())                         /* your UART */
            XelpParseKey(&cli, uart_getc());
    }
}
```

Feed bytes from one loop or task. If the UART receive interrupt collects bytes, have it put them in a queue and feed them from the loop ([Threading](porting.md#threading-one-owner-per-instance)). Compile with any C89 compiler, for example `arm-none-eabi-gcc -mcpu=cortex-m0 -mthumb -Os -c xelp.c`. To leave features out and save space, see [Build profiles](build-profiles.md).

## Bare metal (C++ wrapper)

Add `src/XelpCLI.h` to the three C files. It uses no heap, no exceptions and no standard library.

```cpp
#include "XelpCLI.h"

static void out(XELP*, char c) { /* write c to your UART */ (void)c; }

static void cmd_hello(XelpCLI& c, int, const char**) { c.println("hello"); }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_hello, "hello", "say hello")
);

int main()
{
    XelpCLI cli;                                      // in main's frame: no global constructor needed
    cli.init("My Device", &out);
    cli.commands(kCmds);
    cli.parseKey('\n');
    for (;;) {
        char c;
        if (uart_get(&c)) cli.parseKey(c);            // your UART
    }
}
```

Compile with `-std=c++11 -fno-exceptions -fno-rtti`. See the [C++ guide](cpp-guide.md).

## Linux, macOS, WSL

From a clone:

```bash
cd examples/cpp/posix
make run          # type help; Ctrl+C or Ctrl+D quits
```

The example puts the terminal in raw mode and feeds each key to the console, so line editing, history and the mode keys work as on a device.

## USB and BLE together (ESP32)

[`examples/cpp/esp32-arduino-ble`](../examples/cpp/esp32-arduino-ble/) runs two consoles from one command table: one on USB serial, one on BLE (Nordic UART Service), with BLE input handed to `loop()` through a ring buffer. Install **xelp** and **NimBLE-Arduino** from the Library Manager. Connect with any Nordic UART app or the bundled Web Bluetooth page. `make hw-esp32s3` flashes it to an attached ESP32-S3 and checks both consoles ([hardware checks](../tests/hardware/esp32s3/README.md)).

## Next

- **[Terminal guide](terminal.md)** - what each key does, Enter and line endings, history, masked input, and modes.
- **[Tutorial](tutorial.md)** - arguments, KEY mode, scripts, registers, and more, step by step.
- **[Build profiles](build-profiles.md)** - turn features off to save flash and RAM.
