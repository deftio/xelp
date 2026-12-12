# Examples

Annotated examples showing xelp on different platforms and use cases. All
example source code is in the `examples/` directory of the repository.

## Two starting points

There are two places to start, one for each language. Both have the same
shape: a small platform part you adapt, and commands that do not depend on the
platform.

- **C++** - `examples/cpp/<platform>/` holds a copy-ready console for POSIX,
  Arduino, ESP32 with BLE, ESP-IDF, the Pico SDK and bare metal. Copy one,
  change the lines marked `PORT:`, and keep your commands in `commands.cpp`,
  which is the same file on every platform. See [C++ examples](#c-examples)
  and the [C++ guide](cpp-guide.md).
- **C** - `examples/bare-metal` for one console, `examples/multi-instance`
  for several ports sharing one output function and one command table.

For the shortest path on each platform, see [Quick start by platform](quickstart.md).
What the console does with each key, and over serial or BLE, is in the
[terminal guide](terminal.md).

## Overview

The table lists every example. The C++ examples share one set of commands;
the C examples each show a feature or a platform.

| Example | Platform | What it demonstrates |
|---------|----------|---------------------|
| [C++ examples](#c-examples) | POSIX, Arduino, ESP32, ESP-IDF, Pico SDK, bare metal | The portable C++ wrapper, one command file for every platform |
| [Bare metal](#bare-metal) | Any MCU | Minimal C porting template with all three modes |
| [Multi-instance](#multi-instance) | Any MCU | Two CLIs on separate UARTs, one output function, one table |
| [Posix simple](#posix-simple) | Linux / macOS | Full interactive demo with ncurses |
| [Posix argv](#posix-argv) | Linux / macOS | `XelpBuf2Argv` compared with `XelpArgs` |
| [Scripting](#scripting) | Linux / macOS | Batch scripting vs interactive mode |
| [Arduino](#arduino) | Any Arduino board | C API: LED control, startup script, registers |
| [Arduino Live CLI](#arduino-live-cli) | Any Arduino board | C API hardware CLI: GPIO, ADC, PWM, tone, pulse |
| [ESP32 WiFi](#esp32-wifi) | ESP32 | WiFi config, time and weather fetch via CLI |
| [ESP32-C6 WiFi + BLE](#esp32c6-wifi) | ESP32-C6 | Dual-instance Serial + BLE with WiFi |
| [Pico CLI (C)](#pico-cli) | Raspberry Pi Pico | GPIO, ADC, PWM over USB serial (Pico SDK) |

## C++ examples

**Files:** `examples/cpp/`

Each directory is a complete console built on `XelpCLI.h` (`XelpArduino.h`
on Arduino). The commands live in `commands.cpp` and `commands.h`, which are
byte-identical in every directory, and `make validate` fails if they drift.
The platform part is one file, with every line you may need to change marked
`PORT:`.

| Platform | Directory | Console on |
|---|---|---|
| Linux, macOS, WSL | `examples/cpp/posix` | the terminal |
| Arduino (AVR, ESP32, RP2040, ...) | `examples/cpp/arduino-serial` | `Serial` |
| ESP32, USB serial and BLE, two consoles | `examples/cpp/esp32-arduino-ble` | Serial and BLE (Nordic UART) |
| ESP-IDF | `examples/cpp/esp-idf` | UART0 |
| Raspberry Pi Pico SDK | `examples/cpp/pico-sdk` | USB or UART stdio |
| Any MCU, no OS | `examples/cpp/bare-metal` | your UART |

In 0.4.4 and later, use `XELP_CMD_TABLE` to declare a command table and
`XELP_CMD` to bind a handler to each command name.

```cpp
XELPRESULT cmd_num(XelpCLI& c, int argc, const char** argv)
{
    XELPNUM v;
    if (argc != 2 || XelpCLI::argNum(argv, argc, 1, &v) != XELP_S_OK) {
        c.println("usage: num <n>");
        return XELP_E_ERR;
    }
    c.printNum(v);
    c.print("  ");
    c.printNum(v, XELP_NUM_HEX | XELP_NUM_PFX);
    c.println();
    return XELP_S_OK;
}

XELP_CMD_TABLE(kCommands,
    XELP_CMD(cmd_num, "num", "num <n> -- decimal and hex")
);
```

The platform file binds the console to its port:

```cpp
static void port_out(XELP* x, char c)          /* PORT: */
{
    Port* p = static_cast<Port*>(XelpCLI::from(x).appPtr());
    if (p) uart_write(p->uart, c);
}

cli.init(kAbout, &port_out);
cli.setAppPtr(&gPort);        /* after init(), which clears it */
cli.commands(kCommands);
```

`examples/cpp/esp32-arduino-ble` runs two consoles at once and shows the
threading rule: NimBLE delivers BLE writes in its own task, so the callback
only hands the bytes to `loop()` through a ring buffer (`ble_link.h`), and
`loop()` makes every xelp call.

## Bare metal

**File:** `examples/bare-metal/bare-metal-example.c`

The starting point for any new port. This example shows the complete
xelp integration pattern with no dependencies beyond a UART:

```c
#include "xelp.h"

/* 1. Platform stubs -- replace with your hardware */
static void uart_putc(XELP *ths, char c) { (void)ths; /* UART TX */ }
static void uart_bksp(XELP *ths)         { uart_putc(ths, '\b'); uart_putc(ths, ' '); uart_putc(ths, '\b'); }
static int  uart_rx_ready(void)          { return 0; }
static char uart_getc(void)              { return 0; }

/* 2. KEY mode commands */
static const XELPKeyFuncMapEntry key_commands[] = {
    { &key_help,   '?', "show help"    },
    { &key_banner, 'b', "print banner" },
    XELP_FUNC_ENTRY_LAST
};

/* 3. CLI mode commands ("help" is built in) */
static const XELPCLIFuncMapEntry cli_commands[] = {
    { &cmd_echo, "echo", "echo args back"   },
    { &cmd_info, "info", "show system info" },
    XELP_FUNC_ENTRY_LAST
};

/* 4. Wire everything up */
XELP cli;

void main(void) {
    XelpInit(&cli, "My Device v1.0\n");

    XELP_SET_FN_OUT(cli, &uart_putc);
    XELP_SET_FN_BKSP(cli, &uart_bksp);
    XELP_SET_FN_KEY(cli, key_commands);
    XELP_SET_FN_CLI(cli, cli_commands);
    XELP_SET_FN_THR(cli, &thr_passthrough);      /* optional */
    XELP_SET_FN_EMCHG(cli, &on_mode_change);     /* optional */

    XelpHelp(&cli);
    XelpParseKey(&cli, '\n');   /* show initial prompt */

    for (;;) {
        if (uart_rx_ready())
            XelpParseKey(&cli, uart_getc());
    }
}
```

### Key points

These are the parts every C port has.

- **Five callbacks** - output, error, backspace, pass-through and mode
  change are the whole platform layer. Each receives the calling `XELP*`
  first. Only output is required.
- **Tables** - command tables end with `XELP_FUNC_ENTRY_LAST`, can be
  `const`, and can live in flash. `help` is built in.
- **Main loop** - it only feeds characters. xelp handles line buffering,
  backspace, mode switching and command dispatch.

## Multi-instance

**File:** `examples/multi-instance/multi-instance-example.c`

Two independent xelp consoles on two UARTs, with one set of callbacks and
one command table. Each instance has its own line buffer, mode, history and
registers, and carries a pointer to its port in `mpAppPtr`.

```c
typedef struct { int uart; const char *name; } Port;
static Port gPorts[2] = { { 0, "debug (UART0)" }, { 1, "service (UART1)" } };

static void port_putc(XELP *ths, char c)
{
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

static XELPRESULT cmd_whoami(XELP *ths, const char *args, int len)
{
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    (void)args; (void)len;
    XelpOut(ths, p ? p->name : "?", 0);
    XelpOut(ths, "\n", 0);
    return XELP_S_OK;
}

for (i = 0; i < 2; i++) {
    XelpInit(&cli[i], about[i]);
    XELP_SET_FN_OUT(cli[i], &port_putc);
    XELP_SET_FN_BKSP(cli[i], &port_bksp);
    XELP_SET_FN_CLI(cli[i], commands);
    XELP_SET_APP_PTR(cli[i], &gPorts[i]);   /* after XelpInit, which clears it */
}

/* one task owns both consoles and polls both UARTs */
for (;;)
    for (i = 0; i < 2; i++)
        while (uart_read(gPorts[i].uart, &c))
            XelpParseKey(&cli[i], c);
```

### Use cases

A few common reasons to run more than one console.

- **Debug and production** - a debug console on one UART, a production
  interface on another.
- **Several transports** - USB CDC, UART and BLE each with their own console.
- **Per-port permissions** - the port struct can hold a role that commands
  check before running.

## Posix simple

**File:** `examples/posix-simple/xelp-example.c`

A full interactive demo for Linux and macOS using ncurses for terminal
handling. Build and run from the repo root:

```bash
make example
```

Requires ncurses (`sudo apt-get install libncurses5-dev` on Debian/Ubuntu).

### Features demonstrated

- CLI commands: `echo`, `banner`, `help`, `numtoks`, `lt` (list tokens),
  `num`, `led`, `divmod`, `pr` (print registers), math operators
  (`+`, `-`, `*`, `/`), `exit`
- KEY mode commands: `h` (help), `f` (fooBar), `p`/`w` (print), `b`
  (banner), `x` (exit)
- Mode switching: ESC for KEY mode, CTRL-P for CLI, CTRL-T for THR
- Backspace handling with ncurses `delch()`
- Mode change callback showing mode transitions
- Token parsing and numeric argument handling
- Command history: UP/DOWN arrow recall of previous commands

### Architecture

```
stdin (ncurses getch)
  |
  v
XelpParseKey(&example, char)
  |
  +---> CLI mode: line buffer -> tokenize -> dispatch
  +---> KEY mode: immediate dispatch
  +---> THR mode: pass-through function
  |
  v
gPutChar() -> ncurses addch() -> terminal
```

## Arduino

**File:** `examples/arduino/arduino.ino`

Basic example using the raw C API. Works on any Arduino board with a
Serial port -- LED control, token listing, and built-in help. No
external library dependencies.

```c
void writeChar(XELP *ths, char c) { (void)ths; Serial.write(c); }

void setup() {
    Serial.begin(115200);
    XelpInit(&cli, "xelp Arduino example v1.0\n");
    XELP_SET_FN_OUT(cli, &writeChar);
    XELP_SET_FN_CLI(cli, gMyCLICommands);
}

void loop() {
    if (Serial.available() > 0) {
        char c = Serial.read();
        XelpParseKey(&cli, c);
    }
}
```

### Commands

- `help` -- list all commands (built in)
- `banner` -- print xelp ASCII art
- `echo <args...>` -- print the arguments
- `led <0|1>` -- set the LED
- `divmod <a> <b>` -- quotient in R1, remainder in R2

For the same thing with the C++ wrapper, see `examples/cpp/arduino-serial`.

## ESP32 WiFi

**File:** `examples/esp32-wifi/esp32-wifi.ino`

ESP32 WiFi example using `XelpArduino` (`begin("...", Serial)`, then
`poll()` in `loop()`). Configure WiFi credentials
over the serial CLI, then fetch the current time and weather from free
APIs (worldtimeapi.org and open-meteo.com). No API keys needed.

### Commands

- `ssid <name>` / `pass <password>` -- set WiFi credentials
- `connect` / `disconnect` -- manage WiFi connection
- `status` -- show WiFi status, IP, RSSI
- `time` -- fetch current time
- `weather <lat> <lon>` -- fetch weather for coordinates
- `led <0|1>`, `divmod <a> <b>`, `pr` -- LED and register demo

## Arduino Live CLI

**File:** `examples/arduino-live-cli/arduino-live-cli.ino`

Full interactive hardware CLI using the C API. Over 15 commands for
GPIO, ADC, PWM, tone generation, pulse width measurement, and pin scanning.
Works on any Arduino-compatible board (AVR, ARM, ESP32, RP2040).

### Commands

- `help` / `?` -- list all commands
- `setpin <pin> <0|1>` / `getpin <pin>` -- digital I/O
- `pinmode <pin> <in|out|pullup>` -- configure direction
- `setpwm <pin> <0-255>` / `readadc <pin>` -- analog I/O
- `tone <pin> <freq>` / `notone <pin>` -- tone generation
- `pulsein <pin>` -- measure pulse width
- `scanpins <start> <end>` -- scan GPIO states
- `reboot` -- software reset

## ESP32-C6 WiFi + BLE

**Files:** `examples/esp32c6-wifi/`

Dual-instance demo for Seeed XIAO ESP32-C6: one CLI on USB Serial, one on
BLE (Nordic UART Service), sharing one command table. WiFi commands
(`ssid`, `wifipass`, `connect`, `disconnect`, `status`), `led` and `adc`.
BLE input reaches `loop()` through the same ring buffer handoff as
`examples/cpp/esp32-arduino-ble` (`ble_link.h`). Includes a Web Bluetooth
terminal in `web/index.html`.

## Pico CLI (C)

**Files:** `examples/pico-cli/`

Pure C example for Raspberry Pi Pico / Pico W / Pico 2 using the Pico SDK.
Controls GPIO, ADC, and PWM over USB CDC serial. Automatically detects Pico W
boards and uses the CYW43 driver for the wireless-chip LED. For C++ on the
Pico SDK, see `examples/cpp/pico-sdk`.

```bash
mkdir build && cd build
cmake -DPICO_BOARD=pico ..   # or pico_w, pico2, pico2_w
make
```

## Scripting

**File:** `examples/scripting/scripting-example.c`

Demonstrates the difference between **scripting mode** (`XelpParse` /
`XelpParseXB` -- execute a buffer of commands at once) and **interactive
mode** (`XelpParseKey` -- character-by-character terminal input).

```bash
gcc -Wall -Isrc examples/scripting/scripting-example.c src/xelp.c -o scripting-example
./scripting-example
```

### Notes

Two things to keep in mind when adapting it.

- **Output** - on Arduino, `Serial.write()` inside a `void fn(XELP*, char)`
  callback is your output function.
- **Prompt** - use `XELP_SET_VAL_CLI_PROMPT` (or `setPrompt()`) to give each console its own prompt.

## Posix argv

**File:** `examples/posix-argv/posix-argv-example.c`

A non-interactive demo that shows the two argument styles side by side:
`XelpBuf2Argv` (null-terminated argc/argv with quotes and escapes handled)
and the `XelpArgs` iterator (pointer spans, no scratch buffer).

## Writing your own commands

All CLI commands have the same signature:

```c
XELPRESULT my_command(XELP *ths, const char *args, int maxlen);
```

- `ths` is a pointer to the XELP instance that dispatched the command
  (use it for output, and `XELP_GET_APP_PTR(*ths)` for that console's context)
- `args` points to the full command line (including the command name)
- `maxlen` is the number of valid bytes in `args`
- Return `XELP_S_OK` (0) for success, negative for error, positive for warning

### Pattern: argc/argv with XELP_PARSE_ARGV (recommended)

Enable `XELP_ENABLE_ARGV` in `xelpcfg.h`. The `XELP_PARSE_ARGV` macro
declares `argc`/`argv`, tokenizes the command line, strips quotes,
expands escape sequences, and null-terminates each token:

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    XELP_PARSE_ARGV(ths, args, len);
    /* argv[0]="set", argv[1]=key, argv[2]=value (null-terminated) */
    XELPNUM val;
    if (XelpArgvNum(argv, argc, 2, &val) != XELP_S_OK)
        return XELP_E_ERR;
    /* ... use argv[1] as key string, val as integer ... */
    return XELP_S_OK;
}
```

### Pattern: sequential iterator with XelpArgs (minimal code size)

`XelpArgs` iterates tokens left-to-right in O(1) per token. Tokens are
pointer spans (not null-terminated), so use `tok.s`..`tok.p` for length.
No extra scratch buffer -- good when code size is critical:

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    XelpArgs a;
    XelpBuf key;
    XELPNUM value;

    XelpArgsInit(&a, args, len);
    XelpNextTok(&a, 0);              /* skip command name ("set") */
    XelpNextTok(&a, &key);           /* key: use key.s .. key.p */
    if (XelpNextNum(&a, &value) != XELP_S_OK)
        return XELP_E_ERR;

    /* do something with key and value */
    return XELP_S_OK;
}
```

### Pattern: random-access by index (XelpTokN)

For random access to any token by index:

```c
XELPRESULT cmd_get(XELP *ths, const char *args, int len) {
    XelpBuf b, tok;
    XELP_XB_INIT(b, (char*)args, len);  /* cast: XELP_XB_INIT takes char* */
    XelpTokN(&b, 1, &tok);              /* 0-indexed: token 1 = first arg */
    /* use tok.s .. tok.p */
    return XELP_S_OK;
}
```

### Pattern: output without printf

xelp has no printf. For strings, use `XelpOut`. For integers, use
`XelpOutNum` and `XelpOutUNum` (with `XELP_ENABLE_NUMOUT`, on by default).
They go through the instance's output, so mute applies, and use no division.

```c
XelpOutNum(ths, -12, 0);                                           /* "-12"        */
XelpOutUNum(ths, addr, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 10); /* "0x2000fff0" */
```

The format is the `XELP_NUM_HEX`, `XELP_NUM_PFX` and `XELP_NUM_ZPAD` flags
plus a minimum field width (0 to 31).

## Next steps

- [Tutorial](tutorial.md) -- step-by-step guide to building your first xelp CLI
- [C++ Guide](cpp-guide.md) -- the `XelpCLI` wrapper and `XelpArduino`
- [API Reference](api-reference.md) -- complete function documentation
- [Configuration Guide](configuration.md) -- compile-time options
- [Porting Guide](porting.md) -- platform-specific notes
