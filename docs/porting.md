# Porting Guide

xelp is designed to be trivially portable. The library has no dependencies
on standard headers, no assembly, and no dynamic memory. Porting requires
implementing a small number of function pointers and compiling two files.

## Files to Include

Add to your project:

- `src/xelp.c` -- implementation
- `src/xelp.h` -- public header
- `src/xelpcfg.h` -- configuration (edit for your platform)

## Required: Output Function

xelp needs a way to emit characters. Provide a function with the signature
`void fn(XELP *ths, char c)` and register it. Every platform callback
receives the instance that called it, so one function can serve several
consoles.

```c
void uart_putc(XELP *ths, char c) {
    (void)ths;
    while (!UART_TX_READY);
    UART_TX_REG = c;
}

XELP_SET_FN_OUT(myXelp, &uart_putc);
```

The `XELP_SET_FN_*` setters check the callback's argument list at compile
time, so a callback written for 0.3.x (without the `XELP*` argument) is a
compile error. The setters also cannot take `0`. `XelpInit()` already clears
every callback; to unbind one later use `XELP_CLR_FN_OUT`, `XELP_CLR_FN_ERR`,
`XELP_CLR_FN_BKSP`, `XELP_CLR_FN_THR` or `XELP_CLR_FN_EMCHG`. See
[migration-0.4.md](migration-0.4.md) for the full list of 0.4.0 changes.

## Required: Character Feeding

Feed received characters one at a time via `XelpParseKey`, from the loop or
task that owns the instance:

```c
/* main loop (or the one task that owns this console) */
for (;;) {
    char c;
    if (uart_rx_get(&c))          /* filled by the UART ISR, see below */
        XelpParseKey(&myXelp, c);
}
```

## Threading: One Owner per Instance

xelp has no locks and never blocks. Every call on an instance (input,
dispatch, configuration, `XelpCopy`) must come from one owner, a single loop
or task.

- **Interrupts** - a UART receive ISR puts the byte in a small ring buffer
  or queue and returns. The main loop takes bytes out and calls
  `XelpParseKey`. Calling `XelpParseKey` from the ISR itself runs command
  handlers in interrupt context.
- **Other tasks** - on an RTOS, a task that receives data (BLE, USB, a
  network socket) hands bytes to the owning task through a queue.
  `examples/cpp/esp32-arduino-ble` shows a BLE callback handing input to
  `loop()`.
- **Several instances** - different instances are independent, so each can
  have its own owner.

## Optional: CRLF Output

Use this output callback when a terminal needs CR LF. Keep its previous-byte
state in the port context and initialize it to zero when binding the port or
starting a new session (alongside `XelpRestart`). On Arduino, `XelpArduino`
does this for you and is on by default. Attach the context with `XELP_SET_APP_PTR` after
`XelpInit`. `uart_putc` is the byte writer from the example above.

```c
typedef struct { int previous_cr; } Port;

void terminal_putc(XELP *ths, char c) {
    Port *port = (Port *)XELP_GET_APP_PTR(*ths);
    if (c == '\n' && !port->previous_cr) uart_putc(ths, '\r');
    uart_putc(ths, c);
    port->previous_cr = (c == '\r');
}
```

A bare LF sends `\r\n`. An existing CR LF stays `\r\n` even if written in
separate calls. Two consecutive LFs send `\r\n\r\n`. Backspace bytes
`\b \b` pass through unchanged. [Line-ending contract](terminal.md#line-endings)

## Optional: Backspace Handler

Both CLI builds erase a visible tail cell with `\b \b` by default. Install
a backspace callback for a display that needs a different erase operation.

```c
void handle_bksp(XELP *ths) {
    uart_putc(ths, '\b');
    uart_putc(ths, ' ');
    uart_putc(ths, '\b');
}

XELP_SET_FN_BKSP(myXelp, &handle_bksp);
```

BS and DEL both erase backward. Echo-off and mute suppress the callback.
The line editor handles mid-line redraw itself. [Terminal erase rules](terminal.md#cli-typing-and-editing-a-line)

## Optional: Command History

If you enable `XELP_ENABLE_HISTORY` (requires `XELP_ENABLE_CLI` + `XELP_ENABLE_LINE_EDIT`),
users can recall previous commands with UP/DOWN arrows. No extra setup needed --
it works automatically. Be aware of the RAM cost:

```
RAM = XELP_HIST_DEPTH * XELP_CMDBUFSZ + XELP_CMDBUFSZ + 4 ints
    = 4 * 64 + 64 + 16 = 336 bytes  (default settings, 32-bit target)
```

Reduce `XELP_HIST_DEPTH` (default 4) or `XELP_CMDBUFSZ` (default 64) if RAM is tight.
Override via compiler flag (`-DXELP_HIST_DEPTH=2`) or `xelp_ovr.h` when using
`XELP_CONFIG_OVERRIDE`.

## Optional: Other Callbacks

These callbacks are optional. Each one receives the calling instance first.

| Callback | Signature | Purpose |
|----------|-----------|---------|
| `XELP_SET_FN_ERR` | `void fn(XELP *ths, char c)` | Error output (separate channel, used by `XelpErr`, ignores mute) |
| `XELP_SET_FN_THR` | `void fn(XELP *ths, char c)` | Pass-through output (modem, etc.) |
| `XELP_SET_FN_EMCHG` | `void fn(XELP *ths, int mode)` | Mode change notification |

All callbacks are cleared by `XelpInit()` and skipped if not set. With no
error callback, `XELP_ERR_FALLBACK` decides whether `XelpErr` text is dropped
(0, the default) or sent through the normal output (1).

## Several Ports: the Application Pointer

Each instance carries `mpAppPtr`, a pointer to your own data for that
console, such as a port descriptor. xelp stores it and returns it, and never
reads, frees or copies what it points at. One output function can then serve
every port by looking up the port of the console that called it.

```c
typedef struct { int uart; } Port;
static Port gPorts[2] = { {0}, {1} };            /* must outlive the consoles */

static void port_putc(XELP *ths, char c) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

XelpInit(&cli[i], "console");
XELP_SET_FN_OUT(cli[i], &port_putc);             /* same function for every port */
XELP_SET_APP_PTR(cli[i], &gPorts[i]);            /* after XelpInit, which clears it */
```

Command handlers can read the same pointer with `XELP_GET_APP_PTR(*ths)`.
See `examples/multi-instance` for a complete two-UART version.

## Char Signedness

Plain `char` is signed on x86 and Apple ARM64, but **unsigned** on most ARM
Linux and embedded MCU toolchains. xelp is built and tested both ways
(`make tests-unsigned-char`), so no action is needed to port it.

It matters for your own code: if you store a negative value or a `-1`
sentinel in a plain `char`, it silently becomes `255` on unsigned-`char`
targets and never compares equal to `-1`. This is what broke history recall
in [issue #18](https://github.com/deftio/xelp/issues/18). Use `int` for
state variables and sentinels, or compile with an explicit
`-fsigned-char` / `-funsigned-char` so behavior does not vary by toolchain.

## Platform-Specific Notes

### 8051 (SDCC)

```
sdcc -c xelp.c --model-small
```

xelp adds `__reentrant` to its callback and handler pointer types when
compiled with SDCC for 8051 (the `REENTRANT_SDCC` macro), so your handlers
and callbacks may be reentrant functions.

xelp's own functions are not marked reentrant. In the small model without
`--stack-auto`, SDCC keeps their parameters and locals in fixed memory, so
two calls into xelp must never overlap:

- **Nested calls** - a handler that calls `XelpParseKey` (the
  [bridge example](terminal.md#modes-cli-key-and-thr)) overwrites the running call's
  state. Set a flag in the handler and feed the key from the owner loop
  after the call returns, as that page shows.
- **Two contexts** - an instance driven from an interrupt while another is
  driven from the main loop can interrupt xelp mid-call. Keep all instances
  in one context, or build with `--stack-auto`.

The size tables use `--model-small` without `--stack-auto`. A
`--stack-auto` build is larger and has not been measured or run on
hardware by the project. The cross-build's static RAM column reads
`.data` + `.bss`, which on SDCC does not include the overlaid parameter
and local storage, so it measures something different from "no globals".

### AVR / Arduino

```
avr-gcc -c xelp.c -Os -mmcu=atmega328p -Isrc
```

Use `-Os` for size optimization. Consider using `PROGMEM` for command name
and help strings to save RAM.

`int` is 16 bits on AVR. The number parsers use `XELPNUM` (default `long`, at
least 32 bits), so values such as timestamps still parse. If 32-bit
arithmetic is too costly, see the `XELPNUM` settings in
[configuration.md](configuration.md).

For C++ on Arduino, start from `examples/cpp/arduino-serial`, which uses
`XelpArduino.h`.

### ARM (bare metal)

```
arm-none-eabi-gcc -c xelp.c -Os -mthumb -mcpu=cortex-m0 -Isrc
```

Thumb mode gives the smallest code. No special considerations needed.
`examples/bare-metal` (C) and `examples/cpp/bare-metal` (C++) are porting
templates.

### MSP430

```
msp430-gcc -c xelp.c -Os -mmcu=msp430f2012 -Isrc
```

Watch `int` size (16-bit on MSP430). If you need 32-bit registers, override
`XELPREG` in `xelpcfg.h`:

```c
#define XELPREG long
```

## Compiler Support Routines

xelp's source calls no C library function and does no division, so
`xelp.o` has no undefined symbols with the flags the project tests
(`make symcheck`, and `make m0-check` on Cortex-M0, RV32, Xtensa LX7 and
MSP430). A compiler can still choose to call its own support library
(libgcc) for some code shapes. The case to know about:

- **Cortex-M0 switch tables** - GCC may build a jump table for a
  `switch`, or for a chain of `==` tests on small values, and call
  `__gnu_thumb1_case_uqi` or `__gnu_thumb1_case_shi` to index it. xelp is
  written to avoid this, but another GCC version or different flags
  could produce one.

Every normal link includes libgcc, so this only matters if you link with
`-nostdlib` and without `-lgcc`. If the linker reports one of these
symbols, add `-lgcc`, or compile `xelp.c` with `-fno-jump-tables`.

## Cross-Compilation Test

The `tools/compactbuilds-docker.sh` script compiles xelp with various
cross-toolchains inside Docker and reports code sizes in three
configurations (KEY-only, CLI, FULL) grouped by word size. Run via
the crossbuild wrapper:

```bash
bash tools/crossbuild.sh            # builds Docker image (first time) and runs
bash tools/crossbuild.sh --build    # force rebuild the Docker image
```

## C++ Ports

The C++ wrapper (`src/XelpCLI.h`) is plain C++11 and includes only
`xelp.h`, so it builds on any platform with a C++11 compiler. Copy the
example for your platform from `examples/cpp/` (posix, arduino-serial,
esp32-arduino-ble, esp-idf, pico-sdk, bare-metal), change the lines marked
`PORT:`, and keep your commands in `commands.cpp`. See
[cpp-guide.md](cpp-guide.md).

## Minimal Example

This is the whole C integration: an output function, a backspace function,
a command table and an input loop.

```c
#include "xelp.h"

/* Platform HAL */
void my_putc(XELP *ths, char c) { (void)ths; /* ... */ }
void my_bksp(XELP *ths)         { my_putc(ths, '\b'); my_putc(ths, ' '); my_putc(ths, '\b'); }

/* Commands */
XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "Hello!\n", 0);
    return XELP_S_OK;
}

/* help is built in */
static const XELPCLIFuncMapEntry cmds[] = {
    {&cmd_hello, "hello", "say hello"},
    XELP_FUNC_ENTRY_LAST
};

XELP x;

void main(void) {
    XelpInit(&x, "My Device v1.0");
    XELP_SET_FN_OUT(x, &my_putc);
    XELP_SET_FN_BKSP(x, &my_bksp);
    XELP_SET_FN_CLI(x, cmds);

    for (;;) {
        if (char_available())
            XelpParseKey(&x, get_char());
    }
}
```
