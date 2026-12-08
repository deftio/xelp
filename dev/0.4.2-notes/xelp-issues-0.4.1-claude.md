# xelp 0.4.2: terminal behaviour contract (plan, not yet committed to)

This is a working plan for discussion. It responds to issues #28 and #29, found while moving Firebrat to 0.4.1, and it widens the scope to the whole key-at-a-time input path. Work will go on the branch `release-0.4.2`, cut from master at `fe88dde`. Line numbers are from `src/xelp.c` at that commit.

## What xelp is for

xelp is the line discipline for a device with no operating system. It reads one key at a time, so the same instance handles a CLI line, single-key menus (KEY mode) and pass-through (THR mode) over serial, USB or BLE. The terminal on the other end can be dumb. Backspace, cursor keys, line handling and mode switches are notoriously brittle when each project writes its own, and that is the reason to use xelp.

That sets the bar for 0.4.2:

* **One behaviour** - what xelp sends for a given sequence of input bytes is the same on every platform, every transport and every build profile, and it is written down.
* **Deterministic** - output depends only on the bytes received and the settings. It does not depend on timing, or on how the transport splits the bytes into packets. BLE delivers packets of up to 20 bytes or so, and an escape sequence can be split across two of them.
* **Nobody reads `xelp.c` to find out** - Firebrat did, and that is the real bug behind #29. Some of Firebrat's requests may turn out to be wrong. The docs gap is certain.

## How consistency survives from release to release

The contract only holds if a behaviour change without a document change fails the build. This part of the plan is unchanged from the previous draft.

* **One document** - `docs/terminal-io.md`. api-reference.md, porting.md, cpp-guide.md, AGENTS.md and `llms.txt` link to it and do not restate it.
* **Numbered rules** - each rule has a stable ID that is never reused. A retired rule stays in the document, marked with the version that retired it.
* **One test per rule, named by ID** - in `tests/xelp_unit_tests.c`, comparing the exact bytes the output callback receives. `make tests-profiles` already runs the suite in every profile, including `append-only`, so each rule is checked in both builds. The C++ tests cover the rules `XelpCLI` and `XelpArduino` touch.
* **Chunking test** - each rule's input is also replayed split at every possible point, one byte at a time and in packets, and must give the same output.
* **`make io-contract`** - fails if an active rule has no test, or a test names a rule that is not in the document. It runs inside `make validate`, so every PR and every `release.sh` run checks it.
* **Changelog by rule** - a change to a rule is a "Behaviour change" line naming its ID.

## Two kinds of client

Most of the confusion in #29 comes from one setting, echo-off, serving two different kinds of client. The contract should name both.

* **Character terminal** - `screen`, `picocom`, PuTTY, a BLE terminal in character mode. It sends each key as it is pressed and shows only what it receives. xelp owns the display: echo, erase, cursor moves, the newline after ENTER. This is the model line editing, KEY mode and THR mode are built for, and the one the contract is mainly about.
* **Line client** - sends the line whole on ENTER, with editing done in the client. There are two kinds, and only one needs a different setting.
    * **Line client without local display** - the Arduino IDE Serial Monitor (1.x and 2.x). It does not show sent text in its output pane, so normal echo gives a correct transcript: prompt, command, output. No special setting is needed.
    * **Line client with local display** - some phone BLE apps with a chat-style view show the sent line themselves. These use echo off and get one blank line after each command. That is documented, not given its own setting.

Settled: xelp's design target over every transport, BLE included, is a character terminal sending key at a time. Fast typing or a paste arrives as packets of several keys, and xelp still parses them one at a time (I7). The recommended setup is normal echo, and echo-off is the secret-entry setting. The contract is written for xelp's users in general; what it means for Firebrat goes in the ticket replies.

The Arduino Serial Monitor needs one documented setting: its line-ending dropdown must be Newline, Carriage return or Both NL & CR. With "No line ending", xelp never sees ENTER and no command runs. For line editing, history, KEY and THR modes on an Arduino board, the docs point to a key-at-a-time terminal: `pio device monitor`, `screen`, `picocom`, `minicom`, PuTTY, or a VS Code serial terminal in terminal mode. Check `arduino-cli monitor` before listing it.

## Password entry and masking

Ordinary terminals do not mask passwords with `*`. Unix login, `sudo`, `ssh` and `getpass()` show nothing at all and print a newline after ENTER. `sudo` has an optional `pwfeedback` that shows `*`, which is off by default. Masking is a web and GUI convention.

Does xelp need a mask? Possibly. A user on a device with no other feedback may want to see that keys arrive. The options:

* **Option A, drop the mask** - echo-off becomes the only secret-entry mode, as on Unix. It is the simplest, but it breaks the 0.4 API (`XELP_SET_ECHO(x, '*')`, `echo('*')`), which is documented with a password example.
* **Option B, keep the mask, restrict secret lines** - while echo is anything other than normal, the line is append-only: printable keys and backspace only. Cursor keys, Home, End, Delete and history recall are ignored, and the line is never saved to history. Backspace erases one mask character. The leaks in #29 (Right, End, history) cannot happen, because the paths that leaked are not reachable. The same bytes come out of both builds, because a secret line behaves like the append-only build.
* **Option C, keep everything and mask every path** - the plan in the previous draft. Every editing path has to apply the mask correctly, now and in every future change, and a mistake leaks a password.
* **Recommendation: B** - it fixes the security bug by construction rather than path by path, keeps the API, and matches what `getpass()` offers (type and erase, nothing else). Hidden entry (no echo) and masked entry then differ only in whether a mask character is shown.

## The rules

This is the draft content of `docs/terminal-io.md`, assuming option B. Items marked "decide" are open.

### Input

These rules say how bytes become keys. They are the same in every mode.

* **I1 Bytes to keys** - printable bytes are keys. `ESC [` starts a CSI sequence, which runs to its final byte (0x40 to 0x7E) however long it is. Known sequences become keycodes, and unknown ones are dropped whole.
* **I2 Bare ESC** - ESC is held until the next byte, with no timeout, so the result does not depend on timing. ESC followed by anything other than `[` (or `O`, see I3) is ESC, then that byte.
* **I3 SS3 cursor keys** (decide) - terminals in application cursor mode send `ESC O A` for Up. Today that is read as ESC, which switches to KEY mode, then `O` and `A`. The recommendation is to read `ESC O A..D, H, F` as the same cursor keys.
* **I4 ENTER** - CR, LF and CR LF are one ENTER each (CR LF is already coalesced). LF CR is two.
* **I5 Backspace** - BS (0x08) and DEL (0x7F) are both backspace.
* **I6 Other control bytes** - dropped silently in CLI mode, including TAB. In KEY mode they go to the key table.
* **I7 Chunking** - any split of the same byte stream gives the same keys and the same output.

### CLI echo

These rules cover a character terminal. A line client is covered by E6.

* **E1 Normal** - each typed character is echoed as typed, including inserts and redraws.
* **E2 Secret line** - with echo off or a mask set, the line is append-only, as in option B. Echo off sends nothing for each key, and a mask sends the mask character.
* **E3 Erase** - backspace at the end of a line sends `\b \b`, or calls the backspace callback when one is set (decide, see below). With echo off it sends nothing. At the start of the line it sends nothing, with no bell.
* **E4 Newline after ENTER** - sent for normal echo, a mask and echo off, so the next prompt starts on a new line, as `getpass()` does.
* **E5 Full line** - a printable key with the buffer full is not echoed. ENTER then discards the line and sets `XELP_E_CMDBUFFULL` (today's behaviour, now written down).
* **E6 Line clients** - no separate echo value. A line client that does not display what it sends (Arduino Serial Monitor) uses normal echo. One that displays it uses echo off and gets one newline after ENTER (E4).
* **E7 One row** - line editing assumes the prompt and the line fit on one terminal row, since `\b` does not move to the previous row on most terminals. The default `XELP_CMDBUFSZ` of 64 plus the prompt fits in 80 columns. Larger buffers are documented as the user's responsibility.

### History

There is one history rule.

* **H1** - a line is saved only if it was typed with normal echo. Recall works only with normal echo (E2).

### Modes

These rules cover what xelp itself sends in KEY and THR mode and on a mode switch, which today is undocumented.

* **K1 KEY mode** - xelp echoes nothing. Only the key handler's output appears.
* **T1 THR mode** - every key except the mode-switch keys goes to the pass-through function. xelp echoes nothing.
* **S1 Mode switch** (decide) - today a switch sends nothing and calls the mode-change callback. The question is whether returning to CLI should reprint the prompt and the partial line, so the user can see where they are.

### Output and line endings

The remaining rules cover output, mute and line endings.

* **M1 Mute** - silences echo, the newline after ENTER, and output. The error channel is not affected.
* **L1 Line endings** - xelp ends every line it writes with `\n`. A per-instance CRLF option sends `\r\n` instead, without doubling a `\r` already sent. It is off by default in C and `XelpCLI` and on by default in `XelpArduino`, which already writes `\r\n` through `println` (#28).

## The backspace callback

The callback exists for output devices that cannot erase with `\b \b`, such as an LCD or a log.

* **Today** - the append-only build calls it even with echo off, the leak in row 1 of #29. The line-editing build never calls it. Neither is documented.
* **The constraint** - editing in the middle of a line needs `\b` and redraws. A device that cannot handle `\b` cannot do line editing, whatever the callback does.
* **Recommendation** - call it for every erase at the end of a line, in both builds, gated by echo-off and mute. With option B, secret lines are append-only, so every erase on them is at the end of the line. A normal line in the line-editing build calls it only for erase at the end of the line. Document that line editing in the middle of a line needs a terminal that handles `\b`.

## Problems found in the input path

Reading the key accumulator while drafting I1 to I7 turned up two more inconsistencies of the kind this release is about. Both need a test to confirm before any fix.

* **Long CSI sequences spill into the line** - `_xelpKeyAccum` ends any sequence at its fourth byte (lines 150 to 158). F5 (`ESC [ 1 5 ~`) ends after the `5`, and the `~` is then typed into the line, or dispatched as a key in KEY mode. Ctrl and Shift arrows (`ESC [ 1 ; 5 C`) type `5C`. I1 fixes this by consuming to the final byte, with one extra state bit rather than a bigger buffer.
* **`ESC O` arrows switch to KEY mode** - described under I3.

## Issue #29, row by row

Each row of the issue's table maps to a rule. This shows the bugs are covered.

* **Rows 2 and 3** (mask leaks on Right and End) - fixed by E2: cursor keys are ignored on a secret line.
* **Row 4** (masked line recalled from history) - fixed by H1.
* **Row 1** (append-only backspace with echo off) - fixed by E3.
* **Row 5** (newline after ENTER with echo off) - kept, by E4. The request to drop it came from echo off being used on a key-at-a-time terminal, where normal echo is the recommended setting.
* **Row 6** (callback ignored with line editing) - fixed by E3 and the callback recommendation.
* **Row 7** (mute) - already correct; M1 and its tests keep it that way.

## Decisions needed before an implementation plan

These are the open points. Everything else follows from them.

* **Mask** - option A, B or C. The recommendation is B.
* **SS3 keys** - read `ESC O x` as cursor keys (I3).
* **Mode switch** - reprint the prompt and line on return to CLI, or not (S1).
* **Version** - option B, I1, I3 and H1 change behaviour. As a pre-1.0 patch release this is 0.4.2 with "Behaviour change" lines. If you would rather keep patch releases free of behaviour changes, the contract work becomes 0.5.0, and 0.4.2 ships only the leak fixes.

## Docs

The docs point to the contract rather than repeating it.

* **docs/terminal-io.md** - new: the rules, the two kinds of client, and a short "why" for each decision, so nobody needs to read `xelp.c` or this file.
* **Arduino Serial Monitor** - in the Arduino getting-started docs and `XelpArduino` notes: set the line-ending dropdown to anything but "No line ending", and use a key-at-a-time terminal for line editing, history, KEY and THR modes.
* **BLE porting notes** - key at a time with normal echo is the recommended setup. Each echoed key goes back over BLE, so a paste sends a burst of echo.
* **api-reference.md, porting.md, cpp-guide.md, AGENTS.md, llms.txt** - link to the contract; add the CRLF option and the backspace callback scope.
* **CHANGELOG.md, pages/releases.html** - Security: masked input sent in clear on Right, End and history recall (#29). Behaviour changes listed by rule ID. Credit the Firebrat port for both reports.

## Firebrat

Firebrat is a separate project and a user of xelp. Our recommendations go to it through the replies on #28 and #29, and what Firebrat changes is up to Firebrat.

* **Reply on #29** - once the decisions are settled, comment with the contract link and what it means for Firebrat: run the BLE console key at a time with normal echo, and make sure its terminal does not echo locally. Explain which of the issue's rules were adopted and which were not, and why: rule 2 (no newline after ENTER with echo off) is not adopted, because echo off is the secret-entry setting and `getpass()`-style entry needs that newline.
* **Reply on #28** - comment with the CRLF option, how to turn it on per console, and that `XelpArduino` turns it on by default, so `CrlfStream` can be removed once Firebrat moves to 0.4.2.
* **Close the tickets** - with the release, linking the v0.4.2 notes, as with #21 to #25. The ticket replies are drafted for your review before posting.

## Small item found along the way

One stale comment in the release script needs a fix:

* **`tools/release.sh:1171`** - the comment still says `gh run list --branch <tag>` matches nothing. That was wrong; the code no longer uses `--branch`, and the comment should give the real reason.
