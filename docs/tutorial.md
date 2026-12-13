# Tutorial

A step-by-step introduction to xelp. By the end you will have a working
CLI with custom commands, KEY mode shortcuts, scripting, token parsing,
and several consoles sharing one command table, in C and in C++.

To get a console running on your board first, see
[Quick start by platform](quickstart.md). For what each key does at the
prompt, see the [terminal guide](terminal.md).

## Prerequisites

You need a compiler and the library sources.

- A C compiler (GCC, Clang, or any C89-compatible toolchain)
- The three xelp source files: `xelp.c`, `xelp.h`, `xelpcfg.h`
- For the C++ sections, a C++11 compiler and `XelpCLI.h`

## 1. Hello World -- minimal CLI

The smallest useful xelp program: one command, one output function.

```c
#include <stdio.h>
#include "xelp.h"

/* Platform: write one char. Replace with your UART TX.
   Every callback receives the instance that called it. */
void my_putc(XELP *ths, char c) { (void)ths; putchar(c); }
void my_bksp(XELP *ths)         { my_putc(ths, '\b'); my_putc(ths, ' '); my_putc(ths, '\b'); }

/* Your first command */
XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    (void)args; (void)len;
    XelpOut(ths, "Hello, world!\n", 0);
    return XELP_S_OK;
}

/* Command table -- ended by XELP_FUNC_ENTRY_LAST; const, so it can stay in flash */
static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_hello, "hello", "say hello" },
    XELP_FUNC_ENTRY_LAST
};

XELP cli;

int main(void) {
    int c;

    XelpInit(&cli, "Tutorial v1.0");
    XELP_SET_FN_OUT(cli, &my_putc);
    XELP_SET_FN_BKSP(cli, &my_bksp);
    XELP_SET_FN_CLI(cli, commands);

    /* Feed characters from stdin (or UART, BLE, etc.) */
    while ((c = getchar()) != EOF)
        XelpParseKey(&cli, (char)c);
    return 0;
}
```

Compile and run:

```bash
gcc -Isrc src/xelp.c tutorial.c -o tutorial
./tutorial
```

Type `hello` and press ENTER. You should see `Hello, world!`. Type `help`
to see the command list; help is built in.

### What just happened

Each setup call does one thing.

1. `XelpInit` zeroes all internal state, clears every callback and stores the about message. It returns `XELP_E_LAYOUT` instead if this file and `xelp.c` were built with different settings.
2. `XELP_SET_FN_OUT` tells xelp how to emit characters on this platform.
3. `XELP_SET_FN_BKSP` tells xelp how to handle destructive backspace.
4. `XELP_SET_FN_CLI` registers your command table.
5. `XelpParseKey` feeds one character at a time into xelp's state machine.
   When ENTER is received, xelp tokenizes the line and dispatches to the
   matching command function.

The callback setters check the function's argument list at compile time,
so a callback with the wrong signature does not build. They cannot take
`0`; use `XELP_CLR_FN_OUT(cli)` and its siblings to unbind a callback.

## 2. Commands with arguments

Command functions receive the raw argument string and its length. Use
`XelpArgs` to iterate tokens left-to-right, and `XelpOutNum` to print a
number without `printf`:

```c
XELPRESULT cmd_add(XELP *ths, const char *args, int len) {
    XelpArgs a;
    XELPNUM x, y;

    XelpArgsInit(&a, args, len);
    XelpNextTok(&a, 0);              /* skip command name ("add") */
    if (XelpNextNum(&a, &x) != XELP_S_OK ||
        XelpNextNum(&a, &y) != XELP_S_OK) {
        XelpOut(ths, "usage: add <a> <b>\n", 0);
        return XELP_E_ERR;
    }
    XelpOutNum(ths, x + y, 0);
    XelpPutc(ths, '\n');
    return XELP_S_OK;
}
```

Register it:

```c
{ &cmd_add, "add", "add <a> <b>" },
```

Usage: `add 10 25`

### Tokenizer rules

The tokenizer reads the line without changing it.

- Tokens are separated by whitespace (spaces, tabs)
- Quoted strings are a single token: `echo "hello world"`
- `#` starts a comment (rest of line ignored)
- `;` separates statements on one line: `hello; add 1 2`
- Backtick (`` ` ``) escapes the next character at the CLI
- Backslash (`\`) escapes inside quoted strings

### argc/argv style (alternative)

If you prefer standard C argc/argv conventions, keep `XELP_ENABLE_ARGV`
on (it is by default) and use `XELP_PARSE_ARGV`. This tokenizes the
command line into the instance's own scratch buffer, strips quotes,
processes escape sequences (`\n`, `\t`), and null-terminates each token:

```c
XELPRESULT cmd_add(XELP *ths, const char *args, int len) {
    XELPNUM x, y;
    XELP_PARSE_ARGV(ths, args, len);
    /* argv[0] = "add", argv[1] = first arg, argv[2] = second arg */
    if (XelpArgvNum(argv, argc, 1, &x) != XELP_S_OK) return XELP_E_ERR;
    if (XelpArgvNum(argv, argc, 2, &y) != XELP_S_OK) return XELP_E_ERR;
    XelpOutNum(ths, x + y, 0);
    XelpPutc(ths, '\n');
    return XELP_S_OK;
}
```

`XELP_PARSE_ARGV` is a convenience macro that declares `argc` and `argv`
for you and returns `XELP_E_ERR` if tokenization fails. Tokens are
null-terminated (unlike `XelpArgs` / `XelpTokN` which return pointer
spans).

For new code, `XELP_PARSE_ARGV` is the recommended approach when you need
multiple arguments. Use `XelpArgs` when code size is critical or you only
need a left-to-right single pass.

## 3. Counting and iterating tokens

Using `XelpArgs` to walk all tokens sequentially:

```c
XELPRESULT cmd_args(XELP *ths, const char *args, int len) {
    XelpArgs a;
    XelpBuf tok;
    int n;

    XelpArgsInit(&a, args, len);
    XelpArgCount(&a, &n);            /* n includes the command name */

    while (XelpNextTok(&a, &tok) == XELP_S_OK) {
        XelpOut(ths, tok.s, (int)(tok.p - tok.s));
        XelpOut(ths, "\n", 0);
    }
    return XELP_S_OK;
}
```

For random access by index (e.g. "get the 3rd argument"), use `XelpTokN`:

```c
XelpBuf b, tok;
XELP_XB_INIT(b, (char*)args, len);  /* cast required: XELP_XB_INIT takes char* */
XelpTokN(&b, 2, &tok);              /* 0-indexed: token 2 = third token */
```

## 4. KEY mode -- single keypress actions

KEY mode is for menus and quick toggles. Each keypress fires a function
immediately (no ENTER needed):

```c
XELPRESULT key_help(XELP *ths, XELPKEYCODE c) {
    (void)c;
    return XelpHelp(ths);
}

XELPRESULT key_toggle_led(XELP *ths, XELPKEYCODE c) {
    (void)c;
    /* toggle your LED here */
    XelpOut(ths, "LED toggled\n", 0);
    return XELP_S_OK;
}

static const XELPKeyFuncMapEntry key_commands[] = {
    { &key_help,       '?', "show help"    },
    { &key_toggle_led, 'l', "toggle LED"   },
    XELP_FUNC_ENTRY_LAST
};
```

Register with `XELP_SET_FN_KEY(cli, key_commands)`.

### Switching modes

The default mode keys are below. They are configurable in `xelpcfg.h` or
`xelp_ovr.h`.

- **ESC** switches to KEY mode (needs a key table or a default key handler)
- **CTRL-P** switches to CLI mode (always, even with no command table)
- **CTRL-T** switches to THR (pass-through) mode (needs a pass-through function)

## 5. Scripting

Any sequence of commands can be run as a script. Scripts are const
strings -- they can live in ROM on embedded targets:

```c
const char *startup = "hello; add 10 20; echo done";
XelpParse(&cli, startup, XelpStrLen(startup));
```

Multi-line scripts work too:

```c
const char *script =
    "# configuration script\n"
    "set mode 1\n"
    "set gain 50\n"
    "echo config complete\n";
XelpParse(&cli, script, XelpStrLen(script));
```

`XelpParse` returns the parser's own status. Each command's result is in
R0 after it runs (see section 14).

### XelpBuf variant

For scripts already in an `XelpBuf`:

```c
XelpBuf xb;
XELP_XB_INIT(xb, (char*)script, XelpStrLen(script));
XelpParseXB(&cli, &xb);
```

## 6. Help system

If `XELP_ENABLE_HELP` is defined (it is by default), typing `help` lists
all registered KEY and CLI commands with their help strings, and
`XelpHelp(&cli)` does the same from code. You do not need a `help` entry in
your table. If you add one, yours wins. This is why the third field in
every command table entry matters:

```c
{ &cmd_hello, "hello", "say hello" },
/*                      ^^^^^^^^^^^ shown in help output */
```

The command word is `XELP_HELP_CMD`; see the
[Configuration Guide](configuration.md#help) to rename it or turn it off.

## 7. Per-command context

A table entry holds a function, a name and a help string, and no extra
data. When several commands do the same job with different data, put the
data in the handler. There are two plain ways to do it.

**Two small handlers** that call one generic function:

```c
static XELPRESULT led_cmd(XELP *ths, int pin, const char *args, int len) {
    XELPNUM on;
    if (XelpArgNum(args, len, 1, &on) != XELP_S_OK) {
        XelpOut(ths, "usage: <led> 0|1\n", 0);
        return XELP_E_ERR;
    }
    gpio_write(pin, on != 0);
    return XELP_S_OK;
}

static XELPRESULT cmd_red  (XELP *ths, const char *args, int len) { return led_cmd(ths, PIN_RED,   args, len); }
static XELPRESULT cmd_green(XELP *ths, const char *args, int len) { return led_cmd(ths, PIN_GREEN, args, len); }

static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_red,   "red",   "red 0|1"   },
    { &cmd_green, "green", "green 0|1" },
    XELP_FUNC_ENTRY_LAST
};
```

**One handler that reads its arguments** and then calls the generic
function. This keeps the table short when there are many similar items:

```c
/* led <n> 0|1 */
static XELPRESULT cmd_led(XELP *ths, const char *args, int len) {
    XELPNUM n, on;
    if (XelpArgNum(args, len, 1, &n)  != XELP_S_OK || n < 0 || n > 7 ||
        XelpArgNum(args, len, 2, &on) != XELP_S_OK) {
        XelpOut(ths, "usage: led <0-7> 0|1\n", 0);
        return XELP_E_ERR;
    }
    gpio_write(gLedPins[n], on != 0);
    return XELP_S_OK;
}
```

Data that belongs to a console rather than a command (which port, which
user, what they may do) goes in the application pointer, shown next.

## 8. Multiple consoles, one table (C)

xelp uses no global state, so you can run independent consoles on
different ports. Every callback and every command receives the console
that called it, and each console carries a pointer to your own data for
it (`mpAppPtr`). One output function and one const table can therefore
serve all of them.

```c
/* Long-lived context, one per console: static, never on the stack */
typedef struct {
    int         uart;    /* which UART this console is on */
    const char *name;
    int         level;   /* what this console may do      */
} Console;

static Console gConsoles[2] = {
    { 0, "debug",   2 },
    { 1, "service", 1 }
};

/* One output function for every console */
static void con_putc(XELP *ths, char c) {
    Console *k = (Console *)XELP_GET_APP_PTR(*ths);
    if (k) uart_write(k->uart, c);
}

/* Handlers read the context of the console that ran them */
static XELPRESULT cmd_whoami(XELP *ths, const char *args, int len) {
    Console *k = (Console *)XELP_GET_APP_PTR(*ths);
    (void)args; (void)len;
    XelpOut(ths, k->name, 0);
    XelpOut(ths, " level ", 0);
    XelpOutNum(ths, k->level, 0);
    XelpPutc(ths, '\n');
    return XELP_S_OK;
}

static XELPRESULT cmd_reboot(XELP *ths, const char *args, int len) {
    Console *k = (Console *)XELP_GET_APP_PTR(*ths);
    (void)args; (void)len;
    if (k->level < 2) {
        XelpOut(ths, "not allowed on this console\n", 0);
        return XELP_E_ERR;
    }
    system_reboot();
    return XELP_S_OK;
}

static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_whoami, "whoami", "this console"      },
    { &cmd_reboot, "reboot", "restart (level 2)" },
    XELP_FUNC_ENTRY_LAST
};

static XELP cli[2];

void consoles_init(void) {
    int i;
    for (i = 0; i < 2; i++) {
        XelpInit(&cli[i], "My Device");
        XELP_SET_FN_OUT(cli[i], &con_putc);
        XELP_SET_FN_CLI(cli[i], commands);            /* same table */
        XELP_SET_APP_PTR(cli[i], &gConsoles[i]);      /* after XelpInit, which clears it */
    }
}
```

A few rules keep this safe:

- **Attach after init** - `XelpInit` sets the application pointer to 0, so
  attach it afterwards.
- **Long-lived context** - xelp stores the pointer and never copies or
  frees what it points at. The object must outlive the console.
- **One owner per console** - one task or loop calls `XelpParseKey` for a
  console. Bytes from an interrupt or another task go to that owner
  through a queue.

Each instance has its own command buffer, history, mode, registers and
prompt. See `examples/multi-instance/` for a complete example.

## 9. The same in C++

The C++ wrapper `XelpCLI.h` does the same with C++ syntax. In 0.4.4 and later,
`XELP_CMD_TABLE` declares a const table and `XELP_CMD` binds a named handler
in it. `appPtr()` returns the console's context.

```cpp
#include "XelpCLI.h"

struct Console { int uart; const char* name; int level; };
static Console gConsoles[2] = { { 0, "debug", 2 }, { 1, "service", 1 } };   /* long-lived */

static void con_out(XELP* x, char c) {
    Console* k = static_cast<Console*>(XelpCLI::from(x).appPtr());
    if (k) uart_write(k->uart, c);
}

static void cmd_whoami(XelpCLI& c, int, const char**) {
    Console* k = static_cast<Console*>(c.appPtr());
    c.print(k->name);
    c.print(" level ");
    c.println(k->level);
}

static XELPRESULT cmd_reboot(XelpCLI& c, int, const char**) {
    Console* k = static_cast<Console*>(c.appPtr());
    if (k->level < 2) {
        c.println("not allowed on this console");
        return XELP_E_ERR;               /* lands in c.r0() */
    }
    system_reboot();
    return XELP_S_OK;
}

XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_whoami, "whoami", "this console"),
    XELP_CMD(cmd_reboot, "reboot", "restart (level 2)")
);

static XelpCLI gCli[2];

void consoles_init() {
    for (int i = 0; i < 2; i++) {
        gCli[i].init("My Device", &con_out);   /* resets everything, including appPtr */
        gCli[i].setAppPtr(&gConsoles[i]);       /* after init() */
        gCli[i].commands(kCmds);                /* stores a pointer; both share kCmds */
    }
}
/* the owner loop: gCli[i].parseKey(byte) for each received byte */
```

For argv handlers, `XELP_CMD` splits the line into `argc` and `argv`. Use
`XelpCLI::argNum`, `argStr` and `argIs` to read arguments. On Arduino,
`XelpArduino` adds `begin(about, Stream&)` and `poll()`. To start on a real
board, copy the matching example from `examples/cpp/` and change only the
lines marked `PORT:`.

### Static allocation in C++

The wrapper is written so it never allocates, and application code around
it should follow the same rules.

- **Static objects** - consoles, tables and contexts are static or global,
  so their lifetime is the program's.
- **No allocating types** - no `std::function`, `std::string`, containers or
  `new`. Commands are plain functions; capture-less function pointers and
  templates are fine.
- **No run-time-initialized function-local statics** - they need a guard
  lock (a mutex on ESP32) and are unsafe in an interrupt. Use file-scope
  statics.
- **No exceptions or RTTI** - the wrapper builds without them.
- **No floats in `print`** - the portable wrapper rejects them at compile
  time. Print fixed units such as tenths, or use Arduino `Print`.

`make tests-cpp` checks that the wrapper links against nothing but xelp's
C API. See the [C++ guide](cpp-guide.md) for the full wrapper.

## 10. Numeric parsing and output

xelp parses decimal and hexadecimal into `XELPNUM` (default `long`) and
reports what went wrong:

```c
XELPNUM  v;
XELPUNUM u;
XELPRESULT r;

r = XelpStrToNum("255", 3, &v);       /* XELP_S_OK, v = 255           */
r = XelpStrToNum("FFh", 3, &v);       /* hex suffix: 255              */
r = XelpStrToNum("0xFF", 4, &v);      /* hex prefix: 255              */
r = XelpStrToNum(" -12 ", 5, &v);     /* spaces trimmed: -12          */
r = XelpStrToNum("12x", 3, &v);       /* XELP_E_ERR, v unchanged      */
r = XelpStrToUNum("-1", 2, &u);       /* XELP_E_ERR: unsigned, no '-' */
r = XelpStrToNum("99999999999999999999", 20, &v);  /* XELP_E_OVERFLOW */
```

Test `r != XELP_S_OK` for "any failure". To print numbers, use
`XelpOutNum` / `XelpOutUNum` with optional hex, prefix, zero-pad and width:

```c
XelpOutNum (ths, -12, 0);                                       /* -12        */
XelpOutUNum(ths, 255, XELP_NUM_HEX | XELP_NUM_PFX);             /* 0xff       */
XelpOutUNum(ths, 255, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 6);  /* 0x00ff */
```

## 11. THR (pass-through) mode

THR mode forwards typed keys to another peripheral -- useful for
interacting with a modem or a second MCU through the same terminal:

```c
void modem_send(XELP *ths, char c) {
    (void)ths;
    /* forward to modem UART */
}

XELP_SET_FN_THR(cli, &modem_send);
```

When the user presses CTRL-T, each following key goes to `modem_send()`
instead of the command line, one byte at a time, including CR, LF, Tab and
Backspace. xelp still decodes the input first: CTRL-P returns to CLI and
is not forwarded, and multi-byte keys such as arrows are consumed, not
forwarded. To send arbitrary binary data, use your own route to the
peripheral. See [THR mode](terminal.md#modes-cli-key-and-thr) (TIO-18).

## 12. Line editing

In the default editor, move Left or Right and type to insert at the cursor.
Home and End move to the line's edges. Backspace erases before the cursor
and Delete erases at the cursor. Ctrl+U clears the line. The
[terminal guide](terminal.md#cli-typing-and-editing-a-line) shows an editing
session and the corresponding append-only behavior.

## 12a. Command history

When `XELP_ENABLE_HISTORY` is defined (requires `XELP_ENABLE_LINE_EDIT`),
the CLI remembers previously entered commands. Press UP to recall older
commands, DOWN to return to newer ones.

- Empty commands are never stored
- Consecutive duplicates are suppressed (typing "help" three times stores one entry)
- In-progress text is saved when you first press UP and restored when you press DOWN past the newest entry
- The number of stored commands is configurable via `XELP_HIST_DEPTH` (default 4)

No API calls are needed -- history works automatically once enabled.

## 13. Mode change callback

Get notified when the user switches modes. The callback receives the
console that changed mode:

```c
void on_mode_change(XELP *ths, int mode) {
    if (mode == XELP_MODE_CLI)
        XelpOut(ths, "[CLI]\n", 0);
    else if (mode == XELP_MODE_KEY)
        XelpOut(ths, "[KEY]\n", 0);
    else if (mode == XELP_MODE_THR)
        XelpOut(ths, "[THR]\n", 0);
}

XELP_SET_FN_EMCHG(cli, &on_mode_change);
```

## 14. Registers -- returning values from commands

Every XELP instance has 4 integer registers (`mR[0]`..`mR[3]`).
The engine writes R0 with the command's return code after every dispatch.
R1-R3 are available for commands to return extra values to the caller.

**Convention: callee-clobbers-all** -- any command call may overwrite all
registers, so read them immediately after dispatch.

### Reading R0 after a command

```c
XelpParse(&cli, "hello", 5);
if (XELP_R0(cli) == XELP_S_OK) {
    /* command succeeded */
}
```

An unknown command with no default handler leaves `XELP_E_CMDNOTFOUND` in
R0.

### Writing R1-R3 in a command handler

```c
XELPRESULT cmd_divmod(XELP *ths, const char *args, int len) {
    int a = 17, b = 5;
    ths->mR[1] = a / b;  /* quotient  -> R1 */
    ths->mR[2] = a % b;  /* remainder -> R2 */
    return XELP_S_OK;    /* engine writes R0 */
}
```

### Reading results

```c
XelpParse(&cli, "divmod 17 5", 11);
int quot = XELP_R1(cli);   /* 3 */
int rem  = XELP_R2(cli);   /* 2 */
```

Registers are `XELPREG` (`int` by default). A parsed `XELPNUM` is `long`,
so range-check it before storing it in a register on a 16-bit target.

## Next steps

These pages go further.

- [API Reference](api-reference.md) -- complete function and macro documentation
- [C++ guide](cpp-guide.md) -- the `XelpCLI` and `XelpArduino` wrappers
- [Configuration Guide](configuration.md) -- all compile-time options
- [Porting Guide](porting.md) -- platform-specific integration notes
- [Examples](examples.md) -- annotated example code for various platforms
- [Migrating to 0.4.0](migration-0.4.md) -- changes from 0.3.x
