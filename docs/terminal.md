# Using a xelp terminal

xelp reads one byte at a time. Use it to edit and submit commands (**CLI**), run commands with a single key (**KEY**), or send keystrokes to a peripheral (**THR**). This guide describes what someone at the terminal sees and what an application can rely on. The [API reference](api-reference.md) covers script input, argument parsing, and numbers.

## The promise

Start with the same console state, build options, settings, and application callback behavior. Feed the same bytes in the same order, and xelp makes the same edits, dispatches the same commands, and emits the same core bytes over UART, USB, or BLE. A split escape sequence or CR LF pair behaves exactly as it would in a single packet. The decoder uses no timeout.

The application delivers bytes in order and handles loss and reconnects. The terminal controls what it sends for each key and whether it echoes input locally. The output sink controls any line-ending conversion. Use the same client and sink settings to reproduce a screen transcript across transports. [Output line endings](#line-endings) · [Recovering from lost bytes](#lost-bytes-reconnects-and-several-consoles)

## Connect a terminal

xelp works best with a terminal that sends each key as it is pressed and lets the device own the display. Other clients work too, with the settings below.

* **Character terminal** — Turn off local echo and leave xelp echo on. Choose a client that sends each key immediately and renders the bytes the device sends back. This is how you get xelp's editing, history, and immediate KEY and THR actions, including over BLE.
* **Line client with a received-output pane** — Edit in the client's input box and leave xelp echo on if you want the submitted text in the output pane. In Arduino Serial Monitor, choose Newline, Carriage return, or Both NL & CR with the default xelp build. A submission needs an enabled line ending to run.
* **Line client that shows sent text** — Set xelp echo off to avoid displaying input twice. xelp still sends its own newline on Enter, so a client that also advances the display locally can show an extra line break.

For interactive CLI editing, allow for two limits.

* **One screen row** — Leave enough columns for the prompt and the entire editable line without wrapping. The default buffer holds 63 input characters. The editor uses `\b` to move left within that row. Use a line client for local editing if the display cannot handle those movements.
* **Printable ASCII** — Each input character occupies one screen cell. See [the CLI input rules](#cli-typing-and-editing-a-line) for editing keys and other control bytes.

For port setup, see [Quick start by platform](quickstart.md), the [porting guide](porting.md) and the [USB plus BLE example](../examples/cpp/esp32-arduino-ble/README.md).

## How input flows

CLI may claim the LF of a CR LF pair before key decoding. For every other byte, the decoder assembles a key, xelp checks for an actual mode transition, and the current mode handles the remaining keys.

```
 bytes ──► decode keys ──► changes mode? ──yes──► switch (core prints nothing)
          (escape sequences)     │
                                  no
                                  ▼
              ┌───────────────────┼───────────────────┐
              ▼                   ▼                   ▼
             CLI                 KEY                 THR
        edit the line       run the key's       pass a single byte to
        Enter runs it       handler             the THR callback
```

* **Decode** - plain bytes are keys. Escape sequences (arrows, Home, End, Delete) are collected into one key. See [Keys xelp recognizes](#keys-xelp-recognizes).
* **Switch** — A decoded single-byte key can change modes before the current mode handles it.
* **Dispatch** - the key goes to the current mode.

## Build options

Each mode can be compiled in or out on its own, and every combination behaves according to this page. Most applications use only CLI, but KEY and THR are first-class modes, held to the same rules and tests.

**TIO-17 Building with modes on or off.**

| Option | Turns on | Notes |
| --- | --- | --- |
| `XELP_ENABLE_CLI` | CLI mode | the line, Enter, the prompt |
| `XELP_ENABLE_LINE_EDIT` | cursor keys, insert, Delete | requires CLI; turned off without it. Turn it off for append-only CLI. |
| `XELP_ENABLE_HISTORY` | Up and Down recall | needs line editing; turned off without it |
| `XELP_ENABLE_HELP` | the built-in `help` command and `XelpHelp` | lists CLI and KEY tables, aligned by `XELP_HELP_PAD` ([TIO-20](#help)) |
| `XELP_ENABLE_KEY` | KEY mode | single-key commands |
| `XELP_ENABLE_THR` | THR mode | pass-through to a peripheral |

* **Any combination compiles** - CLI, KEY and THR in any mix, with at least one of them on, builds cleanly with no warnings at the project's lint settings.
* **Starting mode** — In 0.4.2, `XelpInit()` (or the wrapper's initialization) selects the first compiled mode in the order CLI, KEY, THR. For a KEY-only device, initialize the instance, bind its key table or default handler, and feed the first real key. It is already in KEY. A THR-only device starts in THR and forwards input once its pass-through callback is bound.
* **A mode that is compiled out** - its switch key is an ordinary key, handled by the current mode.
* **Dependent options** - `xelpcfg.h` turns off `XELP_ENABLE_LINE_EDIT` and `XELP_ENABLE_ARGV` when CLI is off, and `XELP_ENABLE_HISTORY` when line editing is off, so an override that removes a base option still builds.
* **Tested across the combinations** - every combination of modes is built and tested, and each rule must pass in the builds listed for it in `tools/check_terminal_rules.py` (`REQUIRED`), which include builds without the default modes, not only the default build. `make io-contract` fails if a rule has no passing test in one of those builds. Not every rule's tests run in every combination; [Testing](testing.md#terminal-contract-tests) lists what each build covers.

## Modes (CLI, KEY, and THR)

A console is in one mode at a time. The default switch keys can take you from any mode to a different, available mode.

```
        Ctrl+P = CLI        Esc = KEY        Ctrl+T = THR
            (when the target mode is available)

   ┌──────────────┐     ┌──────────────┐     ┌──────────────┐
   │     CLI      │◄───►│     KEY      │◄───►│     THR      │
   │ type a line, │     │ one key runs │     │ bytes go to  │
   │ Enter runs it│     │ one command  │     │ a peripheral │
   └──────▲───────┘     └──────────────┘     └──────▲───────┘
          └─────────────────────────────────────────┘
```

**TIO-04 Switching modes.** A switch key changes the mode when the target is available and differs from the current mode.

| Key | Byte | Switches to | Available when |
| --- | --- | --- | --- |
| Ctrl+P | `0x10` | CLI | CLI is compiled in. A command table is optional. |
| Esc | `0x1b` | KEY | KEY is compiled in and there is a key table or a default key handler. Esc waits for lookahead. |
| Ctrl+T | `0x14` | THR | THR is compiled in and a pass-through callback is set. |

* **Switches are silent** — An actual transition leaves `r0` alone and sends no core output, including when returning to CLI. A configured mode-change callback runs once and can supply application feedback.
* **Only an actual transition consumes the key** — If the target is unavailable or already active, the decoded key follows the current mode's rules. For example, pressing Ctrl+T again in THR passes `0x14` to the peripheral.
* **A half-typed CLI line is kept** — On return, editing resumes at the same cursor position. The core sends no redraw. If intervening output has replaced the display, the application can discard the draft between input calls and print a fresh prompt.
* **Output during editing** — An application log message leaves the pending line and cursor in memory. If logs share the terminal, the application can queue them until the line ends, or discard the draft between input calls before printing the message and a fresh prompt.
* **Different keys** - `XELPKEY_CLI`, `XELPKEY_KEY` and `XELPKEY_THR` in `xelpcfg.h` change the switch keys.

**Switching from application code.** Use `XelpParseKey(ths, XELPKEY_THR)` in C or `cli.parseKey(XELPKEY_THR)` in C++ to request THR through the public API. This uses the same decoder and availability rules as a typed switch key, so install the pass-through callback first. A CLI command can make the switch itself. For a command such as `bridge uart2`, select UART2 in the application's port state before feeding the switch key. The user can press Ctrl+P to return to CLI.

```c
#include "xelp.h"

/* Register as "bridge" and install a pass-through callback. */
static XELPRESULT cmd_bridge(XELP *ths, const char *args, int len) {
    (void)args;
    (void)len;
    XelpOut(ths, "bridge on, Ctrl+P to return\n", 0);
    XelpParseKey(ths, XELPKEY_THR);
    return XELP_S_OK;
}
```

This nested call needs a compiler that gives each call its own parameters and locals, which every stack-based C compiler does. SDCC's 8051 small model without `--stack-auto` keeps them in fixed memory instead, so a call made from inside a handler overwrites the outer call's state. On such a build, have the handler record the request and let the owner loop feed the switch key after `XelpParseKey` returns:

```c
static XELPRESULT cmd_bridge(XELP *ths, const char *args, int len) {
    (void)args;
    (void)len;
    XelpOut(ths, "bridge on, Ctrl+P to return\n", 0);
    gBridgeRequested = 1;                    /* the owner loop switches */
    return XELP_S_OK;
}

/* owner loop, for each received byte c: switch before the next byte,
   unless it is the LF that completes the CR LF that ran the command */
if (gBridgeRequested && c != '\n') {
    gBridgeRequested = 0;
    XelpParseKey(&cli, XELPKEY_THR);
}
XelpParseKey(&cli, c);
```

The deferred switch differs from the nested one in two ways. The Enter has finished with CLI still active, so the CLI prints its prompt before THR starts. And the switch key is an input byte of its own: fed between a CR and its LF, it ends the CR LF pairing (TIO-03) and the LF is passed through to the peripheral, which is why the loop above lets that LF reach the CLI first. For `bridge\r\nAT\r\n` this sends `bridge\nbridge on, Ctrl+P to return\nxelp>` and passes `AT\r\n` through. xelp's own tests run both forms on host compilers; the 8051 build is compiled for size only.

With the default mapping, a fed `XELPKEY_KEY` waits for lookahead like a typed Esc. See the [escape sequence rules](#keys-xelp-recognizes) and the [bridge transcript](#what-enter-prints).

In this walkthrough, KEY has bindings for `1` and `2`. The right column describes console actions. Exact output bytes for the bridge example are listed under [What Enter prints](#what-enter-prints).

| What you type | What happens |
| --- | --- |
| `led o` in CLI | CLI holds a partial line. |
| Esc | xelp waits for the next byte. |
| `1`, then `2` | The pending Esc switches to KEY when `1` arrives. KEY dispatches `1`, then `2`, once each. |
| Ctrl+P | xelp returns silently to CLI with `led o` and its cursor still in the editor. |
| `n`, then Enter | CLI submits `led on`. |

**TIO-05 KEY mode.** A decoded key invokes its binding or the default handler. KEY has no line buffer of its own and generates no echo.

```
 key ──► key table, first entry for that key ──► its handler
             │ no entry
             ▼
         default key handler ──► if none: nothing sent, r0 = XELP_S_NOTFOUND
```

* **What reaches KEY** — Printable characters, CR, LF, Backspace, Tab, other control bytes, and dispatchable sequences such as `XELP_KEYCODE_UP`. A key that changes modes is consumed by the switch.
* **First match wins** - the table is searched in order, and the first entry for the key runs.
* **Result** — `r0` receives the matched or default handler's result, or `XELP_S_NOTFOUND` for an unbound key with no default handler.
* **Output** - xelp echoes nothing. Only the handler's own output appears, subject to mute.
* **Help** - `help` is a CLI command. In KEY mode, bind a key such as `?` to a handler that calls `XelpHelp`, which lists the key table too.

**TIO-18 THR mode.** THR forwards decoded single-byte keys unchanged to the pass-through callback. This includes CR, LF, Tab, Backspace, NUL and bytes above `0x7e`. A CR typed in THR leaves the following LF intact.

* **Mode changes and escape sequences** — An actual mode change consumes its switch key. The decoder consumes multibyte keys such as arrows as a unit. Send arbitrary binary data through an application-owned transport route when every byte must reach the peripheral.
* **Output** — THR generates no echo. The application decides how to deliver bytes coming back from the peripheral.
* **Result** — Forwarding bytes leaves `r0` unchanged unless the application callback writes it.

## CLI: typing and editing a line

In CLI mode you type a line at the prompt, and Enter runs it. What the editing keys do depends on how xelp was built.

| Build | Cursor keys, Delete | Up and Down |
| --- | --- | --- |
| Append-only (`XELP_ENABLE_LINE_EDIT` off) | ignored | ignored |
| Line editing without history | move and edit | ignored |
| Line editing and history (default) | move and edit | recall history |

```
 Line editing                          Append-only
 xelp> say h│llo                       xelp> say hllo│
       ◄ ► move the cursor                   typing always appends
       typing inserts at │                   Backspace deletes the last character
       Backspace deletes before │            arrows, Home, End, Delete are ignored
       Delete deletes at │
```

Here is a session correcting `hllo` to `hello`, with a device that has a `say` command. `│` is the cursor.

| What you do | The line |
| --- | --- |
| Type `say hllo` | `say hllo│` |
| Press Left three times | `say h│llo` |
| Type `e` | `say he│llo` |
| Press End | `say hello│` |
| Press Backspace | `say hell│` |
| Type `o` | `say hello│` |
| Press Enter | runs `say hello`, which prints `hello`, then the prompt |

**TIO-01 What CLI accepts.** Both editor builds store printable ASCII (`0x20` to `0x7e`). The decoded control keys in this guide act on the console. Tab, unbound controls and high bytes leave the line, display and capacity unchanged. Separate typed arguments with spaces.

**TIO-07 Editing keys.** The same decoded key behaves the same way on every transport. See [the supported byte sequences](#keys-xelp-recognizes) if a key on your terminal does something unexpected.

| Key | Line editing | Append-only |
| --- | --- | --- |
| Printable character | inserts at the cursor | appends |
| Backspace | deletes the character before the cursor | deletes the last character |
| Delete | deletes the character at the cursor | ignored |
| Left, Right | move one character | ignored |
| Home, End | move to the start or end | ignored |
| Up, Down | history, when compiled in | ignored |
| Enter | runs the line | runs the line |
| Ctrl+U (TIO-16) | clears the line | clears the line |

**TIO-09 Backspace and erase.** Both builds use the same display rules for Backspace at the end of the line.

* **Backspace bytes** — BS (`0x08`, Ctrl+H) and DEL (`0x7f`) both erase backward. Forward Delete has its own sequence (`ESC [ 3 ~`). In 0.4.1, BEL (`0x07`) also erased backward. In 0.4.2, CLI ignores BEL.
* **At the start of the line** - nothing happens. No bell, no bytes.
* **At the end of the line** — With visible echo and ordinary output enabled, xelp calls the backspace callback once, or sends `\b \b` (left, space, left) when none is set. A silent editor still deletes the character.
* **In the middle of the line** — Backspace moves left and redraws the tail. Forward Delete redraws from the cursor. Both use the editor's display rules. The callback handles tail Backspace and the cell-by-cell erase for append-only Ctrl+U.
* **Display support** — Remote line editing needs a terminal that moves left on `\b`. For append-only input on a display with a different erase operation, supply a backspace callback.

### Full line

**TIO-19 Full line.** In both CLI builds the buffer holds `XELP_CMDBUFSZ - 1` characters.

* **Typing past the end** - the extra character is dropped silently and the line is marked too long.
* **Enter on a too-long line** — Discard the line and set `r0` to `XELP_E_CMDBUFFULL`. The truncated text never runs or enters history.
* **Recovery** — Backspacing leaves the too-long mark in place. In either build, press Enter to discard the line and report the error, press Ctrl+U to clear it, or have the application call `XelpDiscardInput()`. With history enabled, recall can also replace the line with an intact entry. Returning to the original draft restores its too-long mark. Append-only input has no history recall.

**TIO-03 Enter.** With the default settings, CR, LF, and CR LF each count as one Enter.

* **CR LF is one Enter** — With both forms enabled, a CR that submits a CLI line consumes one immediately following LF from the input stream, even across packets or when that command switches modes. An intervening byte in that stream or an explicit input discard ends the pairing.
* **LF CR is two** — With both forms enabled, these are two independent input events. If CLI stays active, both submit.
* **CR in KEY or THR** — A CR handled as a key or passed through as data leaves any following LF intact.
* **Settings** — Define `XELP_ENTER_CR` or `XELP_ENTER_LF` to enable the respective byte. With neither defined, LF is Enter. [Configuration guide](configuration.md#enter-key-detection)

### What Enter prints

**TIO-12 What Enter prints.** CLI Enter sends LF first, then dispatches the line. It prints the instance's prompt (TIO-21) afterward if CLI is still active and ordinary output is enabled.

| Line at the prompt when you press Enter | New output, with the default prompt and CLI still active |
| --- | --- |
| `xelp>led on` | `\n`, the command's output, then `xelp>` |
| `xelp>` | `\nxelp>` |

* **Submission result** — Read `r0` with `XELP_R0(cli)` in C or `cli.r0()` in C++. CLI stores the last dispatch result. A line with no command, including an empty, spaces-only, or comment-only line, leaves `r0` unchanged. An overlong line sets `XELP_E_CMDBUFFULL` without dispatching. These submissions still send LF and the configured prompt when output is enabled.
* **Output settings apply at each step** — Echo-off still allows the submission LF. Mute applies when each byte would be sent, so a command can leave its initial LF visible and silence the prompt.
* **Command switches away from CLI** — The initial LF still belongs to the CLI submission. There is no trailing CLI prompt. If the submission used CR LF, the following LF stays with that submission and never reaches the new mode.
* **First prompt** — Initialization and mode switches are silent. The application can print the prompt at startup or on return to CLI, for example `XelpOut(&cli, cli.mpPrompt, 0)`. `XelpParse` dispatches a buffer of commands without automatic echo, history, or a prompt.

For the `bridge` command above, start in CLI with normal echo, raw LF output, no output from the mode-change callback, and a pass-through callback that captures bytes. These are the bytes sent after each input, independent of how the input is packetized.

| Input | Normal output | Passed to the peripheral |
| --- | --- | --- |
| `bridge\r` | `bridge\nbridge on, Ctrl+P to return\n` | none |
| `\n` | none | none |
| `AT\r\n` | none | `AT\r\n` |
| Ctrl+T | none | `\x14` |
| Ctrl+P | none | none, now back in CLI |

## Clearing a line

**TIO-16 Ctrl+U clears the line.** Press Ctrl+U (`0x15`) to start over at the same prompt. Both CLI builds empty the line, reset the cursor, clear the overflow and mask marks, and abandon the current history browse and its draft. The action preserves saved history, `r0`, and the configured echo setting. It runs no command.

* **Visible line editing** — Move left to the beginning of the line, overwrite the old cells with spaces, and move left to the beginning again. This erases the line without replaying its contents or printing a prompt.
* **Visible append-only editing** — Erase one cell at a time from the end using the backspace callback or `\b \b`.
* **Silent editing** — With echo off, mute, or an early return to normal echo on a masked line, the buffer clears without sending bytes or invoking the backspace callback. Clearing an empty line also sends no bytes.
* **Configuration** — `XELPKEY_KILL` sets the key. Undefine it in the configuration override to disable the action. KEY and THR handle the key as usual. Ctrl+C remains available to the application under the normal mode rules.

## History

History is compiled in with `XELP_ENABLE_HISTORY` and needs the line-editing build. Each console keeps its own fixed number of lines, `XELP_HIST_DEPTH` (default 4).

```
 saved:   [ led on ]  [ temp ]  [ led off ]  │ draft: "le│"
             oldest                 newest
                                     ▲ Up (1st)
                         ▲ Up (2nd)
             ▲ Up (3rd), further Up does nothing
   Down moves back toward newest; Down past newest restores "le│"
```

**TIO-10 How history works.**

* **What is saved** — A nonempty, intact line submitted in CLI, including unknown commands, unless the line is masked or identical to the newest saved entry.
* **Up** - the first Up saves the line you were typing as a draft and shows the newest entry. Each further Up shows an older one, and stops at the oldest.
* **Down** - shows a newer entry. Down past the newest brings back your draft, cursor at the end, with its too-long mark if it had one.
* **Recalled lines are editable** - change one and press Enter to run the changed line.
* **Nothing to recall** — Up at the oldest entry and Down when you are outside a browse send no bytes. With no saved history, both keys do nothing.
* **Echo off and mute** - lines are still saved and recalled, but recall sends nothing to the screen.
* **Without history** - Up and Down are ignored.

## Echo, mask and mute

Echo controls editor output. Mute silences ordinary output, including echo. Editing and command dispatch continue. Set the display policy before beginning a line so the local display and xelp's cursor stay in sync.

**TIO-08 What each setting sends.**

| Output | Echo normal | Mask, such as `*` | Echo off | Muted |
| --- | --- | --- | --- | --- |
| Typed or redrawn characters | the characters | the mask | nothing | nothing |
| Cursor moves and erase (`\b`, spaces) | sent | sent | nothing | nothing |
| LF after Enter, prompt, help, command output | sent | sent | sent | nothing |
| `XelpErr` to an error callback | sent | sent | sent | sent |

* **Echo normal** - `XELP_ECHO_NORMAL`, the default.
* **Mask** — Use a printable character, for example `XELP_SET_ECHO(cli, '*')` in C or `cli.echo('*')` in C++. Every character re-emitted from the buffer uses the mask. This includes Right, End, and the tail redrawn after mid-line insertion, Backspace, or forward Delete. Cursor movement and blank cells used for erasure still use ordinary `\b` and space bytes.
* **Echo off** — Use `XELP_ECHO_OFF` to suppress typed text, replay, cursor movements, erase bytes, and the backspace callback. The same edits still change the buffer and cursor. Echo-off alone preserves normal history behavior.
* **Mute** - `XELP_SET_OUT_ENABLE(cli, 0)` in C, `outputEnable(false)` in C++.

**TIO-11 Entering a secret.** Select a mask before the line starts. The current editor keeps its normal cursor and erase behavior, so Left, Right, Home, End and Backspace still work in a line-editing build. A line that accepts a character under a mask stays marked until submission, Ctrl+U, or input discard. Submitting while a mask is selected also excludes the line from history.

* **History** — While a mask is selected or the pending line is marked, Up and Down are no-ops. They save no draft, recall nothing, leave the editor and history unchanged, and send no bytes. Accepting masked text during a browse ends the browse and keeps the current line in the editor.
* **Changing echo before submission** — Echo-off makes editing silent. Returning to normal echo while the line is marked also makes editing silent until that line ends. In either case the line stays out of history. Subsequent lines use the selected echo setting.
* **Changes from a callback** — xelp checks echo and mute for every byte it sends, so a change made inside the output callback, partway through a redraw, applies from the next byte. A marked line stays hidden whatever the callback changes.
* **Application ownership** — The handler receives the original input span. Masking protects xelp's editor output and history. The application and the client own transport protection, local echo, logging, and any output generated by the handler. Keep client-side echo off for secret entry.

For example, type `login` and press Enter. The `login` command prints instructions, selects `*` and installs a table whose only command is `unlock`. Then type `unlock ` followed by your one-word alphanumeric code and press Enter. The whole line is masked from its first byte, including the command name, and stays out of history. The `unlock` handler restores the normal table and echo after it consumes the argument. To retype the masked line, press Ctrl+U and start again.

```c
#include "xelp.h"

/* Application function. The code is a span valid during the call. */
extern int check_code(XELP *ths, const char *code, int len);

extern const XELPCLIFuncMapEntry login_commands[];

/* Runs only from unlock_commands, which login installs. */
static XELPRESULT cmd_unlock(XELP *ths, const char *args, int len) {
    const char *code;
    int code_len;
    int ok;

    ok = XelpArgStr(args, len, 1, &code, &code_len) == XELP_S_OK
         && check_code(ths, code, code_len);
    XELP_SET_FN_CLI(*ths, login_commands);   /* back to the normal table */
    XELP_SET_ECHO(*ths, XELP_ECHO_NORMAL);
    XelpOut(ths, ok ? "Unlocked\n" : "Invalid code\n", 0);
    return ok ? XELP_S_OK : XELP_E_ERR;
}

/* The table for the masked line: unlock is the only command. */
static const XELPCLIFuncMapEntry unlock_commands[] = {
    { &cmd_unlock, "unlock", "check code" },
    XELP_FUNC_ENTRY_LAST
};

static XELPRESULT cmd_login(XELP *ths, const char *args, int len) {
    (void)args;
    (void)len;
    XelpOut(ths, "Type unlock followed by your code, then press Enter.\n", 0);
    XELP_SET_FN_CLI(*ths, unlock_commands);
    XELP_SET_ECHO(*ths, '*');
    return XELP_S_OK;
}

const XELPCLIFuncMapEntry login_commands[] = {
    { &cmd_login, "login", "enter a code" },
    XELP_FUNC_ENTRY_LAST
};
```

Install `login_commands` with `XELP_SET_FN_CLI(cli, login_commands)` after initialization. A typed C++ handler can select and restore echo with `cli.echo('*')` and `cli.echo(XELP_ECHO_NORMAL)`, and the table with `cli.commands()`.

* **Select the mask before typing a secret** - this protects the display from the first byte. At Enter, xelp skips history if a mask is selected or the pending line accepted input under a mask. It makes that decision before the handler runs. Typing `unlock 1234` without `login` echoes and saves the line like any ordinary command, even though `unlock` is unknown in the normal table. Keep secrets out of commands that can be typed in the normal state.
* **Retries** - a mistyped command while `unlock_commands` is installed leaves the mask and that table active, so the user can retry `unlock`. Keep any unknown-command messages generic during masked entry.
* **Cancelling** - if the application cancels the entry, discard pending input between input calls, then restore the normal table and echo.

**TIO-13 Output paths.** Ordinary output and errors are separate.

* **Ordinary output** - `XelpOut`, `XelpPutc`, number output, help, the prompt and the LF after Enter. Mute silences all of it.
* **Errors** - with an error callback set, `XelpErr` and `err()` always reach it, muted or not. With none set, `XELP_ERR_FALLBACK=0` drops the text and `=1` sends it as ordinary output, where mute applies.
* **Separate routes** — Direct application writes and bytes delivered to the THR callback follow their own output policy.
* **Arduino `Print::write`** - returns the count the console accepted. Whether the transport delivered them is up to the stream.

## Help

`help` (or a key bound to `XelpHelp`) lists the about text, then the KEY table and the CLI table, one command per line.

**TIO-20 Help layout.** Each line is the name, padding, the description and LF. Within a section, descriptions start two spaces past the longest name, so they line up. The column is capped at `XELP_HELP_PAD` (default 16): a longer name is followed by two spaces only. With `XELP_HELP_PAD` set to 0, a single tab separates name and description instead, as before 0.4.2.

```text
CLI functions
led         set an LED
brightness  set level
go          run
help        list commands
```

* **Each section on its own** - the KEY section pads to its longest key name (`?`, `Up`, `0xFF1234`), the CLI section to its longest command, including the built-in `help` line when it is listed.
* **Spaces, not tabs** - the padding is plain spaces, so it lines up on terminals and BLE apps that show a tab as one space or not at all. Width counts bytes; a name with multi-byte UTF-8 characters lines up a little short.
* **What it skips** - entries without a name are not listed and do not count toward the width, as in dispatch.
* **Output rules** - help is ordinary output: mute silences it, and the CR LF rule (TIO-14) applies to its line ends. `XELP_HELP_MAXSTR` bounds each string, and the width uses the bounded length.
* **Scripts that read help** - split each line at the first run of two or more spaces (or at the tab, with `XELP_HELP_PAD` 0).

## Line endings

xelp writes LF (`\n`) at the end of its own lines. Arduino's `Print::println()` writes CR LF. A raw terminal needs one convention on the whole port.

**TIO-14 Line endings on the wire.**

* **What xelp writes** - LF after Enter, in help, and in portable `XelpCLI::println()`. Everything else is sent exactly as the application wrote it.
* **Raw terminals that need CR LF** - put one filter at the output that adds CR before a bare LF and leaves an existing CR LF alone. Help, Enter and command output then agree.
* **Arduino** — The adapter converts on its normal output stream by default (since 0.4.5), so xelp's lines match `println()`. `begin()` turns it on; call `crlf(false)` after `begin()` for exact LF bytes. `crlfEnabled()` reports it. A CR LF split across two writes stays one CR LF. Rebinding the stream or changing the setting resets the previous-byte state. Muted output does not advance it. A separately bound error stream keeps its own byte policy.
* **C and portable C++** - do the same in the [port's output callback](porting.md#optional-crlf-output), with the last-byte state in the port's context.
* **Exact-byte protocols** - leave conversion off.

With prompt `> ` and a `go` command that prints `ok\n`, type `gox` and press Backspace. The erase bytes remove the displayed `x` and the buffer now contains `go`. Press Enter to run it. The captures start after the initial prompt has already been drawn, and the console uses its default erase bytes.

| Configuration | Bytes sent |
| --- | --- |
| Normal echo | `gox\b \b\nok\n> ` |
| Normal echo, CR LF filter | `gox\b \b\r\nok\r\n> ` |
| Echo off | `\nok\n> ` |
| Muted | none. `go` still runs. |

With line editing and a `*` mask, typing `abc`, then Left, then Right sends `***\b*`. These results are the same on UART, USB and BLE. A CR and LF in separate BLE packets give the same bytes as a serial CR LF.

## Keys xelp recognizes

The table lists the cursor sequences xelp recognizes. The decoder consumes complete CSI and SS3 sequences as units. Other escape protocols and terminal behaviors are outside this keyboard subset.

**TIO-02 Escape sequences.**

| Key | Bytes |
| --- | --- |
| Up, Down, Right, Left | `ESC [ A`, `ESC [ B`, `ESC [ C`, `ESC [ D`, or `ESC O A`, `ESC O B`, `ESC O C`, `ESC O D` |
| Home | `ESC [ H`, `ESC O H`, `ESC [ 1 ~`, `ESC [ 7 ~` |
| End | `ESC [ F`, `ESC O F`, `ESC [ 4 ~`, `ESC [ 8 ~` |
| Delete | `ESC [ 3 ~` |
| Insert, Page Up, Page Down | `ESC [ 2 ~`, `ESC [ 5 ~`, `ESC [ 6 ~` (available for KEY bindings) |

* **Bare Esc waits** — If Esc is the last byte received, it stays pending. Neither time nor a packet boundary resolves it. A subsequent `[` or `O` starts a sequence. Any other byte resolves Esc first. For example, in CLI or THR with KEY available, `Esc` followed by `a` switches to KEY, then dispatches `a` there exactly once. Input discard clears a pending Esc silently without switching modes.
* **CSI (`ESC [`)** — Consume bytes `0x20` to `0x3f` until a final byte `0x40` to `0x7e`. Complete sequences of up to four bytes keep their packed keycodes in KEY, including the numeric Home and End aliases, which act as Home and End in CLI. Longer CSI keys are consumed and ignored, including their final byte.
* **SS3 (`ESC O`)** — Consume one printable suffix. The listed sequences map to the corresponding arrow, Home or End keycodes. Other printable suffixes are ignored with their prefix.
* **Broken sequences** — A byte that cannot belong to an in-progress CSI or SS3 sequence cancels the prefix. xelp handles that byte once as fresh input. For example, `ESC [ Ctrl+U` in CLI clears the line, and `ESC [ Ctrl+T` can switch to THR. A *bare* Esc follows the lookahead rule above, so `Esc Ctrl+U` can switch to KEY before Ctrl+U is handled.

### The prompt

**TIO-21 The prompt.** Each instance has its own prompt. `XelpInit` sets it to `XELP_CLI_PROMPT` (default `xelp>`), and the CLI prints whatever the instance's prompt is at that moment.

* **Set it any time** - `XELP_SET_VAL_CLI_PROMPT(cli, "ser1>")` in C, `cli.setPrompt("ser1>")` in C++, or assign `cli.mpPrompt` directly. The new prompt shows at the next prompt, including the one after the command that set it.
* **Per console** - two consoles can show `ser1>` and `ble>` from one command table, and a command can change its own console's prompt, for example to `xelp-admin>` after a login. Other consoles keep theirs.
* **Stored by pointer** - the string is not copied. It must be null-terminated and stay valid while it is the prompt. A null pointer or `""` prints no prompt.
* **Copies and init** - `XelpCopy` and `XelpRestart` keep the instance's prompt; `XelpInit`, `init()` and `begin()` restore the default.
* **The first prompt** - `XelpPrompt` (`prompt()` in C++) prints the prompt the way Enter does: in CLI mode only, through the ordinary output (mute applies), and nothing for a null or empty prompt. It leaves the pending line, history and `r0` alone. Call it once output is bound, instead of feeding a fake Enter.
* **Without a prompt** - `#undef XELP_CLI_PROMPT` in `xelp_ovr.h` builds with no prompt: Enter omits the prompt (the LF and any command output still go out), and the setters do not compile. A build without CLI never prints a prompt, but keeps the field and setters, as 0.4.2 did, so setup code shared with CLI builds still compiles.

| Input, `a` and `b` sharing one table | Output on `a` | Output on `b` |
| --- | --- | --- |
| `a`: prompt `ser1>`, `b`: prompt `ble>`, Enter on each | `\nser1>` | `\nble>` |
| `a`: `su` (a command that sets `xelp-admin>`), Enter | `su\nxelp-admin>` | none |

In 0.4.2 and earlier the default build always printed `XELP_CLI_PROMPT` and ignored the setter unless `xelp_ovr.h` set `XELP_CLI_PROMPT` to `(ths->mpPrompt)`. That setting still compiles, and the instance then starts with no prompt until one is set; it is no longer needed.

## Lost bytes, reconnects and several consoles

These rules are for the port code that feeds xelp.

**TIO-06 Feeding input and recovering.**

* **Feed bytes in order** — Make one synchronous call to `XelpParseKey` or `parseKey` per byte. A partial key carries over to the next packet. The port queues bytes that arrive while the owner is busy, including while a command runs. A dropped byte in that queue is stream loss, distinct from the CLI line reaching its capacity (TIO-19).
* **Read command status from `r0`** — `XelpParseKey` returns `XELP_S_OK` for processing a byte, including bytes that complete no key or dispatch. Use `r0` for dispatch results and CLI line overflow.
* **After lost bytes** — Drop the damaged input through a known boundary. For CLI, discard through the affected line's terminator, including its paired LF if present. With CLI built in, call `XelpDiscardInput()` or `discardInput()` between input calls before feeding new bytes. In any build, `XelpRestart()` also drops the damaged input.
* **What discard clears** - the line, pending escape and CR LF state, the mask mark, the too-long mark and any history browse. It sends nothing.
* **What discard keeps** - saved history, mode, settings and registers. The application can print a fresh prompt.
* **A new connection or a new user** — Call `XelpRestart()` or `restart()` between input calls. It starts a fresh session on the configured instance: what the remote user can change from the keyboard is reset, and what only the application's code sets is kept. It sends nothing.
  * **Cleared** - the line, pending escape and CR LF state, history and its saved draft, the registers, and an echo mask (a mask guards one line, so it never carries over to the next user).
  * **Restored** - the build's starting mode (CLI, else KEY, else THR). The mode-change callback runs only if the mode changes.
  * **Kept** - tables, default handlers, callbacks, prompt, about text, application pointer, mute and echo off. On Arduino the stream and the CR LF setting are kept too, and the last-byte state is reset. State the application set for a session, such as mute for a data stream, is the application's to undo.

**TIO-15 Several consoles.**

* **One instance per console, one owner** — Serialize all calls on an instance. An ISR or fault handler that could interrupt its owner queues input or a recovery request for later. A dedicated interrupt-owned console can run in that context if its callbacks are safe there and access to its instance remains serialized. Running two instances in two contexts at once also needs reentrant code generation: with SDCC's 8051 small model, build with `--stack-auto` or keep every instance in one context (see [Porting: 8051](porting.md#8051-sdcc)).
* **From a command handler** — A handler can send output and change echo, mute, and tables. The mode-key call in TIO-04 is a specific use of `XelpParseKey`. Feed ordinary input and perform discard, copy, or initialization between input calls, after the handler returns.
* **Sharing** - consoles can share a const command table and callback functions. A callback finds its port through the instance's application pointer, attached after init or `begin()`.
* **Copies** - a copy keeps the logical state and the borrowed bindings until they are rebound. An Arduino copy keeps its CR LF setting with fresh last-byte state.
* **Separate history** - restart the instance (`XelpRestart`) when a new peer should not see the previous peer's history.
* **Shared output** - if two consoles share one physical output, serialize access and convert line endings once, at that output.

## Keeping this contract

This page is the public reference for terminal behavior. The [implementation plan](../dev/0.4.2-notes/xelp-0.4.2-plan.md) tracks the work to bring 0.4.2 into conformance.

* **Stable IDs** - a rule's ID never changes and is never reused. A rule that is dropped stays here, marked with the version that retired it.
* **Tests by ID** — Every active rule maps to a test or build fixture. Test assertions start with the rule ID, and `REQUIRED` in `tools/check_terminal_rules.py` names the builds each rule must pass in. Verify the applicable profiles and public wrapper entry points, using exact input and output bytes, callback order, and `r0` where relevant. Check transport chunking at ingress and line-ending conversion at the sink.
* **Change the page and the code together** - a pull request that changes terminal behavior updates this page in the same change. CHANGELOG.md lists the change under "Behavior changes" with the rule ID.
* **One copy** - other docs link here instead of restating these rules.

## Rule index

Each rule ID points to its section on this page.

| ID | Rule | Section |
| --- | --- | --- |
| TIO-01 | CLI accepts printable ASCII only | [CLI](#cli-typing-and-editing-a-line) |
| TIO-02 | Escape sequences | [Keys](#keys-xelp-recognizes) |
| TIO-03 | Enter: CR, LF, CR LF | [CLI](#cli-typing-and-editing-a-line) |
| TIO-04 | Switching modes | [Modes](#modes-cli-key-and-thr) |
| TIO-05 | KEY mode | [Modes](#modes-cli-key-and-thr) |
| TIO-06 | Feeding input and recovering | [Lost bytes](#lost-bytes-reconnects-and-several-consoles) |
| TIO-07 | Editing keys | [CLI](#cli-typing-and-editing-a-line) |
| TIO-08 | Echo, mask and mute | [Echo](#echo-mask-and-mute) |
| TIO-09 | Backspace and erase | [CLI](#cli-typing-and-editing-a-line) |
| TIO-10 | History | [History](#history) |
| TIO-11 | Entering a secret | [Echo](#echo-mask-and-mute) |
| TIO-12 | What Enter prints | [What Enter prints](#what-enter-prints) |
| TIO-13 | Output paths | [Echo](#echo-mask-and-mute) |
| TIO-14 | Line endings | [Line endings](#line-endings) |
| TIO-15 | Several consoles | [Lost bytes](#lost-bytes-reconnects-and-several-consoles) |
| TIO-16 | Ctrl+U clears the line | [Clearing a line](#clearing-a-line) |
| TIO-17 | Building with modes on or off | [Build options](#build-options) |
| TIO-18 | THR mode | [Modes](#modes-cli-key-and-thr) |
| TIO-19 | Full line and overflow recovery | [Full line](#full-line) |
| TIO-20 | Help layout | [Help](#help) |
| TIO-21 | The prompt | [The prompt](#the-prompt) |
