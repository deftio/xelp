# xelp 0.4.2 terminal contract and implementation plan

This is the proposed handoff for `release-0.4.2`. The implementation base is
`v0.4.1` (`fe88dde`). The four reviews are recorded at `e781f6b`. This plan
reconciles their recommendations and defines the work to implement and
verify. Source, public docs, and release actions follow in the work packages.

The rule text lives in one place, [`docs/terminal.md`](../../docs/terminal.md).
This plan does not restate it. For each rule ID it records what the code does
today and what has to change, so the two documents cannot drift apart.

## The terminal xelp should make easy

An application gives xelp one received byte at a time. xelp owns the meaning
of that byte for its current CLI, KEY, or THR mode. It also owns the command
buffer, optional editing and history, and the bytes it generates to display
them. A terminal on UART, USB, or BLE should run the same transcript when it
sends the same bytes. Splitting an arrow sequence or CRLF across packets has
no effect on the result. A second console can use the same const command
table and different input, echo, history, output, and line-ending settings.

The baseline is an ASCII character terminal with backspace, space, and line
advance. Editing assumes one display row for prompt plus input, with room to
avoid automatic wrap. A client using xelp's editor sends keys as they happen
and displays returned bytes with its own local echo disabled. A line client
can send a whole line with an enabled terminator. Its own editing stays local.
Choose normal echo if it does not show sent text, and echo-off if it already
does. A client that advances its own display on submit may show an extra
newline. Document that behavior. Neither BLE packets nor the Arduino Serial
Monitor's send button change the core grammar. For Serial Monitor, show a
line-ending selection that sends CR, LF, or both. For editing, history, and
single-key modes, show a character terminal that implements the chosen keys.

Use [ECMA-48](https://ecma-international.org/publications-and-standards/standards/ecma-48/)
for the 7-bit CSI framing and the [xterm keyboard sequence tables](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
for CSI and SS3 cursor-key forms. The public promise is the keyboard subset
listed below. Terminal emulation, Unicode display width, wrapping, mouse
reports, and bracketed-paste semantics stay outside this patch. Multiline text
already runs through `XelpParse`. Interactive continuation across multiple
physical lines is a separate future feature, as is the XelpScript language.

Keep the core freestanding C89, with fixed per-instance state and one byte per
output callback. Each instance has one owner task or loop. The application
handles queues, connection changes, terminal settings, and any blocking
transport writes. Preserve the C callback signatures, const table sharing,
raw command spans, `r0` status, and the separation of portable `XelpCLI` and
`XelpArduino`. New state follows the instance or adapter that owns it.

## Decisions from the reviews

| Question | Decision for 0.4.2 | Reason |
| --- | --- | --- |
| Full editing or append-only while masked | Keep the configured editor. Mask every replay of input text. | A masked line uses the same Left, Right, Home, End, and deletion semantics as a normal one. A shared rendering rule fixes the leak without creating a second editor mode. |
| Echo-off and history | Echo-off changes display. Masked lines are private for editor replay and history. Mute also leaves normal history policy intact. | A line client that displays its own input can still use history. Document the mask workflow separately from local echo. |
| Change echo before the masked line is finished | Keep a per-line mask mark through submit or discard. If normal echo is requested early, hide the pending line's display until that boundary. | Both history buffers and pending redraws share a simple rule. A property of a pending line cannot be undone by changing the current setting. |
| ENTER output | Keep the existing LF before dispatch and the configured prompt afterward. | This is the shipped behavior even with echo off. Existing tests and issue #29 call it out. |
| Tail and mid-line Backspace | Use the same optional tail-erase hook in both builds. Let the editor handle mid-line edits. | The existing callback erases one cell at the end. A redraw needs the editor's cursor and tail context. |
| CRLF | Core-generated line breaks stay LF. Add opt-in `XelpArduino::crlf(bool)` at the normal stream and publish the same adapter recipe for C and portable C++. | The adapter sees both core output and Arduino `Print`. Default off preserves bytes for existing consoles and protocols. |
| CRLF on the error stream | An explicitly bound error stream stays byte-transparent. Use a common transport filter when normal output, diagnostics, or direct writes share one physical terminal and need one policy. | Independently normalizing two logical streams cannot reliably infer the previous byte on a shared sink. |
| Escape handling | Consume a complete CSI, add common SS3 cursor aliases, and keep bare ESC deterministic with lookahead. | Common terminal keys deserve to work without turning an unknown key's suffix into text or a KEY command. Existing short packed KEY bindings deserve compatibility. |
| Mode switch output | Silent core transitions in both directions. The existing mode-change callback is the place for app-specific feedback. | A port can change roles promptly without introducing a banner or newline into a protocol. |
| Canonical docs | One [`docs/terminal.md`](../../docs/terminal.md) contract with stable rule IDs and runnable transcript coverage. | Guides can teach setup while pointing to the same answers for exact behavior. |
| Clearing a line | Adopt Ctrl+U (`0x15`, `XELPKEY_KILL`) in both CLI builds (TIO-16). Ctrl+C stays with the application. | Ctrl+U is the termios `VKILL` default and the readline binding. Before this there was no way to abandon a line without running it. |
| Home and End aliases | Accept `ESC [ 1 ~`, `ESC [ 7 ~` for Home and `ESC [ 4 ~`, `ESC [ 8 ~` for End, beside the CSI and SS3 forms (TIO-02). | PuTTY, `screen`, `tmux` and rxvt send these, and Home and End did nothing there. |
| BEL as Backspace | Drop `0x07` (TIO-09). CLI ignores it. | Defined as `XELPKEY_BKSP` by mistake in the 2018 initial commit and kept as "legacy" in 0.3.2. No terminal sends it for Backspace. |
| THR and escape sequences | THR forwards single-byte keys only. The decoder consumes multi-byte keys; they are not re-sent (TIO-18). | Keeps THR small and the decoder shared. An application that needs every byte owns the route. |
| Starting mode | A console starts in the first mode compiled in, CLI, KEY, THR (TIO-17). | A KEY-only or THR-only build must answer its first byte. |
| Switching from code | Feed the configured `XELPKEY_*` key to `XelpParseKey`; no new setter (TIO-04). A command that leaves CLI gets no trailing prompt, and its CR LF stays paired (TIO-12, TIO-03). | Uses the existing path and availability rules. |
| KEY and THR rules | TIO-05 covers KEY only and TIO-18 covers THR, each with its own tests. | Both are first-class modes. |
| Full line | The full-line rule has its own ID, TIO-19, separate from the editing keys (TIO-07). | One ID per rule, so each has its own tests. |
| Recovery in builds without CLI | `XelpDiscardInput` stays CLI-only. A KEY-only or THR-only port recovers by initializing the instance and reinstalling its callbacks, tables and context (TIO-06). | No new API or size in the smallest builds. |
| Status and `r0` | `XelpParseKey` returns `XELP_S_OK` for every byte; results are in `r0` (TIO-06). Mode switches and THR forwarding leave `r0` alone (TIO-04, TIO-18). A line with no command leaves `r0` unchanged (TIO-12). | Matches 0.4.1; now written down. |
| Calls from a command handler | Only the mode-key `XelpParseKey` call is supported inside a handler. Ordinary input, discard, copy and initialization happen between input calls (TIO-15). | Keeps the re-entrant surface to one tested case. |
| Type-ahead | The port queues bytes that arrive while the owner is busy, including while a command runs. A dropped byte is stream loss, not CLI overflow (TIO-06, TIO-19). | A burst over BLE or a paste stays a transport concern. |

## Rules: today and the change

The rule text is in [`docs/terminal.md`](../../docs/terminal.md). Each row says
what 0.4.1 does and what 0.4.2 changes. "Tests only" means the code already
conforms and the work is exact-byte tests in every profile the rule applies to.

| Rule | Today (0.4.1) | Change for 0.4.2 |
| --- | --- | --- |
| **TIO-01** What CLI accepts | Line editing stores printable ASCII only. Append-only stores any byte that is not Backspace or Enter, including Tab, controls and high bytes. | One printable predicate in both builds. Test with signed and unsigned `char`. |
| **TIO-02** Escape sequences | A CSI sequence ends at its fourth byte, so F5 types `~` and Ctrl+arrows type `5C`. `ESC O` is read as Esc (a switch to KEY), then two keys. Numeric Home and End are ignored. | Consume CSI to its final byte with a bounded discard state, keeping packed codes for short keys. Add SS3 and the numeric Home and End aliases. Broken-prefix recovery as documented. |
| **TIO-03** Enter | CR LF is coalesced at the top of `XelpParseKey` in every mode, so an LF after a CR is swallowed in KEY and THR. A `XelpParseKey` call from inside a command clears the pairing, so the LF leaks into the new mode. | Arm pairing only from a CLI Enter, and keep it across a mode switch made by that command. Compile the pairing state out of builds without CLI. |
| **TIO-04** Switching modes | Conforms, including feeding a mode key from code, Ctrl+T again in THR passing `0x14`, and `r0` left alone. | Tests only, plus the `bridge` transcript. |
| **TIO-05** KEY mode | Conforms, except CR then LF loses the LF (TIO-03). | Tests only, after TIO-03. |
| **TIO-06** Feeding and recovery | Conforms: `XelpParseKey` always returns `XELP_S_OK`, and `XelpDiscardInput` (CLI builds only) clears the line, pending key, CR LF pairing and history browse. | Also clear the new mask mark. Test reinitialization as the recovery path in builds without CLI. |
| **TIO-07** Editing keys | Conforms, apart from Ctrl+U (TIO-16). | Tests only. |
| **TIO-08** Echo, mask and mute | Right and End send the real characters under a mask. Append-only Backspace calls the callback with echo off. | Send replayed characters through the mask. Gate every erase on echo and mute. |
| **TIO-09** Backspace and erase | The line-editing build never calls the backspace callback. Append-only with no callback sends nothing. `0x07` erases. | One tail-erase helper in both builds: the callback, or `\b \b`. Drop `0x07`. Drop the Arduino adapter's private eraser once the core fallback sends the same bytes. |
| **TIO-10** History | Masked lines are saved and can be recalled in clear. | Skip masked lines. Leave both history buffers alone while masked. |
| **TIO-11** Entering a secret | No per-line mask state. | Add a per-line mask mark, carried in existing storage if possible, and audit every reset, history and copy site. |
| **TIO-12** What Enter prints | The prompt is printed even when the command left CLI. `r0` already conforms: a host check shows empty, spaces-only, comment-only and `;` lines leave it unchanged, and an unknown command sets `XELP_E_CMDNOTFOUND`. | Print the prompt only if CLI is still active. |
| **TIO-13** Output paths | Conforms. | Tests only. |
| **TIO-14** Line endings | No conversion anywhere. | `XelpArduino::crlf(bool)` and `crlfEnabled()`, default off. C recipe in the porting guide. No core change. |
| **TIO-15** Several consoles and handlers | Conforms. | Tests only, plus Arduino copy behaviour for the CRLF state and the mode-key call from a handler. |
| **TIO-16** Ctrl+U | Does not exist. | Add `XELPKEY_KILL` (default `0x15`). Line editing erases by moving left, overwriting with spaces, moving left. Append-only erases cell by cell through the tail-erase helper. Silent under echo-off, mute or a hidden masked line. |
| **TIO-17** Build options | A console starts in mode 0 (CLI) even when CLI is compiled out, so a KEY-only device ignores keys until Esc (from reading the code; confirm with a test first). Mode-off builds are compiled only for the size tables. | `XelpInit` (and so `XelpCLI::init` and `XelpArduino::begin`) selects the first compiled mode, CLI, KEY, THR. Add `key-only`, `thr-only`, `no-cli`, `no-key` and `no-thr` profiles and run each rule's tests in every build that contains its mode. |
| **TIO-18** THR mode | Conforms, except CR then LF loses the LF (TIO-03). `r0` is left alone. | Tests only, after TIO-03. |
| **TIO-19** Full line | Conforms: the extra character is dropped, Enter discards the line with `XELP_E_CMDBUFFULL`, and the mark survives Backspace and history browsing. | Tests only, plus Ctrl+U as a recovery path in both builds. |

The CLI key list in the contract is the one to implement: BS (`0x08`), DEL
(`0x7f`), Ctrl+U, the configured Enter and mode keys, and the sequences in
TIO-02. `0x07` is an ignored control byte.

### Transport notes

The BLE handoff already has an ordered reset and loss mechanism. Keep the
RX callback on the bounded handoff side. Drain in order in the owner loop
and apply pending discard before feeding bytes from a recovered line or a
new session. For CLI overflow recovery, the transport drops the damaged
line through its delimiter and treats a following LF after a discarded CR
as part of that boundary. Pure packet splits require no discard. An already
drained byte batch belongs to the owner's current snapshot. Reset is applied
before bytes from a later session. Reuse that model in the examples. It
gives BLE and Wi-Fi or UART queue adapters a concrete way to satisfy TIO-06.
[Existing BLE handoff](../../examples/cpp/esp32-arduino-ble/ble_link.h)

For a C porting example, put previous-output-byte state in the application
port context passed to the existing output callback. Show the wire result
for bare LF, split CR and LF, repeated LF, and an ordinary erase sequence.
One instance can use a CRLF sink while another uses byte-transparent output.
Keep `XELP_ENTER_*` receive-only and leave the existing help strings and core
output on LF. This gives an Arduino terminal example a one-call opt-in after
`begin()` and keeps core state unrelated to the transport's output policy.

## Size budget

xelp's size is part of its contract. The 0.4.0 Cortex-M0 Thumb `-Os` sizes are the baseline: KEY only 424 bytes, CLI only 1928, everything on 4390. 0.4.2 fixes behaviour; it should not grow the library noticeably.

* **Budget** - at most about 5% (roughly 220 bytes) on the full build, and no growth in the KEY-only build beyond the starting-mode fix.
* **Each change states its cost** - every item in the closure map records its measured byte cost per profile from `make sizes` in the PR.
* **Cost goes behind the flag that needs it** - Ctrl+U lives under `XELP_ENABLE_CLI` (it is in both CLI builds), the starting-mode logic compiles only into builds without CLI, the CR LF pairing state only into builds with CLI, and CRLF output lives in `XelpArduino` with no core cost.
* **Reuse before adding** - Ctrl+U reuses the tail-erase helper in the append-only build and the existing replace-line path with line editing.
* **A size gate** - add a check that compares each profile against the recorded table and fails on growth past the budget, so later releases keep the limit too.

Rough estimates before measuring, full build: mask mark and history fixes 20 to 40 bytes, CSI, SS3 and numeric Home/End decoding 55 to 85, prompt and LF handling on a mode switch about 20, Ctrl+U 40 to 60, the shared tail-erase helper about 10 to 20 net, dropping `0x07` saves a few. That totals roughly 150 to 230 bytes, close to the budget, so measure after each work package rather than at the end. THR sequence forwarding is not adopted, and no redraw call is added.

## Issue and finding closure map

| Issue or finding | Resolution and proof |
| --- | --- |
| [#28, mixed output EOL](https://github.com/deftio/xelp/issues/28) | TIO-14. Publish LF and CRLF policy, prove mixed help, ENTER, portable output, and Arduino `Print` agree on the opted-in stream, and show an actual raw terminal setup. Test the existing raw default. |
| [#29, rows 1 and 6, backspace](https://github.com/deftio/xelp/issues/29) | TIO-08 and TIO-09. Gate erase with echo and mute, unify visible tail erasure with or without a callback, and document the mid-line boundary. |
| #29, rows 2 and 3, masked Right and End | TIO-08 and TIO-11. Send replayed characters through the same mask transform as new input. Assert exact bytes on both paths. |
| #29, row 4, masked command history | TIO-10 and TIO-11. Exclude masked submissions and private in-progress drafts from both history buffers. Test restoring normal before and after submission. |
| #29, rows 5 and 7, ENTER and mute | TIO-12 and TIO-13. Preserve LF with output enabled, including echo-off. Prove mute, diagnostics, and before/after-dispatch order. |
| Long CSI tails and `ESC O` cursor keys | TIO-02. Establish the old behavior with focused tests, then drain unsupported long CSI and map SS3 aliases. Cover KEY dispatch as well as CLI buffer contents. |
| CLI accepts different bytes in append-only | TIO-01 and TIO-19. Use the editing build's printable ASCII policy in both profiles. Test TAB, NUL, other control values and high bytes with both plain-char signedness settings. Document the intentional restriction. |
| CRLF receive filter can swallow KEY or THR data | TIO-03 and TIO-05. Arm CRLF pairing only from a real CLI submission. Test a pending ESC, a genuine CLI pair, and KEY and THR CR/LF payload. |
| Password example and C++ echo spelling | Replace the same-handler set/reset example with a line lifecycle. Replace `echo(A \| B \| '*')` with literal mode calls. Define callback fallback, output gate, and line handling in one contract linked from the guides. |
| Prior issues #18 and #21–#25 | Keep existing history signedness coverage and C++11, help, const registration, per-console output, raw unknown handlers, and USB/BLE handoff coverage green. These issues are closed. |
| KEY-only and THR-only builds start in CLI | TIO-17. `XelpInit` zeroes the struct, so a console starts in mode 0 (CLI) even when CLI is compiled out, and a KEY-only device ignores keys until Esc (from reading `XelpParseKey`; confirm with a test first). `XelpInit` selects the first compiled mode, CLI, KEY, THR. Add `key-only`, `thr-only`, `no-cli`, `no-key`, `no-thr` profiles and run each rule's tests in every build that contains its mode. |
| Mode switch fed from a command leaks the Enter | TIO-04 and TIO-03. Host test: a `bridge` command calling `XelpParseKey(ths, XELPKEY_THR)` on `bridge\r\n` prints the prompt after leaving CLI and forwards the LF (`0x0a`) to the THR callback. Suppress the prompt when the command left CLI, and keep the LF with the submission. |
| KEY and THR rules split | TIO-05 now covers KEY mode only, and TIO-18 covers THR, so each has its own tests. |
| No way to abandon a line | TIO-16. Add Ctrl+U in both CLI builds, with exact-byte tests for visible, masked, silent and empty lines and a history browse in progress. |
| Home and End ignored on PuTTY, `screen`, `tmux`, rxvt | TIO-02. Map `ESC [ 1 ~`, `7 ~` to Home and `4 ~`, `8 ~` to End. Keep their packed codes for KEY bindings. |
| `0x07` (BEL) accepted as Backspace | TIO-01 and TIO-09. Remove `0x07` from both editing paths; keep or deprecate the `XELPKEY_BKSP` name without the Backspace meaning. Test that `0x07` is ignored in CLI in both profiles. CHANGELOG "Behaviour change" line naming TIO-09. |
| Stale release run lookup comment | Update the comment in `tools/release.sh` near `RELEASE_RUN_JQ` to describe workflow event, tag name, and pinned SHA matching. Leave the working lookup logic as-is. |

## Open spec questions

The last review of `docs/terminal.md` settled discard without CLI, handler
calls, type-ahead, the `XelpParseKey` return value, `r0` after a switch and
the full-line ID. These remain. Each one changes what users see or what a
port must do.

* **A mask that outlives its line** - in the TIO-11 example only `unlock` restores normal echo. If the masked line is a typo or another command, the mask stays on for every following line, and an application default handler may print the secret. Proposed: either a one-line mask that clears itself when the line ends, or a rule (and example code) that the default handler also restores echo.
* **Backspace callback and Ctrl+U** - TIO-09 says the callback "is reserved for tail Backspace", but TIO-16 uses it for every cell Ctrl+U erases in the append-only build, and not at all with line editing, even when the cursor is at the end. Reword TIO-09 to "tail erase: Backspace at the end of the line, and Ctrl+U in the append-only build", and say that line-editing Ctrl+U uses `\b` and spaces.
* **Feature flags that need another flag** - TIO-17 says line editing requires CLI and history needs line editing, but not what happens when they are set without it. Proposed: a compile-time `#error`, so a wrong configuration never builds silently.
* **Output while a line is being typed** - TIO-04 covers return from another mode, but not a log line the application prints mid-line. State that xelp does not redraw, and give the recommended pattern (newline, message, application reprints prompt, or discard).
* **Mode keys and `XELPKEY_KILL` set to printable characters** - the `xelpcfg.h` comment suggests `#define XELPKEY_CLI ('c')`. A mode key always wins, so `c` could never be typed. State that these keys should be control bytes, and fix the comment.
* **Help output format** - name, Tab, help text, LF, and how multi-byte KEY names print. Help output is checked byte for byte, so its format is part of the contract.
* **Settings changed inside a handler** - TIO-15 lists what must wait until after a handler. The `login` example changes echo inside one. Say that output, echo, mute and table changes are allowed during a handler.
* **A "Since" column** - in the rule index, the version each rule took effect, changed or was retired.

## Implementation and verification sequence

### 1. Put the contract and test names in place

Use [`docs/terminal.md`](../../docs/terminal.md) as the canonical public
description. Lead with connecting, typing, editing, and submitting a line
from the user's perspective. Keep short setup examples and exact escaped-byte
transcripts for the same interaction across transports. Link the rule IDs
from the current API reference, porting, configuration, C++ guide, tutorial,
docs index, `llms.txt`, and `AGENTS.md`. Published HTML pages
should link to the same canonical text at a public docs URL. Keep useful
examples in their natural guides and put the authoritative rules in one
place. The 0.4 migration guide can continue to describe its original release.
Keep each contract or guide update in the same change as its behavior and
test, so intermediate commits describe what they actually ship. Keep the
draft label on the terminal guide until the implementation and conformance
tests are in place. Then remove the draft labels from the guide and docs
index so release users can go straight to the contract.

Tag executable transcript cases with the rule IDs they exercise. A small
`make io-contract` check inside `make validate` can verify that every active
ID maps to a registered test or build fixture and that fixtures reference
real IDs. Add the check when those tests and the public document exist. Keep
retired IDs stable and record the retirement version. This check guards the
mapping. The exact-byte tests and reviewer reading the rule against its
fixtures guard the meaning. Avoid a separate CI job or an independent copy
of the test suite for this check.

### 2. Make CLI display, history, and input agree across profiles

Start with #29's masked replay and history regressions, including the draft
buffer and return to normal mid-line. Use one path for displayed characters
and the existing path for movement bytes. Add one narrowly scoped tail-erase
helper used by both builds. Drop the Arduino-installed private eraser once
the ordinary core fallback provides the same bytes. Keep the public hook.
Use the same printable predicate in both CLI branches. Track the mask mark
with the line state and audit every reset, history save/restore, and copy
site. A flag is sufficient. Let code review and size results determine
which existing storage can carry it safely. Keep display policy changes
inside CLI and retain silent `XelpDiscardInput`.

Run the targeted C tests, `make tests-profiles` and the C++ wrapper tests.
Use callback counts as well as byte comparisons. Update old tests that
intentionally encoded masked history or early restoration to normal echo.
Preserve the echo-off ENTER and mute-only history assertions.

### 3. Make key framing and submission independent of transport

Add a bounded CSI discard state or equivalent in the key decoder. Preserve
the packed values for existing short keys. Ensure a longer sequence cannot
collide with a valid short prefix, overflow a shift, or dispatch a suffix.
Add SS3 alias recognition and the documented malformed-prefix recovery. Move
CRLF pairing to the acceptance of a CLI CR. Leave mode-change output to the
caller. Keep CLI pairing state out of builds that have no CLI. Put new parser
cases in the existing tests and add representative
seeds to the existing `parsekey` corpus. Run feature-off builds, sanitizer
tests, and the freestanding symbol checks with the parser changes.

### 4. Teach transports how to present line endings and input

Add the small opt-in Arduino CRLF control at its existing output funnel.
Keep raw default behavior and the existing `Print` overloads. Add the C
callback recipe to the porting guide and use the Arduino opt-in in a
character-terminal example. Label the existing browser line client as a
line client. Explain how a character-by-character BLE terminal should feed
keys and display received bytes. Reuse the existing BLE handoff and tests.
A port that already converts line endings in its own output filter owns that
policy. Describe the adapter option as an alternative at the same boundary.

### 5. Verify the transcript at each boundary and prepare release notes

| Check | Coverage and pass condition |
| --- | --- |
| **C baseline and profiles** | Use length-aware capture and exact bytes. Editing with history, editing without history, append-only, and the mode profiles from TIO-17 (`key-only`, `thr-only`, `no-cli`, `no-key`, `no-thr`). Exercise public calls, size bounds, normal/mask/off/mute, erase hook and fallback, start/end of line, insert/delete, recalled and discarded drafts, CR/LF variants, and status. Add small receive-flag variants for CR-only and LF-only. In the test fixture with prompt `> `, `gox`, BS, ENTER and a `go` handler printing `ok\n` yields `gox\b \b\nok\n> ` with normal echo. With echo off it yields `\nok\n> `. Muted it dispatches `go` with an empty normal-output capture. |
| **Keys and modes** | Real octets for all documented CSI/SS3 keys, legacy KEY codes, bare ESC followed by a printable key in the resulting mode, double ESC, unsupported long CSI, truncated or malformed prefixes, and known recovery events. Mode changes produce empty core output and exactly one callback. CR and LF in KEY or THR both reach their handlers. CLI CRLF submits once even if the mode changes at the submission boundary. |
| **Privacy and history** | Start from an ordinary history entry, accept masked characters, traverse Right/End, insert and delete, then submit or discard. Assert input reaches the intended handler and only expected masks and control bytes were rendered. Try Up/Down before and after restoring normal, including restoring before ENTER, with both history buffers accounted for. Keep silent echo-off recall, mute-only history, duplicate suppression, and unsigned-char history coverage. |
| **C++ wrappers and sinks** | Public API transcripts through `XelpCLI` and `XelpArduino`, including an append-only smoke case. Out of the box, core LF and `Print` CRLF keep their existing bytes. With `crlf(true)`, help, ENTER, and both printing routes produce single CRLF endings on the chosen stream. Split CRLF between producers, repeat LF, preserve standalone CR and binary bytes in raw mode, and check begin, copy, mute, and the independent error stream. |
| **Chunking and multi-instance** | Compare complete transcripts, callback order, final status, and forwarded bytes for each possible single split of the short escape and CRLF cases, plus byte-by-byte and several multi-packet partitions. Exercise the ingress adapter or BLE ring as well as the core. Interleave two consoles with one const command table and different echo, mute, and CRLF choices. In the BLE handoff, cover reconnect and loss while a draft or escape is pending, including split CRLF after an overflow. The next intact line executes once. No damaged prefix or cross-instance command runs. |
| **Real terminal and transport** | Run the same short acceptance script on a raw character terminal over serial and a BLE character client, with local echo off for those runs. Verify erase at tail and mid-line, Left/Right/Home/End, Up/Down, separate Enter events, and silent CLI→KEY→THR→CLI transitions. Confirm output starts at column one on a CRLF sink. Exercise normal line-mode submission using Arduino Serial Monitor or an equivalent line client. Also verify a separate byte-transparent or muted protocol console. Record the client settings and board in the evidence. |

Keep the existing `make validate`, parallel PR checks, Arduino and SDK
builds, and Cortex-M0 freestanding check in the release path. Record object
sizes and per-instance size deltas on the existing compact and full profiles.
Use the existing short fuzz jobs on PRs. Run a longer `parsekey` campaign on
the final candidate tree because this patch changes the input decoder. Keep
that campaign in the existing manual fuzz path, with its duration and tree
recorded, instead of adding a second full serial fuzz run to every release.
The current release tool already reuses PR verification for an identical
pinned tree and checks release metadata on the pinned commit. Use that
evidence and run the terminal smoke tests on the candidate content before
release approval. The release settings provide a recorded waiver if the
maintainer chooses to use one. [Current release process](../../tools/release.md)

Add the 0.4.2 changelog and release page entry when the version is bumped.
Call out the masked input fix and the user-visible changes with rule IDs.
In particular, cover tail callback behavior, append-only byte filtering,
masked history, SS3 recognition, complete CSI consumption, and the KEY/THR
CRLF change. Describe the opt-in CRLF adapter and confirm the release default
and ENTER framing. Draft the GitHub responses for #28 and #29 with the
public contract link and exact consumer instructions. Publish replies and
close the issues under the maintainer's direction once the fixed release
and its verification are available. What the reporting project does with the
recommendations is up to that project.

## Review sources

- [Claude's terminal contract](xelp-issues-0.4.1-claude.md) supplies the
  byte-at-a-time framing, client distinction, stable rule IDs, review
  checks, and discovery of CSI and SS3 behavior.
- [Gemini's architecture review](xelp-issues-0.4.1-gemini-feedback.md)
  supplies the editing and printable-input parity, per-instance transport
  policy, and masked draft/history failure paths.
- [GP62's issue analysis](xelp-issues-0.4.1-gp62.md) supplies the output
  gates, submission boundary, tail-hook scope, diagnostics policy, and
  conservative adapter defaults. The follow-up discussion narrows history
  privacy to masked lines and keeps echo-off useful for local-echo clients.
- [Grok's review](xelp-issues-0.4.1-grok-feedback.md) supplies the concrete
  exact-byte tests, echo-off history compatibility, doc cross-links, and
  mixed Arduino `Print` example. The unified plan keeps erase behavior at
  the tail hook and adds the per-line mark for early echo restoration.
