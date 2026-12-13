# API Reference

All public types, functions, and macros defined in `xelp.h`, plus the C++
wrapper in `XelpCLI.h` and the Arduino layer in `XelpArduino.h`. Version 0.4.4.
For changes from 0.3.x, see [migration-0.4.md](migration-0.4.md).

## Types

These are the types an application uses directly.

| Type | Description |
|------|-------------|
| `XELP` | Runtime instance of the interpreter. Holds all state. |
| `XELPRESULT` | Return type (`int`). 0 = OK, negative = error, positive = warning. |
| `XELPREG` | Register type (default `int`, overridable in xelpcfg.h). |
| `XELPNUM`, `XELPUNUM` | Signed and unsigned number types of the parsers and formatters (default `long`, `unsigned long`). |
| `XELPKEYCODE` | Key code type (`unsigned long`). Single-char keys are their natural value; multi-byte ANSI sequences are packed little-endian. |
| `XelpBuf` | Buffer wrapper with start, position, and end pointers. |
| `XELPKeyFuncMapEntry` | Single-key command entry: `XELPRESULT fn(XELP *ths, XELPKEYCODE key)`, key code, help string. |
| `XELPCLIFuncMapEntry` | CLI command entry: `XELPRESULT fn(XELP *ths, const char *args, int len)`, command name, help string. |
| `XelpOutFn` | Output and error callback: `void fn(XELP *ths, char c)`. |
| `XelpBkspFn` | Backspace callback: `void fn(XELP *ths)`. |
| `XelpThruFn` | Pass-through callback: `void fn(XELP *ths, char c)`. |
| `XelpModeFn` | Mode-change callback: `void fn(XELP *ths, int mode)`. |

## Return Codes

Errors are negative, success is 0, and warnings are positive.

| Constant | Value | Meaning |
|----------|-------|---------|
| `XELP_S_OK` | 0 | Success |
| `XELP_W_WARN` | 1 | Warning (still success) |
| `XELP_S_NOTFOUND` | 2 | Token or command not found |
| `XELP_E_ERR` | -1 | General error |
| `XELP_E_CMDBUFFULL` | -2 | Command buffer full |
| `XELP_E_CMDNOTFOUND` | -3 | Command not found during dispatch |
| `XELP_E_OVERFLOW` | -4 | A valid numeral outside the destination's range |
| `XELP_E_LAYOUT` | -5 | The instance was built with other settings than `xelp.c`, or was never initialized (since 0.4.5) |

`XELP_T_OK(r)` -- macro that returns true if `r >= 0` (OK or warning).

## Initialization

These functions create, copy and reset instances.

### `XelpInit`

```c
XELPRESULT XelpInit(XELP *ths, const char *pAboutMsg);
```

Initialize an XELP instance. Must be called before any other function.
`pAboutMsg` is displayed at the start of help output. `XelpInit` clears
every callback, both tables and the application pointer, so set those
after it.

Returns `XELP_S_OK`, or `XELP_E_LAYOUT` when the file calling it and `xelp.c`
were built with different settings (`XELP_CMDBUFSZ`, `XELP_HIST_DEPTH`, a
feature switch, ...), which would give the two different layouts of `XELP`.
`XelpInit` is a macro that passes the caller's `XELP_LAYOUT_SIG`; on a
mismatch it writes only the first member (`mLayout = 0`) and returns. Every
function that takes an instance then refuses it: it does nothing and returns
`XELP_E_LAYOUT` (`XelpDiscardInput` just returns), so a refused console stays
inert even if the result is ignored. A function of the same name exists for
code that takes its address; it cannot see the caller's settings.

### `XelpRestart`

```c
XELPRESULT XelpRestart(XELP *ths);
```

Start a new session on a configured instance, for example when a new user
connects. What the remote user can change from the keyboard is reset; what
only the application's code sets is kept. Sends nothing. Since 0.4.5.

- **Cleared** - the pending line and cursor, the key decoder, CR/LF state,
  history and its saved draft, the registers, and an echo mask.
- **Restored** - the starting mode (CLI when compiled in, else KEY, else THR).
  The mode-change callback runs if the mode changes.
- **Kept** - tables, default handlers, callbacks, prompt, about text,
  `mpAppPtr`, mute, and echo off.

Call it between input calls, not from inside a command handler.

### `XelpPrompt`

```c
XELPRESULT XelpPrompt(XELP *ths);
```

Print the instance's prompt, as Enter does after a command: only in CLI mode,
through the normal output (mute applies), and nothing for a null or empty
prompt or a build without one. The pending line, history and registers are
not touched. Use it for the first prompt, once output is bound. Since 0.4.5.

### `XelpCopy`

```c
XELPRESULT XelpCopy(XELP *dst, const XELP *src);
```

Copy an instance, mid-line or not, and rebase its internal buffer pointers
onto `dst`'s own buffers, so the copy can be driven independently. Use it
to configure one console once and clone it per transport. Everything else
is copied by value and stays borrowed: the about text, prompt, both tables,
every callback and `mpAppPtr` point at the same objects as the original.
Rebind the copy's output and application pointer before driving another
transport. `XelpCopy(x, x)` does nothing. Do not copy an instance while one
of its handlers is running. Like `XelpInit` it is a macro that checks the
caller's settings: it returns `XELP_E_LAYOUT` (and marks `dst` refused) when
they differ from `xelp.c`'s, and `XELP_E_LAYOUT` without touching `dst` when
`src` was never initialized.

### `XelpDiscardInput`

```c
void XelpDiscardInput(XELP *ths);
```

Silently cancel pending interactive input: the partial command line,
cursor, key-sequence accumulator, CR/LF coalescing and any active history
browse. Saved history, mode, tables, callbacks, output and echo settings,
`mpAppPtr` and registers are kept. Use it for a transport that loses bytes;
for a new session, use `XelpRestart`. Call it between input or dispatch
calls, not from inside a command handler. Requires `XELP_ENABLE_CLI`.

## Setup Macros

Every platform callback receives the instance that called it, so one
function can serve several consoles. The `XELP_SET_FN_*` callback setters
check the callback's argument list at compile time (a 0.3.x callback
without `XELP *` is a hard error), and because of that check they cannot
take `0`. `XelpInit` already clears every callback; use `XELP_CLR_FN_*`
to unbind one at run time.

| Macro | Purpose |
|-------|---------|
| `XELP_SET_FN_OUT(ths, fn)` | Set output function: `void fn(XELP *ths, char c)` |
| `XELP_SET_FN_ERR(ths, fn)` | Set error output function: `void fn(XELP *ths, char c)` |
| `XELP_SET_FN_BKSP(ths, fn)` | Set backspace handler: `void fn(XELP *ths)` |
| `XELP_SET_FN_THR(ths, fn)` | Set pass-through function: `void fn(XELP *ths, char c)` |
| `XELP_SET_FN_EMCHG(ths, fn)` | Set mode-change callback: `void fn(XELP *ths, int mode)` |
| `XELP_CLR_FN_OUT(ths)` | Unbind the output function (also `XELP_CLR_FN_ERR`, `XELP_CLR_FN_BKSP`, `XELP_CLR_FN_THR`, `XELP_CLR_FN_EMCHG`) |
| `XELP_SET_FN_CLI(ths, tbl)` | Set CLI command table (const or not) |
| `XELP_SET_FN_KEY(ths, tbl)` | Set KEY command table (const or not) |
| `XELP_SET_FN_DEF_CLI(ths, fn)` | Set default CLI handler: called when no command name matched |
| `XELP_SET_FN_DEF_KEY(ths, fn)` | Set default KEY handler: called when no key matched |
| `XELP_SET_APP_PTR(ths, ptr)` | Attach application context (set 0 to clear) |
| `XELP_GET_APP_PTR(ths)` | Read application context (`void*`) |
| `XELP_SET_VAL_CLI_PROMPT(ths, str)` | Set this instance's prompt, at any time; it shows from the next prompt. Starts as `XELP_CLI_PROMPT`; 0 or `""` prints none. Stored by pointer, must be null-terminated and stay valid ([TIO-21](terminal.md#the-prompt)) |
| `XELP_SET_ABOUT(ths, str)` | Change the about/help message (stored by pointer, must be null-terminated and remain valid) |

## Application Context (`mpAppPtr`)

Each instance has one `void*` field that belongs to the application: a
port descriptor, a session, roles or permissions. It lets one output
function and one command table serve several ports, because each callback
and handler can look up the context of the console that called it.

- **Null by default** - `XelpInit()` (and `init()` / `begin()` in C++) sets
  it to 0. Attach it after initialization.
- **Borrowed lifetime** - xelp stores and returns the pointer and never
  dereferences, allocates, frees or type-checks it. The application keeps
  the object alive while any callback can use it (static or global
  storage), and synchronizes changes to it.
- **Shallow copy** - `XelpCopy()` copies the pointer value, so a copy
  shares the same object until you attach another.
- **Data only** - use a data pointer here; function pointers belong in the
  callback fields.

```c
typedef struct { int uart; } Port;
static Port gPorts[2] = { {0}, {1} };              /* long-lived */

static void port_putc(XELP *ths, char c) {
    Port *p = (Port *)XELP_GET_APP_PTR(*ths);
    if (p) uart_write(p->uart, c);
}

XelpInit(&cli[i], "console");
XELP_SET_FN_OUT(cli[i], &port_putc);               /* same function for every console */
XELP_SET_APP_PTR(cli[i], &gPorts[i]);              /* after XelpInit */
```

## Command Tables

A command table is an array of entries ended by `XELP_FUNC_ENTRY_LAST`.
The instance stores only a pointer to it, so a table can be `static const`
(and stay in flash) and can be shared by any number of instances. The
library sets no limit on the number of entries.

```c
static const XELPCLIFuncMapEntry commands[] = {
    { &cmd_status, "status", "system status" },
    { &cmd_led,    "led",    "led <n> on|off" },
    XELP_FUNC_ENTRY_LAST
};
```

The rules for every table walk (dispatch, help, everything) are short:

- **One stop rule** - a walk ends at the first entry whose function pointer
  is 0.
- **Nameless entries** - a CLI entry with a function and a null name is
  skipped.
- **Built-in help** - when `XELP_ENABLE_HELP` is on, xelp answers
  `XELP_HELP_CMD` (default `help`) itself if no table entry has that name.
  A table entry with that name always wins.
- **Default handler** - runs only when no name matched and the built-in
  help did not match either. A matched handler that returns
  `XELP_E_CMDNOTFOUND` keeps that value in R0 and goes no further.
- **R0 is always written** - with no default handler (or no table), an
  unhandled line leaves `XELP_E_CMDNOTFOUND` in R0.

### Why tables end with `XELP_FUNC_ENTRY_LAST`

A terminated table carries its own end, so it works through any pointer:
passed to a function, kept in an array of command sets, or swapped at run
time with `XELP_SET_FN_CLI(x, other)`. A count would have to travel with
every pointer, and `sizeof` only works where the array itself is visible.
The instance stores one pointer per table and no size, the table can be
`const` and live in flash, and the same table serves C and the C++
wrapper. Forgetting the terminator walks off the end of the array.

## Core Functions

These functions feed input, run scripts and produce output.

### `XelpParseKey`

```c
XELPRESULT XelpParseKey(XELP *ths, char key);
```

Feed a single character from the input stream. This is the main entry point
for interactive use. Call this for every character received from UART,
keyboard, BLE, etc. In append-only builds (no `XELP_ENABLE_LINE_EDIT`),
both BS (0x08) and DEL (0x7F) erase the last character.

A typed line longer than the buffer (`XELP_CMDBUFSZ - 1` characters) is discarded at ENTER, never run as its truncated prefix: R0 is set to `XELP_E_CMDBUFFULL` and the line is not saved to history. Characters that do not fit are not echoed. CTRL-P
always returns to CLI mode when CLI is compiled in, with or without a
command table. ESC enters KEY mode when a key table or a default key handler is
set, and CTRL-T enters THR mode when a pass-through function is set.

All calls on one instance must come from one owner (a task or a main
loop). Bytes received in an interrupt or another task are handed to the
owner through a queue.

### `XelpParse`

```c
XELPRESULT XelpParse(XELP *ths, const char *buf, int blen);
```

Parse and execute a command string. Used for scripting -- pass a complete
command or multi-statement script. Returns the parser's own status; each
command's result is in R0.

### `XelpParseXB`

```c
XELPRESULT XelpParseXB(XELP *ths, XelpBuf *script);
```

Same as `XelpParse` but takes a `XelpBuf`.

### `XelpExecKC`

```c
XELPRESULT XelpExecKC(XELP *ths, XELPKEYCODE key);
```

Execute a single-key command directly (bypasses mode checking).

### `XelpOut`

```c
XELPRESULT XelpOut(XELP *ths, const char *msg, int maxlen);
```

Output a string through the instance's output function. If `maxlen > 0`,
prints at most that many characters. If `maxlen <= 0`, prints until null
terminator.

### `XelpPutc`

```c
XELPRESULT XelpPutc(XELP *ths, char c);
```

Output a single character through the instance's output function. Respects
`mOutEnable` (muted when disabled). Use this instead of `XelpOut` when
emitting a single character.

### `XelpErr`

```c
XELPRESULT XelpErr(XELP *ths, const char *msg, int maxlen);
```

Write a string to the instance's error channel, with the same `maxlen`
rules as `XelpOut`. The error callback (`XELP_SET_FN_ERR`) ignores mute, so
diagnostics still go out while normal output is off. With no error
callback, `XELP_ERR_FALLBACK` decides: 0 (default) drops the text, 1 sends
it through the normal output path, which respects mute. The core never
calls `XelpErr` itself; it reports through R0.

### `XelpHelp`

```c
XELPRESULT XelpHelp(XELP *ths);
```

Print the about text and all registered KEY and CLI commands, plus the
built-in help command when the table has no entry of that name. Only
available when `XELP_ENABLE_HELP` is defined. Strings print in full unless
`XELP_HELP_MAXSTR` sets a limit. Descriptions line up two spaces past the
longest name in each section, up to `XELP_HELP_PAD` columns
([TIO-20](terminal.md#help)).

## Tokenizer

These are the low-level tokenizer functions that the dispatcher and the
argument helpers use.

### `XelpTokLineXB`

```c
XELPRESULT XelpTokLineXB(XelpBuf *buf, XelpBuf *tok, int srchType);
```

Get the next token or line from a buffer. `srchType` is `XELP_TOK_ONLY`
(token) or `XELP_TOK_LINE` (full line).

### `XelpTokN`

```c
XELPRESULT XelpTokN(XelpBuf *buf, int n, XelpBuf *tok);
```

Get the Nth token (0-indexed) from a buffer.

### `XelpNumToks`

```c
XELPRESULT XelpNumToks(XelpBuf *buf, int *n);
```

Count the number of tokens in a buffer.

## XelpArgs -- Sequential Argument Iterator

A left-to-right token iterator for CLI command handlers. Preferred over
`XelpTokN` when arguments are processed sequentially (O(1) per token
instead of O(n) re-scan).

### `XelpArgsInit`

```c
XELPRESULT XelpArgsInit(XelpArgs *a, const char *args, int len);
```

Initialize an argument iterator. `args` and `len` come directly from
the CLI command callback parameters.

### `XelpNextTok`

```c
XELPRESULT XelpNextTok(XelpArgs *a, XelpBuf *tok);
```

Get the next token. On success, `tok->s` points to the first character
and `tok->p` points one past the last. Pass `NULL` for `tok` to skip a
token (useful for skipping the command name).

Returns `XELP_S_OK` on success, non-OK when no more tokens remain.

### `XelpNextNum`

```c
XELPRESULT XelpNextNum(XelpArgs *a, XELPNUM *val);
```

Get the next token and parse it as a signed number with the
`XelpStrToNum` rules. Returns `XELP_S_OK`, `XELP_E_OVERFLOW` or
`XELP_E_ERR`.

### `XelpArgCount`

```c
XELPRESULT XelpArgCount(XelpArgs *a, int *n);
```

Count the total number of tokens without consuming them. The iteration
position is preserved.

### Example

```c
XELPRESULT cmd_divmod(XELP *ths, const char *args, int len) {
    XelpArgs a;
    XELPNUM dividend, divisor;
    XelpArgsInit(&a, args, len);
    XelpNextTok(&a, 0);              /* skip command name */
    if (XelpNextNum(&a, &dividend) != XELP_S_OK ||
        XelpNextNum(&a, &divisor)  != XELP_S_OK || divisor == 0)
        return XELP_E_ERR;
    ths->mR[1] = (XELPREG)(dividend / divisor);
    ths->mR[2] = (XELPREG)(dividend % divisor);
    return XELP_S_OK;
}
```

### `XelpArgNum`

```c
XELPRESULT XelpArgNum(const char *args, int len, int n, XELPNUM *val);
```

Get argument `n` (0-indexed, 0 is the command name) and parse it as a
signed number in a single call. Returns `XELP_S_OK` on success,
`XELP_E_OVERFLOW` if it does not fit, `XELP_E_ERR` if the token does not
exist or is not a valid number.

### `XelpArgStr`

```c
XELPRESULT XelpArgStr(const char *args, int len, int n,
                      const char **s, int *slen);
```

Get argument `n` (0-indexed) as a string span. On success, `*s` points to
the first character of the token and `*slen` is its length. The token is
NOT null-terminated. Returns `XELP_S_OK` on success, `XELP_E_ERR` if the
token does not exist.

### Example

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    const char *key;
    int klen;
    XELPNUM value;
    XelpArgStr(args, len, 1, &key, &klen);           /* arg 1 = key name */
    if (XelpArgNum(args, len, 2, &value) != XELP_S_OK) /* arg 2 = number */
        return XELP_E_ERR;
    /* ... use key/klen and value ... */
    return XELP_S_OK;
}
```

## XelpBuf2Argv -- Structured argc/argv Parsing

Requires `XELP_ENABLE_ARGV`. Tokenizes a command line into a standard
argc/argv array using the instance's own scratch buffer `ths->mArgvBuf`
(`XELP_ARGVBUFSZ` bytes, separate from the CLI line buffer). Strips quotes,
processes escape sequences (via `XELP_ESC_MAP`), and null-terminates each
token. The input line is not modified.

### `XelpBuf2Argv`

```c
XELPRESULT XelpBuf2Argv(XELP *ths, const char *args, int len,
                         int *argc, const char **argv, int maxargs);
```

Tokenize `args` into `argv[0]..argv[argc-1]`. `argv[0]` is the command
name (per argc/argv convention). Returns `XELP_E_ERR` if input exceeds
`XELP_ARGVBUFSZ` or there are more than `maxargs` tokens. The tokens are
valid until the next call that uses the scratch buffer. `args` may itself
be one of those tokens, to split a quoted argument again; the new tokens
then replace the old ones.

### `XELP_PARSE_ARGV`

```c
XELP_PARSE_ARGV(ths, args, len);
```

Convenience macro (C99+ / C++). Declares `const char *argv[XELP_ARGV_MAX]`
and `int argc`, calls `XelpBuf2Argv`, and returns `XELP_E_ERR` on failure.
Place at the top of a command handler body, before other statements.

### `XelpArgvNum`

```c
XELPRESULT XelpArgvNum(const char **argv, int argc, int n, XELPNUM *val);
```

Get `argv[n]` as a signed number (`XelpStrToNum` rules). Returns
`XELP_E_ERR` if `n` is out of range or not numeric, `XELP_E_OVERFLOW` if
it does not fit.

### `XelpArgvStr`

```c
XELPRESULT XelpArgvStr(const char **argv, int argc, int n,
                        const char **s, int *slen);
```

Get `argv[n]` as a string pointer and length. Returns `XELP_E_ERR` if
out of range.

### Example

```c
XELPRESULT cmd_set(XELP *ths, const char *args, int len) {
    XELPNUM val;
    XELP_PARSE_ARGV(ths, args, len);
    /* argv[0] = "set", argv[1] = key, argv[2] = value */
    if (XelpArgvNum(argv, argc, 2, &val) != XELP_S_OK)
        return XELP_E_ERR;
    /* ... use argv[1] and val ... */
    return XELP_S_OK;
}
```

### Which argument API to use

Each API trades code size against convenience.

| Situation | Recommended |
|-----------|-------------|
| C handler, multiple args | `XELP_PARSE_ARGV` + `XelpArgvNum`/`XelpArgvStr` |
| C++ handler | `XELP_CMD(fn, name, help)` with `XelpCLI::argNum`/`argStr`/`argIs` |
| Minimal code size, left-to-right | `XelpArgs` iterator |
| Quick single-arg access | `XelpArgNum`/`XelpArgStr` |

## Numbers

Parsing and output use `XELPNUM` / `XELPUNUM` (default `long` /
`unsigned long`, set in `xelpcfg.h`). Neither uses division or any library
call.

### `XelpStrToNum`, `XelpStrToUNum`

```c
XELPRESULT XelpStrToNum (const char *span, int len, XELPNUM  *value);
XELPRESULT XelpStrToUNum(const char *span, int len, XELPUNUM *value);
```

Parse a bounded, read-only span. Leading and trailing spaces and tabs are
trimmed, and the whole rest must be the numeral: decimal, hex with a `0x`
or `0X` prefix, or hex with an `h` suffix (`FFh`). The signed parser
accepts an optional `+` or `-`; the unsigned parser accepts an optional `+`
and rejects `-`. Returns `XELP_S_OK`, `XELP_E_OVERFLOW` for a valid numeral
outside the type's range, or `XELP_E_ERR` for anything malformed. On
failure `*value` is left unchanged. Requires `XELP_ENABLE_CLI`.

### `XelpOutNum`, `XelpOutUNum`

```c
XELPRESULT XelpOutNum (XELP *ths, XELPNUM  v, int fmt);
XELPRESULT XelpOutUNum(XELP *ths, XELPUNUM v, int fmt);
```

Print a number through the instance's output path, so mute applies.
Requires `XELP_ENABLE_NUMOUT`. `fmt` is flags ORed with a minimum field
width (0..31). The width covers the whole field, sign and `0x` included, as
in printf. With `XELP_NUM_ZPAD` the zeros go between the sign/prefix and the
digits. A negative number in hex prints as `-0x...`.

| Flag | Value | Effect |
|------|-------|--------|
| `XELP_NUM_DEC` | 0x000 | Decimal (default) |
| `XELP_NUM_HEX` | 0x100 | Hexadecimal, lowercase digits |
| `XELP_NUM_ZPAD` | 0x400 | Pad with `0` instead of space |
| `XELP_NUM_PFX` | 0x800 | `0x` prefix |
| `XELP_NUM_WIDTH(fmt)` | | Extract the width from a format |

Decimal and `XELP_NUM_HEX | XELP_NUM_PFX` output parse back to the same
value across each type's full range. Unprefixed hex is for display.

```c
XelpOutNum (ths, -12, 0);                                                    /* "-12"        */
XelpOutUNum(ths, 0x2000fff0UL, XELP_NUM_HEX | XELP_NUM_PFX | XELP_NUM_ZPAD | 10); /* "0x2000fff0" */
```

## String Utilities

These replace the libc string functions, so `xelp.o` links against
nothing.

### `XelpStrLen`

```c
int XelpStrLen(const char *c);
```

Compute length of a null-terminated string. No stdlib dependency.

### `XelpStrEq`

```c
XELPRESULT XelpStrEq(const char *pbuf, int blen, const char *cmd);
```

Compare a buffer of length `blen` against a null-terminated string `cmd`.
Returns `XELP_S_OK` if equal.

### `XelpStrEq2`

```c
XELPRESULT XelpStrEq2(const char *pbuf, const char *pend, const char *cmd);
```

Same as `XelpStrEq`, with the buffer given as a start and end pointer.

### `XelpBufCmp`

```c
XELPRESULT XelpBufCmp(const char *as, const char *ae,
                      const char *bs, const char *be, int cmpType);
```

Compare two buffers. `cmpType` controls null-terminator handling:

- `XELP_CMP_TYPE_BUF` (0x00) -- pure byte comparison by length
- `XELP_CMP_TYPE_A0` (0x01) -- buffer A also terminates on `\0`
- `XELP_CMP_TYPE_A0B0` (0x11) -- both buffers terminate on `\0`

## XelpBuf Macros

| Macro | Purpose |
|-------|---------|
| `XELP_XB_INIT(xb, buf, len)` | Initialize from pointer + length |
| `XELP_XB_INIT_PTRS(xb, s, p, e)` | Initialize from three pointers |
| `XELP_XB_INIT_BP(xb, buf, pos, len)` | Initialize with cursor position |
| `XELP_XB_COPY(a, b)` | Copy XelpBuf a to b |
| `XELP_XB_LEN(xb)` | Total buffer length |
| `XELP_XB_POS(xb)` | Current position as int offset |
| `XELP_XB_PUTC(xb, ch)` | Write char with bounds check |
| `XELP_XB_GETC(xb, ch)` | Read char and advance position |
| `XELP_XB_TOP(xb)` | Reset position to start |
| `XELP_XB_OUT(x, xb)` | Print XelpBuf contents from current position |

## Registers

Each XELP instance contains an array of `XELPREG` (default `int`) registers
used to pass return values between the engine and command handlers.

- **`XELP_REGS_SZ`** -- register count (default 4, minimum 4).
- **`XELPREG`** -- register type (default `int`, overridable in xelpcfg.h).
  A parsed `XELPNUM` (default `long`) may not fit on a 16-bit target;
  range-check it before storing, or set `XELPREG` to `long`.
- **Convention: callee-clobbers-all** -- any command call may overwrite all
  registers. Do not rely on values persisting across calls.

| Macro | Description |
|-------|-------------|
| `XELP_R0(ths)` | Command status (written by engine after dispatch). Read-only by convention. |
| `XELP_R1(ths)` | Command-specific return value 1 (engine never touches). |
| `XELP_R2(ths)` | Command-specific return value 2 (engine never touches). |
| `XELP_R3(ths)` | Command-specific return value 3 (engine never touches). |
| `XELP_SET_R0(ths, v)` .. `XELP_SET_R3(ths, v)` | Write a register. |

`ths` is a struct (not a pointer). For pointer access inside command
handlers, use `ths->mR[1]` directly.

### Example: command returning multiple values

```c
XELPRESULT cmd_divmod(XELP *ths, const char *args, int len) {
    int a = 17, b = 5;
    ths->mR[1] = a / b;  /* quotient  -> R1 */
    ths->mR[2] = a % b;  /* remainder -> R2 */
    return XELP_S_OK;    /* engine writes R0 */
}

/* caller reads results via macros */
XELP_R1(cli)  /* 3 */
XELP_R2(cli)  /* 2 */
```

## Multi-byte Key Codes

`XELPKEYCODE` constants for ANSI escape sequences. Packed little-endian:
byte[0] in bits 0-7, byte[1] in 8-15, etc. Single-char keys are their
natural value (e.g. `'a'` == 0x61). Multi-byte keys are >= 0x100.

| Constant | Value | Sequence |
|----------|-------|----------|
| `XELP_KEYCODE_UP` | `0x00415B1BUL` | ESC [ A |
| `XELP_KEYCODE_DOWN` | `0x00425B1BUL` | ESC [ B |
| `XELP_KEYCODE_RIGHT` | `0x00435B1BUL` | ESC [ C |
| `XELP_KEYCODE_LEFT` | `0x00445B1BUL` | ESC [ D |
| `XELP_KEYCODE_HOME` | `0x00485B1BUL` | ESC [ H |
| `XELP_KEYCODE_END` | `0x00465B1BUL` | ESC [ F |
| `XELP_KEYCODE_INS` | `0x7E325B1BUL` | ESC [ 2 ~ |
| `XELP_KEYCODE_KDEL` | `0x7E335B1BUL` | ESC [ 3 ~ |
| `XELP_KEYCODE_PGUP` | `0x7E355B1BUL` | ESC [ 5 ~ |
| `XELP_KEYCODE_PGDN` | `0x7E365B1BUL` | ESC [ 6 ~ |

### Key code accessor macros

| Macro | Description |
|-------|-------------|
| `XELP_KC_B0(k)` | Extract byte 0 (bits 0-7) |
| `XELP_KC_B1(k)` | Extract byte 1 (bits 8-15) |
| `XELP_KC_B2(k)` | Extract byte 2 (bits 16-23) |
| `XELP_KC_B3(k)` | Extract byte 3 (bits 24-31) |
| `XELP_KC_IS_MULTI(k)` | True if key code is multi-byte (>= 0x100) |

## Constants

`XELP_VERSION` packs the version as `0x00MMmmpp`, so 0.4.4 is
`0x00000404`. Settings in this table are described in
[configuration.md](configuration.md).

| Constant | Value | Description |
|----------|-------|-------------|
| `XELP_VERSION` | 0x00000404 | Library version (32-bit hex: `0x00MMmmpp`) |
| `XELP_VER_MAJOR(v)` | | Extract major version byte |
| `XELP_VER_MINOR(v)` | | Extract minor version byte |
| `XELP_VER_PATCH(v)` | | Extract patch version byte |
| `XELP_CMDBUFSZ` | 64 | CLI input buffer size |
| `XELP_ARGVBUFSZ` | `XELP_CMDBUFSZ` | Scratch buffer size for `XelpBuf2Argv` |
| `XELP_ARGV_MAX` | 8 | Default max arguments for `XelpBuf2Argv` / `XELP_PARSE_ARGV` |
| `XELP_ENTER_LF` | 1 | Accept `\n` (0x0A) as ENTER in interactive input |
| `XELP_ENTER_CR` | 1 | Accept `\r` (0x0D) as ENTER in interactive input |
| `XELP_ESC_MAP` | `"n\x0A" "t\x09" ""` | Escape expansion table for quoted strings in `XelpBuf2Argv` |
| `XELP_HELP_CMD` | `"help"` | Command word answered by the built-in help |
| `XELP_HELP_MAXSTR` | 0 | Max bytes read from each help string (0 = no limit) |
| `XELP_HELP_PAD` | 16 | Column where help descriptions start (longest name, capped here, plus 2 spaces); 0 = tab |
| `XELP_ERR_FALLBACK` | 0 | `XelpErr` with no error callback: 0 drops, 1 uses normal output |
| `XELPNUM_MAX`, `XELPNUM_MIN`, `XELPUNUM_MAX` | `LONG_MAX`, `LONG_MIN`, `ULONG_MAX` | Range of the number types |
| `XELP_MODE_CLI` | 0x00 | CLI mode identifier |
| `XELP_MODE_KEY` | 0x01 | KEY mode identifier |
| `XELP_MODE_THR` | 0x02 | THRU mode identifier |
| `XELP_ECHO_NORMAL` | `'\0'` | Echo typed character as-is (default) |
| `XELP_ECHO_OFF` | `'\1'` | Suppress character echo entirely |

## Build Profiles

xelp is modular -- enable only what you need. Sizes are `.text` bytes of
`xelp.o` for xelp 0.4.3, from `make sizes` (`dev/size_profiles.sh`):
`arm-none-eabi-gcc -Os -mcpu=cortex-m0 -mthumb`, with every `XELP_ENABLE_*`
flag off except the ones named. The cross-architecture tables in the
README come from `make size-report` (plain `-mthumb`) and differ by a few
percent.

| Profile | .text (bytes) | Flags |
|---------|------------:|-------|
| KEY only | 468 | `XELP_ENABLE_KEY` |
| CLI only | 2036 | `XELP_ENABLE_CLI` |
| CLI + help | 2375 | + `XELP_ENABLE_HELP` |
| CLI + key | 2124 | CLI + `XELP_ENABLE_KEY` |
| CLI + help + key | 2810 | CLI + both |
| CLI + help + key + thru | 2842 | + `XELP_ENABLE_THR` |
| CLI + line edit | 2471 | CLI + `XELP_ENABLE_LINE_EDIT` |
| CLI + LE + help | 2814 | + `XELP_ENABLE_HELP` |
| CLI + LE + help + key | 3253 | + `XELP_ENABLE_KEY` |
| + thru | 3289 | + `XELP_ENABLE_THR` |
| + argv | 3630 | + `XELP_ENABLE_ARGV` |
| + number output | 3978 | + `XELP_ENABLE_NUMOUT` |
| + history (everything) | 4370 | + `XELP_ENABLE_HISTORY` |

Run `make sizes` to regenerate this table for your toolchain.

## Output Control

Two independent mechanisms control what an XELP instance sends to its
output function:

### Output Enable (`mOutEnable`)

Gates **all** normal output: `XelpOut`, `XelpPutc`, `XelpOutNum`, help,
prompt, character echo, backspace and redraw. Useful for silent scripting
or batch mode. The error callback is not muted.

| Macro | Description |
|-------|-------------|
| `XELP_SET_OUT_ENABLE(ths, val)` | Set output enable: 0 = mute, nonzero = normal |
| `XELP_GET_OUT_ENABLE(ths)` | Read current output-enable state |

Default after `XelpInit`: **1** (enabled).

### Echo Control (`mEchoChar`)

Controls the interactive editor's output, including redraw and cursor movement.
Command output, the submission LF, and the prompt use the separate ordinary
output gate. [Terminal output rules](terminal.md#echo-mask-and-mute)

| Macro | Description |
|-------|-------------|
| `XELP_SET_ECHO(ths, ch)` | Set echo mode: `XELP_ECHO_NORMAL`, `XELP_ECHO_OFF`, or a mask character |
| `XELP_GET_ECHO(ths)` | Read current echo character |

Values:
- `XELP_ECHO_NORMAL` (`'\0'`) -- echo the typed character (default)
- `XELP_ECHO_OFF` (`'\1'`) -- suppress echo entirely
- Any other character (e.g. `'*'`) -- echo that character instead

Default after `XelpInit`: `XELP_ECHO_NORMAL`.

For a complete masked input lifecycle, see the [terminal example](terminal.md#echo-mask-and-mute).

## C++ Wrapper: `XelpCLI` (XelpCLI.h)

`XelpCLI.h` is a portable C++11 wrapper over the C API. It includes only
`xelp.h` and uses no standard library, heap, exceptions, RTTI or
function-local statics, so it builds unchanged on POSIX, Arduino, ESP-IDF,
the Pico SDK and bare metal. A `XelpCLI` holds an `XELP` as its first
member. See also the [C++ guide](cpp-guide.md).

### Types

| Type | Description |
|------|-------------|
| `XelpCLI::Cmd` | Alias for `XELPCLIFuncMapEntry` |
| `XelpCLI::Key` | Alias for `XELPKeyFuncMapEntry` |
| `XelpCLI::UnknownFn` | `XELPRESULT (*)(XelpCLI& cli, const char* line, int len)` |

### Life cycle and context

| Member | Description |
|--------|-------------|
| `XelpCLI()` | Constructs an initialized console with no about text and no output |
| `XELPRESULT init(const char* about, XelpOutFn out, XelpOutFn err = nullptr)` | Initialize or fully reset the console and set its output callbacks. Returns `XELP_E_LAYOUT` (and binds nothing) if this file and `xelp.c` were built with different settings. On Arduino, `begin()` resets the console and binds a stream. |
| `XELPRESULT restart()` | Since 0.4.5. `XelpRestart`: a new session that keeps the setup |
| `XELPRESULT prompt()` | Since 0.4.5. `XelpPrompt`: print the prompt, for the first one |
| copy constructor, `operator=` | Copy with `XelpCopy`; output, hooks, tables and app pointer are copied as pointer values |
| `static XelpCLI& from(XELP* x)` | The console behind the `XELP*` a callback receives (a cast; `x` must belong to a live `XelpCLI`) |
| `XELP* raw()` | The underlying C instance |
| `void setAppPtr(void* p)`, `void* appPtr() const` | Application context, the same slot as `XELP_SET_APP_PTR`. `init()` clears it. |

### Tables and handlers

| Member | Description |
|--------|-------------|
| `void commands(const Cmd* table)` | Set the CLI table (pointer stored, no copy, no limit) |
| `void keys(const Key* table)` | Set the KEY table |
| `XELP_CMD_TABLE(table, entry, ...)` | Since 0.4.4. Declare a named `static constexpr Cmd` array and append its terminator. Requires `XELP_ENABLE_CLI`. |
| `XELP_CMD_TABLE_EXTERN(table, entry, ...)` | Since 0.4.5. The same, with external linkage (`extern constexpr`), for a table other files declare as `extern const XelpCLI::Cmd table[];` |
| `XELP_CMD(handler, name, help)` | Since 0.4.4. Constant-initializable CLI table entry for a named, non-overloaded handler. Accepts the argv forms below and raw `XELPRESULT fn(XELP*, const char*, int)` handlers. |
| `template <fn> static XELPRESULT cmd(XELP*, const char*, int)` | Table entry for `XELPRESULT fn(XelpCLI&, int argc, const char** argv)` or `void fn(...)` (reports `XELP_S_OK`). Needs `XELP_ENABLE_ARGV`. |
| `XELP_KEY_TABLE(table, entry, ...)` | Since 0.4.4. Declare a named `static constexpr Key` array and append its terminator. Requires `XELP_ENABLE_KEY`. |
| `XELP_KEY_TABLE_EXTERN(table, entry, ...)` | Since 0.4.5. The same, with external linkage |
| `XELP_KEY(handler, keycode, help)` | Since 0.4.4. Constant-initializable KEY table entry for a named, non-overloaded handler. Accepts `XELPRESULT` or `void fn(XelpCLI&, XELPKEYCODE)` and raw `XELPRESULT fn(XELP*, XELPKEYCODE)` handlers. |
| `template <fn> static XELPRESULT key(XELP*, XELPKEYCODE)` | Table entry for `fn(XelpCLI&, XELPKEYCODE)` |
| `void onUnknown(fn)` | Hook for unmatched commands: `UnknownFn`, or since 0.4.5 a C-signature `XELPRESULT fn(XELP*, const char*, int)`. Gets the raw line (not null-terminated); `nullptr` clears; the last registration wins |
| `void setDefaultCommandHandler(fn)` | The same hook as `onUnknown`, under the C name (`XELP_SET_FN_DEF_CLI`) |
| `void setDefaultKeyHandler(fn)` | C-signature default KEY handler |

For argv handlers, `XELP_CMD` uses `cmd<&fn>` to split the line with
`XelpBuf2Argv`. Exceeding `XELP_MAX_EASY_ARGV` arguments gives `XELP_E_ERR`.
Raw C and argv handlers can share a table.

In both table macros, `table` is the array name you choose. Supply at least
one entry and put commas between entries. The macro appends
`XELP_FUNC_ENTRY_LAST`. After initialization, pass the array to
`cli.commands(table)` or `cli.keys(table)` on either wrapper.

```cpp
static XELPRESULT cmd_led(XelpCLI& c, int argc, const char** argv) {
    XELPNUM n;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) {
        c.println("usage: led <n> on|off");
        return XELP_E_ERR;
    }
    led_set((int)n, XelpCLI::argIs(argv, argc, 2, "on"));
    return XELP_S_OK;                       /* lands in c.r0() */
}
XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_led, "led", "led <n> on|off")
);
```

### Callbacks

| Member | Description |
|--------|-------------|
| `setOutput(XelpOutFn)`, `setErrorOutput(XelpOutFn)` | Output and error functions. All callback setters are typed, so a wrong argument list does not compile; `nullptr` unbinds |
| `setBackspace(XelpBkspFn)` | Backspace callback |
| `setPassThru(XelpThruFn)` | Pass-through callback |
| `setModeChangeHandler(XelpModeFn)` | Mode-change callback |
| `setPrompt(const char*)` | This console's prompt, at any time; `init()` sets `XELP_CLI_PROMPT`, `nullptr` prints none ([TIO-21](terminal.md#the-prompt)) |

### Input

| Member | Description |
|--------|-------------|
| `XELPRESULT parseKey(char c)` | Feed one received byte |
| `XELPRESULT run(const char* script)`, `run(script, len)` | Run a script; returns the parser's status, each command's result is in `r0()` |
| `void discardInput()` | `XelpDiscardInput` |
| `XELPRESULT help()` | `XelpHelp` |

### Output, echo and errors

| Member | Description |
|--------|-------------|
| `print(const char*)`, `print(const char* s, int len)`, `print(char)` | Text; the span form prints exactly `len` bytes |
| `println(...)`, `println()` | Same, followed by `\n` |
| `print(int)`, `print(unsigned)`, and `XELPNUM`/`XELPUNUM` | Decimal integers (needs `XELP_ENABLE_NUMOUT`) |
| `printNum(XELPNUM v, int fmt = 0)`, `printUNum(XELPUNUM v, int fmt = 0)` | Formatted integers (`XELP_NUM_*` flags) |
| `echo(char mode)`, `echoMode()` | `XELP_ECHO_NORMAL`, `XELP_ECHO_OFF` or a mask character |
| `outputEnable(bool)`, `outputEnabled()` | Mute; the error channel is not muted |
| `err(const char*)` | Text to the error channel (`XelpErr`) |

Floating point is rejected at compile time. Use fixed units (tenths,
millivolts) or Arduino `Print`. Without `XELP_ENABLE_NUMOUT`, a number
passed to `print` does not compile, rather than printing as a character.

### Arguments and registers

| Member | Description |
|--------|-------------|
| `split(line, len, &argc, argv, maxargs)` | `XelpBuf2Argv` on a raw span |
| `static argNum(argv, argc, n, XELPNUM*)` | `XelpArgvNum` |
| `static argStr(argv, argc, n, const char**, int*)` | `XelpArgvStr` |
| `static bool argIs(argv, argc, n, const char* word)` | True when `argv[n]` exists and equals `word` |
| `r0()` | Last command result (read-only) |
| `r1()`, `r2()`, `r3()` | Registers (read and write) |

### Rules

These keep the wrapper free of allocation and safe to use from several
consoles.

- **One owner** - serialize all calls on one console (input, dispatch,
  copy, configuration, output). The wrapper has no locks and never blocks.
- **Static allocation** - consoles, tables and contexts are static or
  global. No `std::function`, containers, heap, exceptions, RTTI or
  function-local statics with run-time initialization. `make tests-cpp`
  checks this.
- **Lifetimes** - about text, prompt, tables and app context are stored by
  pointer and must outlive the console.
- **Raw spans** - the line passed to C handlers and `onUnknown` is not
  null-terminated and is valid only during the call.

## Arduino Layer: `XelpArduino` (XelpArduino.h)

`XelpArduino` is an Arduino `Print` bound to a `Stream`, built on a private
`XelpCLI`. Only Arduino code includes `XelpArduino.h`; it includes
`XelpCLI.h` itself.

| Member | Description |
|--------|-------------|
| `XELPRESULT begin(const char* about, Stream& s)` | Reset the console like `XelpCLI::init()` and bind a stream for input and output, with CR LF output on. Attach `setAppPtr()` after it. On `XELP_E_LAYOUT` (the sketch and the library built with different settings) it prints why on the stream. |
| `void poll()` | Read everything the stream has and feed it to the console |
| `void errOutput(Stream& s)` | Send `err()` / `XelpErr` text to a separate stream |
| `size_t write(uint8_t)` | Every `Print` overload ends here, through the console's output path (mute applies) |
| `static XelpArduino* from(XELP* x)` | The adapter behind `x`, or `nullptr` for a plain `XelpCLI` |
| `void crlf(bool)`, `bool crlfEnabled()` | Set or read normal-output CR LF conversion. On by default since 0.4.5; `begin()` turns it on. |
| `restart()` | `XelpCLI::restart()`, and resets the CR LF last-byte state; keeps the stream and the CR LF setting |
| `commands`, `keys`, `onUnknown`, `setAppPtr`, `appPtr`, `parseKey`, `run`, `prompt`, `discardInput`, `help`, `echo`, `outputEnable`, `err`, `printNum`, `printUNum`, `argNum`, `argStr`, `argIs`, `r0()`..`r3()` | Forward to the portable console |

`XELP_CMD` accepts `XELPRESULT` or `void` argv handlers with parameters
`(XelpArduino&, int argc, const char** argv)` or the portable `XelpCLI&`
form. `XELP_KEY` accepts key handlers taking `XelpArduino&` or `XelpCLI&`
and an `XELPKEYCODE`. A table that uses `XelpArduino&` handlers belongs on an `XelpArduino`.
On a plain `XelpCLI`, those entries return `XELP_E_ERR`. `onUnknown` accepts
raw-line handlers taking either wrapper reference.

```cpp
#include <XelpArduino.h>

XelpArduino usb;

static void cmd_temp(XelpArduino& c, int, const char**) {
    c.println(readTemp(), 2);
}
XELP_CMD_TABLE(kCmds,
    XELP_CMD(cmd_temp, "temp", "read sensor")
);

void setup() { Serial.begin(115200); usb.begin("My Device", Serial); usb.commands(kCmds); }
void loop()  { usb.poll(); }
```

Platform printing may allocate (`String`, `printf`), so keep it out of
interrupts.
