# xelp 0.4.2: Architecture, Terminal I/O Contract, and Concrete Fix Plan

Reviewed on `release-0.4.2` (`fe88dde`), incorporating the codebase audit (`src/xelp.c`, `src/xelp.h`, `src/xelpcfg.h`, `src/XelpCLI.h`, `src/XelpArduino.h`) and the decisions settled for `0.4.2`: full line editing preserved under masks, silent mode switches by default, full CSI sequence consumption in the key accumulator, and opt-in `crlf(bool)` on `XelpArduino`.

---

## Core Design Principle for 0.4.2

`xelp` is a freestanding C89 line discipline (~3–5 KB) built for multi-instance, zero-allocation embedded systems. Its defining invariant is: **compile-time build profiles decide *which features exist*, never *how existing features behave*.**

A user typing at a serial or BLE terminal should experience the exact same byte-level rules for printable input, escape sequences, backspace erasure, masking, mute, and line endings regardless of whether `XELP_ENABLE_LINE_EDIT` is compiled in, how the transport chunks incoming packets, or which C/C++ wrapper they use.

---

## 1. Issue #29 — Echo, Mask, Mute, and History Contract

### Root Causes in `0.4.1`

1. **Clear-text leak on `Right` and `End` (`src/xelp.c` `_xelpCursorMove`):** Advancing the cursor calls `_CURSOR(*ths->mCur)`. `_xelp_cursor()` checks `mEchoChar != XELP_ECHO_OFF` and emits `*ths->mCur` directly, bypassing mask substitution and printing buffered plaintext characters to the wire.
2. **Clear-text leak via history ring and stash (`src/xelp.c` `_xelpHistSave`, `_xelpHistRecall`):**
* `_xelpHistSave()` copies every non-empty submitted line into `mHistBuf` regardless of `mEchoChar`. Once normal echo is restored, `Up` replays the secret in clear text.
* Pressing `Up` while typing a masked or echo-off line copies the in-progress buffer into `mHistSaved`; restoring normal echo and pressing `Down` past the newest entry replays `mHistSaved` in the clear.


3. **Profile split-brain on Backspace (`src/xelp.c` `XelpParseKey`):**
* Append-only CLI (`#ifndef XELP_ENABLE_LINE_EDIT`) calls `mpfBksp(ths)` whenever `mOutEnable` is nonzero—even under `XELP_ECHO_OFF` (leaking keystroke deletions)—and emits nothing at all when `mpfBksp` is unset.
* Line-editing CLI (`#ifdef XELP_ENABLE_LINE_EDIT`) never calls `mpfBksp`, even when deleting the last character at the tail of the line.


4. **Profile split-brain on non-printable bytes (`src/xelp.c` `XelpParseKey`):**
* Line-editing CLI filters printable input to `0x20..0x7E` and silently drops control characters (`TAB`, `CTRL-C`, etc.) and high bytes (`0x80..0xFF`).
* Append-only CLI stores and echoes every non-ENTER, non-backspace byte unconditionally, creating silent behavioral divergence between profiles.


5. **Broken synchronous password example (`docs/api-reference.md`):** The documented `cmd_pass` sample sets `XELP_SET_ECHO(*ths, '*')` and immediately resets `XELP_ECHO_NORMAL` inside the same command handler, which never masks interactive input.

### Concrete Recommendations

* **Keep full cursor editing active under a mask (`*`):**
* **Change:** In `_xelpCursorMove()`, route right-advancing character replay through `_ECHO(*ths->mCur)` instead of `_CURSOR(*ths->mCur)`. Keep `Left` and `Home` on `_CURSOR('\b')`.
* **Reasoning:** Full mid-line cursor editing (`Left`, `Right`, `Home`, `End`, `Delete`, mid-line insert) is a core promise of `xelp`. Routing `Right`/`End` through `_ECHO` emits the mask character (`*`) when masked, emits nothing when `XELP_ECHO_OFF`, and respects `mOutEnable`, eliminating the leak without crippling password editing UX.


* **Latch line privacy in `mLineOver` (zero extra struct RAM):**
* **Change:** Reuse an unused bit in `ths->mLineOver` (e.g., bit 2 = current line is private; bit 3 = stashed `mHistSaved` line is private). Set bit 2 whenever a character is typed while `mEchoChar != XELP_ECHO_NORMAL`, or when `XELP_SET_ECHO` is switched to non-normal mid-line. Clear bit 2 at ENTER reset and in `XelpDiscardInput()`.
* **Reasoning:** Latching privacy on the line guarantees that even if an application restores `XELP_ECHO_NORMAL` mid-line before ENTER, buffered secret characters are never replayed in clear text on subsequent cursor moves or redraws, and the line is still barred from history upon submission.


* **Exclude private lines from both history buffers:**
* **Change:** In `_xelpHistSave()`, skip saving to `mHistBuf` if `mEchoChar != XELP_ECHO_NORMAL` or the line's privacy bit is set. In `_xelpHistRecall()`, return immediately without touching `mHistSaved` when `mEchoChar != XELP_ECHO_NORMAL` or the current line is private.
* **Reasoning:** Treats both masked entry (`'*'`) and hidden entry (`XELP_ECHO_OFF`) as confidential. Prevents secrets from entering `mHistBuf` or leaking into `mHistSaved` via `Up`/`Down` navigation. Mute (`mOutEnable == 0`) alone remains an output gate for silent batch/scripting and continues to record history normally.


* **Unify tail backspace across both CLI profiles via one static helper (`_xelpEraseCell`):**
* **Change:** Introduce `static void _xelpEraseCell(XELP *ths)`: if `!ths->mOutEnable || ths->mEchoChar == XELP_ECHO_OFF`, return; if `ths->mpfBksp`, call `ths->mpfBksp(ths)`; otherwise emit `\b \b` via `_PUTC`. Call `_xelpEraseCell(ths)` on BS/BKSP/DEL in the append-only build, and in the line-editing build when deleting at the end of the line (`ths->mCur == ths->mCmdXB.p`). Mid-line backspace and forward `Delete` continue to use cursor positioning and `_xelpRedrawFromCursor()`.
* **Reasoning:** Gives `XelpBkspFn` one clear, identical job across all build profiles—erasing one terminal cell at the end of the line—while honoring `XELP_ECHO_OFF` and `mute`, and providing a working default `\b \b` eraser in append-only builds when no callback is registered.


* **Keep the post-ENTER `\n` as submission output (not echo):**
* **Change:** Preserve `_PUTC(XELPKEY_ENTER)` followed by `XELP_CLI_PROMPT` in `_xelpHandleEnter()`, gated by `mOutEnable` (mute) and independent of `mEchoChar`.
* **Reasoning:** `getpass()`-style secret entry on character terminals requires advancing to a new line before printing the next prompt; existing unit tests and downstream consumers (such as Firebrat's BLE console) rely on this behavior.


* **Align append-only printable byte filtering with line editing:**
* **Change:** In the append-only branch of `XelpParseKey()`, accept only `ch >= 0x20 && ch <= 0x7E` for buffer insertion and echo, silently dropping other control bytes and high bytes (`0x80..0xFF`), matching the line-editing branch.
* **Reasoning:** Ensures identical input acceptance rules across all CLI profiles.



---

## 2. Issue #28 — Output Line Endings (`LF` vs `CRLF`)

### Root Causes in `0.4.1`

`xelp` emits `\n` (`LF`) for ENTER (`XELPKEY_ENTER`), `XelpHelp()`, and `XelpCLI::println()`, whereas Arduino's `Print::println()` emits `\r\n` (`CRLF`) through `XelpArduino::write(uint8_t)` $\rightarrow$ `XelpPutc()`. On raw serial terminals (`screen`, `minicom`, `picocom`, BLE UART), mixing `\n` and `\r\n` causes staircase formatting unless the transport normalizes line endings.

### Concrete Recommendations

* **Keep the C core strictly on `\n` (`LF`):**
* **Change:** Do not add an `XELP_EOL` macro or output state machine inside `src/xelp.c`.
* **Reasoning:** Keeping `xelp.c` byte-transparent preserves zero RAM/code overhead on 8/16-bit targets, avoids double-CR bugs (`\r\r\n`) when upper layers like Arduino `Print` already emit `\r\n`, and keeps `XELP_ENTER_CR` / `XELP_ENTER_LF` strictly scoped to receive-side input detection.


* **Document the C sink-level CRLF filter in `docs/porting.md`:**
* **Change:** Add a copy-ready `out(XELP *ths, char c)` example using `XELP_GET_APP_PTR(*ths)` to store `char last_out`: when `c == '\n' && last_out != '\r'`, emit `'\r'` before `'\n'`.
* **Reasoning:** Keeps line-ending translation per-transport (e.g., raw UART gets CRLF while a binary/packet port stays raw LF) without touching `XELP` core state.


* **Add opt-in `crlf(bool)` to `XelpArduino` (`src/XelpArduino.h`):**
* **Change:** Add `void crlf(bool on)` and `bool crlfEnabled() const` (default `false`, reset to `false` in `begin()`, preserved across copy/assignment) with `char m_lastOut` per instance. In `XelpArduino::_out()`, when `m_crlf` is enabled and `c == '\n' && m_lastOut != '\r'`, write `'\r'` to `m_stream` before `c`, then update `m_lastOut = c`. Keep `_errOut` byte-transparent.
* **Reasoning:** Defaulting to `false` preserves exact byte compatibility for existing sketches and C++ stub tests, while `usb.crlf(true)` cleanly normalizes core `\n`, `XelpCLI::println()`, and `Print::println()` `\r\n` to uniform `\r\n` without doubling `\r`.



---

## 3. Input Key Accumulator & Mode Switch Refinements (`src/xelp.c`)

### Root Causes in `0.4.1`

1. **Multi-byte CSI sequence overflow (`src/xelp.c` `_xelpKeyAccum`):** `_xelpKeyAccum()` stops after 4 bytes (`case 4:`). Standard sequences longer than 4 bytes—such as `F5` (`ESC [ 1 5 ~`, 5 bytes) or `Ctrl+Right` (`ESC [ 1 ; 5 C`, 6 bytes)—terminate mid-sequence on byte 4, leaking the trailing `'~'` or `'5C'` into the CLI line buffer or firing unintended single-key commands in `KEY` mode.
2. **Mode switch feedback (`src/xelp.c` `XelpParseKey`):** Switching modes via `CTRL-P`, `ESC`, or `CTRL-T` invokes `mpfEditModeChg` (if set) and emits no bytes by default.

### Concrete Recommendations

* **Consume full CSI sequences up to the final byte (`0x40..0x7E`):**
* **Change:** Update `_xelpKeyAccum()` so once `ESC [` is recognized, parameter bytes (`0x20..0x3F`, covering digits and `;`) keep the accumulator in CSI mode until a final byte in `0x40..0x7E` arrives (or an invalid byte aborts). Pack the first 4 bytes into `mKeyAccum` as today (preserving all existing `XELP_KEYCODE_*` constants) and cap `mKeyLen` at 4 while a CSI-active bit tracks ongoing parameter bytes.
* **Reasoning:** Completely prevents multi-byte function keys and modified arrow keys (`Ctrl`/`Alt`/`Shift` + Arrow) from spilling garbage characters into the CLI or `KEY` mode, using only 1 state bit and ~12 bytes of code.


* **Keep mode switches silent by default, with optional compile-time prompt/echo hook:**
* **Change:** Keep `XelpParseKey()` silent on mode transitions by default (relying on `mpfEditModeChg` for custom banners), and optionally guard a compile-time convenience flag in `xelpcfg.h` (e.g., `#ifndef XELP_MODE_SWITCH_PROMPT` / `0`) if applications want automatic `\n` + `XELP_CLI_PROMPT` emission when entering `XELP_MODE_CLI`.
* **Reasoning:** Preserves zero-surprise byte output for existing tests and custom `mpfEditModeChg` handlers while giving terminal users a zero-code option to re-display the prompt upon returning from `KEY` or `THR` mode.



---

## 4. Canonical Output & Terminal I/O Matrix (for Documentation)

Consolidate all terminal I/O rules into one canonical section (**"Terminal I/O & Output Control"**) in `docs/api-reference.md` (and `pages/api-reference.html`), and replace duplicate or contradictory paragraphs across `docs/porting.md`, `docs/cpp-guide.md`, `docs/tutorial.md`, `docs/configuration.md`, `AGENTS.md`, `llms.txt`, and `pages/*.html` with direct links.

| Output Category | `XELP_ECHO_NORMAL` (`'\0'`) | Mask (`'*'`, etc.) | `XELP_ECHO_OFF` (`'\1'`) | Muted (`mOutEnable == 0`) |
| --- | --- | --- | --- | --- |
| **Typed chars, `Right`/`End` replay, mid-line redraw** | Emits actual character | Emits mask character | Suppressed | Suppressed |
| **Cursor left (`\b`), tail erase (`mpfBksp` or `\b \b`)** | Emitted | Emitted | Suppressed | Suppressed |
| **Submission `\n` after ENTER, `XELP_CLI_PROMPT**` | Emitted (`\n` + prompt) | Emitted (`\n` + prompt) | Emitted (`\n` + prompt) | Suppressed |
| **`XelpOut`, `XelpPutc`, `XelpOutNum`, `XelpHelp**` | Emitted | Emitted | Emitted | Suppressed |
| **History (`mHistBuf` save & `Up`/`Down` recall)** | Enabled | Disabled & excluded | Disabled & excluded | Save enabled; recall suppressed |
| **Error channel (`XelpErr` via `mpfErr`)** | Emitted | Emitted | Emitted | **Emitted** (ignores mute) |

### Additional Documentation Fixes

* **Replace `cmd_pass` in `docs/api-reference.md`:** Show the two-step asynchronous state pattern—a command (or application state) sets `XELP_SET_ECHO(*ths, '*')` and returns; the next submitted line is read in the handler/default handler and `XELP_SET_ECHO(*ths, XELP_ECHO_NORMAL)` is restored before returning.
* **Fix `docs/cpp-guide.md` bitwise-OR typo:** Replace `echo(XELP_ECHO_OFF | '*')` with separate calls (`cli.echo(XELP_ECHO_OFF)` and `cli.echo('*')`).
* **Document Arduino Serial Monitor setup:** Note in `docs/cpp-guide.md` and Arduino examples that Serial Monitor requires line endings set to Newline, Carriage Return, or Both NL & CR, and that `crlf(true)` should be enabled when connecting `XelpArduino` to a raw character terminal.
* **Clean up stale comment in `tools/release.sh` (line 1171):** Update the outdated `--branch <tag>` comment to match current `gh run list` logic.

---

## 5. Verification & Acceptance Test Matrix

All C tests must pass under both default (`XELP_ENABLE_LINE_EDIT=1`) and append-only (`make tests-profiles`) configurations, as well as `-funsigned-char` and ASan/UBSan (`make tests-sanitize`):

1. **Mask Leak & Line Editing (`tests/xelp_unit_tests.c`):**
* Type `"secret"` under `'*'`, move `Left` 3, `Right` 3, `Home`, `End`, insert mid-line, and `Delete` $\rightarrow$ assert exact wire output contains only `'*'`, `'\b'`, and `' '` (zero plaintext bytes), while the command handler receives `"secret"`.
* Switch `XELP_SET_ECHO(..., XELP_ECHO_NORMAL)` mid-line before ENTER $\rightarrow$ assert buffered secret characters remain masked/hidden until ENTER, and normal echo resumes on the next line.


2. **History Privacy (`tests/xelp_unit_tests.c`):**
* Submit lines under `'*'` and `XELP_ECHO_OFF`, restore `XELP_ECHO_NORMAL`, and press `Up` $\rightarrow$ assert neither secret appears.
* Type a partial secret under `'*'` or `XELP_ECHO_OFF`, press `Up` and `Down`, restore `XELP_ECHO_NORMAL`, and press `Down` $\rightarrow$ assert `mHistSaved` was never populated with the secret.


3. **Backspace & Non-Printable Parity (`tests/xelp_unit_tests.c`):**
* Assert `mpfBksp` call counts and `\b \b` fallback bytes match across `line-editing` and `append-only` builds for normal, masked, `XELP_ECHO_OFF` (0 calls, 0 bytes), empty-line backspace (0 calls, 0 bytes), and muted states.
* Assert `TAB` and `0x80..0xFF` bytes are ignored in both profiles.


4. **CSI Accumulation & Packet Chunking (`tests/xelp_unit_tests.c`):**
* Feed `F5` (`ESC [ 1 5 ~`) and `Ctrl+Right` (`ESC [ 1 ; 5 C`) in CLI and KEY modes $\rightarrow$ assert sequences are consumed cleanly with no `'~'` or `'5C'` leakage.
* Replay multi-byte sequences and CRLF inputs split 1 byte at a time and in multi-byte chunks $\rightarrow$ assert identical output.


5. **C++ & Arduino CRLF Normalization (`tests/xelp_cpp_tests.cpp`):**
* Verify `XelpCLI` echo/mask/mute behavior matches C.
* Verify `XelpArduino` with `crlf(false)` (default) emits `\n` from core and `\r\n` from `Print::println()`, while `crlf(true)` normalizes core `\n`, `XelpHelp()`, `Print::println()`, split `\r`+`\n` writes, and consecutive `\n\n` to clean `\r\n` without `\r\r\n` doubling.


---
# other feedback

With `Firebrat` running multiple concurrent `XELP` instances across **Serial, Wi-Fi, and BLE**, keeping `xelp` lean, deterministic, and strictly multi-instance becomes even more concrete.

Here is a focused summary of my concerns and feedback for **0.4.2**, tailored to keeping `xelp` lean and reliable for multi-transport firmware like `Firebrat`:

### 1. Multi-Instance Isolation & Shared Resources

* **Per-instance state only:** Every console (Serial, Wi-Fi, BLE) has its own `XELP` instance with its own line buffer, cursor, key accumulator, CR/LF coalescing flag, history, registers, and `mpAppPtr`. Any new 0.4.2 state (such as line-privacy flags or Arduino CRLF state) must live strictly on the instance or adapter—never in static or global variables.


* **Shared tables and callbacks:** Sharing one `const` command table and one output callback across Serial, Wi-Fi, and BLE via `mpAppPtr` is one of `xelp`'s biggest strengths. Just make sure `XelpCopy` and `XelpArduino` copy/rebind cleanly and document that `mpAppPtr` should be attached *after* `XelpInit` / `begin()`.


* **One owner per instance:** Keep the rule that each transport feeds its own instance from its single owner loop/task (queuing bytes from BLE/Wi-Fi/UART callbacks), so there are zero locks and no cross-transport races.



### 2. BLE & Network Packet Fragmentation vs. Escapes

* **Chunking & split escape sequences:** Over BLE or Wi-Fi/Telnet, bytes arrive in arbitrary chunks—an ANSI escape sequence (`ESC [ ...`) or a `CR LF` pair can be split across packets. Determinism requires that splitting the same byte stream into 1-byte, 2-byte, or 20-byte chunks produces the exact same keys, echoes, and command dispatches.


* **Longer CSI sequences:** Capping `_xelpKeyAccum` at 4 bytes lets multi-byte sequences like `F5` (`ESC [ 1 5 ~`) or modified arrows leak trailing characters (`~`, `5C`) into the CLI or `KEY` mode. Consuming CSI bytes cleanly through the final byte (`0x40..0x7E`) prevents stray characters on real terminals without growing `XELP` RAM.



### 3. Security & Consistency on #29 (Echo, Mask, History, Backspace)

* **Eliminate secret leaks:** Right/End cursor movement (`_xelpCursorMove`) and history (`_xelpHistSave` and `mHistSaved` stash on `Up`) must never expose masked or `XELP_ECHO_OFF` input in clear text—even if echo is switched back to normal mid-line before ENTER.


* **Keep cursor editing working under a mask:** Preserving `Left`/`Right`/`Home`/`End`/`Del` while masking characters with `*` keeps the interactive editing feel intact without leaking plaintext.


* **Same rules in every build profile:** Append-only CLI and line-editing CLI should match on printable character filtering (`0x20..0x7E`), non-printable byte dropping, and tail backspace (`mpfBksp` when set and echo isn't off, else `\b \b`, respecting mute).


* **Keep post-ENTER `\n` as output, not echo:** Leaving the `\n` + prompt on ENTER gated by mute (rather than `XELP_ECHO_OFF`) keeps `getpass()`-style behavior intact and avoids breaking `XELP_ECHO_OFF` consoles that rely on it.



### 4. Line Endings on #28 Without Bloat

* **Keep `xelp.c` on `\n`:** Don't add a global `XELP_EOL` macro or per-instance output CRLF state to the C core—different transports on the same device (e.g., a raw terminal vs. a packet/BLE stream) often want different line endings, and 8/16-bit builds shouldn't pay for output EOL logic they don't use.


* **Put CRLF at the sink:** Document a simple stateful `out` callback snippet (using `mpAppPtr`) for C/portable C++ ports, and provide an opt-in `crlf(bool)` toggle on `XelpArduino` (defaulting to `false` so existing sketches and tests don't shift, while normalizing core `\n` and `Print::println()` `\r\n` cleanly when enabled).



### 5. One Source of Truth for Docs & Tests

* **Stop doc drift:** Keep the terminal I/O rules in one canonical place and link to them from `AGENTS.md`, `llms.txt`, the other `docs/`, and `pages/*.html` instead of repeating conflicting summaries. Fix the stale `cmd_pass` example and the `echo(XELP_ECHO_OFF | '*')` typo so examples match reality.


* **Test across profiles and chunkings:** Assert exact bytes and callback counts in both line-editing and append-only builds (`make tests-profiles`), C++ tests, and split-byte/packet chunking tests so regressions get caught automatically.



### 6. Keeping 0.4.2 Lean

* **Hold `XelpScript` for later:** Keep `0.4.2` strictly focused on #28, #29, and input/contract consistency so the foundation is solid before layering on `XelpScript`.