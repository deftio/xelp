# xelp 0.4.1 issue review and suggested fixes

Reviewed December 4, 2026 on `release-0.4.2` at `fe88dde`, the commit tagged
`v0.4.1`. The open regression reports from the Firebrat upgrade are
[#28, output line endings](https://github.com/deftio/xelp/issues/28), and
[#29, echo, mask, mute, and history](https://github.com/deftio/xelp/issues/29).
I read both issue bodies and checked the released source, public docs,
existing tests, and locally installed Arduino `Print` sources. The behavior
below is a source review. The issue author's byte captures provide the runtime
evidence. The proposed fixes and acceptance checks have yet to be run.

## Recommendation

Fix #29 in the core. Apply one echo policy to all ways xelp renders input and
keep protected input out of recallable history. Keep the ENTER separator for
0.4.2 and call it **submission output**. It already has a documented behavior,
a test, and a reported consumer. Give the existing backspace hook a narrow,
consistent job in both CLI profiles.

Fix #28 at the output sink. Specify LF as xelp's generated line ending and keep
the C output callback byte-transparent. Provide one opt-in CRLF conversion
for the Arduino console's normal stream. The converter belongs where xelp
output and Arduino `Print` meet, so help, ENTER, and `Print::println()` agree
on the wire. A small callback example covers C and portable C++ ports.

Publish one output contract that explains both fixes from an application's
point of view. The user should be able to answer “what bytes reach which
callback?” from a table, and verify that answer against an example or test.

## #29 — echo, mask, mute, and history

### What 0.4.1 does

| Path | Behavior and consequence |
| --- | --- |
| Newly typed characters and redraws | Typing uses the echo transform. Redraw has its own mask check. Both honor mute and echo-off. |
| Right and End | Moving right advances the terminal by replaying the buffered character through the cursor-control path. That path honors echo-off and mute but emits the character as supplied under masking. Left and Home emit movement controls and can stay on that path. |
| History | ENTER saves a valid line before dispatch, irrespective of echo. Recall renders through the current echo setting, so a line accepted under a mask can later be shown in normal mode. Up can also copy the in-progress draft to the separate history save buffer. |
| Backspace | Append-only CLI calls the optional hook after deleting a byte when normal output is enabled. It ignores echo-off and has no built-in eraser when the hook is unset. The editing build uses its own cursor and redraw path and skips the hook altogether. |
| ENTER | Both profiles generate an LF before dispatch. The output gate controls the LF. Echo-off still allows the LF and the configured prompt. The existing test explicitly expects this. |
| Diagnostics | A bound error callback receives `XelpErr` even when normal output is muted. With no error callback, `XELP_ERR_FALLBACK=0` drops the message and `=1` routes it through normal output, where mute applies. |

See the [echo and cursor paths](../src/xelp.c#L45-L82),
[redraw and history](../src/xelp.c#L169-L295),
[Right, End, and ENTER](../src/xelp.c#L1033-L1075),
[the two backspace paths](../src/xelp.c#L1187-L1247),
[error output](../src/xelp.c#L351-L374), and
[the echo-off ENTER assertion](../tests/xelp_unit_tests.c#L4093-L4106).

### Proposed public contract

| What xelp sends | Echo mode's effect when normal output is enabled | Effect of `outputEnable(false)` / `XELP_SET_OUT_ENABLE(x, 0)` |
| --- | --- | --- |
| Input characters displayed on the console, including characters replayed by Right, End, or redraw | Normal displays the character. Mask mode displays the mask. Off suppresses it. | Suppressed |
| Input editing controls such as left movement, erase, and redraw positioning | Normal and mask mode permit editing controls. Off suppresses them. | Suppressed |
| Submission separator, prompt, help, and command output sent through xelp | Independent of echo mode. Emit one submission separator before processing ENTER. Emit the configured prompt after it. | Suppressed. Key processing, editing, and command dispatch still happen. |
| Diagnostics with a bound error callback | Independent of echo mode. | Delivered to that callback. Without a callback, the configured ordinary-output fallback respects mute. |

The distinction between **displayed characters** and **editing controls** is
important. A replayed input character must take the same echo path as a typed
character. A movement or erase control still has to reach the terminal under a
mask. This also avoids masking the spaces used to erase cells, which are UI
controls even though their byte value is printable. The table describes the
xelp-owned console paths. Application writes to a transport and the separate
THR callback follow their own contracts.

I would keep the ENTER separator out of the input-echo row. The issue lists
removing it under echo-off as a judgment call and says Firebrat's Bluetooth
console relies on the existing behavior in row 5. The reference and test
already promise that separator. Defining it as submission output gives users
a precise distinction without a new flag or an upgrade surprise. When the
application disables normal output for a protocol, the separator and prompt
are both suppressed. A future request for command replies with no submission
separator has a different requirement from suppressing typed input.

### History and echo transitions

- **Latch privacy for the pending line.** A line that accepts input while
  masked or echo-off, or is submitted in one of those modes, is ineligible for
  command history. I recommend treating echo-off like masking for this purpose.
  That covers an application that hides input entirely instead of showing
  stars. Mute alone remains an output gate and preserves normal history
  behavior. Existing public history remains available on normal lines.
- **Keep a pending private line private.** Restoring `XELP_ECHO_NORMAL`
  before submit or cancel must not expose buffered private characters on a
  later replay or redraw. A small policy is to keep the remainder of that
  pending line visually hidden when normal echo is requested, and apply normal
  echo starting with the next line. `echoMode()` and the C getter can continue
  to report the configured mode. Document this transition explicitly. The
  existing mid-line test expects new normal characters to echo immediately,
  so this privacy rule changes that expectation intentionally.
- **Handle both history buffers.** Skip history navigation in a private
  input session to keep protected drafts out of the history stash. Accounting
  for an active browse when entering a protected mode matters as well. Exit
  the browse without restoring an older draft into the protected line. Clear
  the pending privacy and browse state at submit or discard, including on
  overlong submission. Preserve the existing refusal to dispatch a truncated
  line. These rules concern recall and display. The live command buffer and
  the handler still receive actual input bytes, so the application owns
  credential handling and any logging.

This is a per-instance line property and fits the design better than a new
history store or a second echo API. The exact storage can follow the existing
line state. If reusing a flag byte, audit every history save/restore and input
reset that currently assigns the line flags. The new state must follow
`XelpInit`, `XelpCopy`, and `XelpDiscardInput` consistently.

### Backspace in both profiles

Specify `XelpBkspFn` as an optional **erase-one-cell-at-the-end** terminal
primitive. On successful tail deletion in either profile, xelp calls the
bound hook once when normal output and visible echo are enabled. With no hook,
emit `\b \b` through normal output. BS and DEL share that contract. An empty
line produces no erase, and muted or hidden input still edits internally.
The hook's job is to erase the displayed cell and position the cursor. It
does not need to inspect or print the buffered command.

Mid-line backspace and forward Delete remain editor operations. They move and
redraw the line internally and use the same echo/mute rules. Calling a
tail-erase callback for a mid-line operation could erase the wrong cell or
leave an incorrect cursor position. This is a meaningful profile distinction
users can understand from the docs. Without line editing, cursor and history
operations simply are not available. Ordinary tail deletion can use the core
default on Arduino too, with no adapter-specific eraser needed.

## #28 — output line endings

The evidence is straightforward. ENTER and help rows emit LF in the core, and
the built-in help headings have LF in their strings. Portable
`XelpCLI::println()` emits LF. `XelpArduino` inherits Arduino `Print::println`,
which emits CRLF in the AVR, ESP32, and RP2040 cores checked locally. xelp
output and `Print` writes ultimately use the Arduino adapter's normal output
hook. That hook passes the byte directly to its `Stream`. Direct application
strings and writes can use another convention as well. This explains why one
physical stream mixes line endings today. See [help output](../src/xelp.c#L452-L492),
[portable printing](../src/XelpCLI.h#L254-L263),
[Arduino forwarding](../src/XelpArduino.h#L115-L120),
[Arduino stream output](../src/XelpArduino.h#L243-L251), and
[the Arduino host stub](../tests/cpp/arduino_stub/Arduino.h#L50-L59).

### Proposed public contract

1. **The core generates LF for its own text line breaks.** Raw bytes supplied
   to `XelpPutc` or `XelpOut`, and application-provided text inside about,
   prompts or help descriptions, pass through the core as supplied, subject
   to the existing output and length rules. Portable `println()` generates
   LF. `XELP_ENTER_CR` and `XELP_ENTER_LF` remain receive-side settings.
2. **The transport chooses what its terminal receives.** Document a C output
   callback that inserts CR before a bare LF, with the previous-byte state
   in the port context obtained via `XELP_GET_APP_PTR`. It passes existing
   CRLF unchanged, even when CR and LF arrive in separate calls. The portable
   C++ example uses the same callback pattern, configured per console.
3. **Make the same policy opt-in at the Arduino adapter.** Use one clearly
   named setting such as `setTerminalCRLF(bool)` on `XelpArduino`. Keep the
   current byte-transparent default. In terminal
   mode, normalize at the adapter's shared normal-output hook. Core help and
   ENTER, portable handlers routed through the adapter, and inherited Arduino
   `Print` then use CRLF on that stream. Independent history of the last byte
   per sink lets USB opt in while a BLE client keeps its current wire format.
   Have `begin()` reset to byte-transparent mode and clear the remembered
   byte. Show the opt-in call after `begin()`. Document that terminal
   conversion applies to normal `Print::write()` bytes too. Use raw mode
   for binary or exact-byte protocols. Diagnostics added via `errOutput()`
   remain byte-transparent on their separate path. For a physical sink that
   also receives diagnostics or direct writes and needs one policy on every
   byte, apply conversion once at that common sink instead.

| Normal console bytes before the sink | Byte-transparent sink | CRLF terminal sink |
| --- | --- | --- |
| `A\nB` | `A\nB` | `A\r\nB` |
| `A\r\nB`, including separate writes | `A\r\nB` | `A\r\nB` |
| `A\rB` | `A\rB` | `A\rB` |
| `\n\n` | `\n\n` | `\r\n\r\n` |
| `\b \b` | `\b \b` | `\b \b` |

A global `XELP_EOL` setting would cover only selected producers. Existing
literal strings and inherited `Print::println()` would still have their
own bytes. It would also couple consoles with different transports in the
same firmware. A sink-level policy preserves the one-byte C interface and
keeps the core free of Arduino, transport state, and buffering. For the
Arduino implementation, reuse the byte funnel and preserve the current
`Print::write` return convention. Describe that convention in the adapter
docs so an application does not mistake the count for a UART delivery
acknowledgment. An Arduino raw-terminal example should demonstrate the opt-in
so users can copy it without building their own stream adapter.

## Documentation users can rely on

Make [Output Control in the C API reference](../docs/api-reference.md#output-control)
the canonical contract for the table, history rules, submission separator,
and backspace semantics. Add an adjacent line-ending section that compares
the core, portable `println`, Arduino `Print`, and the optional sink behavior.
Name the same C and C++ settings in the table or nearby. Cross-link it from
the [porting guide](../docs/porting.md#optional-backspace-handler),
[C++ guide](../docs/cpp-guide.md), [configuration](../docs/configuration.md),
and `llms.txt`. Mirror the changes in the published HTML API and porting pages.
Use the same language in the public header comments, tutorial, and `AGENTS.md`
so examples, humans, and tooling all see the same contract.

Three corrections are especially important.

- Replace the [password example](../docs/api-reference.md#password-entry-example).
  It sets and restores masking inside one synchronous callback, so the next
  line is never masked. Show the application entering protected input **before
  receiving any bytes**, handling submission separately, and restoring
  normal echo after that line completes or is discarded. For cancel, show
  discard as an owner-loop call between input calls. Name the handler that
  consumes the secret and keep value logging out of the sample.
- Show `echo(XELP_ECHO_OFF)` and `echo('*')` as separate, literal examples. The
  current [C++ guide](../docs/cpp-guide.md#output) uses bitwise `|` to spell
  alternatives. Copying it changes the mask. Explain that `echo(char)` takes
  a mode or mask character. `outputEnable(bool)` takes a boolean.
- Mention the intentional changes in the 0.4.2 changelog. In particular,
  protected-line history, echo restoration on a pending protected line, and
  the unified tail backspace behavior differ from 0.4.1. The porting example
  should show ordinary text serial and a byte-transparent or muted
  machine-readable channel without asking users to set private fields.

## Acceptance checks

| Area | Tests to add or adjust |
| --- | --- |
| C echo behavior | Capture exact bytes and callback counts with editing on and append-only. Test normal, mask, off, mute, configured hook, default erase, and empty backspace. Assert the same command bytes reach the intended handler under all applicable display policies. |
| Editor | Exercise actual Right and End in addition to Left and Home, plus insert, backspace, and forward Delete. Assert character replay uses the mask and movement/erase controls remain intact. The existing section titled LEFT/RIGHT only exercises Left and then insertion. |
| History | Verify protected lines submitted under mask and off stay out of recall, including restoration to normal immediately before ENTER. Check navigation while protected, enabling protection while browsing, cancellation, and overlong submission. Follow with a normal line and confirm normal history resumes. Preserve the existing mute-only history expectation. |
| Submission and diagnostics | Assert the separator, optional command output, and prompt in order, with echo-off and mute. Include CR, LF, and coalesced CRLF input so the output change cannot double-submit. Check separate error output while muted and both fallback settings. |
| Portable and Arduino wrappers | Exercise public `echo`, `outputEnable`, and command output on each, including append-only. Use the current Arduino `Print` stub for exact CRLF bytes in normal and terminal modes. Mix `help`, ENTER, portable output and inherited `println` on one terminal sink. Cover split CRLF, consecutive LFs, raw binary bytes including NUL, mute, and two adapters with different policies. Include a raw-terminal smoke check on a supported Arduino board. |

Existing tests already provide places to extend this coverage. Update
[the mid-line echo assertion](../tests/xelp_unit_tests.c#L3776-L3804)
and [the masked history assertion](../tests/xelp_unit_tests.c#L4743-L4769)
to reflect the new privacy behavior. The append-only profile and
[existing backspace mute test](../tests/xelp_unit_tests.c#L5974-L5991) are
good starting points for callback counts. Keep the checks in the existing C
profile and C++ suites and reuse the freestanding symbol check for any core
change.

### Scope for the patch

These changes can stay within the existing callback signatures, command
tables, raw spans, and per-instance register rules. The normal path remains
byte-at-a-time. The Arduino setting belongs exclusively to the adapter, and
the privacy state belongs to the instance that owns the input. The patch can
close both issues without involving the XelpScript experiment or adding a
global terminal mode.
