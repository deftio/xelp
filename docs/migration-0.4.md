# Migrating to xelp 0.4.0

xelp 0.4.0 changes the platform callbacks, the number APIs and the C++ wrapper. (0.4.2 keeps that API and specifies terminal behaviour in the [terminal guide](terminal.md).) Almost every change makes the compiler point at the line to fix, so the work is mechanical. This guide covers C first, then C++ and Arduino.

**Arduino Library Manager users:** the Library Manager never indexed 0.3.1 to 0.3.5 (the releases contained symlinks, which it rejects), so it goes from 0.3.0 straight to 0.4.0. The section [Coming from 0.3.0](#coming-from-030) at the end lists what changed in between.

## The C API

These sections cover every change a C integration can hit.

### 1. Every platform callback gets the instance

Output, error, backspace, pass-through and mode-change callbacks now receive the `XELP*` that called them, like command handlers always have. One function can therefore serve any number of consoles.

```c
/* 0.3.x */
void uart_putc(char c)       { UART_TX = c; }
void uart_bksp(void)         { ... }
void on_mode(int mode)       { ... }

/* 0.4.0 */
void uart_putc(XELP *ths, char c) { (void)ths; UART_TX = c; }
void uart_bksp(XELP *ths)         { ... }
void on_mode(XELP *ths, int mode) { ... }
```

The setters check the argument list, so passing a 0.3.x callback is a hard compile error ("too many arguments to function"), not a warning.

Setters no longer take `0`. `XelpInit()` already clears every callback; to unbind one at run time use the clear macros:

```c
XELP_SET_FN_OUT(cli, 0);   /* 0.3.x: no longer compiles */
XELP_CLR_FN_OUT(cli);      /* 0.4.0 */
/* also XELP_CLR_FN_ERR, XELP_CLR_FN_BKSP, XELP_CLR_FN_THR, XELP_CLR_FN_EMCHG */
```

From C++, the fields are typed, so `x.mpfOut = nullptr;` works.

### 2. One output function for many ports: the application pointer

Each instance now carries `mpAppPtr`, a pointer to your own data for that console. xelp stores it and hands it back, and never reads, frees or copies what it points at. `XelpInit()` sets it to 0, so attach it afterwards:

```c
typedef struct { int uart; } Port;
static Port gPorts[2] = { {0}, {1} };            /* long-lived */

static void port_putc(XELP *ths, char c) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

XelpInit(&cli[i], "console");
XELP_SET_FN_OUT(cli[i], &port_putc);             /* same function for every console */
XELP_SET_APP_PTR(cli[i], &gPorts[i]);            /* after XelpInit */
```

The per-UART shim functions that 0.3.x needed can go away. See `examples/multi-instance`.

### 3. Numbers: wider, renamed, and an output formatter

The parsers now use `XELPNUM` (default `long`, at least 32 bits even where `int` is 16) and have names that say what they do. The old names no longer exist, so the compiler or linker finds every call.

| 0.3.x | 0.4.0 |
|---|---|
| `XelpParseNum(s, len, int *n)` | `XelpStrToNum(s, len, XELPNUM *n)` |
| `XelpNextInt(&a, int *n)` | `XelpNextNum(&a, XELPNUM *n)` |
| `XelpArgInt(args, len, i, int *n)` | `XelpArgNum(args, len, i, XELPNUM *n)` |
| `XelpArgvInt(argv, argc, i, int *n)` | `XelpArgvNum(argv, argc, i, XELPNUM *n)` |
| `XelpStr2Int(s, len)` | removed: it returned 0 for bad input, so `"0"` and garbage looked the same. Use `XelpStrToNum` and check the result. |
| | new: `XelpStrToUNum(s, len, XELPUNUM *n)` for unsigned values up to the type's maximum |

Change the variables you pass from `int` to `XELPNUM`:

```c
/* 0.3.x */
int v = XelpStr2Int(tok.s, tok.p - tok.s);

/* 0.4.0 */
XELPNUM v;
if (XelpArgNum(args, len, 1, &v) != XELP_S_OK) { XelpOut(ths, "usage: ...\n", 0); return XELP_E_ERR; }
```

Two behaviours changed:

* **Overflow result** - a valid number outside the type's range now returns `XELP_E_OVERFLOW` instead of `XELP_E_ERR`. Malformed input still returns `XELP_E_ERR`, and the destination is unchanged either way. Code that compares against `XELP_E_ERR` to mean "any failure" should test `!= XELP_S_OK` instead.
* **Whitespace** - leading and trailing spaces and tabs are trimmed, so `" 12 "` parses as 12.
* **New forms** - besides decimal and `12h`, the parsers also accept `0X` and `-0x10`.

Registers (`XELPREG`) are still `int`. On 16-bit targets a parsed `long` may not fit, so either range-check before storing it, or widen the registers for the whole build:

```c
if (v < INT_MIN || v > INT_MAX) return XELP_E_OVERFLOW;   /* range check */
ths->mR[1] = (XELPREG)v;

/* or, in xelp_ovr.h: */
#undef  XELPREG
#define XELPREG long
```

New: integer output without `printf`, through the console (so mute applies):

```c
XelpOutNum(ths, -12, 0);                                                    /* "-12"        */
XelpOutUNum(ths, 0x2000fff0UL, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 10); /* "0x2000fff0" */
```

To use `int` arithmetic on a small part, set the five number settings together in `xelp_ovr.h`:

```c
#include <limits.h>
#define XELPNUM       int
#define XELPUNUM      unsigned int
#define XELPNUM_MAX   INT_MAX
#define XELPNUM_MIN   INT_MIN
#define XELPUNUM_MAX  UINT_MAX
```

### 4. Tables: const, one stop rule, built-in help

* **Const tables** - the table pointers are now `const`, so a `static const` table needs no cast and can stay in flash. Non-const tables still work.
* **One stop rule** - every walk ends at the first entry whose function pointer is 0. In 0.3.x, dispatch stopped at the first null name and help at the first null function. An entry with a function but no name is now skipped.
* **Built-in help** - xelp answers `help` itself when your table has no entry with that name. Remove entries that only called `XelpHelp`; keep yours if it does more, because a table entry named `help` always wins. To turn the built-in off, `#undef XELP_HELP_CMD` in `xelp_ovr.h`. To rename it, `#define XELP_HELP_CMD "?"`.
* **No 255-character cap** - help strings now print in full. `XELP_HELP_MAXSTR` sets a limit if you want one.

### 5. Default handler and r0

The default (unknown-command) handler now runs only when no name matched. Two cases behave differently:

* **Handler returns CMDNOTFOUND** - a matched handler that returns `XELP_E_CMDNOTFOUND` keeps that value in r0. In 0.3.x the line was also passed to the default handler.
* **No table set** - with no command table, the default handler and built-in help still run, and r0 is always written (`XELP_E_CMDNOTFOUND` when nothing handled the line).

### 6. Smaller behaviour changes

These need no code changes:

* **Muted backspace** - in append-only builds, the backspace callback is no longer called while output is muted.
* **DEL in append-only builds** - DEL (0x7F) now works as backspace there. It is what most terminals send for the Backspace key.
* **Error channel** - `XelpErr(ths, msg, maxlen)` writes to the error callback, and ignores mute. With no error callback, `XELP_ERR_FALLBACK` (0 = drop, 1 = normal output) decides.

### 7. New in C

These are additions only:

* **`XelpCopy(dst, src)`** - copies a configured instance, mid-line or not, and rebases its internal buffer pointers.
* **`XelpDiscardInput(ths)`** - silently cancels a partial line or key sequence. Use it for a transport that drops bytes or reconnects.

## The C++ wrapper

`XelpArduino.h` used to be both the C++ wrapper and the Arduino code. It is now two headers:

* **`XelpCLI.h`** - the portable wrapper, class `XelpCLI`. It is plain C++11, includes only `xelp.h`, and builds on every platform.
* **`XelpArduino.h`** - the Arduino layer, class `XelpArduino`. It is an Arduino `Print` bound to a `Stream`.

### Registration: plain functions instead of lambda lists

`commands({...})`, `keyCommands({...})`, `XELP_MAX_CLI_CMDS` and `XELP_MAX_KEY_CMDS` are gone. The wrapper no longer copies tables, so there is no command limit, and both consoles share one const table. Write commands as plain functions and bind them with `cmd<&fn>`:

```cpp
/* 0.3.x */
cli.commands({
    {"led", "led <0|1>", [](XelpCLI& c, int argc, const char** argv) { ... }},
});

/* 0.4.0 */
static XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv) {
    XELPNUM n;
    if (XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) return XELP_E_ERR;
    ...
    return XELP_S_OK;                    /* the result lands in c.r0() */
}
static const XelpCLI::Cmd kCmds[] = {
    { &XelpCLI::cmd<&cmd_led>, "led", "led <0|1>" },
    XELP_FUNC_ENTRY_LAST
};
cli.commands(kCmds);
```

Lambdas can still be used in some cases. In C++20, `cmd<+[](XelpCLI& c, int argc, const char** argv) { ... }>` works inline. Before C++17, avoid lambdas in a table: it compiles, but the table moves to RAM and depends on a static constructor. See [cpp-guide.md](cpp-guide.md#lambdas).

Handlers may return `void` (reported as `XELP_S_OK`) or `XELPRESULT` (its value lands in `r0()`). C-signature handlers and `cmd<&fn>` entries mix in one table. Inside a C handler, `XelpCLI::from(x)` returns the console.

| 0.3.x | 0.4.0 |
|---|---|
| `cli.begin(about, fn)` | `cli.init(about, fn)`; `fn` is `void fn(XELP*, char)`; `init()` fully resets the console |
| `cli.setCommands(table)` | `cli.commands(table)` |
| `cli.setKeyCommands(table)` | `cli.keys(table)` |
| `cli.commands({...})`, `keyCommands({...})` | named functions with `XelpCLI::cmd<&fn>` / `key<&fn>` |
| `cli.onUnknown(fn(XelpCLI&, int, const char**))` | `cli.onUnknown(fn(XelpCLI&, const char* line, int len))`, which gets the raw line and returns `XELPRESULT`. With no hook, an unknown command leaves `XELP_E_CMDNOTFOUND` in `r0()`. |
| `XelpCLI::argInt(argv, argc, n, int*)` | `XelpCLI::argNum(argv, argc, n, XELPNUM*)`, plus `argStr` and `argIs` |
| `cli.setErrorHandler(fn)` | `cli.setErrorOutput(fn)`, or the third argument of `init()` |
| static output stream and unknown hook (shared by all instances) | per instance |

New on `XelpCLI`: `setAppPtr()`/`appPtr()`, `from()`, `print`/`println` for strings, spans, characters and integers, `printNum`/`printUNum`, `echo()`, `outputEnable()`, `err()`, `discardInput()`, and copy, assignment and move. The wrapper needs no `XELP_ENABLE_ARGV` unless you use the argv adapters. Floating point is not printed by the portable wrapper (it rejects floats at compile time); use fixed units such as tenths, or Arduino `Print`.

### Arduino

```cpp
/* 0.3.x */
#include "xelp.h"
#include "XelpArduino.h"
XelpCLI cli;
void setup() { cli.begin("My Device", &myOutput); cli.output(Serial); cli.commands({...}); }
void loop()  { cli.poll(Serial); }

/* 0.4.0 */
#include <XelpArduino.h>
XelpArduino cli;
void setup() { cli.begin("My Device", Serial); cli.commands(kCmds); }
void loop()  { cli.poll(); }
```

`XelpArduino` is an Arduino `Print`, so `cli.println(3.14, 2)`, `String` and `Printable` work and go to that console. Handlers can take `XelpArduino&` (Arduino printing) or `XelpCLI&` (portable). Both bind with `XelpArduino::cmd<&fn>`. `errOutput(Serial)` sends diagnostics to a separate stream. Any number of `XelpArduino` consoles can run at once; 0.3.x's `output(Stream&)` was shared by all instances.

## Coming from 0.3.0

If you are moving from 0.3.0 (the last Arduino Library Manager release), these 0.3.1 to 0.3.5 changes also apply:

* **0.3.1 renames** - public functions changed from the `XELP` prefix to `Xelp` (`XELPInit` became `XelpInit`, `XELPOut` became `XelpOut`). Types, macros and constants keep `XELP`. KEY handlers take `XELPKEYCODE` instead of `int`.
* **0.3.2 additions** - command history (`XELP_ENABLE_HISTORY`) and the one-shot argument helpers (now `XelpArgNum`, `XelpArgStr`).
* **0.3.3 additions** - argc/argv parsing (`XELP_ENABLE_ARGV`, `XelpBuf2Argv`, now `XelpArgvNum`, `XelpArgvStr`), `XELP_ENTER_CR` and `XELP_ENTER_LF`, and `#ifndef`-guarded settings in `xelpcfg.h`.
* **0.3.4 fix** - history works on unsigned-`char` targets.

See [CHANGELOG.md](../CHANGELOG.md) for details.
