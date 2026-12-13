<a href="https://deftio.github.io/xelp/pages/"><img src="https://deftio.github.io/xelp/img/xelp-prompt-med.png" width="30%"></img></a>

![Version](https://img.shields.io/badge/version-0.4.5-blue.svg)
[<img class="quikdown-img" src="https://img.shields.io/badge/License-BSD%202--Clause-blue.svg" alt="License" data-qd-alt="License" data-qd-src="https://img.shields.io/badge/License-BSD%202--Clause-blue.svg" data-qd="!">](https://opensource.org/licenses/BSD-2-Clause)
[<img class="quikdown-img" src="https://github.com/deftio/xelp/actions/workflows/ci.yml/badge.svg" alt="CI" data-qd-alt="CI" data-qd-src="https://github.com/deftio/xelp/actions/workflows/ci.yml/badge.svg" data-qd="!">](https://github.com/deftio/xelp/actions/workflows/ci.yml)
![Coverage](https://img.shields.io/badge/coverage-100%25-brightgreen.svg)  

[<img class="quikdown-img" src="https://img.shields.io/badge/PlatformIO-library-teal.svg" alt="PlatformIO" data-qd-alt="PlatformIO" data-qd-src="https://img.shields.io/badge/PlatformIO-library-teal.svg" data-qd="!">](https://registry.platformio.org/libraries/deftio/xelp)
[<img class="quikdown-img" src="https://img.shields.io/badge/Arduino-library-teal.svg" alt="Arduino" data-qd-alt="Arduino" data-qd-src="https://img.shields.io/badge/Arduino-library-teal.svg" data-qd="!">](https://github.com/deftio/xelp)
[<img class="quikdown-img" src="https://img.shields.io/badge/ESP--IDF-component-teal.svg" alt="ESP Component" data-qd-alt="ESP Component" data-qd-src="https://img.shields.io/badge/ESP--IDF-component-teal.svg" data-qd="!">](https://components.espressif.com/components/deftio/xelp)

# xelp

A tiny extensible command interpreter with scripting support for embedded systems which can run on any OS or on bare metal. 
Xelp provides interactive serial CLI, single-key menus, or scripted command sequences to any microcontroller --
from an 8-bit ATtiny85 to a 64-bit ARM Cortex-A. Pure C (with a C++ wrapper). Xelp does not use malloc and is about 5 KB fully featured on ARM Thumb and ESP32 (larger on other ISAs and on 8/16-bit).

Xelp is instance based so it's possible to run several distinct copies on different ports (such as serial, BLE, and WiFi at the same time). Each instance has one owner (a loop or task); input from an interrupt or another task is handed to the owner through a queue.

<img src="https://deftio.github.io/xelp/img/xelp-cli-demo.png" width="70%" alt="xelp CLI demo session">

[Try xelp in your browser](https://deftio.github.io/xelp/pages/try.html): the real C library, compiled to WebAssembly, driving a simulated board.

## Why xelp

Many embedded projects end up with an ad-hoc `if (char == 'x')` debug
console. xelp replaces that with a proper CLI that:

- Compiles on 8-bit to 64-bit targets with any C89 or later compiler
- Fits in ~1 KB (key dispatch only) to ~5 KB (full CLI with line editing and history)
- Uses zero dynamic memory -- no malloc, no heap, and no library calls (`xelp.o` has no undefined symbols)
- Supports multiple independent instances -- one per UART, no globals. Every callback receives its instance, and each instance can carry a pointer to your own data (`XELP_SET_APP_PTR`), so one output function serves every port
- Runs scripts: command sequences saved as const strings (ROM-able; the parser never modifies its input) and run from C or from the CLI
- Function dispatch tables make any C/C++ function callable from the CLI. Tables can be `const` and live in flash, and have no size limit
- A real line editor: cursor keys, insert and delete, history, Ctrl+U, and masked input for secrets, with every terminal behaviour specified and tested ([terminal guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md))
- Built-in `help` command and live help listing (optional, compile-time removable)
- Number parsing and printing without `printf` (`XelpStrToNum`, `XelpOutNum`, decimal and hex, `long` by default)
- A portable C++11 wrapper (`XelpCLI.h`) and an Arduino layer (`XelpArduino.h`), with copy-ready examples for POSIX, Arduino, ESP32, ESP-IDF, the Pico SDK and bare metal (still no memory allocation)

## Install

- **Arduino IDE** - Library Manager, search for **xelp**.
- **PlatformIO** - `lib_deps = deftio/xelp`
- **ESP-IDF** - `idf.py add-dependency "deftio/xelp"`
- **Anything else** - copy `src/xelp.c`, `src/xelp.h` and `src/xelpcfg.h` into your build. For C++, add `src/XelpCLI.h`; on Arduino, `src/XelpArduino.h`.

## Quick Start (Pure C)

The core of a console in C. For Arduino, PlatformIO, ESP-IDF, the Pico SDK and
Linux, see [Quick start by platform](https://github.com/deftio/xelp/blob/v0.4.5/docs/quickstart.md). Once it runs, the
[terminal guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md) shows what each key does.

Add these three files to your project: `xelp.c`, `xelp.h`, `xelpcfg.h`.
For C++, see [Quick Start (C++)](#quick-start-c) below.

```c
#include "xelp.h"

/* Your output function -- write one char to UART, LCD, etc.
   ths is the instance that is printing (useful with several ports). */
void uart_putc(XELP *ths, char c) { (void)ths; UART_TX = c; }

/* Your destructive backspace function - customize for your terminal */
void uart_bksp(XELP *ths) { uart_putc(ths, '\b'); uart_putc(ths, ' '); uart_putc(ths, '\b'); }

/* Commands -- any C function with this signature */
XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "Hello!\n", 0);
    return XELP_S_OK;
}

XELPRESULT cmd_led(XELP *ths, const char *args, int len) {
    XELPNUM val;
    if (XelpArgNum(args, len, 1, &val) != XELP_S_OK) {
        XelpOut(ths, "usage: led <0|1>\n", 0);
        return XELP_E_ERR;
    }
    LED_PORT = (int)val;
    return XELP_S_OK;
}

/* Command table ("help" is built in) */
static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_hello, "hello", "say hello"  },
    { &cmd_led,   "led",   "led <0|1>"  },
    XELP_FUNC_ENTRY_LAST
};

XELP cli;

void main(void) {
    XelpInit(&cli, "My Device v1.0");
    XELP_SET_FN_OUT(cli, &uart_putc);
    XELP_SET_FN_BKSP(cli, &uart_bksp);
    XELP_SET_FN_CLI(cli, commands);

    for (;;) {
        if (uart_rx_ready())
            XelpParseKey(&cli, uart_getc());
    }
}
```

At the prompt:

```
xelp> hello
Hello!
xelp> led 1
xelp>
```

Each console has its own prompt. It starts as `xelp>` (`XELP_CLI_PROMPT`)
and can be changed at any time, so each port shows which interface you are
on, or a command can switch to `xelp-admin>` after a login:

```c
XELP_SET_VAL_CLI_PROMPT(cli, "mydev>");   /* C++: cli.setPrompt("mydev>") */
```

The prompt is stored by pointer, not copied. It must be a null-terminated
string that stays valid while it is the prompt (string literal, static, or
global -- not a stack buffer that goes out of scope). See
[TIO-21](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md#the-prompt).

Coming from 0.3.x? The callbacks, number functions and C++ wrapper changed in
0.4.0. See [Migrating to 0.4.0](https://github.com/deftio/xelp/blob/v0.4.5/docs/migration-0.4.md).

## Quick Start (C++)

The C++ wrapper `XelpCLI.h` is plain C++11 with no heap and no standard
library. Start from the example for your platform in
[examples/cpp/](https://github.com/deftio/xelp/tree/v0.4.5/examples/cpp/), change the lines marked `PORT:`, and add
commands to `commands.cpp`.

`XELP_CMD` binds a named handler in a command table, and `XELP_KEY` does the
same in a key table (both since 0.4.4). On 0.4.3 and earlier, write the entry
as `{ &XelpCLI::cmd<&cmd_led>, "led", "led <n> on|off" }`, which still works.

```cpp
#include "XelpCLI.h"

static void out(XELP*, char c) { uart_write(c); }       /* PORT: your output */

static XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv) {
    XELPNUM n;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) {
        c.println("usage: led <n> on|off");
        return XELP_E_ERR;
    }
    led_set((int)n, XelpCLI::argIs(argv, argc, 2, "on"));
    return XELP_S_OK;
}

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_led, "led", "led <n> on|off")
);

XelpCLI cli;

void start()         { cli.init("My Device", &out); cli.commands(kCmds); cli.prompt(); }
void on_byte(char c) { cli.parseKey(c); }
```

On Arduino, `XelpArduino.h` binds a console to a `Stream`:

```cpp
#include <XelpArduino.h>

XelpArduino cli;
void setup() { Serial.begin(115200); cli.begin("My Device", Serial); cli.commands(kCmds); cli.prompt(); }
void loop()  { cli.poll(); }
```

See the [C++ guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/cpp-guide.md).

## Three Modes

```
   Ctrl+P            Esc             Ctrl+T
     |                |                |
     v                v                v
  CLI mode         KEY mode        THR mode
  (type a line,    (one key, one   (keys go to another
   press Enter)     command)        device, e.g. a modem)
```

Each switch key goes straight to its mode, from any mode.

- **CLI**: Line-buffered input with prompt. Type commands, press ENTER.
- **KEY**: Each keypress triggers a command immediately. For menus.
- **THR**: Typed keys are forwarded one byte at a time to another peripheral. For debugging modems, serial devices. Multi-byte keys such as arrows are decoded and not forwarded, so use your own transport route for binary data ([TIO-18](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md#modes-cli-key-and-thr)).

Mode switch keys are configurable in `xelpcfg.h`. CTRL-P always reaches CLI when it is compiled in. ESC enters KEY mode when a key table or a default key handler is set, and CTRL-T enters THR when a pass-through function is set. When the target mode is unavailable or already active, the key is handled by the current mode like any other key: for example, Ctrl+T in THR is passed through ([TIO-04](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md#modes-cli-key-and-thr)).

## Scripting

Anything typed at the CLI can be run as a script. Scripts are const strings
parsed without modification -- they can live in ROM:

```c
const char *startup_script = "hello; led 1";   /* cli functions that are available plus mode switch imperatives are allowed */
XelpParse(&cli, startup_script, XelpStrLen(startup_script));
```

Scripts support semicolons (`;`), newlines, `#` comments, quoted strings
(`"..."`), and escape characters (backtick at CLI, backslash in quotes).

## Compiled Sizes

Compiled `.text` section sizes with `-Os`, and RAM for one console
instance (`sizeof(XELP)`, default buffers). Three configurations: KEY
(single-key dispatch only), CLI (typical interactive use), FULL (all
features including history, argv, and THR). RAM here is one instance; stack
use and your own buffers are not included. xelp's source has no mutable
globals, and its static RAM (`.data` + `.bss`) measures 0 on every target
whose toolchain reports it (18 of 22), so RAM grows with the instances you
create. On SDCC's 8051 small model, parameters and locals also live in
fixed memory ([Porting: 8051](https://github.com/deftio/xelp/blob/v0.4.5/docs/porting.md#8051-sdcc)). The largest
builds are on 8-bit compilers without stack-relative addressing (8051).
`make size-report` regenerates this table and `build/sizes.json`.

<!-- Build Size Table -->
| CPU | Width | Compiler | KEY code | CLI code | FULL code | FULL vs 0.4.4 | KEY RAM | CLI RAM | FULL RAM |
|-----|------:|----------|---------:|---------:|----------:|---------:|--------:|--------:|---------:|
| AVR (ATtiny85) | 8 | avr-gcc | 1294 | 5937 | 7786 | +514 | 35 | 115 | 509 |
| AVR (ATmega328P) | 8 | avr-gcc | 1304 | 6045 | 7956 | +534 | 35 | 115 | 509 |
| Z80 | 8 | SDCC | 2198 | 10617 | 13659 | +804 | 35 | 115 | 509 |
| 6502 | 8 | cc65 | 2390 | 9880 | 13000 | +758 | 35 | 115 | 509 |
| 6800 (HC08) | 8 | SDCC | 2668 | 11830 | 15291 | +718 | 35 | 115 | 509 |
| MCS-51 (8051) | 8 | SDCC | 2857 | 13593 | 17756 | +862 | 39 | 124 | 518 |
| MSP430 | 16 | msp430-gcc | 1016 | 5157 | 6832 | +382 | 36 | 116 | 510 |
| 68HC11 | 16 | m68hc11-gcc | 2592 | 10316 | 13826 | +974 | 47 | 127 | 529 |
| ARM Thumb | 32 | arm-none-eabi-gcc | 812 | 3829 | 5054 | +476 | 64 | 160 | 564 |
| Xtensa LX7 (ESP32-S3) | 32 | xtensa-esp-elf-gcc | 850 | 3745 | 5074 | +472 | 64 | 160 | 564 |
| Xtensa LX106 (ESP8266) | 32 | xtensa-lx106-elf-gcc | 993 | 4298 | 5731 | +488 | 64 | 160 | 564 |
| RISC-V (rv32) | 32 | riscv64-unknown-elf-gcc | 1012 | 4511 | 5962 | +506 | 64 | 160 | 564 |
| m68k | 32 | m68k-linux-gnu-gcc | 1026 | 4929 | 6452 | +488 | 64 | 158 | 562 |
| ARM32 | 32 | arm-none-eabi-gcc | 1356 | 5901 | 7718 | +672 | 64 | 160 | 564 |
| x86-32 | 32 | GCC | 1537 | 7005 | 8976 | +678 | 64 | 160 | 564 |
| MIPS32 | 32 | mipsel-linux-gnu-gcc | 1632 | 7344 | 9416 | +704 | 64 | 160 | 564 |
| PowerPC | 32 | powerpc-linux-gnu-gcc | 2028 | 8840 | 11205 | +888 | 64 | 160 | 564 |
| RISC-V (rv64) | 64 | riscv64-linux-gnu-gcc | 998 | 5019 | 6686 | +494 | 104 | 224 | 632 |
| x86-64 | 64 | GCC | 1437 | 7069 | 9134 | +591 | 104 | 224 | 632 |
| x86-64 | 64 | Clang | 1496 | 7294 | 9634 | +698 | 104 | 224 | 632 |
| MIPS64 | 64 | mips64el-linux-gnuabi64-gcc | 1744 | 8304 | 10760 | +704 | 104 | 224 | 632 |
| AArch64 (ARM64) | 64 | aarch64-linux-gnu-gcc | 1768 | 7929 | 10106 | +860 | 104 | 224 | 632 |
<!-- Build Size Table -->

Every row comes from the same Docker cross-build (`tools/Dockerfile.crossbuild`);
`make size-report` regenerates it. These builds track size; xelp and its
predecessors have run on several of these platforms, but not all of them.

## Configuration

All compile-time options (buffer size, key mappings, prompt, escape
characters, register count) are controlled via `#define` flags in
`src/xelpcfg.h`. See the
[Build Profiles &amp; Configuration Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/build-profiles.md).

### Build profiles

xelp is modular -- enable only what you need. `xelpcfg.h` turns every feature on, so a profile is an `xelp_ovr.h` that `#undef`s what you leave out (see [Configuration](https://github.com/deftio/xelp/blob/v0.4.5/docs/configuration.md#config-override)). The KEY, CLI and Full profiles below are the KEY, CLI and FULL columns of the size table.

With no override you get Full, every feature on: about 4.9 KB on ARM Thumb and 564 bytes of RAM per console on a 32-bit target. When size matters, CLI is the usual trimmed build (about 3.7 KB on ARM Thumb). On 8-bit parts RAM is usually the tighter limit: a Full console on AVR needs 509 bytes, mostly history and the argv scratch buffer, and CLI needs 115.

#### KEY only (~1 KB)

Single-keypress dispatch: each key triggers a function immediately, no
ENTER needed. Ideal for debug menus and hardware test jigs.

```c
/* xelp_ovr.h, built with -DXELP_CONFIG_OVERRIDE */
#undef XELP_ENABLE_CLI      /* also turns off line editing, history and argv */
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_HELP
#undef XELP_ENABLE_NUMOUT
```

#### CLI Lean (~2.2-3.8 KB)

Append-only command line with tokenizer, scripting, and command dispatch.
No line editing, no cursor movement, no help listing. Ideal for the
most size-constrained targets that still need a CLI.

```c
/* xelp_ovr.h, built with -DXELP_CONFIG_OVERRIDE */
#undef XELP_ENABLE_LINE_EDIT   /* also turns off history */
#undef XELP_ENABLE_KEY
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_HELP
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_NUMOUT
```

#### CLI (~3.4-5.6 KB)

Line-buffered command prompt with cursor movement, line editing, multi-byte
ANSI key recognition, tokenizer, scripting, and help. This is the typical
interactive configuration.

```c
/* xelp_ovr.h, built with -DXELP_CONFIG_OVERRIDE */
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_NUMOUT
```

Optional: keep `XELP_ENABLE_HISTORY` for UP/DOWN arrow command recall
(~390-650 bytes, requires `XELP_ENABLE_LINE_EDIT`).

#### Full (~4.6-7.4 KB)

Everything: the default `xelpcfg.h` with no override. It adds history, argv
parsing, number output and THR pass-through mode, which forwards typed keys
to another peripheral such as a modem or radio module, so you can send it
raw commands (such as AT commands). THR forwards decoded keys, not a raw
byte stream: see [THR mode](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md#modes-cli-key-and-thr) (TIO-18).

`XELP_ENABLE_FULL` is a narrower shorthand: it forces CLI, KEY, THR and help
on whatever the override says, and leaves the other options as they are.

Every flag is independent -- mix and match. For the full reference see
[Build Profiles &amp; Configuration Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/build-profiles.md).

## Porting

xelp compiles on anything with a C89 compiler. To port:

1. Add `xelp.c`, `xelp.h`, `xelpcfg.h` to your build
2. Write a `void putc(XELP *ths, char c)` function for your output hardware
3. Call `XELP_SET_FN_OUT()` and `XelpParseKey()` -- that's it

No assembly. No platform `#ifdefs` (except optional SDCC `__reentrant`).
See [Porting Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/porting.md).

## Architecture Support

The following toolchains compile xelp with zero warnings. Verified via
Docker cross-compilation (`tools/Dockerfile.crossbuild`):

| Architecture | Compiler | Word Size |
| --- | --- | --- |
| x86-64 | GCC, Clang | 64-bit |
| x86-32 | GCC, Clang | 32-bit |
| ARM64 | aarch64-linux-gnu-gcc | 64-bit |
| ARM32 / Thumb | arm-none-eabi-gcc | 32-bit |
| RISC-V (rv64) | riscv64-linux-gnu-gcc | 64-bit |
| RISC-V (rv32) | riscv64-unknown-elf-gcc | 32-bit |
| Xtensa LX106 (ESP8266) | xtensa-lx106-elf-gcc | 32-bit |
| Xtensa LX7 (ESP32-S3) | xtensa-esp-elf-gcc | 32-bit |
| MSP430 | msp430-gcc | 16-bit |
| m68k (68000) | m68k-linux-gnu-gcc | 32-bit |
| AVR (ATmega, ATtiny) | avr-gcc | 8-bit |
| 8051 | SDCC | 8-bit |
| 68HC11/12 | m68hc11-gcc | 16-bit |
| PowerPC | powerpc-linux-gnu-gcc | 32-bit |

## Documentation

- [Quick start by platform](https://github.com/deftio/xelp/blob/v0.4.5/docs/quickstart.md) -- install and a first console on Arduino, PlatformIO, ESP-IDF, the Pico SDK, bare metal and Linux
- [Terminal guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md) -- what each key does: editing, history, masked input, mode switches, line endings, and transport behavior
- [Tutorial](https://github.com/deftio/xelp/blob/v0.4.5/docs/tutorial.md) -- step-by-step introduction to xelp
- [Examples](https://github.com/deftio/xelp/blob/v0.4.5/docs/examples.md) -- annotated code for various platforms
- [API Reference](https://github.com/deftio/xelp/blob/v0.4.5/docs/api-reference.md) -- all public functions, macros, types
- [Build Profiles &amp; Configuration Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/build-profiles.md) -- feature system and compile-time options
- [Configuration Quick Reference](https://github.com/deftio/xelp/blob/v0.4.5/docs/configuration.md) -- all `#define` flags at a glance
- [Porting Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/porting.md) -- bringing up xelp on a new platform
- [C++ Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/cpp-guide.md) -- the `XelpCLI` wrapper and `XelpArduino`
- [Migrating to 0.4.0](https://github.com/deftio/xelp/blob/v0.4.5/docs/migration-0.4.md) -- every API change from 0.3.x
- [Testing Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/testing.md) -- test targets and the JumpBug framework
- [Release Management](https://github.com/deftio/xelp/blob/v0.4.5/release_management.md) -- versioning, CI, release workflow
- [Tools](https://github.com/deftio/xelp/blob/v0.4.5/tools/README_TOOLS.md) -- build utilities and code generators
- [Contributing](https://github.com/deftio/xelp/blob/v0.4.5/CONTRIBUTING.md) -- how to contribute

## AI / LLM Integration

If you use AI coding agents (Claude Code, Cursor, Copilot, etc.), xelp
provides machine-readable context files for accurate code generation:

- [AGENTS.md](https://github.com/deftio/xelp/blob/v0.4.5/AGENTS.md) -- comprehensive coding reference: architecture, function signatures, parser internals, setup patterns, testing, common mistakes
- [llms.txt](https://github.com/deftio/xelp/blob/v0.4.5/llms.txt) -- project overview and full documentation index ([llmstxt.org](https://llmstxt.org) format)

## Contributing

PRs welcome. `master` is protected -- all changes go through pull requests.
CI must pass (zero warnings, all tests, coverage) before merge.
PRs which affect multi-instance support or require dynamic memory may not be accepted.

```bash
git checkout -b dev-my-feature master
# make changes...
make validate    # must pass, zero warnings
make check       # before pushing: also GitHub settings, Arduino, SDK examples, Cortex-M0 links and CodeQL
```

See [CONTRIBUTING.md](https://github.com/deftio/xelp/blob/v0.4.5/CONTRIBUTING.md) for full guidelines: coding standards,
what we welcome, branch model, and the release process.

## Building and Testing (contributors)

### Local development (fast, no Docker)

```bash
make validate       # lint + C and C++ tests + profiles + compile tests + symcheck + examples (the everyday check)
make check          # gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql (run before pushing)
make tests          # unit tests + coverage only
make tests-cpp      # C++ wrapper tests (g++ and clang++, C++11/17, freestanding)
make arduino        # Arduino examples on the pinned board matrix + arduino-lint
make sdk-examples   # ESP-IDF, Pico SDK and bare-metal C++ examples (Docker)
make codeql         # CodeQL with the CI configuration
make examples       # build all examples (no interactive launch)
make example        # build and run the posix ncurses demo (interactive)
make coverage       # tests + coverage summary
make fuzz           # fuzz testing with libFuzzer (requires clang)
make funcsizes      # per-function compiled sizes (x86-32, ARM32)
make sizes          # print compiled sizes for all feature profiles
make clean          # remove test build artifacts
make clean-all      # clean tests + all examples
```

75 test units, 2495 test cases in the default build, 100% line coverage of `xelp.c`. See the
[Testing Guide](https://github.com/deftio/xelp/blob/v0.4.5/docs/testing.md) for every test target.

Feature profile sizes: `dev/size_profiles.sh` (uses Docker for ARM Cortex-M0, falls back to host GCC).

Releases: see [Release Management](https://github.com/deftio/xelp/blob/v0.4.5/release_management.md).

## Repository Structure

```
xelp/
  src/            xelp.c, xelp.h, xelpcfg.h (the library -- add these to your project)
                  XelpCLI.h (C++ wrapper), XelpArduino.h (Arduino layer)
  tests/          unit tests (jumpbug framework), fuzz harnesses, 100% coverage
  examples/       cpp/ (C++ per platform), bare-metal, multi-instance, POSIX, scripting, Arduino, ESP32, Pico
  tools/          cross-build scripts, release script, banner generator
  docs/           API reference, configuration guide, porting guide
  pages/          GitHub Pages site
  dev/            design notes, planning docs, size profiling tools
  .github/        CI workflows (build, test, fuzz, PlatformIO)
```

## Security, conduct and privacy

- **Security** - report vulnerabilities privately; see [SECURITY.md](https://github.com/deftio/xelp/blob/v0.4.5/SECURITY.md).
- **Code of conduct** - [Contributor Covenant 2.1](https://github.com/deftio/xelp/blob/v0.4.5/CODE_OF_CONDUCT.md).
- **Privacy** - xelp collects no data and makes no network connections. It keeps only what your application gives it, in each console instance.

## History

Xelp was first built for some embedded projects in the late 90s (though under different names) and then made more uniform in the late 2000s.

## License

BSD 2-Clause. See [LICENSE.txt](https://github.com/deftio/xelp/blob/v0.4.5/LICENSE.txt).

Copyright (c) 2005-2026, M. A. Chatterjee
