# Build Profiles & Configuration Guide

xelp is a compile-time modular library. Every feature -- CLI mode, line
editing, single-key menus, pass-through, help -- is controlled by a
`#define` flag in `src/xelpcfg.h`. Features you leave out are stripped at
compile time, not just disabled at runtime. On a target with 8 KB of Flash,
paying 3 KB for a CLI you don't need isn't an option.

This guide explains the feature system, shows three ready-made profiles,
and documents every configuration knob.

## The default build

With no configuration, you get the Full profile: every feature on, about
4.9 KB of code on ARM Thumb (7.8 KB on AVR) and 564 bytes of RAM per
console on a 32-bit target. That is the right start on most 32-bit parts,
and it is what the examples and the C++ wrapper expect. When code size
matters, the usual trimmed build is the CLI profile below: about 3.7 KB
on ARM Thumb, with line editing, help and KEY mode, but no history, argv
or number output.

On 8-bit parts RAM is usually the tighter limit. One Full console on AVR
needs 507 bytes, a quarter of an ATmega328P's 2 KB, and most of it is the
history lines and the argv scratch buffer. The CLI profile drops both and
needs 113 bytes.

## Three Profiles

Most projects fit one of three profiles. Pick the one closest to your needs
and adjust from there. `xelpcfg.h` turns every feature on, so each profile
is an `xelp_ovr.h` that `#undef`s what it leaves out, built with
`-DXELP_CONFIG_OVERRIDE` (see [Configuration](configuration.md#config-override)).
These are the configurations behind the KEY, CLI and FULL size columns.
The same profile can be given as build flags instead, such as
`-DXELP_ENABLE_THR=0 -DXELP_ENABLE_HISTORY=0` (since 0.4.5). Either way, build
`xelp.c` and your own files with the same settings, or `XelpInit` returns
`XELP_E_LAYOUT` ([settings must match](configuration.md#settings-must-match)).

### KEY only (~1 KB)

Single-keypress dispatch. Each key triggers a function immediately -- no
ENTER, no prompt, no line buffer. Good for:

- Debug menus ("press L to toggle LED")
- Hardware test jigs
- Minimal footprint on tiny targets (ATtiny85, 8051)

```c
/* xelp_ovr.h, built with -DXELP_CONFIG_OVERRIDE */
#undef XELP_ENABLE_CLI      /* also turns off line editing, history and argv */
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_HELP
#undef XELP_ENABLE_NUMOUT
```

Representative size: **~510 bytes** on ARM Thumb, **~960 bytes** on AVR.

### CLI (~3.4-5.6 KB)

Line-buffered command prompt with line editing, cursor movement, multi-byte
ANSI key recognition, command dispatch, tokenizer, scripting, and help.
This is the typical interactive configuration.

```c
/* xelp_ovr.h, built with -DXELP_CONFIG_OVERRIDE */
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_NUMOUT
```

Representative size: **~3400 bytes** on ARM Thumb, **~5600 bytes** on AVR.

The C++ wrapper's `cmd<&fn>` handlers need argv, so a C++ build on this
profile keeps `XELP_ENABLE_ARGV` (about 360-560 bytes more).

### Full (~4.6-7.4 KB)

Every feature: the default `xelpcfg.h`, with no override. It adds
history, argv parsing, number output and THR (pass-through) mode, which
forwards decoded single-byte keys to another peripheral -- a modem, radio
module, or debug port. Multi-byte keys such as arrows are not forwarded;
see [THR mode](terminal.md#modes-cli-key-and-thr) (TIO-18).

Representative size: **~4600 bytes** on ARM Thumb and **~7400 bytes** on
AVR (the published FULL column). THR alone adds ~40-90 bytes to the CLI
profile (**~3450 bytes** on ARM Thumb, **~5650 bytes** on AVR).

Every flag is independent -- mix and match. For example, you can enable CLI
without KEY, or KEY without HELP.

## Feature Flag Reference

| Flag | What it enables | Requires | Size impact |
|------|----------------|----------|-------------|
| `XELP_ENABLE_KEY` | Single key press mode (menus, immediate actions) | -- | ~100-600 bytes |
| `XELP_ENABLE_CLI` | Command line prompt, backspace, command dispatch, scripting, tokenizer | -- | Core (~2.2-3.8 KB) |
| `XELP_ENABLE_LINE_EDIT` | Cursor movement (left/right, Home/End), insert-at-cursor, Delete, multi-byte ANSI key recognition | `XELP_ENABLE_CLI` | ~450-710 bytes |
| `XELP_ENABLE_HISTORY` | Command history (UP/DOWN arrow recall of previous commands) | `XELP_ENABLE_CLI` + `XELP_ENABLE_LINE_EDIT` | ~390-650 bytes |
| `XELP_ENABLE_ARGV` | Structured argc/argv parsing (`XelpBuf2Argv`, `XELP_PARSE_ARGV`). Adds a per-instance scratch buffer. | `XELP_ENABLE_CLI` | ~360-560 bytes + `XELP_ARGVBUFSZ` RAM |
| `XELP_ENABLE_THR` | Pass-through mode -- forward decoded single-byte keys to another peripheral (TIO-18) | -- | ~40-90 bytes |
| `XELP_ENABLE_HELP` | `XelpHelp()` and the built-in `help` command listing all registered commands | -- | ~340-940 bytes |
| `XELP_ENABLE_NUMOUT` | Integer output without `printf` (`XelpOutNum`, `XelpOutUNum`). Number parsing comes with CLI. | -- | ~360-630 bytes; division-free |
| `XELP_ENABLE_FULL` | Shorthand: enables KEY, CLI, THR, and HELP | -- | All combined |

`XELP_ENABLE_FULL` forces only those four on. It does not turn line
editing, history, argv or number output back on if the override removed
them; the default `xelpcfg.h` already has all of them.

## Key Mappings

These define which key presses switch between modes:

| Define | Default | Purpose |
|--------|---------|---------|
| `XELPKEY_CLI` | CTRL-P (0x10) | Enter CLI mode |
| `XELPKEY_KEY` | ESC (0x1B) | Enter KEY mode |
| `XELPKEY_THR` | CTRL-T (0x14) | Enter THR mode |
| `XELPKEY_KILL` | CTRL-U (0x15) | Clear the pending CLI line |

Override in `xelp_ovr.h`. Use control bytes, so every printable character
stays available to the editor:

```c
#undef  XELPKEY_CLI
#define XELPKEY_CLI  (0x03)   /* Ctrl+C switches to CLI mode */
#undef  XELPKEY_KILL          /* no clear-line key */
```

See [the terminal contract](terminal.md#modes-cli-key-and-thr) for how
switch keys behave.

## Escape Characters

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CLI_ESC` | `` ` `` (backtick) | Escape character at command line / in scripts |
| `XELP_QUO_ESC` | `\` (backslash) | Escape character inside quoted strings |

## Buffer and Register Sizes

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CMDBUFSZ` | 64 | CLI input buffer size in bytes |
| `XELP_ARGVBUFSZ` | `XELP_CMDBUFSZ` | Scratch buffer size for `XelpBuf2Argv` (bytes per instance, only when `XELP_ENABLE_ARGV`). Override for variable expansion. |
| `XELP_ARGV_MAX` | 8 | Default max arguments for `XelpBuf2Argv` / `XELP_PARSE_ARGV`. |
| `XELP_HIST_DEPTH` | 4 | Number of commands stored in history ring (requires `XELP_ENABLE_HISTORY`). |
| `XELP_REGS_SZ` | 4 | Number of callee-clobbers-all return registers (minimum 4). R0 is command status, R1-R3 are command-specific. |
| `XELPREG` | `int` | Register type (change for platforms where `int` is not ideal) |

Command tables have no size limit in the library. The instance stores one
pointer per table, and every walk stops at `XELP_FUNC_ENTRY_LAST`.

## Number Type

The number parsers and formatters (`XelpStrToNum`, `XelpStrToUNum`,
`XelpNextNum`, `XelpArgNum`, `XelpArgvNum`, `XelpOutNum`, `XelpOutUNum`) use
`XELPNUM` and `XELPUNUM`, `long` and `unsigned long` by default. `long` is at
least 32 bits even where `int` is 16 bits.

| Define | Default | Purpose |
|--------|---------|---------|
| `XELPNUM` | `long` | Signed number type |
| `XELPUNUM` | `unsigned long` | Unsigned number type, same size as `XELPNUM` |
| `XELPNUM_MAX`, `XELPNUM_MIN` | `LONG_MAX`, `LONG_MIN` | Range of `XELPNUM` |
| `XELPUNUM_MAX` | `ULONG_MAX` | Range of `XELPUNUM` |

Set all five together in `xelp_ovr.h`. They are defined after `xelp_ovr.h`
is included, so no `#undef` is needed:

```c
/* xelp_ovr.h -- int arithmetic on a small part */
#include <limits.h>
#define XELPNUM       int
#define XELPUNUM      unsigned int
#define XELPNUM_MAX   INT_MAX
#define XELPNUM_MIN   INT_MIN
#define XELPUNUM_MAX  UINT_MAX
```

## Prompt

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_CLI_PROMPT` | `"xelp>"` | The prompt every instance starts with; `#undef` for no prompt |

Each instance's prompt can be changed at run time, with no override
([TIO-21](terminal.md#the-prompt)):

```c
XELP_SET_VAL_CLI_PROMPT(myXelp, "ser1>");   /* C++: cli.setPrompt("ser1>") */
```

## Help Strings

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_HELP_KEY_STR` | `"\nKey functions\n"` | Header for KEY command help section |
| `XELP_HELP_CLI_STR` | `"\nCLI functions\n"` | Header for CLI command help section |
| `XELP_HELP_ABT_STR` | `(ths->mpAboutMsg)` | About message shown at top of help |
| `XELP_HELP_CMD` | `"help"` | Command word xelp answers itself with `XelpHelp()` when no table entry has that name. `#undef` to turn the built-in off. |
| `XELP_HELP_CMD_STR` | `"list commands"` | Help line shown for the built-in command |
| `XELP_HELP_MAXSTR` | 0 | Bytes read from each help string; 0 means no limit |
| `XELP_HELP_PAD` | 16 | Column where help descriptions start (longest name, capped here, plus 2 spaces); 0 = tab |

## Error Channel

| Define | Default | Purpose |
|--------|---------|---------|
| `XELP_ERR_FALLBACK` | 0 | Where `XelpErr()` text goes with no error callback: 0 drops it, 1 sends it through the normal output (which respects mute) |

## Example xelp_ovr.h for Each Profile

The shipped `xelpcfg.h` enables every feature. To build a smaller profile,
leave `xelpcfg.h` as it is, define `XELP_CONFIG_OVERRIDE`, and `#undef` what
you do not need in `xelp_ovr.h` (see the next section).

### KEY only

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

### CLI (typical)

```c
/* xelp_ovr.h */
#undef  XELP_ENABLE_THR
#undef  XELP_CLI_PROMPT
#define XELP_CLI_PROMPT  "mydev>"
```

### Full

The defaults already enable every feature, so no `xelp_ovr.h` is needed.

## Config Override for Multi-Target Builds

Define `XELP_CONFIG_OVERRIDE` in your compiler flags and create
`xelp_ovr.h` in your include path. The file is included *after* the
defaults in `xelpcfg.h`, so use `#undef` then `#define` to change values.
Anything you don't touch keeps its default.

```c
/* xelp_ovr.h example -- lean build for ATtiny */
#undef  XELP_ENABLE_CLI
#undef  XELP_ENABLE_LINE_EDIT
#undef  XELP_ENABLE_HISTORY
#undef  XELP_ENABLE_THR
#undef  XELP_ENABLE_HELP
#undef  XELP_ENABLE_ARGV
/* leaves only XELP_ENABLE_KEY */
```

Use cases:

- **Docker crossbuild** -- the `tools/Dockerfile.crossbuild` script defines
  different configs for each target architecture.
- **PlatformIO per-board configs** -- use `build_flags = -DXELP_CONFIG_OVERRIDE`
  in `platformio.ini` and provide a per-environment `xelp_ovr.h`.
- **Multi-target firmware** -- a single source tree builds for different
  hardware variants, each with its own feature set.

The 8.3 filename (`xelp_ovr.h`) is intentional for compatibility with
legacy filesystems on older embedded toolchains.

## See Also

- [Configuration Guide](configuration.md) -- concise quick-reference for all `#define` flags
- [API Reference](api-reference.md) -- all public functions, macros, and types
- [Porting Guide](porting.md) -- bringing up xelp on a new platform
