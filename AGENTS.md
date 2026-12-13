# AGENTS.md -- AI Coding Agent Reference for xelp

This file provides the essential context an AI coding agent needs to
generate correct xelp code, write tests, port to new platforms, and
understand the internal architecture. Read this instead of the full
source when integrating xelp into a project.

For the llmstxt.org-format project index, see [llms.txt](llms.txt).
For code written against 0.3.x, see
[docs/migration-0.4.md](docs/migration-0.4.md).
For interactive input and output behavior, see the [terminal contract](docs/terminal.md).
For install and a first console on each platform, see [docs/quickstart.md](docs/quickstart.md).

## What xelp is

A command line interpreter, script engine, and single-key menu system
for embedded systems. Pure C, zero dynamic memory, no OS, no stdlib.
Three files: `xelp.c`, `xelp.h`, `xelpcfg.h`. Compiles on 8-bit
through 64-bit targets with any C89+ compiler. An optional C++ wrapper
(`XelpCLI.h`) and Arduino layer (`XelpArduino.h`) sit on top.
Version 0.4.5.

This file is meant to be enough to use xelp correctly without reading
`src/`. The behavior described here and in the linked guides is
specified and tested; if the code and this file disagree, that is a bug.

## At a glance

What a console built with xelp does, before any detail:

- **Three modes on one console** - CLI: type a line, press Enter, the
  command runs (prompt, editing, history, help). KEY: each keypress runs
  a function at once, for menus and jog controls. THR: keys pass through
  to another device, for example AT commands to a modem or radio. ESC,
  Ctrl+P and Ctrl+T switch modes, and any mode can be compiled out.
- **Line editing** - typing inserts at the cursor; Left, Right, Home,
  End, Delete, Backspace and Ctrl+U are decoded from the ANSI/VT100
  sequences any terminal sends (PuTTY, screen, minicom, a BLE terminal
  app). Without line editing,
  input is append-only with Backspace and Ctrl+U.
- **History** - Up and Down recall recent lines (4 by default); Down
  past the newest brings back the line you were typing. Masked lines
  are never saved.
- **Help** - `help` lists every command with the description from its
  table entry, aligned in columns. No table entry needed.
- **Scripts** - `XelpParse` runs a const string of commands separated by
  `;` or newlines, with `#` comments and quoted arguments. The same
  table serves typed commands and scripts.
- **Arguments and numbers** - read the raw line, iterate tokens, or get
  argc/argv; numbers parse as decimal or hex with overflow detection.
- **Sessions** - `XelpRestart` starts a fresh session for a new user
  (line, history, mask, mode) and keeps the setup; `XelpPrompt` prints
  the first prompt.
- **Prompts** - each console has its own prompt (`xelp>` by default),
  changeable at any time: `ser1>` and `ble>` on two ports, or
  `xelp-admin>` after a login.
- **Passwords** - an echo mask shows `*` (or any character) and keeps
  the line out of history.
- **Several consoles at once** - each instance has its own line,
  history, mode and output; for example USB serial and BLE side by side
  on one ESP32, sharing one command table and one output function.
- **Any byte stream** - xelp takes bytes in and gives characters out,
  so the transport is yours: UART, USB CDC, BLE (the ESP32 examples use
  the Nordic UART Service and include a Web Bluetooth terminal), or a
  TCP socket over WiFi the same way (no socket example ships).
- **Platforms with examples** - Arduino (AVR, ESP32, RP2040), ESP-IDF,
  Raspberry Pi Pico SDK, bare-metal C and C++, and Linux/macOS, in C and
  C++. `examples/cpp/esp32-arduino-ble` runs USB serial and BLE consoles
  together; `examples/esp32c6-wifi` adds WiFi commands.

## Why use xelp

xelp turns firmware functions into commands a person or a script can
call over any byte stream: UART, USB CDC, BLE, a socket. Reach for it
when:

- **There is no OS or heap** - it allocates nothing, links no libc
  (`xelp.o` has zero undefined symbols), and keeps all state in one
  `XELP` struct you own.
- **The part is small** - from about 0.8 KB (KEY menus only) to about
  4.9 KB of code with everything on (ARM Thumb), and 64 to 564 bytes of
  RAM per console. Features compile out one by one.
- **The same commands serve people and scripts** - a command table entry
  is callable interactively, from a const ROM script (`XelpParse`), and
  from the C++ wrapper. Scripts are never modified, so they can live in
  flash.
- **There are several ports** - each console is an independent
  instance; one output function and one const table serve them all,
  with the port found through the application pointer.
- **Terminal behavior has to be predictable** - Enter, Backspace,
  arrows, history, masking and line endings follow a written contract
  (below), so a console behaves the same on a serial terminal, a BLE app
  and a test harness.

It is not a shell or a language. There are no variables, pipes or
control flow (XelpScript, planned separately, is for that), no globbing,
and no dynamic command registration beyond swapping table pointers. If
the target runs Linux with a real shell, use the shell.

## What you can rely on

### The terminal contract

Interactive behavior is specified as 21 rules in
[docs/terminal.md](docs/terminal.md). Each rule has labelled tests, and
`make io-contract` fails unless every rule has a passing assertion in
every build it applies to (C, each feature profile, and C++ on every
compiler and standard tested).

| Rule | Behavior |
|------|----------|
| TIO-01 | The CLI line stores printable ASCII only; Tab, unbound controls and high bytes change nothing |
| TIO-02 | Arrow, Home, End, Insert, Delete, PgUp and PgDn are decoded from their CSI and SS3 sequences, even when split across packets |
| TIO-03 | CR, LF and CR LF are each one Enter; LF CR is two |
| TIO-04 | ESC, Ctrl+P and Ctrl+T switch to KEY, CLI and THR when the target mode is available; otherwise the current mode handles the key |
| TIO-05 | KEY mode runs the first table entry for a decoded key, or the default handler; no echo, no line |
| TIO-06 | Feed bytes in order, one call each; `r0` carries the dispatch result; `XelpDiscardInput` recovers from lost bytes |
| TIO-07 | Each editing key does the same thing on every transport |
| TIO-08 | Normal, mask, echo-off and mute each send a defined set of bytes |
| TIO-09 | BS and DEL erase backward; nothing happens at the start of the line |
| TIO-10 | History saves intact, unmasked lines that differ from the newest entry; the first Up keeps your draft |
| TIO-11 | A masked line is never shown in clear, never recalled and never saved to history |
| TIO-12 | Enter prints LF, runs the line, then prints the prompt if CLI is still active |
| TIO-13 | Ordinary output obeys mute; the error channel does not |
| TIO-14 | xelp writes bare LF; add CR at one output filter if the terminal needs CR LF |
| TIO-15 | One owner per instance; several instances are independent |
| TIO-16 | Ctrl+U clears the pending line without running anything |
| TIO-17 | Every combination of modes builds and behaves as documented |
| TIO-18 | THR forwards decoded single-byte keys unchanged; multi-byte keys are not forwarded |
| TIO-19 | A line longer than `XELP_CMDBUFSZ - 1` is discarded at Enter with `XELP_E_CMDBUFFULL`, never run truncated |
| TIO-20 | Help descriptions line up past the longest name, capped at `XELP_HELP_PAD` |
| TIO-21 | Each instance prints its own prompt, `XELP_CLI_PROMPT` until set; a setter that cannot work does not compile |

### How it is tested

Every release passes all of these, locally and in CI:

- **Unit tests** - about 2,500 cases (JumpBug, C89) with 100% line
  coverage of `xelp.c`, run in 17 feature profiles and every mode
  combination, with signed and unsigned `char`.
- **Sanitizers** - the C and C++ suites and every profile under ASan and
  UBSan, any report fatal.
- **Fuzzing** - libFuzzer on `XelpParse`, `XelpParseKey` and
  `XelpBuf2Argv` on every pull request, with a longer campaign by hand.
- **No hidden dependencies** - `xelp.o` is checked for zero undefined
  symbols in every profile at `-O0` to `-O3` with GCC and Clang, and on
  Cortex-M0, RV32, Xtensa LX7 and MSP430. Cortex-M0 C and C++ programs
  link with `-nostdlib` and no libgcc.
- **C++** - the wrapper with g++ and clang++, C++11 and C++17,
  freestanding, against an Arduino stub, and linked against nothing but
  xelp's C API.
- **Builds** - 22 cross-compiled targets from 8-bit to 64-bit, 11
  Arduino sketches on four cores, and ESP-IDF, Pico SDK and bare-metal
  examples. The C++ platform examples share byte-identical command files
  and must produce the same transcript.
- **Hardware** - `make hw-esp32s3` flashes an ESP32-S3 and runs 24 USB
  serial and 15 BLE checks, labelled with the rules they cover.
- **Static analysis** - cppcheck, ShellCheck, actionlint and CodeQL with
  zero findings.

### The smallest complete programs

C, on any byte stream:

```c
#include "xelp.h"

static void out(XELP *ths, char c) { (void)ths; uart_write(c); }

static XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "hello\n", 0);
    return XELP_S_OK;
}

static const XELPCLIFuncMapEntry cmds[] = {
    { &cmd_hello, "hello", "say hello" },
    XELP_FUNC_ENTRY_LAST
};

static XELP cli;

void console_init(void) {
    XelpInit(&cli, "my device");   /* XELP_E_LAYOUT if built with other settings than xelp.c */
    XELP_SET_FN_OUT(cli, &out);
    XELP_SET_FN_CLI(cli, cmds);
    XelpPrompt(&cli);              /* first prompt */
}

void console_byte(char c) { XelpParseKey(&cli, c); }  /* from the owner loop */
```

C++ (`XelpCLI.h`), with argc/argv handlers:

```cpp
#include "XelpCLI.h"

static void out(XELP*, char c) { uart_write(c); }

static XELPRESULT cmd_add(XelpCLI& c, int argc, const char** argv) {
    XELPNUM a, b;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &a) != XELP_S_OK
                  || XelpCLI::argNum(argv, argc, 2, &b) != XELP_S_OK) {
        c.println("usage: add <a> <b>");
        return XELP_E_ERR;
    }
    c.println(a + b);
    return XELP_S_OK;
}

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_add, "add", "add <a> <b>")
);

static XelpCLI cli;

void console_init() { cli.init("my device", &out); cli.commands(kCmds); cli.prompt(); }
void console_byte(char c) { cli.parseKey(c); }
```

On Arduino, `XelpArduino` binds a `Stream`: `begin("my device", Serial)`
in `setup()` and `poll()` in `loop()` (see [Arduino layer](#arduino-layer-xelparduinoh)).
Its output ends lines in CR LF by default.
For a first console on a specific platform, start from
[docs/quickstart.md](docs/quickstart.md) or `examples/cpp/<platform>/`.

### Defaults and size

With no configuration every feature is on (the Full profile). Trim with
build flags (`-DXELP_ENABLE_THR=0`) or an `xelp_ovr.h` and
`-DXELP_CONFIG_OVERRIDE`; see [docs/build-profiles.md](docs/build-profiles.md).
Build `xelp.c` and every file that declares a console with the same
settings: `XelpInit` checks and returns `XELP_E_LAYOUT` otherwise. The usual trimmed
build drops history, argv, number output and THR (about 3.7 KB on ARM
Thumb). Link with `-ffunction-sections -fdata-sections` and
`--gc-sections` so functions the application never calls are dropped.
On 8-bit parts RAM is usually the tighter limit: history and the argv
scratch buffer are most of a Full console's RAM.

## Critical constraints

These rules apply to all xelp-related code, and most of them are
checked by the build.

- **No malloc, no heap.** Never suggest `malloc`, `calloc`, `strdup`,
  `asprintf`, or any dynamic allocation in xelp-related code.
- **No libc at all in the core.** `xelp.o` has zero undefined symbols
  (`make symcheck` fails otherwise), so not even an implicit `memcpy`
  or `memset` from a struct copy. xelp provides its own string and
  number helpers: `XelpStrLen`, `XelpStrEq`, `XelpStrEq2`,
  `XelpStrToNum`, `XelpStrToUNum`, `XelpBufCmp`, `XelpOutNum`,
  `XelpOutUNum`. Do not use `strlen`, `strcmp`, `atoi`, `strtol`, or
  `sprintf` unless the user's platform already links them.
- **No printf.** xelp outputs one character at a time through a
  user-supplied `void out(XELP *ths, char c)` function. Use `XelpOut()`
  to print strings, `XelpPutc()` for single characters, and
  `XelpOutNum()` / `XelpOutUNum()` for integers.
- **Strings stored by pointer.** Prompt strings and about messages
  passed to `XELP_SET_VAL_CLI_PROMPT()` and `XELP_SET_ABOUT()` are
  stored by pointer, not copied. They must be null-terminated and must
  remain valid for the life of the instance (string literals, static
  buffers, or globals -- never stack-local buffers that go out of scope).
  The same holds for command tables and the application pointer.
- **C89/C90 compatibility.** No `//` comments in `src/` files. No
  mixed declarations and code. No VLAs. No GCC extensions.
- **No globals.** All state goes through the `XELP *ths` instance
  pointer. Multiple instances must run independently.
- **One owner per instance.** One task or loop makes every call on an
  instance. Input from an interrupt or another task is handed to the
  owner through a queue. xelp has no locks and never blocks.
- **Same settings on both sides.** The feature switches and sizes change
  the layout of `XELP`, so `xelp.c` and the code that declares instances
  must be built with the same ones. `XelpInit` compares a layout
  signature from each side; on a mismatch it returns `XELP_E_LAYOUT` and
  every later call on that instance does nothing. On Arduino, never
  `#define` xelp options in the sketch (the library does not see them);
  use build flags ([docs/quickstart.md](docs/quickstart.md#changing-a-setting)).

---

## Architecture overview

```
                          xelp architecture
                          =================

  Hardware byte stream (UART RX, BLE, USB CDC, etc.)
        |
        v
  XelpParseKey(ths, char)        <-- interactive: one byte at a time
        |
        +-- _xelpKeyAccum()      <-- assembles multi-byte ANSI sequences
        |       (ESC [ A -> XELP_KEYCODE_UP, etc.)
        |
        +-- mode switch check    <-- ESC/CTRL-P/CTRL-T
        |
        +-- dispatch by mode:
            |
            +-- KEY mode: XelpExecKC() -> key table lookup -> handler(ths, keycode)
            |
            +-- THR mode: mpfPassThru(ths, char)
            |
            +-- CLI mode: line buffer -> on ENTER:
                    |
                    +-- _xelpHistSave()     (optional, if XELP_ENABLE_HISTORY)
                    |
                    +-- XelpParseXB()       <-- tokenize + dispatch
                            |
                            +-- XelpTokLineXB()  <-- PSM state machine tokenizer
                            |
                            +-- command table linear search
                            |
                            +-- built-in help (if no entry matched)
                            |
                            +-- default handler (if still no match)

  XelpParse(ths, buf, len)       <-- scripting: parse entire buffer at once
        |
        +-- wraps XelpParseXB()  <-- same tokenizer + dispatch pipeline
```

## Three modes

Each instance is in one of three entry modes at a time.

| Mode | Constant | Description | Compile flag |
|------|----------|-------------|-------------|
| CLI | `XELP_MODE_CLI` (0x00) | Line-buffered input with prompt. Type commands, press ENTER. | `XELP_ENABLE_CLI` |
| KEY | `XELP_MODE_KEY` (0x01) | Each keypress triggers a command immediately. For menus. | `XELP_ENABLE_KEY` |
| THR | `XELP_MODE_THR` (0x02) | Decoded single-byte keys are forwarded to another peripheral; multi-byte keys are not (TIO-18). | `XELP_ENABLE_THR` |

Default mode switch keys: **ESC** -> KEY, **CTRL-P** -> CLI,
**CTRL-T** -> THR. Configurable in `xelpcfg.h`. CTRL-P always reaches
CLI when it is compiled in, even with no command table (built-in help
and the default handler still run), so KEY mode is never a trap. The
KEY key needs a key table or a default key handler, and the THR key a
pass-through function. When the target mode is unavailable or already
active, the current mode handles the key like any other (TIO-04).

A typed line longer than the buffer (`XELP_CMDBUFSZ - 1` characters) is discarded at ENTER, never run as its truncated prefix: R0 is set to `XELP_E_CMDBUFFULL` and the line is not saved to history.

---

## Function signatures (v0.4.0)

Every command handler and every platform callback receives the
instance that called it as its first argument.

### CLI command functions

```c
XELPRESULT my_command(XELP *ths, const char *args, int len) {
    /* ths  -- the invoking xelp instance (use for XelpOut, registers, etc.)
       args -- raw argument string including command name (not null-terminated, use len)
       len  -- length of args in bytes */
    XelpOut(ths, "Hello\n", 0);
    return XELP_S_OK;
}
```

### KEY command functions

```c
XELPRESULT my_key_handler(XELP *ths, XELPKEYCODE key) {
    /* ths -- the invoking xelp instance
       key -- XELPKEYCODE (unsigned long): single-char key or packed
              multi-byte ANSI sequence (e.g. XELP_KEYCODE_UP) */
    (void)key;
    XelpOut(ths, "Key pressed\n", 0);
    return XELP_S_OK;
}
```

Multi-byte key constants: `XELP_KEYCODE_UP`, `XELP_KEYCODE_DOWN`,
`XELP_KEYCODE_LEFT`, `XELP_KEYCODE_RIGHT`, `XELP_KEYCODE_HOME`,
`XELP_KEYCODE_END`, `XELP_KEYCODE_INS`, `XELP_KEYCODE_KDEL`,
`XELP_KEYCODE_PGUP`, `XELP_KEYCODE_PGDN`.
Single-char keys are their natural value (`'?'` == 0x3F).
`XELP_KC_IS_MULTI(k)` returns true if the keycode is multi-byte (>= 0x100).

### Platform callbacks

These are the hardware abstraction. Each has a typedef in `xelp.h`.

| Typedef | Signature | Set with |
|---------|-----------|----------|
| `XelpOutFn` | `void out(XELP *ths, char c)` | `XELP_SET_FN_OUT`, `XELP_SET_FN_ERR` |
| `XelpBkspFn` | `void bksp(XELP *ths)` | `XELP_SET_FN_BKSP` |
| `XelpThruFn` | `void thr(XELP *ths, char c)` | `XELP_SET_FN_THR` |
| `XelpModeFn` | `void mode(XELP *ths, int mode)` | `XELP_SET_FN_EMCHG` |

Because the callback receives the instance, one function can serve any
number of consoles: it looks up its port with `XELP_GET_APP_PTR(*ths)`.

### Command tables

Tables can be `const` (and stay in flash). One table can be shared by
any number of instances.

```c
static const XELPCLIFuncMapEntry cli_commands[] = {
    { &my_command,  "mycmd",  "description for help" },
    { &other_cmd,   "other",  "another command"      },
    XELP_FUNC_ENTRY_LAST   /* required terminator */
};

static const XELPKeyFuncMapEntry key_commands[] = {
    { &my_key_handler, '?',              "show help"  },
    { &toggle_led,     'l',              "toggle LED" },
    { &on_arrow_up,    XELP_KEYCODE_UP,  "scroll up"  },
    XELP_FUNC_ENTRY_LAST
};
```

The rule for every table walk (dispatch, help, everything): it stops at
the first entry whose function pointer is 0. A CLI entry also needs a
name; an entry with a function and a null name is skipped. Tables have
no size limit in the library.

`help` is built in (when `XELP_ENABLE_HELP` is on). Do not add a table
entry that only calls `XelpHelp`. A table entry named `help` always
wins over the built-in.

**Note:** v0.2.x used different signatures without the `XELP *ths`
parameter, and 0.3.x platform callbacks had no `XELP *` argument. All
current code must use the 0.4.0 signatures shown above.

### Why tables end with XELP_FUNC_ENTRY_LAST

A terminated table carries its own end, so it works through any
pointer: passed to a function, kept in an array of command sets, or
swapped at run time with `XELP_SET_FN_CLI(x, other)`. A count would
have to travel with every pointer, and `sizeof` only works where the
array itself is visible. The instance stores one pointer per table and
no size, the table can be `const` and live in flash, and the same table
serves C and the C++ wrapper. Forgetting the terminator walks off the
end of the array.

### Default handlers

A default handler is called only when no name matched (and, for CLI,
the built-in help did not match either). It is optional. A matched
handler that returns `XELP_E_CMDNOTFOUND` does not fall through to it.

```c
XELPRESULT default_cli(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "Unknown command\n", 0);
    return XELP_E_CMDNOTFOUND;
}

XELPRESULT default_key(XELP *ths, XELPKEYCODE key) {
    (void)ths; (void)key;
    return XELP_S_NOTFOUND;
}

XELP_SET_FN_DEF_CLI(cli, &default_cli);
XELP_SET_FN_DEF_KEY(cli, &default_key);
```

With no default handler, an unknown command leaves
`XELP_E_CMDNOTFOUND` in `R0`.

---

## Setup pattern

Every xelp integration follows this pattern:

```c
#include "xelp.h"

void uart_putc(XELP *ths, char c) { (void)ths; /* write one char to your hardware */ }
void uart_bksp(XELP *ths)         { uart_putc(ths, '\b'); uart_putc(ths, ' '); uart_putc(ths, '\b'); }

XELP cli;

void init(void) {
    XelpInit(&cli, "My Device v1.0");     /* 1. init instance (clears callbacks and app ptr) */
    XELP_SET_FN_OUT(cli, &uart_putc);     /* 2. set output function     */
    XELP_SET_FN_BKSP(cli, &uart_bksp);    /* 3. set backspace handler   */
    XELP_SET_FN_CLI(cli, cli_commands);   /* 4. register command table  */
    XELP_SET_FN_KEY(cli, key_commands);   /* 5. register key table      */
    XELP_SET_APP_PTR(cli, &my_port);      /* 6. optional: per-console context, after XelpInit */
}

void loop(void) {
    if (char_available())
        XelpParseKey(&cli, read_char());  /* 7. feed chars one at a time */
}
```

### All setup macros

The `XELP_SET_FN_*` callback setters check the callback's argument list
at compile time, so a 0.3.x callback (without `XELP *`) is a hard
compile error. Because of that check, they cannot take `0`; use the
`XELP_CLR_FN_*` macros to unbind a callback at run time.

| Macro | Purpose |
|-------|---------|
| `XELP_SET_FN_OUT(ths, fn)` | Set output function: `void fn(XELP*, char)` **(required)** |
| `XELP_SET_FN_ERR(ths, fn)` | Set error output function: `void fn(XELP*, char)` (optional) |
| `XELP_SET_FN_BKSP(ths, fn)` | Set backspace handler: `void fn(XELP*)` |
| `XELP_SET_FN_THR(ths, fn)` | Set pass-through function: `void fn(XELP*, char)` |
| `XELP_SET_FN_EMCHG(ths, fn)` | Set mode-change callback: `void fn(XELP*, int)` |
| `XELP_CLR_FN_OUT(ths)` and `_ERR`, `_BKSP`, `_THR`, `_EMCHG` | Unbind a callback |
| `XELP_SET_FN_CLI(ths, tbl)` | Set CLI command table (const or not) |
| `XELP_SET_FN_KEY(ths, tbl)` | Set KEY command table (const or not) |
| `XELP_SET_FN_DEF_CLI(ths, fn)` | Set default CLI handler |
| `XELP_SET_FN_DEF_KEY(ths, fn)` | Set default KEY handler |
| `XELP_SET_APP_PTR(ths, ptr)` | Attach application context (set 0 to clear) |
| `XELP_GET_APP_PTR(ths)` | Read application context (`void*`) |
| `XELP_SET_VAL_CLI_PROMPT(ths, str)` | Set this instance's prompt, any time (stored by pointer; 0 or `""` = none) |
| `XELP_SET_ABOUT(ths, str)` | Set about/help message (stored by pointer) |

---

## Application context (mpAppPtr)

Each instance carries `mpAppPtr`, a `void*` that belongs to the
application: a port descriptor, a session, roles or permissions. It is
how one set of callbacks and one command table serve several ports.

- **Null by default** - `XelpInit()` sets it to 0, so attach it after
  `XelpInit()`.
- **Borrowed** - xelp stores and returns it, and never dereferences,
  allocates, frees or type-checks it. The object must outlive every
  callback that can use it (make it static or global).
- **Copied shallow** - `XelpCopy()` copies the pointer value, so a copy
  shares the same object until you set a new one.
- **Data only** - use a data pointer here; function pointers belong in
  the callback fields.

```c
typedef struct { int uart; const char *name; } Port;
static Port gPorts[2] = { { 0, "debug" }, { 1, "service" } };   /* long-lived */

static void port_putc(XELP *ths, char c) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

static XELPRESULT cmd_whoami(XELP *ths, const char *args, int len) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    (void)args; (void)len;
    XelpOut(ths, p ? p->name : "?", 0);
    XelpOut(ths, "\n", 0);
    return XELP_S_OK;
}

for (i = 0; i < 2; i++) {
    XelpInit(&cli[i], "console");
    XELP_SET_FN_OUT(cli[i], &port_putc);       /* same function for every console */
    XELP_SET_FN_CLI(cli[i], commands);         /* same table */
    XELP_SET_APP_PTR(cli[i], &gPorts[i]);      /* after XelpInit */
}
```

See `examples/multi-instance/multi-instance-example.c`.

---

## Parsing arguments inside commands

xelp offers four ways to read arguments. All of them parse numbers as
`XELPNUM` (default `long`) with the same rules as `XelpStrToNum`.

### XelpArgs -- sequential iterator (preferred)

For sequential left-to-right argument parsing, use `XelpArgs`.
O(1) per token. Preferred over `XelpTokN`.

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    XelpArgs a;
    XelpBuf key;
    XELPNUM value;
    XelpArgsInit(&a, args, len);
    XelpNextTok(&a, 0);              /* skip command name ("set") */
    XelpNextTok(&a, &key);           /* key: use key.s .. key.p */
    if (XelpNextNum(&a, &value) != XELP_S_OK) return XELP_E_ERR;
    /* ... use key and value ... */
    return XELP_S_OK;
}
```

| Function | Purpose |
|----------|---------|
| `XelpArgsInit(a, args, len)` | Initialize iterator from `const char *args` |
| `XelpNextTok(a, &tok)` | Get next token as `XelpBuf` (pass `NULL` or `0` to skip) |
| `XelpNextNum(a, &val)` | Get next token and parse as `XELPNUM` |
| `XelpArgCount(a, &n)` | Count total tokens (does not consume; preserves position) |

Tokens are NOT null-terminated. Use `tok.s`..`tok.p` span or
`XELP_XB_LEN(tok)` for length.

### Direct argument access (XelpArgNum / XelpArgStr)

For one-shot access to a specific argument by index (O(N) per call):

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    const char *key;
    int klen;
    XELPNUM value;
    XelpArgStr(args, len, 1, &key, &klen);  /* arg 1 = key name */
    if (XelpArgNum(args, len, 2, &value) != XELP_S_OK)   /* arg 2 = number */
        return XELP_E_ERR;
    return XELP_S_OK;
}
```

| Function | Purpose |
|----------|---------|
| `XelpArgNum(args, len, n, &val)` | Get arg N as `XELPNUM` |
| `XelpArgStr(args, len, n, &s, &slen)` | Get arg N as string span (pointer + length) |

Arg 0 is the command name (per argc/argv convention).

### XelpBuf2Argv -- opt-in argc/argv tokenizer

Tokenizes args into a standard argc/argv array, using the instance's
own scratch buffer `ths->mArgvBuf` (`XELP_ARGVBUFSZ` bytes, separate
from the CLI line buffer). Strips quotes, processes escape sequences,
null-terminates each token. The input line is not modified.

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    const char *argv[XELP_ARGV_MAX];
    int argc;
    XELPNUM v;
    if (XelpBuf2Argv(ths, args, len, &argc, argv, XELP_ARGV_MAX) != XELP_S_OK)
        return XELP_E_ERR;
    /* argv[0] = "set", argv[1] = key, argv[2] = value, etc. */
    if (XelpArgvNum(argv, argc, 2, &v) != XELP_S_OK)
        return XELP_E_ERR;
    return XELP_S_OK;
}
```

| Function | Purpose |
|----------|---------|
| `XelpBuf2Argv(ths, args, len, &argc, argv, maxargs)` | Tokenize into argc/argv (uses `mArgvBuf` as scratch) |
| `XelpArgvNum(argv, argc, n, &val)` | Get argv[n] as `XELPNUM` |
| `XelpArgvStr(argv, argc, n, &s, &slen)` | Get argv[n] as string pointer + length |
| `XELP_PARSE_ARGV(ths, args, len)` | Macro (C99+/C++): declares `argc`/`argv` and returns `XELP_E_ERR` on failure |

`XELP_ARGV_MAX` (default 8) is a convenience constant for sizing the
argv array. Tokens are null-terminated (unlike XelpArgs/XelpTokN) and
valid only during the handler call. Returns `XELP_E_ERR` if the input
exceeds `XELP_ARGVBUFSZ` or there are too many args.

### Random-access alternative (XelpTokN)

For random-access by index, use `XelpTokN`. Note the `(char*)` cast
required because `XELP_XB_INIT` takes `char*`:

```c
XELPRESULT cmd_get(XELP *ths, const char *args, int len) {
    XelpBuf b, tok;
    XELP_XB_INIT(b, (char*)args, len);
    XelpTokN(&b, 1, &tok);
    /* tok.s .. tok.p is the token */
    return XELP_S_OK;
}
```

---

## Numbers

Number parsing and output use `XELPNUM` / `XELPUNUM` (default `long` /
`unsigned long`, at least 32 bits even where `int` is 16). They never
use division or libc.

### Parsing

`XelpStrToNum(span, len, &v)` and `XelpStrToUNum(span, len, &v)` parse
a bounded, read-only span:

- Decimal: `123`, `-45`, `+67` (unsigned rejects `-`)
- Hex prefix: `0xFF`, `0X1A`, `-0x10`
- Hex suffix: `FFh`, `1Ah`
- Leading and trailing spaces and tabs are trimmed; the rest must be the numeral.

They return `XELP_S_OK`, `XELP_E_OVERFLOW` for a valid numeral outside
the type's range, or `XELP_E_ERR` for anything malformed. On failure
the destination is unchanged. Test `!= XELP_S_OK` for "any failure".

### Output

`XelpOutNum(ths, v, fmt)` and `XelpOutUNum(ths, v, fmt)` print through
the instance's output path, so mute applies. `fmt` is flags ORed with a
minimum field width (0..31). Requires `XELP_ENABLE_NUMOUT` (on by
default).

| Flag | Effect |
|------|--------|
| `XELP_NUM_DEC` | Decimal (default, 0) |
| `XELP_NUM_HEX` | Hexadecimal, lowercase digits |
| `XELP_NUM_PFX` | `0x` prefix (hex output then parses back) |
| `XELP_NUM_ZPAD` | Pad with `0` between sign/prefix and digits |

```c
XelpOutNum (ths, -12, 0);                                               /* "-12"        */
XelpOutUNum(ths, 0x2000fff0UL, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 10); /* "0x2000fff0" */
```

---

## Running scripts

Scripts are const strings parsed without modification (ROM-safe):

```c
const char *script = "hello; set mode 1; echo done";
XelpParse(&cli, script, XelpStrLen(script));
```

Separators: `;` and `\n`. Comments: `#` to end of line.
Quoted strings: `"hello world"` is a single token.
Escape chars: backtick (`` ` ``) at CLI, backslash (`\`) inside quotes.

Multi-line scripts:

```c
const char *script =
    "# startup configuration\n"
    "set mode 1\n"
    "set gain 50\n"
    "echo config complete\n";
XelpParse(&cli, script, XelpStrLen(script));
```

`XelpParse` returns the parser's own status. Each command's result is
in `R0` after it runs.

---

## Output from commands

Always use `XelpOut(ths, ...)` -- never hardcode a global instance:

```c
/* CORRECT: works with any instance */
XelpOut(ths, "Status: OK\n", 0);

/* WRONG: breaks multi-instance */
XelpOut(&my_global_cli, "Status: OK\n", 0);
```

`XelpOut(ths, msg, maxlen)`: if `maxlen > 0`, prints at most that many
characters. If `maxlen <= 0`, prints until null terminator.

`XelpPutc(ths, c)`: single-character output through the instance's output
function. Respects `mOutEnable`. Use instead of `XelpOut` for single chars.

`XelpErr(ths, msg, maxlen)`: same rules, but writes to the error
callback (`XELP_SET_FN_ERR`), which ignores mute. With no error
callback, `XELP_ERR_FALLBACK` decides: 0 (default) drops the text, 1
sends it through the normal output path. The core never calls
`XelpErr` itself; it reports through `R0`.

---

## Multiple instances

xelp uses no global state. Each instance is independent: its own line
buffer, history, mode, registers and context. One output function and
one table can serve all of them.

```c
XELP cli_serial;
XELP cli_ble;

XelpInit(&cli_serial, "Serial Console");
XelpInit(&cli_ble,    "BLE Console");

XELP_SET_FN_OUT(cli_serial, &port_putc);   /* one function ...            */
XELP_SET_FN_OUT(cli_ble,    &port_putc);
XELP_SET_APP_PTR(cli_serial, &gSerialPort); /* ... finds its port here     */
XELP_SET_APP_PTR(cli_ble,    &gBlePort);

/* Same command table works for both -- ths routes output correctly */
XELP_SET_FN_CLI(cli_serial, commands);
XELP_SET_FN_CLI(cli_ble,    commands);
```

`XelpCopy(&dst, &src)` copies a configured instance (mid-line or not)
and rebases its internal buffer pointers onto `dst`. Everything else is
copied by value: rebind the copy's output and application pointer
before driving another transport. Do not copy an instance while one of
its handlers is running.

`XelpRestart(ths)` starts a new session on a configured instance, for a
new connection or user. It clears the line, key decoder, history,
registers and an echo mask and returns to the starting mode; tables,
callbacks, prompt, about text, app pointer, mute and echo off are kept.
It sends nothing; call `XelpPrompt(ths)` to show the prompt.

`XelpDiscardInput(ths)` silently cancels a partial line, key sequence
and history browse. Use it for a transport that drops bytes or
reconnects. Call it between input calls, not from inside a handler.

### Threading

xelp has no locks. Serialize all calls on one instance (input,
dispatch, copy, configuration, output) in one owner task or loop. An
interrupt or another task (a BLE stack callback, a USB task) puts
received bytes in a queue, and the owner reads the queue and calls
`XelpParseKey`. Callbacks called from an interrupt-driven instance must
be interrupt-safe. Separate instances can run in separate tasks.

---

## Return codes

Errors are negative, success is 0, warnings and informational results
are positive.

| Constant             | Value | Meaning                       |
|----------------------|-------|-------------------------------|
| `XELP_S_OK`         | 0     | Success                       |
| `XELP_W_WARN`       | 1     | Warning (still success)       |
| `XELP_S_NOTFOUND`   | 2     | Token or command not found    |
| `XELP_E_ERR`        | -1    | General error                 |
| `XELP_E_CMDBUFFULL` | -2    | Command buffer full           |
| `XELP_E_CMDNOTFOUND`| -3    | Command not found in dispatch |
| `XELP_E_OVERFLOW`   | -4    | Valid numeral outside the destination's range |
| `XELP_E_LAYOUT`     | -5    | Instance built with other settings than `xelp.c`, or never initialized |

`XELP_T_OK(r)` returns true if `r >= 0`.

---

## Registers (v0.3.3+)

Each XELP instance has 4 return registers (`mR[0..3]`), accessed via
macros. Convention: **callee-clobbers-all** -- any command call may
overwrite all registers. These are a return-value mailbox.

```c
/* Read after a command call (struct access via macros) */
XELPREG status = XELP_R0(cli);   /* engine writes: XELP_S_OK, etc. */
XELPREG val1   = XELP_R1(cli);   /* command-specific return value 1 */
XELPREG val2   = XELP_R2(cli);   /* command-specific return value 2 */
XELPREG val3   = XELP_R3(cli);   /* command-specific return value 3 */

/* Inside a command handler (pointer access) */
XELPRESULT cmd_divmod(XELP *ths, const char *args, int len) {
    /* ... parse a and b ... */
    ths->mR[1] = a / b;  /* quotient  */
    ths->mR[2] = a % b;  /* remainder */
    return XELP_S_OK;
}
```

`XELPREG` is `int` by default. A parsed `XELPNUM` (default `long`) may
not fit on a 16-bit target: range-check before storing it, or define
`XELPREG` as `long` in `xelp_ovr.h`.

C++ wrapper: `cli.r0()` (read-only), `cli.r1()`-`cli.r3()` (read/write).

---

## Output control

Two `char` fields in the XELP struct control output behavior.

### Output enable (`mOutEnable`)

Gates **ALL** normal output (XelpOut, XelpPutc, XelpOutNum, echo,
prompt, help, redraw, backspace). Set via `XELP_SET_OUT_ENABLE(ths, val)`.
Default: 1 (enabled). Set to 0 for silent scripting / batch mode. The
error callback is not muted.

### Echo control (`mEchoChar`)

Controls editor text, cursor movement, and erase output. Command output,
the submission LF, and the prompt use the ordinary output gate.
- `XELP_ECHO_NORMAL` (`'\0'`) -- echo as typed (default)
- `XELP_ECHO_OFF` (`'\1'`) -- suppress echo
- Any other char (e.g. `'*'`) -- mask: echo that char instead

Select a mask before the sensitive line. Masks apply to redraws and keep
the line out of history. Follow the [masked input example](docs/terminal.md#echo-mask-and-mute)
for the complete lifecycle.

---

## Compile-time configuration

Every switch below accepts `-DX`, `-DX=1` (on), `-DX=0` or `#undef X`
(off); `=0` was ignored before 0.4.5. Edit `src/xelpcfg.h`, or better, override settings in `xelp_ovr.h`
(see below). `xelpcfg.h` turns every feature on by default; `#undef` a
flag to remove it.

| Flag | Purpose | Size impact |
|------|---------|-------------|
| `XELP_ENABLE_CLI` | CLI mode + scripting | Core (~2.2-3.8 KB) |
| `XELP_ENABLE_LINE_EDIT` | Cursor movement, insert, delete | ~450-710 bytes |
| `XELP_ENABLE_HISTORY` | Command history (UP/DOWN recall) | ~390-650 bytes |
| `XELP_ENABLE_KEY` | Single keypress mode | ~100-600 bytes |
| `XELP_ENABLE_THR` | Pass-through mode | ~40-90 bytes |
| `XELP_ENABLE_HELP` | Built-in help (`XelpHelp` and the `help` command) | ~340-940 bytes |
| `XELP_ENABLE_ARGV` | Structured argc/argv parsing (XelpBuf2Argv); needs CLI | ~360-560 bytes + XELP_ARGVBUFSZ RAM |
| `XELP_ENABLE_NUMOUT` | `XelpOutNum` / `XelpOutUNum` (parsing comes with CLI) | ~360-630 bytes |
| `XELP_ENABLE_FULL` | Forces CLI, KEY, THR and HELP on | All combined |

Without `XELP_ENABLE_LINE_EDIT`, input is append-only. Both editors use the
backspace callback or `\b \b` for visible tail erasure. Ctrl+U clears the
pending line in either build.

### Buffer and register sizes

All of these are defined in `xelpcfg.h` and are overridable via compiler
flag (`-DXELP_CMDBUFSZ=128`) or `xelp_ovr.h`.

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELP_CMDBUFSZ` | 64 | CLI input buffer size (bytes). In `xelpcfg.h`, `#ifndef`-guarded. |
| `XELP_ARGV_MAX` | 8 | Default max arguments for `XelpBuf2Argv`. In `xelpcfg.h`, `#ifndef`-guarded. |
| `XELP_ARGVBUFSZ` | `XELP_CMDBUFSZ` | Scratch buffer `mArgvBuf` for XelpBuf2Argv (bytes per instance). Override for variable expansion. |
| `XELP_REGS_SZ` | 4 | Return registers per instance (minimum 4) |
| `XELPREG` | `int` | Register element type |
| `XELP_HIST_DEPTH` | 4 | History ring buffer depth |

### Numbers

These five are set together, or not at all; `xelp.c` checks at compile
time that the pair has the same size.

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELPNUM` | `long` | Signed type of the number parsers and formatters |
| `XELPUNUM` | `unsigned long` | Unsigned twin, same size |
| `XELPNUM_MAX` | `LONG_MAX` | Largest `XELPNUM` |
| `XELPNUM_MIN` | `LONG_MIN` | Smallest `XELPNUM` |
| `XELPUNUM_MAX` | `ULONG_MAX` | Largest `XELPUNUM` |

### Help and error output

These control the built-in help and where `XelpErr` text goes.

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELP_HELP_CMD` | `"help"` | Command word answered by the built-in help. `#undef` to turn it off. |
| `XELP_HELP_CMD_STR` | `"list commands"` | Help line shown for the built-in command |
| `XELP_HELP_MAXSTR` | 0 | Max bytes read from each help string; 0 = no limit |
| `XELP_HELP_PAD` | 16 | Column where help descriptions start (longest name, capped here, plus 2 spaces); 0 = tab |
| `XELP_HELP_KEY_STR` | `"\nKey functions\n"` | Section header for KEY commands |
| `XELP_HELP_CLI_STR` | `"\nCLI functions\n"` | Section header for CLI commands |
| `XELP_HELP_ABT_STR` | `(ths->mpAboutMsg)` | About message at top of help |
| `XELP_ERR_FALLBACK` | 0 | With no error callback: 0 drops `XelpErr` text, 1 sends it to normal output |

### Key mappings

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELPKEY_CLI` | CTRL-P | Switch to CLI mode |
| `XELPKEY_KEY` | ESC | Switch to KEY mode |
| `XELPKEY_THR` | CTRL-T | Switch to THR mode |
| `XELPKEY_KILL` | CTRL-U | Clear the pending CLI line (undefine to turn off) |

Use control bytes for overrides, so printable text stays available to the
editor.

### Escape characters

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELP_CLI_ESC` | `` ` `` (backtick) | Escape next char in CLI/scripts |
| `XELP_QUO_ESC` | `\` (backslash) | Escape next char inside quoted strings |
| `XELP_ESC_MAP` | `"n\x0A" "t\x09" ""` | Packed key-value pairs for escape expansion in quoted strings (XelpBuf2Argv). Each 2-byte entry maps the char after `XELP_QUO_ESC` to a replacement byte. Terminated by `'\0'`. Unmapped escapes pass through as identity. Set to `""` to disable. |

### ENTER key detection

| Setting | Default | Purpose |
|---------|---------|---------|
| `XELP_ENTER_LF` | 1 | Accept `\n` (0x0A) as ENTER |
| `XELP_ENTER_CR` | 1 | Accept `\r` (0x0D) as ENTER |

Both enabled by default for cross-platform use. Only affects interactive
input (`XelpParseKey`); script parsing always uses `\n`.

### Prompt configuration

Each instance has its own prompt, `mpPrompt`. `XelpInit` sets it to
`XELP_CLI_PROMPT` (default `"xelp>"`), and the CLI prints whatever it
points to, so it can change at any time, even from a command
([TIO-21](docs/terminal.md#the-prompt)):

```c
XELP_SET_VAL_CLI_PROMPT(cli, "ser1>");   /* C++: cli.setPrompt("ser1>") */
```

`#undef XELP_CLI_PROMPT` builds with no prompt; the field and setters are
then gone, so calling them does not compile. Older code that set
`XELP_CLI_PROMPT` to `(ths->mpPrompt)` still builds but no longer needs it.

### Configuration override system

To customize without modifying source files:

1. Define `-DXELP_CONFIG_OVERRIDE` in compiler flags
2. Create `xelp_ovr.h` in your include path
3. Use `#undef` / `#define` to change values

```c
/* xelp_ovr.h example */
#undef  XELP_CLI_PROMPT
#define XELP_CLI_PROMPT   "dev>"   /* default prompt for every instance */

#undef  XELP_ENABLE_THR    /* disable THR mode */

#undef  XELP_HIST_DEPTH
#define XELP_HIST_DEPTH  8  /* 8 history entries instead of 4 */

#undef  XELP_HELP_CMD
#define XELP_HELP_CMD    "?" /* built-in help answers "?" */
```

The number types are defined after `xelp_ovr.h`, so overriding them
needs no `#undef`.

---

## Parser internals

### PSM (Parser State Machine)

The tokenizer is a table-driven finite state machine in `xelp.c`. It
operates on the input buffer without modifying it (ROM-safe).

**8 states:**

| State | ID | Description |
|-------|----|-------------|
| `_PS_SEEK` | 0x00 | Seeking next token, skipping whitespace |
| `_PS_ESCA` | 0x01 | CLI escape sequence (backtick) |
| `_PS_TOK0` | 0x02 | Inside first token (command name) |
| `_PS_CMNT` | 0x03 | Inside single-line comment |
| `_PS_SEOL` | 0x04 | Seeking end-of-line after first token |
| `_PS_QUOT` | 0x05 | Inside quoted string |
| `_PS_QESC` | 0x06 | Escape char inside quoted string |
| `_PS_QEND` | 0x07 | Exiting quoted string |

**State table:** `gPSMStates[62]` -- each entry is 2 bytes, built by
`_PSM(ch, flags, next)`: the character to match, then the exec flags in
the high nibble over the next state in the low nibble. Char 0 matches
anything and ends each state's list.

**Jump table:** `gPSMJumpTable[8]` -- maps state ID to offset in
`gPSMStates` for O(1) state lookup.

**Execution flags:**
- `_EF_TS` (0x01) -- mark token start
- `_EF_TE` (0x02) -- mark token end
- `_EF_LE` (0x04) -- mark line end

### Tokenizer function: `XelpTokLineXB()`

Two modes:
- `XELP_TOK_ONLY` -- returns next single token. Output: `tok.s` = start,
  `tok.p` = end of token.
- `XELP_TOK_LINE` -- returns entire line. Output: `tok.s` = command
  start, `tok.p` = command end, `tok.e` = end of line (including args).

### Key accumulator: `_xelpKeyAccum()`

Separate from the PSM. Assembles raw bytes into `XELPKEYCODE` values:
- Single chars complete immediately
- ESC triggers look-ahead: ESC + `[` enters CSI mode
- CSI sequences collect digits and terminate on letter or `~`
- Keycodes packed little-endian into `unsigned long`

### Line editor: `_xelpSplice()`

Every change inside the CLI line is one call to `_xelpSplice(ths, at,
del, src, n)`: replace `del` bytes at `at` with `n` bytes from `src`,
redraw from `at`, and leave the cursor after the new bytes. Insert,
Backspace inside the line, Delete, Ctrl+U and history recall all use it,
so the buffer and screen rules live in one place. Backspace at the end
of the line keeps its own path, because it calls the backspace callback.

Multi-byte keys reach the editor through `_xelpEditAct()`, a small table
from the key's CSI byte to action flags (move, back, to boundary,
history, delete). The flags are tested with `&`, never compared with
`==` or switched on: GCC turns a chain of equality tests on small values
into a jump table, which needs a runtime helper (`__gnu_thumb1_case_*`)
on Cortex-M0.

### Command dispatch

`XelpParseXB()` loop:
1. Call `XelpTokLineXB()` with `XELP_TOK_LINE` to get next command line
2. Linear search through `mpCLIModeFuncs`, stopping at the first null
   function pointer and skipping entries with a null name
3. First match (via `XelpStrEq2`) calls the handler with the full line
4. If no entry matched and the word is `XELP_HELP_CMD`, run `XelpHelp`
5. If still no match, call `mpfDefCLI` if set, else the result is
   `XELP_E_CMDNOTFOUND`
6. Result stored in `ths->mR[0]` (always written, even with no table)

---

## XelpBuf -- buffer wrapper

```c
typedef struct {
    char* s;  /* start of buffer */
    char* p;  /* current position / cursor */
    char* e;  /* end of buffer (s + length) */
} XelpBuf;
```

Invariant: `s <= p <= e`.

| Macro | Purpose |
|-------|---------|
| `XELP_XB_INIT(xb, buf, len)` | Init from pointer + length |
| `XELP_XB_INIT_PTRS(xb, s, p, e)` | Init from three pointers |
| `XELP_XB_INIT_BP(xb, buf, pos, len)` | Init with cursor offset |
| `XELP_XB_COPY(a, b)` | Copy a to b |
| `XELP_XB_PTR(xb)` | Get start pointer |
| `XELP_XB_LEN(xb)` | Total buffer length |
| `XELP_XB_POS(xb)` | Current position as int |
| `XELP_XB_PUTC(xb, ch)` | Write char with bounds check |
| `XELP_XB_PUTC_RAW(xb, ch)` | Write char without bounds check |
| `XELP_XB_GETC(xb, ch)` | Read char and advance |
| `XELP_XB_TOP(xb)` | Reset position to start |
| `XELP_XB_OUT(x, xb)` | Print XelpBuf via XelpOut |

There is also a `XelpBufC` (const variant) with `const char*` members.
`XelpBuf` is an alias for `XelpBufW` (writable).

---

## String utilities

These replace the libc string and number functions.

| Function | Signature | Purpose |
|----------|-----------|---------|
| `XelpStrLen(c)` | `int (const char*)` | Length of null-terminated string |
| `XelpStrEq(buf, len, cmd)` | `XELPRESULT (const char*, int, const char*)` | Compare buffer to null-terminated string |
| `XelpStrEq2(buf, end, cmd)` | `XELPRESULT (const char*, const char*, const char*)` | Compare pointer-pair to null-terminated string |
| `XelpStrToNum(s, len, &n)` | `XELPRESULT (const char*, int, XELPNUM*)` | Parse a signed number |
| `XelpStrToUNum(s, len, &n)` | `XELPRESULT (const char*, int, XELPUNUM*)` | Parse an unsigned number |
| `XelpBufCmp(as, ae, bs, be, type)` | `XELPRESULT (...)` | Compare two buffers with null-term options |
| `XelpFindTok(x, t0s, t0e, type)` | `XELPRESULT (XelpBuf*, ...)` | Find matching token in buffer |

See [Numbers](#numbers) for the accepted forms and result codes.

### Buffer comparison types

| Constant | Value | Behavior |
|----------|-------|----------|
| `XELP_CMP_TYPE_BUF` | 0x00 | Pure byte comparison, `\0` not special |
| `XELP_CMP_TYPE_A0` | 0x01 | Buffer A terminates on `\0` |
| `XELP_CMP_TYPE_A0B0` | 0x11 | Both buffers terminate on `\0` |

---

## XELP instance struct

Key fields (see `xelp.h` for full definition):

```c
typedef struct XELP_tag {
    /* small, often-used fields first, buffers last (see the note below) */
    unsigned int mLayout;            /* layout signature from XelpInit; always first */
    int       mCurMode;              /* CLI / KEY / THR */
    char      mOutEnable;            /* 0=mute, nonzero=normal */
    char      mEchoChar;             /* '\0'=normal, '\1'=off, else mask */
    char      mKeyLen;               /* key decoder state */
    char      mLineOver;             /* line flags (CLI) */
    char      mLastWasCR;            /* CR submitted a line; eat its LF */
    XELPKEYCODE mKeyAccum;           /* packed key being assembled */

    /* Platform abstraction: each callback receives the instance */
    XelpOutFn  mpfOut;               /* character output */
    XelpOutFn  mpfErr;               /* error output (ignores mute) */
    XelpModeFn mpfEditModeChg;       /* mode change callback */
    XelpThruFn mpfPassThru;          /* THR mode forward */
    XelpBkspFn mpfBksp;              /* destructive backspace */

    /* CLI mode (if XELP_ENABLE_CLI) */
    XelpBuf   mCmdXB;                /* the line: start, end, capacity */
    char*     mCur;                  /* cursor (XELP_ENABLE_LINE_EDIT) */
    const XELPCLIFuncMapEntry *mpCLIModeFuncs;
    XELPRESULT (*mpfDefCLI)(struct XELP_tag *, const char *, int);

    /* KEY mode (if XELP_ENABLE_KEY) */
    const XELPKeyFuncMapEntry *mpKeyModeFuncs;
    XELPRESULT (*mpfDefKey)(struct XELP_tag *, XELPKEYCODE);

    const char* mpPrompt;            /* this instance's prompt (when XELP_CLI_PROMPT is defined) */
    const char* mpAboutMsg;          /* help header string */

    /* History indices (if XELP_ENABLE_HISTORY) */
    int       mHistWrite, mHistCount, mHistBrowse, mHistSavedLen;

    void*      mpAppPtr;             /* application context: borrowed, 0 after XelpInit */
    XELPREG   mR[XELP_REGS_SZ];      /* return registers */

    /* Buffers */
    char      mCmdMsgBuf[XELP_CMDBUFSZ];                 /* CLI line */
    char      mArgvBuf[XELP_ARGVBUFSZ];                  /* argv scratch (XELP_ENABLE_ARGV) */
    char      mHistSaved[XELP_CMDBUFSZ];                 /* draft saved on first Up */
    char      mHistBuf[XELP_HIST_DEPTH][XELP_CMDBUFSZ];  /* history ring */
} XELP;
```

Reach fields by name or through the `XELP_*` macros, never by
position or offset: the order is chosen for code size and can change.
Small fields sit ahead of the buffers because the short load and store
instructions on Thumb, AVR, RV32C and Xtensa reach only the first few
dozen bytes of a struct.

---

## Version information

The version is one 32-bit hex value in `src/xelp.h`, packed as
`0x00MMmmpp`. For 0.4.5 it is `0x00000405UL`.

```c
#define XELP_VERSION      (0x00000405UL)  /* 0x00MMmmpp: 0.4.5 */
#define XELP_VER_MAJOR(v) (((v) >> 16) & 0xFF)
#define XELP_VER_MINOR(v) (((v) >>  8) & 0xFF)
#define XELP_VER_PATCH(v) ( (v)        & 0xFF)
```

The version in `src/xelp.h` is the single source of truth.

---

## Common mistakes to avoid

Most of these compile, so check for them when writing or reviewing
xelp code.

1. Forgetting `XELP *ths` as the first parameter of command functions
   or platform callbacks (output, backspace, pass-through, mode, error).
2. Using `printf` or `puts` instead of `XelpOut(ths, ...)` /
   `XelpOutNum(ths, ...)`.
3. Passing stack-local strings to `XELP_SET_VAL_CLI_PROMPT()`, or a
   stack-local object to `XELP_SET_APP_PTR()`.
4. Forgetting `XELP_FUNC_ENTRY_LAST` at the end of command tables.
5. Treating `args` as null-terminated (it is not -- use `len`).
6. Hardcoding `&global_instance` instead of using `ths` in commands.
7. Calling `malloc` or stdlib functions in embedded contexts.
8. Using `//` comments in core source files (must use `/* */` for C89).
9. Mixed declarations and code in core source files.
10. Assuming `int` is a specific size (varies 16-bit to 64-bit).
11. Expecting history without line editing, or line editing or argv
    without CLI. `xelpcfg.h` turns a dependent option off with its base.
12. Forgetting the `(char*)` cast in `XELP_XB_INIT(b, (char*)args, len)`.
13. Passing `0` to an `XELP_SET_FN_*` callback setter. It does not
    compile; use `XELP_CLR_FN_*` (in C++, `setOutput(nullptr)` etc.).
14. Attaching the app pointer before `XelpInit()` / `init()` /
    `begin()`. Initialization clears it.
15. Declaring number variables as `int`. The parsers take `XELPNUM*`.
16. Adding a `help` table entry that only calls `XelpHelp`. Help is
    built in.
17. Calling `XelpParseKey` from an interrupt or a second task while
    the owner also drives the instance. Queue the bytes instead.
18. Using removed 0.3.x names: `XelpStr2Int`, `XelpParseNum`,
    `XelpNextInt`, `XelpArgInt`, `XelpArgvInt`. See
    [docs/migration-0.4.md](docs/migration-0.4.md).
19. Building `xelp.c` and the application with different settings
    (a `#define` in an Arduino sketch, a `-D` on only one file).
    `XelpInit` returns `XELP_E_LAYOUT` and the console stays silent.
20. Feeding `'\n'` to draw the first prompt. Call `XelpPrompt` /
    `prompt()`; it touches no line, history or registers.
21. Re-running the whole setup (`XelpInit` and every setter) for a new
    session. Call `XelpRestart` / `restart()`.

---

## C++ wrapper (XelpCLI.h)

`src/XelpCLI.h` provides class `XelpCLI`, a thin C++11 wrapper over the
C API. It includes only `xelp.h` and uses no standard library, heap,
exceptions, RTTI or function-local statics, so the same header builds
on POSIX, Arduino, ESP-IDF, the Pico SDK and bare metal. See
[docs/cpp-guide.md](docs/cpp-guide.md).

```cpp
#include "XelpCLI.h"

static void out(XELP* x, char c) { uart_write(c); }

static XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv) {
    XELPNUM n;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) {
        c.println("usage: led <n> on|off");
        return XELP_E_ERR;
    }
    led_set((int)n, XelpCLI::argIs(argv, argc, 2, "on"));
    return XELP_S_OK;                    /* lands in c.r0() */
}

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_led, "led", "led <n> on|off")
);

XelpCLI cli;

void start() {
    cli.init("My Device", &out);         /* resets everything, including appPtr */
    cli.setAppPtr(&gPort);               /* after init() */
    cli.commands(kCmds);                 /* stores one pointer; tables can be shared */
}
void on_byte(char c) { cli.parseKey(c); }
```

`XELP_CMD_TABLE(table, entry, ...)` and `XELP_KEY_TABLE(table, entry, ...)`
(since 0.4.4) declare named `static constexpr` arrays and append the
terminator. Choose the array names and register them with `commands()` or
`keys()` after initialization. For a table shared across files, define it
with `XELP_CMD_TABLE_EXTERN` / `XELP_KEY_TABLE_EXTERN` (since 0.4.5) and
declare it `extern const XelpCLI::Cmd table[];` in a header.

`XELP_CMD(f, name, help)` and `XELP_KEY(f, keycode, help)` (since 0.4.4)
create a constant table entry for any of these named, non-overloaded
handlers. The explicit entries in the right column also work.

| Handler | Table | Explicit entry |
|---|---|---|
| `XELPRESULT f(XelpCLI&, int argc, const char** argv)` | `XELP_CMD` | `&XelpCLI::cmd<&f>` (result lands in `r0()`) |
| `void f(XelpCLI&, int argc, const char** argv)` | `XELP_CMD` | `&XelpCLI::cmd<&f>` (reports `XELP_S_OK`) |
| `XELPRESULT f(XELP* x, const char* line, int len)` | `XELP_CMD` | `&f` (C signature, raw line; `XelpCLI::from(x)` gives the console) |
| `XELPRESULT f(XelpCLI&, XELPKEYCODE)` | `XELP_KEY` | `&XelpCLI::key<&f>` (result lands in `r0()`) |
| `void f(XelpCLI&, XELPKEYCODE)` | `XELP_KEY` | `&XelpCLI::key<&f>` (reports `XELP_S_OK`) |
| `XELPRESULT f(XELP* x, XELPKEYCODE k)` | `XELP_KEY` | `&f` (C signature) |

With `XelpArduino.h`, both macros also take `XelpArduino&` in place of
`XelpCLI&`. A wrong signature fails to compile with a message listing the
accepted forms.

**Lambdas:** write plain functions. In C++20,
`cmd<+[](XelpCLI& c, int argc, const char** argv) { ... }>` works inline
in a const table. In C++11/14 (Arduino ESP32 2.x, AVR) a lambda in a
table compiles, but the table moves to RAM and is filled by a static
constructor before `main()`, so never generate one there. Capturing
lambdas never fit a table; use `setAppPtr()`.

`cmd<&fn>` splits the line with `XelpBuf2Argv` into at most
`XELP_MAX_EASY_ARGV` arguments (default `XELP_ARGV_MAX`); more give
`XELP_E_ERR`. It needs `XELP_ENABLE_ARGV`. Key tables use
`XelpCLI::Key` and `cli.keys(table)`:

```cpp
static void key_star(XelpCLI& c, XELPKEYCODE) { c.print('*'); }
XELP_KEY_TABLE(kKeys,
    XELP_KEY(key_star, '*',             "print a star"),
    XELP_KEY(key_star, XELP_KEYCODE_UP, "also on Up")
);
```

Main `XelpCLI` members:

| Member | Purpose |
|--------|---------|
| `init(about, out, err = nullptr)` | Initialize or fully reset; `out`/`err` are `void(XELP*, char)`. Returns `XELP_E_LAYOUT` on a settings mismatch |
| `restart()`, `prompt()` | `XelpRestart`, `XelpPrompt` (since 0.4.5) |
| `commands(table)`, `keys(table)` | Set CLI / KEY table (pointer stored, no copy, no limit) |
| `onUnknown(fn)` | `XELPRESULT fn(XelpCLI&, const char* line, int len)` or C `XELPRESULT fn(XELP*, const char*, int)`, raw span; `nullptr` clears; last registration wins |
| `setDefaultCommandHandler(fn)`, `setDefaultKeyHandler(fn)` | C names: the first is the same hook as `onUnknown` |
| `setOutput`, `setErrorOutput`, `setBackspace`, `setPassThru`, `setModeChangeHandler`, `setPrompt` | Callbacks and this console's prompt. Callbacks are typed (a wrong argument list does not compile); `nullptr` unbinds |
| `setAppPtr(p)`, `appPtr()` | Application context (same slot as `XELP_SET_APP_PTR`) |
| `static from(XELP* x)` | The `XelpCLI` behind a callback's `XELP*` |
| `raw()` | The underlying `XELP*` |
| `parseKey(c)`, `run(script)`, `run(script, len)` | Input; `run` returns the parser's status |
| `discardInput()`, `help()` | `XelpDiscardInput`, `XelpHelp` |
| `print(...)`, `println(...)` | Strings, spans `(s, len)`, chars, integers; floats rejected at compile time |
| `printNum(v, fmt)`, `printUNum(v, fmt)` | Formatted integers (`XELP_NUM_*` flags) |
| `echo(mode)`, `outputEnable(bool)`, `err(text)` | Echo, mute, error channel |
| `split(line, len, &argc, argv, max)` | argv from a raw span |
| `static argNum`, `argStr`, `argIs` | argv helpers (`argNum` takes `XELPNUM*`) |
| `r0()` .. `r3()` | Registers (`r1`-`r3` writable) |

Copies (copy constructor, assignment) use `XelpCopy`. Rebind a copy's
output and app pointer before driving another transport.

### Arduino layer (XelpArduino.h)

`src/XelpArduino.h` provides class `XelpArduino`, an Arduino `Print`
bound to a `Stream`. It wraps an `XelpCLI` and forwards the same
members. Only Arduino code includes it.

```cpp
#include <XelpArduino.h>

XelpArduino usb;

static void cmd_temp(XelpArduino& c, int, const char**) {
    c.println(readTemp(), 2);            /* Arduino Print: floats, String */
}
XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_temp, "temp", "read sensor")
);

void setup() { Serial.begin(115200); usb.begin("My Device", Serial); usb.commands(kCmds); usb.prompt(); }
void loop()  { usb.poll(); }
```

- **`begin(about, stream)`** - resets the console like `XelpCLI::init()` and binds a `Stream`
  for input and output. Attach `setAppPtr()` after it. On a settings
  mismatch it prints why on the stream and returns `XELP_E_LAYOUT`.
- **Line endings** - output ends lines in CR LF by default (since 0.4.5),
  matching `println()`; `crlf(false)` after `begin()` for bare LF.
- **`poll()`** - reads everything the stream has and feeds it in.
- **`errOutput(stream)`** - sends `err()` / `XelpErr` text to another
  stream.
- **Handlers** - take `XelpArduino&` (Arduino printing) or `XelpCLI&`
  (portable). Both bind with `XELP_CMD`, and key handlers with `XELP_KEY`. A C handler
  reaches the adapter with `XelpArduino::from(x)`.

Removed in 0.4.0: `commands({...})` lambda lists, `keyCommands`,
`XELP_MAX_CLI_CMDS`, `argInt`, `setCommands`, `output(Stream&)` and
`poll(Serial)`. See [docs/migration-0.4.md](docs/migration-0.4.md).

### C++ on a platform

The quickest way to put a C++ console on a board is to copy an
example and change only what is platform-specific.

1. Start from `examples/cpp/<platform>/` (`posix`, `arduino-serial`,
   `esp32-arduino-ble`, `esp-idf`, `pico-sdk`, `bare-metal`).
2. Change only the lines marked `PORT:` in the platform file
   (`platform.cpp`, or the `.ino` on Arduino): the output function,
   the input loop, the per-port context and `led_set()`.
3. Keep commands in `commands.cpp` / `commands.h`. These are
   byte-identical in every example, so a command written there builds
   on every platform. A platform that needs more commands builds its
   own table with `XELP_EXAMPLE_COMMANDS` plus its entries.

Keep the one-owner rule: on ESP32, the BLE callback queues bytes and
`loop()` feeds them in (see `examples/cpp/esp32-arduino-ble`).

### C++ rules

These keep the wrapper usable from an interrupt-adjacent, heap-free
build.

- **Static allocation** - consoles, tables and contexts are static or
  global. No `std::function`, containers, `new`, exceptions, RTTI, or
  function-local statics with run-time initialization (they take a lock
  on ESP32 and are unsafe in an interrupt). `make tests-cpp` checks the
  wrapper links against nothing but xelp's C API.
- **Lifetimes** - about text, prompt, tables and app context are stored
  by pointer and must outlive the console.
- **One owner** - one task or loop makes every call on a console.

---

## Testing

### Test framework

xelp uses **JumpBug**, a minimal C89-compatible unit test framework with
no external dependencies. Tests are in `tests/xelp_unit_tests.c`; the
C++ wrapper tests are in `tests/xelp_cpp_tests.cpp`. `make validate`
requires 100% line coverage of `xelp.c`.

### Running tests

```bash
make validate     # everyday check: lint, unit tests (+ unsigned char, profiles),
                  # compile tests, C++ tests, symcheck, examples, cpp-examples
make check        # gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql (run before pushing)
make tests        # unit tests + gcov coverage
make tests-cpp    # C++ wrapper: g++ and clang++, C++11/17, freestanding, Arduino stub
make tests-profiles # unit tests in each tests/profiles/*/xelp_ovr.h, plus every mode combination
make io-contract  # every terminal rule (TIO-xx) passed in each build that must test it
make tests-sanitize # C and C++ suites (and every profile) under ASan + UBSan
make tests-compile  # must-build and must-fail compile tests (tests/compile/)
make tests-config   # switch spellings; apps built with other settings than xelp.c
make symcheck     # zero undefined symbols in standalone xelp.o
make coverage     # coverage summary
make fuzz         # libFuzzer fuzz testing (requires clang)
```

### Writing a new test

```c
static char out_buf[256];
static int  out_pos = 0;

static void capture(XELP *ths, char c) {
    (void)ths;
    if (out_pos < (int)sizeof(out_buf)) out_buf[out_pos++] = c;
}

static XELPRESULT test_my_feature(void) {
    XELP cli;

    out_pos = 0;
    XelpInit(&cli, "test");
    XELP_SET_FN_OUT(cli, &capture);
    XELP_SET_FN_CLI(cli, test_commands);

    /* ... exercise the feature ... */

    T_EXPECT(out_pos > 0, "should produce output");           /* positive sense; returns on failure */
    T_EXPECT(XELP_R0(cli) == XELP_S_OK, "should succeed");

    return XELP_S_OK;
}
```

Register in the test runner (`run_tests()` in `tests/xelp_unit_tests.c`):

```c
JumpBug_RunUnit(test_my_feature, "my feature");
```

JumpBug results are 0 pass, positive warning, negative fail, and the suite
treats warnings as errors (`JumpBug_SetWarnAsError(1)`). Older tests use
the inverted `if (JB_ASSERT(failed_condition, msg)) return XELP_E_ERR;`
form; write new ones with `T_EXPECT(ok, msg)`. See
[docs/testing.md](docs/testing.md#assertions).

### Fuzz testing

Harnesses in `tests/fuzz/`:
- `fuzz_parse.c` -- fuzzes `XelpParse` (script buffer)
- `fuzz_parsekey.c` -- fuzzes `XelpParseKey` (byte-by-byte input)
- `fuzz_buf2argv.c` -- fuzzes `XelpBuf2Argv` + `XelpArgvNum`/`XelpArgvStr`

Seed corpora in `tests/fuzz/corpus_parse/`, `tests/fuzz/corpus_buf2argv/`.

---

## Build system

### Makefile targets

```bash
make validate       # lint + tests + compile/C++/profile tests + symcheck + examples
make check          # gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql (before pushing)
make tests          # unit tests + coverage
make tests-cpp      # C++ wrapper tests
make tests-profiles # unit tests in other feature profiles + mode combinations
make io-contract    # terminal rules: a passing test per rule per required build
make tests-sanitize # unit suites under ASan + UBSan
make m0-check      # symcheck on M0, RV32, LX7, MSP430 + Cortex-M0 -nostdlib C/C++ links (Docker)
make tests-compile  # positive and negative compile tests
make tests-config   # switch forms and layout-mismatch programs
make symcheck       # undefined-symbol check of xelp.o
make examples       # build the POSIX examples
make cpp-examples   # examples/cpp: identical commands, transcript, coverage
make arduino        # Arduino examples on the pinned matrix + arduino-lint
make sdk-examples   # ESP-IDF, Pico SDK, bare-metal C++ examples (Docker)
make codeql         # CodeQL with the CI config (fails on any finding)
make example        # build and run posix ncurses demo (interactive)
make coverage       # coverage summary
make fuzz           # libFuzzer fuzz testing
make funcsizes      # per-function compiled sizes
make sizes          # feature profile sizes (Cortex-M0)
make size-report    # code + RAM on every architecture vs last release (Docker)
make hw-esp32s3     # flash an attached ESP32-S3, check its USB + BLE consoles
make pages          # rebuild pages/ terminal, quickstart and porting from docs/
make version        # extract version as YAML
make prerelease     # validate + Docker cross-compile + size table update
make clean          # remove build artifacts (keeps pinned tool caches)
make clean-all      # remove all artifacts including examples
```

### CMake

```cmake
# As ESP-IDF component (auto-detected)
idf_component_register(SRCS "src/xelp.c" INCLUDE_DIRS "src")

# As plain CMake library
add_library(xelp src/xelp.c)
target_include_directories(xelp PUBLIC src)
```

### Package manifests

- `library.json` -- PlatformIO
- `library.properties` -- Arduino Library Manager
- `idf_component.yml` -- ESP-IDF Component Registry

---

## Platform-specific notes

### 8051 (SDCC)

SDCC for 8051 requires `__reentrant` on function pointers that may be
called reentrantly. xelp handles this with the `REENTRANT_SDCC` macro.
No user action needed.

### AVR / Arduino

Flash-resident strings (`PROGMEM`) are not directly supported by xelp's
string functions. For ROM strings, use standard AVR pgm_read techniques
to copy to RAM before passing to xelp. `XELPNUM` is `long` (32 bits);
on a part where that costs too much, set the number types to `int` in
`xelp_ovr.h`.

### ARM bare metal

ARM Thumb (`-mthumb`) produces the smallest code. xelp's primary size
baseline is ARM Cortex-M0 Thumb with `-Os`.

### MSP430

16-bit `int` is fine -- xelp uses `int` intentionally for portability.
The `XELPREG` typedef can be overridden to `long` if wider registers
are needed, for example to hold a parsed `XELPNUM`.

### ESP32 / ESP-IDF

Install as component: `idf.py add-dependency "deftio/xelp"`. xelp
auto-registers via `CMakeLists.txt` when placed in `components/`. BLE
and other stack callbacks run in their own task: queue the bytes and
feed them from the task that owns the console.

---

## File structure

```
src/xelp.c         -- implementation (~1550 lines)
src/xelp.h         -- public API (types, macros, function declarations)
src/xelpcfg.h      -- compile-time feature flags and settings
src/XelpCLI.h      -- portable C++11 wrapper (optional)
src/XelpArduino.h  -- Arduino layer over XelpCLI.h (optional)
```

Add the three C files to your build. No other dependencies.

### Repository layout

```
xelp/
  src/              xelp.c, xelp.h, xelpcfg.h, XelpCLI.h, XelpArduino.h
  tests/            unit tests (JumpBug), C++ tests, profiles, compile tests, fuzz harnesses
  examples/         C examples, and examples/cpp/ for C++ on each platform
  docs/             API reference, tutorial, configuration, porting, testing, C++ guide, migration
  pages/            GitHub Pages website (HTML)
  tools/            cross-build scripts, check scripts, release pipeline
  dev/              design notes, size profiling
  .github/          CI workflows (build, test, fuzz, CodeQL, release)
```

### Examples directory

There are two starting points: `examples/cpp/` for C++ on each
platform, and the C examples.

| Directory | Platform | Description |
|-----------|----------|-------------|
| `cpp/posix/` | Linux/macOS/WSL | C++ console on the terminal |
| `cpp/arduino-serial/` | Arduino | `XelpArduino` on `Serial` |
| `cpp/esp32-arduino-ble/` | ESP32 (Arduino) | Two consoles: USB serial and BLE, BLE input queued to `loop()` |
| `cpp/esp-idf/` | ESP-IDF | C++ console on UART0 |
| `cpp/pico-sdk/` | Raspberry Pi Pico SDK | C++ console on USB or UART stdio |
| `cpp/bare-metal/` | Any MCU | C++ console on your UART |
| `bare-metal/` | Any MCU | Minimal C porting template |
| `multi-instance/` | Any MCU | Two C consoles on two UARTs, one output function, `XELP_SET_APP_PTR` |
| `posix-simple/` | Linux/macOS | Full interactive CLI with ncurses |
| `scripting/` | Linux/macOS | Script execution vs interactive mode |
| `posix-argv/` | Linux/macOS | XelpBuf2Argv argc/argv vs XelpArgs comparison |
| `arduino/` | Arduino | Raw C API with LED control |
| `arduino-live-cli/` | Arduino | Full hardware CLI: GPIO, ADC, PWM, tone, pulse, pin scan |
| `esp32-wifi/` | ESP32 | WiFi config, time/weather fetch |
| `esp32c6-wifi/` | ESP32-C6 | Dual-instance Serial + BLE with WiFi commands, Web Bluetooth terminal |
| `pico-cli/` | Raspberry Pi Pico | Pure C (GPIO, ADC, PWM) |

---

## Compiled sizes (Cortex-M0 Thumb -Os, 0.4.5)

`make sizes`: `.text` of `xelp.o`, before the linker drops unused functions.

| Configuration | .text (bytes) | 0.4.4 |
|--------------|-------------:|------:|
| KEY only | 760 | 468 |
| CLI only | 2384 | 2036 |
| CLI + line edit | 2831 | 2471 |
| CLI + line edit + help + key | 3649 | 3253 |
| + THR | 3681 | 3289 |
| + argv + number output | 4426 | 3978 |
| + history (everything on) | 4830 | 4370 |

0.4.5 adds the layout check (about 20 bytes per public entry point) and
`XelpRestart`, `XelpPrompt` and the address-taking `XelpInit` /
`XelpCopy` functions. Linked with `--gc-sections`, an application that
does not call `XelpRestart` or take those addresses drops about 170 bytes
of that again.

One console instance (`sizeof(XELP)`) on 32-bit targets is 64 bytes KEY
only, 160 bytes with CLI, line edit and help, and 564 bytes with everything
on (default buffers: 64-byte line, 4 history lines, 64-byte argv scratch).
xelp itself keeps no static variables. `make size-report` measures every
architecture.

Full size tables for 20+ architectures in [README.md](README.md).

---

## Quick reference: all public functions

| Function | Purpose |
|----------|---------|
| `XelpInit(ths, aboutMsg)` | Initialize instance (clears callbacks and app ptr) |
| `XelpRestart(ths)` | New session: clear line, history, mask, registers; keep the setup |
| `XelpPrompt(ths)` | Print the prompt (CLI mode), for the first one |
| `XelpCopy(dst, src)` | Copy a configured instance, rebasing its buffers |
| `XelpDiscardInput(ths)` | Cancel a partial line or key sequence |
| `XelpParseKey(ths, char)` | Feed one interactive character |
| `XelpParse(ths, buf, len)` | Execute script buffer |
| `XelpParseXB(ths, &xb)` | Execute script from XelpBuf |
| `XelpExecKC(ths, keycode)` | Execute single-key command directly |
| `XelpOut(ths, msg, maxlen)` | Output string |
| `XelpPutc(ths, char)` | Output single character |
| `XelpErr(ths, msg, maxlen)` | Output to the error channel |
| `XelpOutNum(ths, v, fmt)` | Output a signed number |
| `XelpOutUNum(ths, v, fmt)` | Output an unsigned number |
| `XelpHelp(ths)` | Print help listing |
| `XelpTokLineXB(&buf, &tok, type)` | Tokenize next token or line |
| `XelpTokN(&buf, n, &tok)` | Get Nth token (random access) |
| `XelpNumToks(&buf, &n)` | Count tokens |
| `XelpArgsInit(&a, args, len)` | Init sequential iterator |
| `XelpNextTok(&a, &tok)` | Get next token |
| `XelpNextNum(&a, &val)` | Get next token as `XELPNUM` |
| `XelpArgCount(&a, &n)` | Count tokens (non-destructive) |
| `XelpArgNum(args, len, n, &val)` | Get arg N as `XELPNUM` (one-shot) |
| `XelpArgStr(args, len, n, &s, &slen)` | Get arg N as string span |
| `XelpBuf2Argv(ths, args, len, &argc, argv, max)` | Tokenize into argc/argv (null-terminated tokens) |
| `XelpArgvNum(argv, argc, n, &val)` | Get argv[n] as `XELPNUM` |
| `XelpArgvStr(argv, argc, n, &s, &slen)` | Get argv[n] as string + length |
| `XelpStrLen(s)` | String length |
| `XelpStrEq(buf, len, cmd)` | Compare buffer to string |
| `XelpStrEq2(buf, end, cmd)` | Compare pointer-pair to string |
| `XelpStrToNum(s, len, &n)` | Parse a signed number |
| `XelpStrToUNum(s, len, &n)` | Parse an unsigned number |
| `XelpBufCmp(as, ae, bs, be, type)` | Compare two buffers |
| `XelpFindTok(&xb, t0s, t0e, type)` | Find matching token |

---

## License

BSD 2-Clause. See [LICENSE.txt](LICENSE.txt).

Copyright (c) 2005-2026, M. A. Chatterjee.
