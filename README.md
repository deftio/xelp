<a href="https://deftio.github.io/xelp/pages/"><img src="https://deftio.github.io/xelp/img/xelp-prompt-med.png" width="30%"></img></a>

![Version](https://img.shields.io/badge/version-0.4.2-blue.svg)
[![License](https://img.shields.io/badge/License-BSD%202--Clause-blue.svg)](https://opensource.org/licenses/BSD-2-Clause)
[![CI](https://github.com/deftio/xelp/actions/workflows/ci.yml/badge.svg)](https://github.com/deftio/xelp/actions/workflows/ci.yml)
![Coverage](https://img.shields.io/badge/coverage-100%25-brightgreen.svg)  
[![PlatformIO](https://img.shields.io/badge/PlatformIO-library-teal.svg)](https://registry.platformio.org/libraries/deftio/xelp)
[![Arduino](https://img.shields.io/badge/Arduino-library-teal.svg)](https://github.com/deftio/xelp)
[![ESP Component](https://img.shields.io/badge/ESP--IDF-component-teal.svg)](https://components.espressif.com/components/deftio/xelp)

# xelp

A tiny extensible command interpreter with scripting support for embedded systems. 
Add an interactive serial CLI, single-key menus, or scripted command sequences to any microcontroller --
from an 8-bit ATtiny85 to a 64-bit ARM Cortex-A. Pure C, no malloc, no OS,
about 5 KB fully featured on ARM Thumb and ESP32 (larger on other ISAs and on 8/16-bit).

Xelp is instance based so it's possible to run distinct copies on different ports. Each instance has one owner (a loop or task); input from an interrupt or another task is handed to the owner through a queue.

<img src="https://deftio.github.io/xelp/img/xelp-cli-demo.png" width="70%" alt="xelp CLI demo session">

## Why xelp

Many embedded projects end up with an ad-hoc `if (char == 'x')` debug
console. xelp replaces that with a proper CLI that:

- Compiles on 8-bit to 64-bit targets with any C89 or later compiler
- Fits in ~1 KB (key dispatch only) to ~5 KB (full CLI with line editing)
- Uses zero dynamic memory -- no malloc, no heap, and no library calls (`xelp.o` has no undefined symbols)
- Supports multiple independent instances -- one per UART, no globals. Every callback receives its instance, and each instance can carry a pointer to your own data (`XELP_SET_APP_PTR`), so one output function serves every port
- Multiple commands can be saved as strings (scripts) and run from C or from the CLI.
- Scripts are ROM-able const strings -- the parser never modifies its input (e.g. no strtok style processing)
- Function dispatch tables make any C/C++ function callable from the CLI. Tables can be `const` and live in flash, and have no size limit
- Built-in `help` command and live help listing (optional, compile-time removable)
- Number parsing and printing without `printf` (`XelpStrToNum`, `XelpOutNum`, decimal and hex, `long` by default)
- CLI commands can be called from C or C functions can be called from the CLI.
- A portable C++11 wrapper (`XelpCLI.h`) and an Arduino layer (`XelpArduino.h`), with copy-ready examples for POSIX, Arduino, ESP32, ESP-IDF, the Pico SDK and bare metal (still no memory allocation)

## History
Xelp was first built for some embedded projects in the late 90s (though under different names) and then made more uniform in the late 2000s.


## Build Profiles

xelp is modular -- enable only what you need. Three profiles cover most use cases.

### KEY only (~1 KB)

Single-keypress dispatch: each key triggers a function immediately, no
ENTER needed. Ideal for debug menus and hardware test jigs.

```c
#define XELP_ENABLE_KEY  1
```

### CLI Lean (~2-4 KB)

Append-only command line with tokenizer, scripting, and command dispatch.
No line editing, no cursor movement, no help listing. Ideal for the
most size-constrained targets that still need a CLI.

```c
#define XELP_ENABLE_CLI  1
```

### CLI (~3-5.5 KB)

Line-buffered command prompt with cursor movement, line editing, multi-byte
ANSI key recognition, tokenizer, scripting, and help. This is the typical
interactive configuration.

```c
#define XELP_ENABLE_CLI        1
#define XELP_ENABLE_LINE_EDIT  1
#define XELP_ENABLE_KEY        1
#define XELP_ENABLE_HELP       1
```

Optional: add `XELP_ENABLE_HISTORY` for UP/DOWN arrow command recall
(~550 bytes, requires `XELP_ENABLE_LINE_EDIT`).

### Full (~3-6 KB)

Adds THR pass-through mode (~50-125 bytes more) for forwarding all
keystrokes to another peripheral such as a modem or radio module. This enables 
the cli to flip in to a mode where one can send raw commands (such AT commands) to another device.  

```c
#define XELP_ENABLE_FULL  1
```

Every flag is independent -- mix and match. For the full reference see
[Build Profiles & Configuration Guide](docs/build-profiles.md).

## Quick Start (Pure C)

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

The prompt string is settable per instance:

```c
XELP_SET_VAL_CLI_PROMPT(cli, "mydev>");
```

The prompt is stored by pointer, not copied. It must be a null-terminated
string that remains valid for the life of the instance (string literal,
static, or global -- not a stack buffer that goes out of scope).

Prompts can be global (all instances share a prompt), or per-instance (each peripheral gets its own prompt)

Coming from 0.3.x? The callbacks, number functions and C++ wrapper changed in
0.4.0. See [Migrating to 0.4.0](docs/migration-0.4.md).

## Quick Start (C++)

The C++ wrapper `XelpCLI.h` is plain C++11 with no heap and no standard
library. Start from the example for your platform in
[examples/cpp/](examples/cpp/), change the lines marked `PORT:`, and add
commands to `commands.cpp`.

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

static const XelpCLI::Cmd kCmds[] = {
    { &XelpCLI::cmd<&cmd_led>, "led", "led <n> on|off" },
    XELP_FUNC_ENTRY_LAST
};

XelpCLI cli;

void start()         { cli.init("My Device", &out); cli.commands(kCmds); }
void on_byte(char c) { cli.parseKey(c); }
```

On Arduino, `XelpArduino.h` binds a console to a `Stream`:

```cpp
#include <XelpArduino.h>

XelpArduino cli;
void setup() { Serial.begin(115200); cli.begin("My Device", Serial); cli.commands(kCmds); }
void loop()  { cli.poll(); }
```

See the [C++ guide](docs/cpp-guide.md).

## Scripting

Anything typed at the CLI can be run as a script. Scripts are const strings
parsed without modification -- they can live in ROM:

```c
const char *startup_script = "hello; led 1";   /* cli functions that are available plus mode switch imperatives are allowed */
XelpParse(&cli, startup_script, XelpStrLen(startup_script));
```

Scripts support semicolons (`;`), newlines, `#` comments, quoted strings
(`"..."`), and escape characters (backtick at CLI, backslash in quotes).

## Three Modes

```
         CTRL-P           ESC            CTRL-T
CLI mode -------> KEY mode -----> THR mode
   ^                                |
   +--------------------------------+
              mode switch keys
```

- **CLI**: Line-buffered input with prompt. Type commands, press ENTER.
- **KEY**: Each keypress triggers a command immediately. For menus.
- **THR**: All keys pass through to another peripheral. For debugging modems, serial devices.

Mode switch keys are configurable in `xelpcfg.h`. CTRL-P always reaches CLI. ESC enters KEY mode when a key table or a default key handler is set, and CTRL-T enters THR when a pass-through function is set; otherwise, or when the mode is not compiled in, the key is ignored.

## Building and Testing

### Local development (fast, no Docker)

```bash
make validate       # lint + C and C++ tests + profiles + compile tests + symcheck + examples (the everyday check)
make check          # gh-settings + validate + arduino + sdk-examples + m0-check + codeql (run before pushing)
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

64 test units, 2428 test cases, 100% line coverage of `xelp.c`. See the
[Testing Guide](docs/testing.md) for every test target.

Feature profile sizes: `dev/size_profiles.sh` (uses Docker for ARM Cortex-M0, falls back to host GCC).

### Pre-release (validates + updates size tables)

```bash
make prerelease     # tests + examples + Docker cross-compile + update README size tables
```

Runs `make validate`, then `tools/crossbuild.sh` (Docker), then
`tools/update_sizes.sh` to patch the compiled-size tables in README.md
and pages/index.html. Does not tag, push, or publish.

### Full release

```bash
./tools/release.sh             # release the version in src/xelp.h (one prompt)
./tools/release.sh --yes       # the same, with no prompt
./tools/release.sh --validate  # local CI only (no git, no push)
```

After the version bump and the notes, the script does the rest: manifest
sync, badges, size tables (Docker cross-build), local CI, the release PR
and GitHub CI. It then asks once, and squash-merges, tags and publishes to
GitHub, PlatformIO, ESP-IDF and (from the tag) the Arduino Library Manager.
See [tools/release.md](tools/release.md).

## Compiled Sizes

Compiled `.text` section sizes with `-Os`, and RAM for one console
instance (`sizeof(XELP)`, default buffers). Three configurations: KEY
(single-key dispatch only), CLI (typical interactive use), FULL (all
features including history, argv, and THR). xelp keeps no static
variables, so RAM grows only with the instances you create. The largest
builds are on 8-bit compilers without stack-relative addressing (8051).
`make size-report` regenerates this table and `build/sizes.json`.

<!-- Build Size Table -->
| CPU | Width | Compiler | KEY code | CLI code | FULL code | FULL vs 0.4.1 | KEY RAM | CLI RAM | FULL RAM |
|-----|------:|----------|---------:|---------:|----------:|---------:|--------:|--------:|---------:|
| AVR (ATtiny85) | 8 | avr-gcc | 1002 | 5877 | 8133 | +648 | 33 | 113 | 507 |
| AVR (ATmega328P) | 8 | avr-gcc | 1004 | 6061 | 8359 | +678 | 33 | 113 | 507 |
| Z80 | 8 | SDCC | 1752 | 10036 | 13442 | +587 | 33 | 113 | 507 |
| 6502 | 8 | cc65 | 1806 | 9296 | 13295 | +651 | 33 | 113 | 507 |
| 6800 (HC08) | 8 | SDCC | 2041 | 11625 | 15713 | +871 | 33 | 113 | 507 |
| MCS-51 (8051) | 8 | SDCC | 2244 | 13159 | 17820 | +524 | 37 | 122 | 516 |
| MSP430 | 16 | msp430-gcc | 774 | 5136 | 6890 | +612 | 34 | 114 | 508 |
| 68HC11 | 16 | m68hc11-gcc | 1802 | 9238 | 13465 | +860 | 43 | 123 | 525 |
| ARM Thumb | 32 | arm-none-eabi-gcc | 524 | 3529 | 4962 | +384 | 64 | 160 | 564 |
| Xtensa LX7 (ESP32-S3) | 32 | xtensa-esp-elf-gcc | 541 | 3531 | 4926 | +364 | 64 | 160 | 564 |
| Xtensa LX106 (ESP8266) | 32 | xtensa-lx106-elf-gcc | 649 | 3988 | 5491 | +416 | 64 | 160 | 564 |
| RISC-V (rv32) | 32 | riscv64-unknown-elf-gcc | 668 | 4146 | 5772 | +442 | 64 | 160 | 564 |
| m68k | 32 | m68k-linux-gnu-gcc | 702 | 4529 | 6232 | +578 | 60 | 154 | 558 |
| ARM32 | 32 | arm-none-eabi-gcc | 924 | 5357 | 7310 | +564 | 64 | 160 | 564 |
| x86-32 | 32 | GCC | 1010 | 6466 | 8568 | +673 | 64 | 160 | 564 |
| MIPS32 | 32 | mipsel-linux-gnu-gcc | 1184 | 6736 | 8984 | +576 | 64 | 160 | 564 |
| PowerPC | 32 | powerpc-linux-gnu-gcc | 1384 | 7825 | 10354 | +608 | 64 | 160 | 564 |
| RISC-V (rv64) | 64 | riscv64-linux-gnu-gcc | 660 | 4660 | 6458 | +466 | 104 | 232 | 640 |
| x86-64 | 64 | GCC | 1024 | 6791 | 9100 | +740 | 104 | 232 | 640 |
| x86-64 | 64 | Clang | 1045 | 7031 | 9739 | +320 | 104 | 232 | 640 |
| MIPS64 | 64 | mips64el-linux-gnuabi64-gcc | 1248 | 7696 | 10472 | +688 | 104 | 232 | 640 |
| AArch64 (ARM64) | 64 | aarch64-linux-gnu-gcc | 1256 | 7185 | 9506 | +596 | 104 | 232 | 640 |
<!-- Build Size Table -->

x86-64 GCC row is measured directly; others from cross-compilation via
`tools/Dockerfile.crossbuild`.  This is for size tracking, older versions / cousins of xelp were compiled and run on several (but not all of the above platforms)

## Configuration

All compile-time options (buffer size, key mappings, prompt, escape
characters, register count) are controlled via `#define` flags in
`src/xelpcfg.h`. See the
[Build Profiles & Configuration Guide](docs/build-profiles.md).

## Porting

xelp compiles on anything with a C89 compiler. To port:

1. Add `xelp.c`, `xelp.h`, `xelpcfg.h` to your build
2. Write a `void putc(XELP *ths, char c)` function for your output hardware
3. Call `XELP_SET_FN_OUT()` and `XelpParseKey()` -- that's it

No assembly. No platform `#ifdefs` (except optional SDCC `__reentrant`).
See [Porting Guide](docs/porting.md).

## Architecture Support

The following toolchains compile xelp with zero warnings. Verified via
Docker cross-compilation (`tools/Dockerfile.crossbuild`):

| Architecture | Compiler | Word Size |
|-------------|----------|-----------|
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
| 8051 | SDCC | 8-bit (compiles, not in size table) |
| 68HC11/12 | m68hc11-gcc | 16-bit |
| PowerPC | powerpc-linux-gnu-gcc | 32-bit |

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

## Contributing

PRs welcome. `master` is protected -- all changes go through pull requests.
CI must pass (zero warnings, all tests, coverage) before merge.  Please note that 
PRs which affect multi-instance support or require dynamic memory may not be accepted.

```bash
git checkout -b dev-my-feature master
# make changes...
make validate    # must pass, zero warnings
make check       # before pushing: also GitHub settings, Arduino, SDK examples, Cortex-M0 links and CodeQL
```

See [CONTRIBUTING.md](CONTRIBUTING.md) for full guidelines: coding standards,
what we welcome, branch model, and the release process.

## Documentation

- [Terminal guide](docs/terminal.md) -- user-visible editing, mode switches, and transport behavior
- [Tutorial](docs/tutorial.md) -- step-by-step introduction to xelp
- [Examples](docs/examples.md) -- annotated code for various platforms
- [API Reference](docs/api-reference.md) -- all public functions, macros, types
- [Build Profiles & Configuration Guide](docs/build-profiles.md) -- feature system and compile-time options
- [Configuration Quick Reference](docs/configuration.md) -- all `#define` flags at a glance
- [Porting Guide](docs/porting.md) -- bringing up xelp on a new platform
- [C++ Guide](docs/cpp-guide.md) -- the `XelpCLI` wrapper and `XelpArduino`
- [Migrating to 0.4.0](docs/migration-0.4.md) -- every API change from 0.3.x
- [Testing Guide](docs/testing.md) -- test targets and the JumpBug framework
- [Release Management](release_management.md) -- versioning, CI, release workflow
- [Tools](tools/README_TOOLS.md) -- build utilities and code generators
- [Contributing](CONTRIBUTING.md) -- how to contribute

## AI / LLM Integration

If you use AI coding agents (Claude Code, Cursor, Copilot, etc.), xelp
provides machine-readable context files for accurate code generation:

- [AGENTS.md](AGENTS.md) -- comprehensive coding reference: architecture, function signatures, parser internals, setup patterns, testing, common mistakes
- [llms.txt](llms.txt) -- project overview and full documentation index ([llmstxt.org](https://llmstxt.org) format)

## License

BSD 2-Clause. See [LICENSE.txt](LICENSE.txt).

Copyright (c) 2011-2026, M. A. Chatterjee
