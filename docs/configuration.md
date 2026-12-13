# Configuration Guide

All compile-time options have defaults in `src/xelpcfg.h`, and every
feature is on by default. The recommended way to change them is an
`xelp_ovr.h` file in your own project (see [Config Override](#config-override)),
so the library sources stay untouched. Each feature that is compiled out
saves code space.

## Feature Flags

Every feature is on by default. Turn one off with `-DXELP_ENABLE_THR=0` on the
command line, `#define XELP_ENABLE_THR 0` in `xelp_ovr.h`, or `#undef XELP_ENABLE_THR`
in `xelp_ovr.h`. Since 0.4.5 these all mean the same thing:

| Written as | Result |
|---|---|
| not defined | the default (on) |
| `#define XELP_ENABLE_THR` (empty), `-DXELP_ENABLE_THR`, `=1` | on |
| `-DXELP_ENABLE_THR=0`, `#define XELP_ENABLE_THR 0`, `#undef XELP_ENABLE_THR` | off |

The same holds for `XELP_ENTER_LF`, `XELP_ENTER_CR` and `XELP_ENABLE_FULL`. In
0.4.4 and earlier, `=0` left the feature on. Build `xelp.c` and every file that
declares a console with the same switches ([settings must match](#settings-must-match)).

| Flag | Purpose | Size Impact |
|------|---------|-------------|
| `XELP_ENABLE_CLI` | Command line mode with prompt, backspace, and command dispatch | Required for CLI and scripting |
| `XELP_ENABLE_LINE_EDIT` | Cursor movement (left/right, Home/End), insert-at-cursor, Delete. Requires `XELP_ENABLE_CLI`. Without it, input is append-only and both BS and DEL erase the last character. | ~450-710 bytes |
| `XELP_ENABLE_KEY` | Single key press mode (menus, immediate actions) | ~100-600 bytes |
| `XELP_ENABLE_THR` | Pass-through mode: forward decoded single-byte keys to another peripheral ([TIO-18](terminal.md#modes-cli-key-and-thr)) | ~40-90 bytes |
| `XELP_ENABLE_HELP` | Built-in help: `XelpHelp()` and the `help` command | ~340-940 bytes |
| `XELP_ENABLE_HISTORY` | Command history (UP/DOWN arrow recall). Requires `XELP_ENABLE_CLI` + `XELP_ENABLE_LINE_EDIT`. | ~390-650 bytes |
| `XELP_ENABLE_ARGV` | Structured argc/argv parsing (`XelpBuf2Argv`, `XelpArgvNum`, `XelpArgvStr`, `XELP_PARSE_ARGV`). Adds a scratch buffer per instance. Needed by the C++ `cmd<&fn>` adapters. Requires `XELP_ENABLE_CLI` (turned off without it). | ~360-560 bytes + `XELP_ARGVBUFSZ` RAM |
| `XELP_ENABLE_NUMOUT` | Integer output: `XelpOutNum`, `XelpOutUNum`, and C++ `print(int)` / `printNum`. Number parsing (`XelpStrToNum` and the argument helpers) comes with CLI. | ~360-630 bytes (division-free) |
| `XELP_ENABLE_FULL` | Forces KEY, CLI, THR, and HELP on. It does not turn anything else off. | Core modes combined |

```c
/* xelp_ovr.h: drop pass-through mode and integer output */
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_NUMOUT
```

An option whose base is off is turned off with it: line editing and argv
without CLI, history without line editing. Any mix of CLI, KEY and THR
builds cleanly and starts in the first compiled of CLI, KEY, THR.
[Building with modes on or off](terminal.md#build-options)

### Settings must match

The feature switches, the buffer and register sizes, `XELPREG`, the number
types, `XELP_CLI_PROMPT` and the ENTER settings all change the size or layout
of `XELP`. The code that declares a console and `xelp.c` must be built with
the same ones. `XelpInit` checks: each side computes `XELP_LAYOUT_SIG` from
its own settings, and on a mismatch `XelpInit` returns `XELP_E_LAYOUT`, writes
nothing but the first member, and every later call on that console does
nothing. The C++ `init()` and Arduino `begin()` report the same code, and
`begin()` prints why on its stream.

The usual cause is a `#define` in an Arduino sketch, which the separately
compiled library never sees; set options as build flags instead
([Arduino quick start](quickstart.md#changing-a-setting)).

## Command Tables

Command tables have no library limit. The instance stores only a pointer
to each table, and every walk stops at the `XELP_FUNC_ENTRY_LAST`
terminator, so the size of a table is up to the application. The C++
wrapper also stores only the pointer.

## Key Mappings

These define the mode switch keys and the CLI clear-line key.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELPKEY_CLI` | CTRL-P (0x10) | Enter CLI mode |
| `XELPKEY_KEY` | ESC (0x1B) | Enter KEY mode |
| `XELPKEY_THR` | CTRL-T (0x14) | Enter THRU mode |
| `XELPKEY_KILL` | CTRL-U (0x15) | Clear the pending CLI line |

Use control bytes for overrides in `xelp_ovr.h` to keep printable text
available to the editor. Undefine `XELPKEY_KILL` there to disable clearing
by key. [Terminal behavior](terminal.md#clearing-a-line)

## Escape Characters

These control how special characters are escaped in commands and quoted
strings.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CLI_ESC` | `` ` `` (backtick) | Escape character at command line / in scripts |
| `XELP_QUO_ESC` | `\` (backslash) | Escape character inside quoted strings |
| `XELP_ESC_MAP` | `"n\x0A" "t\x09" ""` | Packed key-value pairs for escape expansion inside double-quoted arguments (`XelpBuf2Argv`). Each 2-byte entry maps the char after `XELP_QUO_ESC` to a replacement byte (e.g. `\n` -> newline, `\t` -> tab). Terminated by `'\0'`. Unmapped escapes pass through as identity (`\\` -> `\`, `\"` -> `"`). Set to `""` to disable expansion. |

## Buffer and Register Sizes

These set the per-instance RAM cost. Pass a compiler flag such as
`-DXELP_CMDBUFSZ=128` to the xelp C source and all application sources that
include xelp headers so they agree on the `XELP` layout.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CMDBUFSZ` | 64 | CLI input buffer size in bytes |
| `XELP_ARGVBUFSZ` | `XELP_CMDBUFSZ` | Scratch buffer size for `XelpBuf2Argv` (bytes per instance). Override to a larger value if variable expansion or long script lines may produce arguments longer than the CLI input buffer. Only allocated when `XELP_ENABLE_ARGV` is defined. |
| `XELP_ARGV_MAX` | 8 | Default maximum number of arguments for `XelpBuf2Argv` and `XELP_PARSE_ARGV`. |
| `XELP_MAX_EASY_ARGV` | `XELP_ARGV_MAX` | C++ only (`XelpCLI.h`): the most arguments a `cmd<&fn>` adapter splits a line into. A longer line gives `XELP_E_ERR` to argv handlers; raw handlers and `onUnknown` always get the whole line. |
| `XELP_HIST_DEPTH` | 4 | Number of commands stored in history ring (requires `XELP_ENABLE_HISTORY`) |
| `XELP_REGS_SZ` | 4 | Number of callee-clobbers-all return registers (minimum 4). R0 is command status, R1-R3 are command-specific. |
| `XELPREG` | `int` | Register type (change for platforms where `int` is not ideal) |

`XELP_MAX_EASY_ARGV` is read by `XelpCLI.h`, after `xelp_ovr.h`, so it
needs no `#undef`:

```c
/* xelp_ovr.h: C++ handlers with up to 12 arguments */
#define XELP_MAX_EASY_ARGV  12
```

The argv array lives on the stack of each `cmd<&fn>` call, so a larger value
costs stack, not static RAM. Keep `XELP_ARGVBUFSZ` large enough for the
lines you expect.

## Number Types

The number parsers and formatters (`XelpStrToNum`, `XelpStrToUNum`,
`XelpNextNum`, `XelpArgNum`, `XelpArgvNum`, `XelpOutNum`, `XelpOutUNum`) use
these types. The default `long` is at least 32 bits on every C89 compiler,
including targets where `int` is 16 bits.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELPNUM` | `long` | Signed number type |
| `XELPUNUM` | `unsigned long` | Unsigned number type, same size as `XELPNUM` |
| `XELPNUM_MAX` | `LONG_MAX` | Largest `XELPNUM` (overflow limit) |
| `XELPNUM_MIN` | `LONG_MIN` | Smallest `XELPNUM` |
| `XELPUNUM_MAX` | `ULONG_MAX` | Largest `XELPUNUM` |

Set all five together, or none; a partial set is a compile error, and
`xelp.c` checks at compile time that the pair has the same size. They are
defined after `xelp_ovr.h` is included, so an override needs no `#undef`.
For example, on a part where 32-bit arithmetic is too costly:

```c
/* xelp_ovr.h: int-sized numbers */
#include <limits.h>
#define XELPNUM       int
#define XELPUNUM      unsigned int
#define XELPNUM_MAX   INT_MAX
#define XELPNUM_MIN   INT_MIN
#define XELPUNUM_MAX  UINT_MAX
```

Registers (`XELPREG`) stay `int` either way. To store a full `long` result
in a register, widen the registers too:

```c
/* xelp_ovr.h */
#undef  XELPREG
#define XELPREG long
```

## ENTER Key Detection

These decide which characters end a line in interactive input.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_ENTER_LF` | 1 | Accept `\n` (0x0A) as ENTER |
| `XELP_ENTER_CR` | 1 | Accept `\r` (0x0D) as ENTER |

Both enabled by default for cross-platform use (some terminals send CR,
others LF, some send both). Turn one off with `=0` or `#undef`, like a
feature switch. Only affects interactive input (`XelpParseKey`); script
parsing always uses `\n`.

## Prompt

Each instance has its own prompt, which starts as `XELP_CLI_PROMPT`.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CLI_PROMPT` | `"xelp>"` | The prompt every instance starts with. `#undef` it to build with no prompt (no `mpPrompt` field, and the setters do not compile) |

Change an instance's prompt at any time with
`XELP_SET_VAL_CLI_PROMPT(myXelp, "ser1>")` (or `setPrompt()` in C++).
See [TIO-21](terminal.md#the-prompt). In 0.4.2 and earlier this needed
`XELP_CLI_PROMPT` set to `(ths->mpPrompt)`; that is no longer necessary.

## Help

These settings control the built-in help command and the help listing.
They apply when `XELP_ENABLE_HELP` is defined.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_HELP_CMD` | `"help"` | The command word xelp answers itself with `XelpHelp()`. The application's table is searched first, so a table entry with this name always wins; the built-in runs only when no entry matched, before the default handler. `#undef` it to turn the built-in off. |
| `XELP_HELP_CMD_STR` | `"list commands"` | Help line shown for the built-in command |
| `XELP_HELP_MAXSTR` | 0 | How many bytes `XelpHelp` reads from each help string (about text, command names, help strings). 0 means no limit: strings print up to their terminator. A positive value bounds each read. |
| `XELP_HELP_PAD` | 16 | Where help descriptions start. Each section pads its names with spaces to its longest name, at most this many bytes, then adds two spaces, so descriptions line up; a longer name gets just the two spaces. 0 separates name and description with a tab instead, as before 0.4.2, and saves 164 bytes on ARM Thumb ([TIO-20](terminal.md#help)). |
| `XELP_HELP_KEY_STR` | `"\nKey functions\n"` | Header for KEY command help section |
| `XELP_HELP_CLI_STR` | `"\nCLI functions\n"` | Header for CLI command help section |
| `XELP_HELP_ABT_STR` | `(ths->mpAboutMsg)` | About message shown at top of help |

```c
/* xelp_ovr.h: answer "?" instead of "help" */
#undef  XELP_HELP_CMD
#define XELP_HELP_CMD      "?"
#undef  XELP_HELP_CMD_STR
#define XELP_HELP_CMD_STR  "this list"

/* or turn the built-in command off (XelpHelp() is still available) */
#undef  XELP_HELP_CMD

/* bound every help string read to 80 bytes */
#undef  XELP_HELP_MAXSTR
#define XELP_HELP_MAXSTR   80
```

A bound only protects against a string with a missing terminator when at
least that many bytes are readable. 0.3.x always cut help strings at 255
characters; 0.4.0 has no cap unless you set one.

## Error Output

`XelpErr()` writes to the error callback set with `XELP_SET_FN_ERR`. That
channel ignores mute, so diagnostics still go out while the console is
silenced, for example while it streams data. This setting decides what
happens when no error callback is set.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_ERR_FALLBACK` | 0 | 0 drops `XelpErr` text. 1 sends it through the normal output channel, which respects mute. |

```c
/* xelp_ovr.h: bring-up build, show errors on the console */
#undef  XELP_ERR_FALLBACK
#define XELP_ERR_FALLBACK  1
```

There is no fallback that ignores mute, because it would put error text
into a data stream.

## Config Override

Define `XELP_CONFIG_OVERRIDE` in your compiler flags and create
`xelp_ovr.h` in your include path. The file is included *after* the
defaults in `xelpcfg.h`, so use `#undef` then `#define` to change values.
Anything you don't touch keeps its default. The number types are the one
exception: they are defined after `xelp_ovr.h`, so they need no `#undef`.

```c
/* xelp_ovr.h example */
#undef  XELP_CLI_PROMPT
#define XELP_CLI_PROMPT   "dev>"   /* default prompt for every instance */

#undef  XELP_ENABLE_THR    /* disable THR mode (or: #define XELP_ENABLE_THR 0) */

#undef  XELP_CMDBUFSZ
#define XELP_CMDBUFSZ  128 /* larger input buffer */
```

## Example Configurations

Each example is an `xelp_ovr.h` that starts from the defaults (everything
on) and removes what is not needed.

### Minimal (KEY mode only)

```c
/* xelp_ovr.h */
#undef XELP_ENABLE_CLI
#undef XELP_ENABLE_LINE_EDIT
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_HELP
#undef XELP_ENABLE_NUMOUT
```

Size: about 510 bytes on ARM Thumb, 960 on AVR

### CLI with help

```c
/* xelp_ovr.h */
#undef XELP_ENABLE_LINE_EDIT
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_KEY
#undef XELP_ENABLE_THR
```

Size: about 2.9 KB on ARM Thumb, 4.9 KB on AVR

### Full

Use the defaults, with no `xelp_ovr.h`.

Size: about 4.9 KB on ARM Thumb, 7.8 KB on AVR
