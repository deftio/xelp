# Fixes suggested for 0.4.1

Two issues are open, both from moving Firebrat onto 0.4.1 (`fe88dde`). [#29](https://github.com/deftio/xelp/issues/29) is the echo, mask and mute contract, including a real leak of masked input. [#28](https://github.com/deftio/xelp/issues/28) is output line endings. This note is the recommended fix for each, and the terminal model the docs have to carry so a caller never has to open `xelp.c`. It is a plan only.

The bar for the docs is that a programmer who imports xelp can predict every byte of interactive behaviour from one section. Which keys are accepted, which are ignored, what is echoed, what a mask hides, what mute silences, what ENTER prints, what a full buffer does, what history keeps, and what a compile flag removes. If a behaviour is missing from that section, it is not a behaviour we ship. If the code does something the section does not say, the sentence gets added or the code gets changed. A second, shorter copy in another page is how the current echo sentence survived: it says cursor motion is outside echo, and that sentence is the leak.

The docs checked against the code were `docs/api-reference.md`, `docs/porting.md`, `docs/cpp-guide.md`, `docs/configuration.md`, `docs/tutorial.md`, `docs/migration-0.4.md`, `llms.txt`, `AGENTS.md`, and the matching pages under `pages/`. The behaviour below is what `src/xelp.c` does today. Tutorial section 12 names the arrow keys and stops there. The api reference says echo does not affect cursor movement. Neither page says what a tab, a high byte, a partial ESC, or an arrow does in an append-only build.

Ship this as 0.4.2. The history change is a bug fix. The backspace change and the append-only key set are small, and both belong in the changelog, since a few builds will see different bytes.

## The terminal model

One new section in `docs/api-reference.md`, "Interactive input", is the contract. Tutorial, porting, the C++ guide, configuration, `llms.txt`, `AGENTS.md`, and the HTML under `pages/` link to it. They keep a sentence and the link. They do not restate the rules. `pages/` is hand-written, so the HTML twins of those pages get the same link. Nothing generates them from `docs/`.

The model a caller should be able to hold:

A byte becomes a key, the key is handled in the current mode, and output is one of three kinds. Echo, mute, and the error channel each own a fixed set of bytes, in every build. A compile flag removes a feature. It does not invent a second meaning for the same key.

### Bytes become keys

This is the same in every build. The accumulator already runs before the line editor, including when line editing is compiled out, so an arrow sequence is consumed rather than dumped into the buffer as `ESC [ A`. That fact is not written down anywhere.

* **Printable** - `0x20` through `0x7E` is that character.
* **Backspace** - `0x08` (BS), `0x7F` (DEL, what most terminals send), and `0x07` (the legacy `XELPKEY_BKSP`) are backspace.
* **ENTER** - CR, LF, or both, per `XELP_ENTER_CR` and `XELP_ENTER_LF`. With both enabled, a CR followed immediately by LF is one ENTER. The LF is swallowed.
* **ESC** - held until the next byte. `ESC [` starts a short CSI sequence: arrows, Home, End, Delete, Page Up, Page Down, and anything else of that shape. A finished sequence xelp does not use is ignored. `ESC` followed by any other byte is the ESC key, and that other byte is then handled on its own.
* **Mode switches** - CTRL-P enters CLI when CLI is compiled in. ESC enters KEY when a key table or a default key handler is set. CTRL-T enters THR when a pass-through function is set. A switch that does not apply falls through to the rules above. The switch key is not echoed and is not inserted.
* **Anything else** - ignored. Not echoed, not inserted. This includes tab, other control bytes, and bytes above `0x7E`.

Append-only builds do not follow the last rule today. After backspace and ENTER, any other byte is stored and echoed, including tab and high bytes. Line editing drops those. That split is invisible in the docs. Make append-only use the same set: printable, the three backspace values, and ENTER. Unknown bytes are ignored in both builds. Arrow, Home, End, Delete, Up, and Down are still consumed. With line editing compiled out they do nothing, and the section says so. With history compiled out, Up and Down do nothing, and the section says so.

A partial ESC sequence is held inside the instance. `XelpDiscardInput` clears it, along with a partial line, the CR/LF pair, and a history browse, and it prints nothing. A transport that drops bytes or reconnects calls it. Otherwise the next byte can finish a stale ESC.

### Modes

* **CLI** - keys assemble a line, as below. This is the mode after `XelpInit`.
* **KEY** - each completed key is dispatched. xelp does not echo it. The handler prints if it wants to.
* **THR** - each completed single-byte key is passed to the thru callback. xelp does not echo it. A multi-byte key is ignored.

### The line

* **Insert** - a printable character goes in at the cursor. With line editing compiled out, the cursor is always at the end, so this is append.
* **Backspace** - deletes the character before the cursor. At the start of the line it does nothing and prints nothing.
* **Editing keys** - Left, Right, Home, End, and forward Delete move or edit. Up and Down recall history when history is compiled in. The byte sequences are the usual ANSI ones. The section lists them.
* **Full buffer** - a character that does not fit is not stored and not echoed. On ENTER the whole line is discarded, never run as its prefix. R0 is `XELP_E_CMDBUFFULL`, the line is not saved, and the newline and the prompt still appear. The limit is `XELP_CMDBUFSZ - 1` characters, which the api reference already states.
* **Empty ENTER** - newline, then the prompt. Nothing is saved.
* **Prompt** - `XelpInit` does not print it. It is printed after every ENTER, as output. To show one at startup the application prints it. Feeding a newline also prints it, and that newline is an empty command.

### What the output callback receives

The table from issue 29, with the ENTER decision filled in. This replaces the echo section. The password sample moves here too, rewritten as the two-step pattern in the issue 29 notes: a command sets the mask and returns, the next line arrives as an ordinary command line, that handler reads it and restores echo, and the line is not in history.

| Kind | What it is | Echo | Mute | Error channel |
|---|---|---|---|---|
| Echo | the line being typed: characters, backspace erase, cursor motion, redraw, history recall | controls it | silences it | |
| Output | the prompt, help, the about text, anything a command prints, and the newline after ENTER | | silences it | |
| Errors | `XelpErr` / `err()` | | | always sent |

* **Normal** - echo shows the typed characters.
* **Off** - no echo bytes at all. No characters, no erase, no cursor motion, no redraw, no history recall. The prompt, the ENTER newline, and command output still appear.
* **Mask** - every echo byte that would have been a typed character is the mask, on every path. The output callback never receives the real text. Any byte other than `XELP_ECHO_NORMAL` (`'\0'`) and `XELP_ECHO_OFF` (`'\1'`) is a mask.
* **History** - a line entered while a mask is set is not stored. Up and Down do nothing for the whole time a mask is set. A line entered with echo off is stored. Empty lines are not stored. The same command twice in a row is stored once. The first Up saves the in-progress line, and Down past the newest entry restores it. Depth is `XELP_HIST_DEPTH`.
* **Backspace erase** - the callback when it is set, otherwise the three bytes `\b \b`, in both builds. It erases one cell. Line editing redraws the tail after a mid-line delete, so the callback does not reprint the line. Echo off and mute both skip it.
* **ENTER newline** - output. Echo off still sends `\n`, then the prompt. Mute silences both.
* **Line endings** - the core emits `\n`. A raw terminal translates in its output function. `XelpArduino::crlf(true)` is that translation on Arduino. Issue 28 has the details. Input accepting CR and LF does not change what xelp writes.

Scripts are not this path. `XelpParse` runs a buffer, does not echo, does not print a prompt, and splits commands on `\n`. The interactive ENTER rules belong to `XelpParseKey` only. One sentence in the `XelpParse` section says so and points here.

### Tests are the other half of the page

Each rule above gets an assertion on the exact bytes, in `tests/xelp_unit_tests.c`, with the line-edit and history rows under the ifdefs the file already uses. `make tests-profiles` is what proves the append-only build matches. A C++ test walks the echo rows through `XelpCLI`, because the wrapper must not grow its own meaning. The Arduino CRLF rows live in the C++ suite, against the stub stream.

The comments on those tests name the rule in the section. When a test and the section disagree, one of them is wrong and both get fixed in the same change.

## Issue 29, echo mask and mute

Masked input reaches the output callback in the clear, and echo-off does not mean the same thing in every build. An app author currently has to read `xelp.c` to find out.

What the code does:

* **Typing and redraw** - `_xelp_echo` and `_xelpRedrawFromCursor` already substitute the mask, and they emit nothing when echo is off.
* **Right and End** - `_xelpCursorMove` sends `*mCur` through `_xelp_cursor`. That helper checks echo-off and mute, and then writes the real character. Home and Left only send `\b`, so they do not leak.
* **History** - `_xelpHistSave` copies every non-empty line, mask or not. After echo is restored, Up prints it through `_ECHO` in the clear. That is row 4 of the issue.
* **Backspace** - with line editing off, BS and DEL call `mpfBksp` whenever output is enabled, including echo-off. With line editing on, the callback is never called. xelp sends `\b` and a redraw itself.
* **ENTER** - `_xelpHandleEnter` always does `_PUTC('\n')`, then the prompt through `XelpOut`. Mute can silence both. Echo cannot.

`docs/api-reference.md` currently says echo does not affect the ENTER newline, cursor movement, or the prompt. The cursor half of that sentence is the leak, written down as the contract. `AGENTS.md` repeats it. `test_EchoControl` checks stars for typed characters, and for backspace it only checks that nothing crashed.

The bytes this issue is about are the output table in the terminal model above. The code changes below are what make that table true. There is one write-up of the rules, in that section.

### ENTER stays a newline

The draft in the issue counts that newline as echo, and asks for a decision. Keep it as output.

Firebrat's Bluetooth console runs with echo off and depends on today's row 5, which is `\n` and then the prompt. `test_EchoControl` already requires the same byte. A local-echo terminal that has already moved to the next line will show a blank line. That client can live with the blank line. A byte pipe that does not local-echo the newline cannot invent one, and the prompt would sit on the previous line.

The terminal model says this in those words. The sentence in the api reference that groups the ENTER newline with cursor movement goes away with the old echo section. Cursor motion is echo. The newline after ENTER is output.

### Code

A small static erase helper, used by both CLI builds:

* **When** - return immediately when the console is muted (`mOutEnable` is 0) or echo is `XELP_ECHO_OFF`.
* **How** - if `mpfBksp` is set, call it. Otherwise emit `\b`, a space, and `\b`.
* **Append-only** - BS, BKSP and DEL shrink the buffer, then call the helper. Today this path ignores echo, and it emits nothing when the callback was never set. The same path stores any other non-ENTER byte. Change that to the printable range only, so a tab or a high byte is ignored here the way line editing already ignores it.
* **Line editing, cursor at the end** - shrink, then the helper, and no redraw. The helper is already the full erase.
* **Line editing, cursor in the middle** - shrink, call the helper, then `_xelpRedrawFromCursor`. The redraw paints the tail, including its usual trailing space, so the space from the helper is overwritten. Forward delete (`XELP_KEYCODE_KDEL`) stays redraw-only. It is not a backspace.

Right and End in `_xelpCursorMove` should emit the character with `_ECHO`, which already applies the mask, echo-off and mute. Left and Home stay on `_CURSOR('\b')`.

`_xelpRedrawFromCursor` and the character half of `_xelpHistReplaceLine` already mask. Leave them, and add tests so they stay that way.

History, two early returns:

* **Save** - `_xelpHistSave` already clears the browse at ENTER. After that, if `mEchoChar` is neither `XELP_ECHO_NORMAL` nor `XELP_ECHO_OFF`, return before the ring copy. The line is still dispatched. The handler has to see it.
* **Recall** - `_xelpHistRecall` returns immediately while a mask is set, before it copies the in-progress line into `mHistSaved`. Otherwise Up during the secret stores it, and a later recall after echo is restored can print it. Echo-off recall stays as it is: the line is kept, and while echo is off the recall prints nothing.

No new field and no new API. A mask character is any byte other than the two constants, which is the rule already.

The password sample in the api reference cannot work as written. A handler runs on ENTER and returns before the next key, so it cannot set the mask, read keystrokes, and restore the mask in one call. Replace it with the two-step pattern that actually exists: a command sets the mask and returns, the next line is typed under the mask and arrives as an ordinary command line (a default handler, or a flag on the app pointer), that handler reads `args` and sets echo back to normal, and the line is not in the ring. This does not need a password-read mode.

### Tests

These are rows of the terminal model, not a separate echo suite. Extend `test_EchoControl` in `tests/xelp_unit_tests.c`, and add the history rows next to the existing history tests. Assert exact bytes. Feed arrows with the existing `feedKeycode` helper so the CSI bytes are not part of the assertion. Guard the line-edit and history rows with the same ifdefs the file already uses, so `make tests-profiles` covers both builds. Add the ignored-byte rows (tab, a byte above `0x7E`, backspace on an empty line) in both builds.

The rows from the issue, as acceptance tests:

* **Echo off, `ab`, Backspace** - no bytes, both builds. The buffer holds `a`. The callback is not called.
* **Mask, `secret`, Left three, Right three** - six `*`, three `\b`, three `*`. The bytes `r`, `e`, `t` never appear. Append-only: six `*` and the arrows do nothing.
* **Mask, Home, End** - six `\b`, then six `*`. Append-only: nothing further.
* **Mask, ENTER, echo back to normal, Up** - `\n`, the prompt, and command output. The secret is absent. Up recalls the previous real command, or nothing if the ring was empty. Append-only has no history.
* **Echo off, ENTER** - `\n`, then the prompt. Both builds.
* **Callback set** - called for a backspace when echo is normal or a mask, in both builds. Not called when echo is off or the console is muted. Mid-line in the line-edit build: the callback, then the masked redraw of the tail.
* **Mute** - no bytes, and the callback is not called. Both builds.
* **Redraw and insert under a mask** - the tail is stars, spaces and backspaces. A direct test, so the path that already works cannot regress.

One C++ test in `tests/xelp_cpp_tests.cpp` should walk the leak rows through `XelpCLI::echo` and `parseKey`. The wrapper stores the mode on the instance and does not have its own echo path. The test is there so a later wrapper change cannot step around the C checks. It does not need a second copy of every profile.

### Docs

The rules live only in the Interactive input section. The old echo section and the password sample are removed, and a link is left behind. Other pages do the same: one sentence, then the link. A restated paragraph will drift, which is the failure this issue already hit.

* **`docs/porting.md`** - the backspace section becomes the link, plus the one constraint the callback author needs: it erases one cell, and line editing redraws the tail after a mid-line delete.
* **`docs/cpp-guide.md`** - the echo and mute bullet becomes the link. `echo()` and `outputEnable()` do not have a second meaning on the wrapper.
* **`docs/tutorial.md`** - line editing and history each keep their how-to, and point at the section for what the bytes are. The how-to must not contradict the section.
* **`llms.txt`** - the output-control bullet points at the section.
* **`AGENTS.md`** - the output-control section is replaced by the link. It currently repeats the sentence that treats cursor motion as outside echo. Agents will follow whichever copy they read.
* **`pages/api-reference.html`, `pages/porting.html`, `pages/tutorial.html`** - the same link, by hand.

Leave `docs/migration-0.4.md` alone. It describes 0.4.0, and its muted-backspace note stays true.

### Changelog lines

Under Fixed: a masked line is no longer recalled in the clear, and Right, End and history recall never emit the characters behind a mask.

Under Changed: append-only backspace with no callback emits `\b \b` when echo is on, append-only backspace with echo off no longer calls the callback, a line-edit build calls the backspace callback, and an append-only build ignores bytes outside the printable range, the same as line editing.

## Issue 28, output line endings

xelp ends its own lines with `\n`. Arduino `Print::println` ends them with `\r\n`. One console mixes the two, and a raw terminal staircases on the help list and on the line after ENTER. The serial monitors hide it. Nothing in `docs/` or `llms.txt` says what xelp emits.

Keep the core on `\n`. Put the translation in the output function, and give `XelpArduino` a switch for the same rule.

### Why the core stays on LF

Output is one byte through the callback the port supplies. The port is what knows whether the other end is a raw terminal.

Input is already settled, and it should stay a separate question. `XELP_ENTER_CR` and `XELP_ENTER_LF` accept CR, LF, or both, and `mLastWasCR` collapses a CRLF into one ENTER. `docs/configuration.md` says those flags affect interactive input only. They should not start meaning something about output.

The `\n` bytes are in several places, all of which a stream filter sees and a help-string edit would not:

* **ENTER** - `_PUTC(XELPKEY_ENTER)`, and `XELPKEY_ENTER` is `'\n'`.
* **Help** - `_PUTC('\n')` after each entry, plus the `\n` characters inside `XELP_HELP_CLI_STR` and `XELP_HELP_KEY_STR`, which go out through `XelpOut` one byte at a time.
* **The C++ wrapper** - `XelpCLI::println` writes `\n`.
* **Commands** - `XelpOut` writes whatever the command wrote.

Arduino is where the two conventions meet. `Print::println` writes `\r` then `\n`. The stub in `tests/cpp/arduino_stub/Arduino.h` matches that. `XelpArduino::write` passes each byte to `XelpPutc`, which calls `_out`, which writes the stream. Help and ENTER arrive at the same `_out` as a bare `\n`.

### The filter

One rule, the same one Firebrat already uses in `CrlfStream`: if this byte is `\n` and the previous byte actually written was not `\r`, write `\r` first. Remember the byte that was written.

On the C side this is a snippet in `docs/porting.md`, next to the output callback. A console that talks to `screen`, `minicom`, or `picocom` without `--imap lfcrlf` uses it. A console whose monitor already displays `\n` does not. No new macro in `xelpcfg.h`.

On `XelpArduino`, a method on the adapter, default off:

* **`crlf(bool)`** - off after `begin`, so existing sketches keep today's bytes. On, the filter runs in `_out` and `_errOut`.
* **State** - a flag and one previous-byte per stream, on the adapter. Nothing new in `XELP`. A copy carries the flag the way it already carries the stream pointers.
* **`println`** - with the filter on, Print's own `\r\n` stays a single CRLF, because the `\n` is preceded by `\r`. A bare `\n` from ENTER, help, `XelpOut`, or a portable `XelpCLI::println` gains one `\r`. The help list and a handler's `println` then agree.

Default off is deliberate. The monitors that hide the staircase are the common Arduino case, and the C++ tests already match `\r\n` from `println` and `\n` from the core. The new test is the one that turns the mode on.

Mute drops a byte inside `XelpPutc`, before `_out`. The remembered byte is the last one written, which is the right input to the rule.

### Tests

In `tests/xelp_cpp_tests.cpp`, against the stub stream:

* **Default** - a newline from the core is `\n`. `println` is `\r\n`.
* **`crlf(true)`** - ENTER, a help newline, and an `XelpOut` of `"\n"` each become `\r\n`. `println` is still one `\r\n`.
* **Error stream** - the same rule when `errOutput` is set and the mode is on.

### Docs

The line-ending rule is one bullet of the terminal model, not a separate essay. The porting page carries the filter snippet, because that is where a porter is writing the output callback. Everywhere else is a sentence and a link.

* **`docs/porting.md`** - the filter, next to the output callback.
* **`docs/api-reference.md`** - the bullet in Interactive input, and `XelpArduino::crlf` on the Arduino member list. `XelpCLI::println` stays `\n`.
* **`docs/cpp-guide.md`** - the Arduino bullet. `begin` is unchanged. `crlf(true)` is what a raw serial terminal wants. Serial Monitor can leave it off.
* **`docs/configuration.md`** - under ENTER key detection, one sentence: those flags choose which input bytes are ENTER. The link covers what xelp writes.
* **`llms.txt`** - the same bullet that points at Interactive input mentions `\n` and the Arduino switch.
* **`pages/porting.html`, `pages/api-reference.html`, `pages/configuration.html`** - the same sentence and link.

A C console in Firebrat keeps its stream filter. An `XelpArduino` console can call `crlf(true)` and drop the wrapper. That change is in Firebrat, not here.

### What I would leave out

A compile-time `XELP_EOL`, or a translator inside `_xelp_emit`, was the other suggestion. It would need a previous-byte on every instance to avoid turning Print's `\r\n` into `\r\r\n`, and a branch on every character. The default would still have to be `\n`, or every capture test changes. The ports that want CRLF are the ones attached to a terminal. The core can keep emitting LF.

Also leave `XELPKEY_ENTER` and the help strings as they are. Putting `\r` into those strings would change every platform, including the ones that do not want it.

## Order

Write the Interactive input section first, as the list of rules, and implement until the tests match it. The leak is the first code change. Line endings follow. A doc page that still describes the bytes in its own words gets cut back to a link in the same change.

* **The section** - Interactive input in `docs/api-reference.md`, with the output table, the key rules, the line rules, and the line-ending bullet. Links replace the old echo wording in the api reference, the tutorial, the porting guide, the C++ guide, configuration, `llms.txt`, `AGENTS.md`, and the HTML pages.
* **29, code and tests** - erase helper, Right/End through `_ECHO`, history skips a masked line, arrows ignored while a mask is set, append-only accepts the same bytes as line editing. `make tests` and `make tests-profiles`.
* **28, adapter, snippet, tests** - `crlf` on `XelpArduino`, the porting filter, the C++ tests above. The section's line-ending bullet is that behaviour.
* **Read-through** - someone who has not opened `xelp.c` can answer, from the section alone, what echo off does to backspace, what a mask does to Right and to history, what ENTER prints, what a tab does, what an arrow does with line editing compiled out, and who turns `\n` into `\r\n`. If any answer is still "it depends, check the source", the section is not done.
* **Changelog** - the Fixed and Changed lines, under a 0.4.2 heading when the version is bumped.

`docs/migration-0.4.md` stays the 0.4.0 document. No new password API, no `XELP_EOL`, and no change to the ENTER key flags.
