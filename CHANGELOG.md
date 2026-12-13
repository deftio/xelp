# Changelog

All notable changes to xelp will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/),
and this project adheres to [Semantic Versioning](https://semver.org/).

The version source of truth is `XELP_VERSION` in `src/xelp.h` (hex format).
Versions always use three-component semver (e.g. `0.3.0`, never `0.3`).

## [0.4.5] - 2026-12-13

Fixes from the 0.4.4 review ([#36](https://github.com/deftio/xelp/issues/36)).
The main fix stops a settings mismatch between the application and `xelp.c`
from corrupting memory. The rest make configuration, line endings and session
handling work the way a programmer would expect.

### Behavior changes

- **`XelpArduino` ends lines in CR LF by default.** xelp's own output (Enter,
  help, `XelpCLI::println`) now matches Arduino's `Print::println()`, which
  already wrote CR LF, so a raw terminal no longer shows mixed endings.
  `begin()` turns conversion on; call `crlf(false)` after it for a peer that
  needs bare LF.
- **`=0` turns a feature off.** `-DXELP_ENABLE_THR=0` and
  `#define XELP_ENABLE_THR 0` used to leave the feature on, because the
  switches were tested with `#ifdef`. Every `XELP_ENABLE_*` switch,
  `XELP_ENTER_LF` and `XELP_ENTER_CR` now treat `0` as off and an empty
  definition or `1` as on, the same in `xelp.c` and in the headers.

### Fixed

- **A settings mismatch corrupted memory.** When the application and `xelp.c`
  were built with different settings (a `#define` in an Arduino sketch, a
  `-DXELP_CMDBUFSZ` on one file only), the two disagreed on the size and
  layout of `XELP`, and `XelpInit` wrote past the application's object.
  `XelpInit` and `XelpCopy` are now macros that pass a layout signature
  computed from the caller's settings (`XELP_LAYOUT_SIG`: `sizeof(XELP)`, the
  feature switches, buffer and register sizes and number types). On a
  mismatch `XelpInit` writes only the first member, returns the new
  `XELP_E_LAYOUT` (-5), and every function that takes the instance does
  nothing and returns `XELP_E_LAYOUT`, so the console stays inert even if the
  result is ignored. Same-sized layouts with different offsets are caught too.
  `XelpCLI::init()` returns the result, and `XelpArduino::begin()` also prints
  why on its stream. Plain functions named `XelpInit` and `XelpCopy` remain
  for code that takes their address.
- **Arduino IDE users could not change settings.** The quick start now
  explains why a `#define` in the sketch never reaches the library and how to
  set options for both: `build_opt.h` on the ESP32 cores, `--build-property`
  with arduino-cli, `platform.local.txt`, and PlatformIO `build_flags`, each
  checked against the pinned cores.
- **A command that needs `XelpArduino` failed silently on a plain `XelpCLI`.**
  It still returns `XELP_E_ERR` (the table is a plain array of
  `XelpCLI::Cmd`, so this cannot be a compile error without breaking shared
  and `extern` tables), and now also writes
  `xelp: this command needs an XelpArduino console` to the error channel.
- **README links broke in installed packages.** The PlatformIO, Arduino and
  ESP-IDF packages ship `README.md` without `docs/`. Its links are now
  absolute and pinned to the release tag; `tools/update_badges.py` moves the
  pin at each release and `make lint` rejects a relative link. Fixed the
  "mallocand" typo.

### Added

- **`XelpRestart()`** (`restart()` in C++) starts a new session on a
  configured console, for a new connection or user, instead of replaying the
  whole setup. What the remote user can change from the keyboard is reset
  (line, key decoder, history, registers, an echo mask, the mode); what only
  the application sets is kept (tables, callbacks, prompt, about text, app
  pointer, mute, echo off; on Arduino also the stream and CR LF setting).
- **`XelpPrompt()`** (`prompt()` in C++) prints the prompt the way Enter does,
  for the first prompt. Examples used to feed a fake `'\n'`, which also went
  through the line, history and `r0`.
- **`XELP_CMD_TABLE_EXTERN` and `XELP_KEY_TABLE_EXTERN`** define a table with
  external linkage (`extern constexpr`) for one declared in a header, so a
  shared table no longer needs the hand-written array and terminator.
- **`onUnknown()` takes a C-signature handler** as well as the `XelpCLI&`
  form. `setDefaultCommandHandler()` is now the same hook under the C name.

### Changed

- **Size.** The layout check costs about 20 bytes per public entry point on
  Cortex-M0: with everything on, `xelp.o` grows from 4370 to 4830 bytes, and
  KEY only from 468 to 760, counting the new and address-taking functions,
  about 170 bytes of which `--gc-sections` drops when they are unused.
  `sizeof(XELP)` grows by one `unsigned int`.
- **Examples** use `prompt()` / `XelpPrompt()` for the first prompt, and the
  shared C++ example table uses `XELP_CMD_TABLE_EXTERN`. The ESP32 BLE example
  calls `restart()` for each new peer instead of setting the console up again.
- **Browser demo** - `pages/demo/console.wasm` is rebuilt from this source
  (9684 bytes, was 9388) and starts with the prompt instead of a blank line.

### Tests

- `make tests-config` (part of `make validate`): every spelling of every
  switch, alone and with its dependents, in C89 `-pedantic -Werror` on each
  available compiler; and programs built with settings that differ from
  `xelp.c` (smaller and larger buffers, other history depth, registers,
  prompt, ENTER settings, and an equal-sized layout with different offsets),
  in C and C++, under ASan and UBSan where available, checking that nothing
  outside the application's object is written.
- Unit tests for the layout check at every entry point (including an
  uninitialized instance and the address-taking functions), `XelpPrompt`
  (TIO-21) and `XelpRestart` (TIO-03, -04, -06, -08, -10, -11, -13, -21), and
  terminal-profile checks of both in CLI-less builds.
- C++ tests for `init()` results, `prompt()`, `restart()`, both `onUnknown`
  forms, `extern` tables, the CR LF default and the wrong-wrapper message. The
  ESP32-S3 BLE checks expect CR LF.

### Documentation

- Quick start, terminal contract, C++ guide, API reference, configuration,
  build profiles, porting, AGENTS.md and llms.txt describe the layout check,
  `=0`, the CR LF default, `XelpRestart`, `XelpPrompt` and the `_EXTERN`
  macros.

### Credits

- The fixes, tests and documentation in this release were done with
  substantial help from Anthropic's Claude (Claude Code), under the
  maintainer's direction and review.

## [0.4.4] - 2026-12-12

This patch adds optional shorthand for C++ and Arduino command and key tables.
Existing C and C++ users can upgrade without editing their tables.

### Added

- `XELP_CMD_TABLE(table, entry, ...)` and `XELP_KEY_TABLE(table, entry, ...)`
  declare named `static constexpr` arrays and append `XELP_FUNC_ENTRY_LAST`.
  Pass the arrays to `commands()` and `keys()` on either C++ wrapper.
- `XELP_CMD(handler, name, help)` builds a constant command-table entry for
  `XelpCLI`, `XelpArduino` and raw C handlers in C++11. It reports the expected
  signatures when a named handler has the wrong type. ([#34](https://github.com/deftio/xelp/issues/34))
- `XELP_KEY(handler, keycode, help)` does the same for KEY tables: `XELPRESULT`
  or `void` handlers taking `XelpCLI&` (or `XelpArduino&`) and an `XELPKEYCODE`,
  and raw `XELPRESULT fn(XELP*, XELPKEYCODE)` handlers.

### Fixed

- The macOS CI job passes ShellCheck 0.12 by avoiding `grep -q` in pipelines
  that use `pipefail`.
- CodeQL traces a single full-profile build of the C core and C++ wrappers.
  This avoids a duplicate numeric-parser definition in the scan database
  that caused [CodeQL alert #2](https://github.com/deftio/xelp/security/code-scanning/2).
- **`CMakeLists.txt` reported version 0.4.0** for 0.4.1 through 0.4.3. It now
  carries the release version, and `tools/release.sh` syncs it and
  `tools/release_verify.sh` checks it with the other manifests.

### Tests

- Must-fail compile checks for `XELP_CMD` and `XELP_KEY` with wrong signatures
  on `XelpCLI` and `XelpArduino`, and for an argv handler in a build without
  argv; `XelpArduino` tables built with both macros are `constexpr` in gnu++11.
- `XELP_KEY` entries run on the console that received the key, for portable,
  `XelpArduino&` and raw C handlers and for a multi-byte keycode.
- The ESP32-S3 hardware checks read the expected version from `src/xelp.h`
  instead of a literal.

### Documentation

- The website tutorial highlights C, C++ and shell snippets. The browser demo
  uses a 24-row serial-style screen with wrapped columns and local scrollback.
- The Arduino quick start documents the existing `XELP_CMDBUFSZ` build flag,
  the overlong-line status, and how `begin()` relates to `init()`.

## [0.4.3] - 2026-12-10

### Behavior changes
- **Per-instance prompts work in the default build** (TIO-21, #32). `XelpInit` sets each instance's prompt to `XELP_CLI_PROMPT` (`xelp>`), and the CLI prints the instance's prompt, so `XELP_SET_VAL_CLI_PROMPT`, `setPrompt()` or assigning `mpPrompt` takes effect at the next prompt, including from a command. Before, the default build always printed `XELP_CLI_PROMPT` and silently ignored the setter unless `xelp_ovr.h` set `XELP_CLI_PROMPT` to `(ths->mpPrompt)`; that setting still builds and is no longer needed. A null or empty prompt prints none. `#undef XELP_CLI_PROMPT` builds with no prompt, and then the setters do not compile. A build without CLI keeps the prompt field and setters, as in 0.4.2, so shared setup code still compiles; it never prints a prompt. `XelpInit` now reads `XELP_CLI_PROMPT` once per instance, where 0.4.2 read it at every prompt, so a setting that calls a function or reads changing state is evaluated only at `XelpInit`.
- **A callback that mutes output or changes echo during a line redraw** takes effect from the next byte (TIO-08, TIO-11). Before, the cursor and blanking bytes of that redraw still went out after a mute. A masked line stays hidden whatever a callback does (TIO-11).

### Fixed
- **`XELP_SET_VAL_CLI_PROMPT` did not take an expression** such as `*p`, unlike the other setters; its argument is now parenthesized.
- **`examples/esp32-wifi`** called `setPrompt()` without the override, so it showed `xelp>`; it now shows `wifi>` and `esp32>` as written.

### Changed
- **Smaller core, same behavior.** The core was reworked for size with no change to the API or to what a console sends: unit tests, the terminal rules, and a differential test that feeds the same random key streams to 0.4.3 and the new code in all 18 build profiles show the same bytes and the same `r0` (the one exception is in Behavior changes, for callbacks that mute mid-redraw). Where the bytes went:
  - **One line edit** - `_xelpSplice()` replaces the separate insert, Backspace, Delete, Ctrl+U and history-redraw code. Multi-byte keys map to editor actions through one small table, so the Home and End aliases are table rows instead of switch cases.
  - **Field order in `XELP`** - small, often-used fields now come before the buffers, so the short load and store instructions on Thumb, AVR, RV32C and Xtensa reach them. This was the largest single saving (about 200 bytes on Cortex-M0, 330 on AVR). Source compatibility is unchanged: the fields, macros and setters are the same, and code that reaches fields by name builds as before. Field offsets and `sizeof(XELP)` differ, as they already do between feature profiles; rebuild xelp with the header it ships with.
  - **Numbers** - the parser catches overflow by checking for unsigned wraparound against one limit instead of three precomputed thresholds, and the formatter uses one loop for decimal and hex.
  - **argv decoding** - `XelpBuf2Argv` copies the line to the start of its scratch buffer and decodes it in place in one loop. The input may be one of its own earlier tokens, to split a quoted argument again.
  - **Tokenizer table** - two bytes per entry instead of three (flags and next state share a byte), 62 bytes instead of 94.
  - **History, help key names and string output** - shorter shared code for Up and Down, key names looked up by one byte, and one loop behind `XelpOut` and `XelpErr` that looks up the callback for every byte and stops at once when there is none.
- **Comments** - the editor, tokenizer table, number parser and struct layout explain why they are shaped the way they are, including two compiler pitfalls: equality chains that GCC lowers to a jump table needing `__gnu_thumb1_case_*` on Cortex-M0, and an avr-gcc 7.3 LTO branch-length bug (`R_AVR_7_PCREL`) that an earlier shape of the splice triggered in the Arduino AVR sketches.

- **Browser demo** - `pages/demo/console.wasm` is rebuilt from this source (9388 bytes, was 10350); its transcript is unchanged.
- **Parser table generator** - `tools/xelp_parser_sm_gen.py` writes the packed table, refuses a table that does not fit it, and `--check` compares its tables with `xelp.c`; `make lint` runs the check.

### Size
- Cortex-M0 (`-Os`, `make sizes`): everything on is 4370 bytes (was 4914 in 0.4.2, 11% smaller), CLI only 2036 (was 2156), KEY only 468 (was 484). In the cross-build size report (everything on, against 0.4.2) every target is smaller: ARM Thumb −524, RISC-V rv32 −488, Xtensa LX7 −432, AVR ATmega328P −1145, MSP430 −584 bytes.
- RAM: `sizeof(XELP)` is 4 bytes smaller on 32-bit targets in every profile (KEY only 60, CLI 156, everything on 560) and 8 bytes smaller on 64-bit targets; 8- and 16-bit targets are unchanged. On AVR the read-only data the linker copies to SRAM drops from 299 to 226 bytes.
- Stack: the number formatter's frame grew from 48 to 64 bytes on Cortex-M0 and from 24 to 36 on AVR (register use in the shared loop, not its 10-byte digit buffer).

### Tests
- The `XelpBuf2Argv` fuzz harness re-splits one of its own tokens in place and aborts unless the result matches splitting a copy from a separate buffer.
- Callbacks that change echo, mute, or the output and error callbacks while xelp writes (TIO-08, TIO-11, TIO-13), and `XelpBuf2Argv` given one of its own tokens as input, at the start of the scratch buffer and at an offset, plus `;`, newline and `#` right after a quoted token.
- Help prints CSI-shaped keycodes that have no name (`ESC [ A ~`, `ESC [ 3`, `ESC [ G`) as hex, and the decimal parser reports `XELP_E_OVERFLOW` for `UMAX+1` through `UMAX+4`, where only the final digit add overflows.
- TIO-21 in the terminal contract, with unit tests (two consoles, a command that changes its own prompt, null and empty prompts, copy and re-init), C++ and `XelpArduino` checks, a `no-prompt` profile, and must-fail compile tests for the setters in a build without a prompt. The KEY-only, THR-only and no-CLI terminal profiles check that the prompt setter still builds there and prints nothing.

### Credits
- Done with Anthropic's Claude (Claude Code), under the maintainer's direction and review.

## [0.4.2] - 2026-12-07

### Behavior changes

- Masked input stays masked during cursor movement and redraws and stays out of both history buffers. Restoring normal echo mid-line keeps the pending line hidden. Echo-off and mute leave ordinary history available (TIO-08, TIO-10, TIO-11, #29).
- Both CLI editors use the same visible tail Backspace callback or `\b \b` fallback. BS and DEL erase backward, BEL is ignored, and Ctrl+U clears the pending line, including overflow, without dispatching (TIO-01, TIO-09, TIO-16, TIO-19).
- Complete CSI sequences survive packet splits and unsupported long keys are consumed whole. SS3 cursor keys and additional Home and End forms are recognized. KEY-only and THR-only builds start in their first available compiled mode (TIO-02, TIO-17).
- A CLI CR claims its paired LF even when the command switches modes. KEY and THR receive independent CR and LF bytes. A command that leaves CLI gets no trailing CLI prompt (TIO-03, TIO-04, TIO-05, TIO-12, TIO-18).
- `XelpArduino::crlf(true)` normalizes normal output to CRLF at the bound stream. Conversion is opt-in and preserves existing CRLF across split writes (TIO-14, #28).

- Ctrl+U (`XELPKEY_KILL`, new in `xelpcfg.h`) clears the pending line in both CLI builds without running anything. Undefine it to turn the key off (TIO-16).
- `XelpDiscardInput` also drops a history draft saved by Up, along with the mask mark (TIO-06, TIO-10, TIO-11).
- `XelpArduino::begin()` no longer installs its own Backspace eraser. The core's `\b \b` fallback sends the same bytes (TIO-09).
- Inserting mid-line redraws the tail without the trailing blank it used to send, so a line that exactly fills the terminal row no longer wraps. Deleting mid-line still blanks the freed cell (TIO-07).
- Help lines up its descriptions. Each section pads names with spaces to its longest name, capped at the new `XELP_HELP_PAD` (default 16), then two spaces; before, a tab separated them, which misaligned names of 8 or more characters and showed as one space in many BLE apps. `XELP_HELP_PAD 0` restores the tab (TIO-20).

See the [terminal contract](docs/terminal.md) for exact byte transcripts, the recovery rules, and porting examples.

### Fixed
- **KEY-only and THR-only builds with the default settings did not compile in 0.4.1.** Argv parsing stayed on without CLI and called the CLI number parser. `xelpcfg.h` now turns `XELP_ENABLE_ARGV` off without CLI, as it already did for line editing and history (TIO-17).
- **`docs/api-reference.md` and its page still said 0.4.1.**
- **`XelpNextTok` could call `memcpy`.** It copied a token with a struct assignment, which GCC turns into a `memcpy` call at `-Os` on RISC-V and MSP430, and at `-O0` on Xtensa, even with `-ffreestanding`. The tokenizer now writes straight into the caller's buffer, which is also 8 to 62 bytes smaller on every target. `make m0-check` now checks for undefined symbols on RV32, Xtensa LX7 and MSP430 as well as Cortex-M0, in every profile and at every optimization level.
- **The BLE examples could send one client's output to the next.** If a client disconnected and another connected between two passes of `loop()`, queued output went to the new client. Output is now tied to the connection it was written for and sent to that connection's handle only, and a new client gets a fresh console with no history from the previous one (`examples/cpp/esp32-arduino-ble`, `examples/esp32c6-wifi`, with host tests).
- **Docs:** THR is described as forwarding decoded single-byte keys (TIO-18), not every byte. The profile snippets are now `xelp_ovr.h` files that remove what the profile leaves out. Calling `XelpParseKey` from a handler needs reentrant code generation, which SDCC's 8051 small model does not give; the terminal guide shows a deferred switch for such builds. The masked-input example installs `unlock` only after `login`. Number parsing comes with CLI, and argv needs CLI.

### Tests and tooling
- **Every mode combination is tested.** The unit suite now builds and runs in 16 profiles, including CLI only, no KEY, no THR, line editing without history, Ctrl+U off (with and without line editing), CR-only and LF-only Enter. Builds without CLI run `tests/xelp_terminal_profiles.c`, which now has labelled checks for KEY only, THR only and KEY plus THR.
- **Terminal conformance tests.** New tests compare output byte for byte for the Enter transcript in each echo setting, the editing walkthrough in both editors, history order and drafts, mode switching, KEY and THR dispatch, escape sequences, the error channel, and two consoles fed alternately.
- **`make io-contract` checks results, not names.** It runs the C, profile and C++ suites, reads their logs and requires every rule in the terminal contract to have a passing assertion, labelled with its ID, in each build that must test it, and in every C++ compiler and standard. Each run writes its own log, a stale log fails, and only a `PASS` result counts. Before, a comment naming the rule was enough.
- **Size report with RAM.** `make size-report` cross-compiles every architecture and writes `build/sizes.json` and `build/sizes.md`: code for KEY, CLI and FULL, RAM per console instance (`sizeof(XELP)`), static RAM (zero wherever the toolchain reports it), and the change in FULL code since the previous release (`dev/sizes/`). Sizes are release information; nothing fails on size. The README and site tables gain the RAM columns. The report records the version of the source it measured, and the table updater refuses a report from another source tree or with missing figures.

- **ESP32-S3 hardware checks.** `make hw-esp32s3` (`tests/hardware/esp32s3/`) builds and flashes the USB + BLE example, then runs 24 USB serial and 15 BLE checks against the board, labelled with the terminal rules they cover. First run on an Adafruit QT Py ESP32-S3: all pass. It found that the example's diagnostics on USB ended in a bare LF; they now end in CR LF.
- **JumpBug 1.1.0** (the in-repo test framework). Its result codes are unchanged: 0 pass, positive warning, negative fail.
  - `JumpBug_SetWarnAsError(1)` makes warnings failures; the xelp C and C++ suites turn it on. Before, a failed check in the C suite's `JB_ASSERT(failed_condition, ...)` style was a warning, and failed the run only because the test returned an error. Three `XelpExecKC` checks returned `r` instead, which could be success; they now return `XELP_E_ERR`.
  - Failures and warnings print their message, file and line. A unit fails if any of its cases failed, and a run with no cases fails.
  - `JB_EXPECT(ok, msg)` is a positive-sense check; `T_EXPECT` uses it. `JB_ASSERT_RET` returns on any failure, including a warning treated as an error.
  - The YAML log is valid YAML: one `result` per case, failures at the right indent, messages escaped, and a new `resultCode` field. PyYAML reads the full xelp log.
  - Per-unit warning counts reset between units, number output handles every `int`, the never-defined `JumpBug_TestRunner` declaration is gone, and the framework builds clean with `-std=c89 -pedantic` and as C23, with `const char*` messages (no `const_cast` in the C++ tests).
  - `docs/testing.md` and the `AGENTS.md` test example describe the real API.

### Size notes
Measured against 0.4.1 on every cross-build target (`.text` bytes, `-Os`; RAM is `sizeof(XELP)` with default buffers, the same in both releases). The full table is in `build/sizes.md` after `make size-report`.

| Target | KEY | CLI | FULL | RAM KEY / CLI / FULL |
|---|---|---|---|---|
| ARM Thumb | 466 -> 524 | 3189 -> 3677 | 4578 -> 5102 | 64 / 160 / 564 |
| Xtensa LX7 (ESP32-S3) | 444 -> 541 | 3187 -> 3655 | 4562 -> 5034 | 64 / 160 / 564 |
| RISC-V (rv32) | 580 -> 668 | 3710 -> 4318 | 5330 -> 5944 | 64 / 160 / 564 |
| AVR (ATmega328P) | 814 -> 1004 | 5447 -> 6267 | 7681 -> 8567 | 33 / 113 / 507 |
| MSP430 | 588 -> 774 | 4534 -> 5280 | 6278 -> 7034 | 34 / 114 / 508 |

- **ARM Thumb FULL grows 11%** (+524 bytes). The growth is the new behavior: the merged editor with Ctrl+U and the mask mark, SS3 and long-CSI decoding, the Home and End aliases, the CR LF and prompt rules (+388 together), and aligned help (+144, TIO-20). Each was measured; compacting the decoder saved 16 bytes, restructuring the help layout brought it down from +207, and removing a struct copy from `XelpNextTok` saved 8. With `XELP_HELP_PAD 0` (the tab), ARM Thumb FULL is 4938 bytes.
- **About 5 KB on ARM Thumb and ESP32-S3 with everything on** (5102 and 5034 bytes, under the 5120-byte reference line). Other 32-bit ISAs were over 5 KB in 0.4.1 too (RISC-V rv32 5330, ESP8266 5075, ARM32 6746). The 5 KB line is a reference in the report, not a gate.
- **RAM is unchanged** with CLI: the mask mark uses a spare bit of an existing field. KEY-only instances are 1 byte smaller on 8- and 16-bit targets (the CR LF flag now exists only with CLI). xelp's source has no mutable globals; static RAM (`.data` + `.bss`) measures 0 on every target whose toolchain reports it (18 of 22).

### Project files
- **SECURITY.md** - report vulnerabilities through GitHub's private advisory form; scope, testing, and a privacy statement (xelp collects no data).
- **CODE_OF_CONDUCT.md** - the Contributor Covenant 2.1.
- **Issue and pull request templates** - a bug report form that asks for version, target, toolchain and `xelp_ovr.h`; a feature request form; a PR checklist.
- **License** - `LICENSE.txt` now covers 2005-2026 and names xelp; every source file carries the same copyright line and an `SPDX-License-Identifier: BSD-2-Clause` tag.
- **README** - reorganized so install and quick start come first; release instructions moved to `release_management.md`. The mode diagram showed the switch keys in a chain; each key now goes straight to its mode.
- **Quick start by platform** - `docs/quickstart.md` and `pages/quickstart.html`: install and a first console on Arduino, PlatformIO, ESP-IDF, the Pico SDK, bare metal (C and C++) and Linux, each matching a CI-built example.
- **Site** - a terminal guide page (`pages/terminal.html`) with an "At a glance" walkthrough of keys and screens, generated from `docs/terminal.md` with the quick start and porting pages (`make pages`; `make check` fails if a page is out of date). The porting page had fallen behind its Markdown. Every page links Quick Start and Terminal. The home page gains an Install section and drops stale claims (sizes, test counts, static RAM).
- **Try it in the browser** - `pages/try.html` runs `xelp.c`, compiled to WebAssembly, against a simulated board with an RGB LED and an analog input. It shows line editing, history and KEY mode, with the C and C++ source of the console. `tools/build_web_demo.sh` rebuilds `pages/demo/console.wasm` (Clang with wasm32 and `wasm-ld`), and `make pages` puts the current source into the page.
- **Copyright** - 2005-2026 everywhere: xelp grew out of earlier projects and was unified under the xelp name over a decade ago.
- **Example transcripts** - the C++ example READMEs showed `xelp 0.4.0`; they now show 0.4.2.
- **llms.txt** - updated for 0.4.2: THR forwarding, Ctrl+U, masked input, the terminal contract, argv needing CLI, and the security and conduct files.

### Credits
- The review, design, implementation and tests of this release were done with substantial help from Anthropic's Claude (Claude Code), under the maintainer's direction and review. The terminal contract (`docs/terminal.md`) was written by the maintainer with Claude's edits.

## [0.4.1] - 2026-12-03

**0.4.0, published everywhere.** The library is the same as 0.4.0; only the version macro changed. The v0.4.0 tag was pushed, but its release workflow failed before publishing, so 0.4.0 reached the Arduino Library Manager (which reads tags) and nowhere else. 0.4.1 is the 0.4.0 library on GitHub Releases, PlatformIO and the ESP Component Registry, and the next version on the Arduino Library Manager. The 0.4.0 notes below describe the library changes. The v0.4.0 tag is left in place.

### Fixed
- **The release workflow could not pass.** `release.yml` ran `make lint` without installing actionlint, which `make lint` requires. The release workflow now runs no tests: it checks that the tag, `xelp.h`, the manifests and the dated notes agree and that the tagged commit is on master, then publishes. Every commit on master already passed CI on an up-to-date branch.
- **The release script could not see the release run.** It looked the run up with `gh run list --branch <tag>`, which came back empty during the 0.4.0 release, and waited 20 minutes without reporting the failure. Runs are now matched by tag and commit, the lookup is tried against the last published release before anything is pushed, and the release tests serve the script real `gh` output.
- **A failed release run now stops the release at once**, naming the failed jobs and printing their log. Running the script again re-runs the failed jobs once (for a registry outage or a token fixed in the repository secrets); a second failure needs a new patch version.
- **An existing GitHub Release no longer counts as done.** `release.yml` creates the Release before it uploads to the registries, so the script now waits for the whole run to succeed.

### Changed
- **CI runs in a few minutes, and is the only test gate.** Every job runs in parallel: the unit and coverage suite on Ubuntu GCC and macOS Clang, one job per Arduino core, the three fuzz harnesses (one minute each, on every PR), the Cortex-M0 symbol and `-nostdlib` link checks, and a PlatformIO and ESP-IDF pack of the library. The ESP-IDF, Pico SDK and bare-metal C++ examples (about 8 minutes) build when `src/`, `examples/cpp/` or their build files change. Ubuntu Clang is dropped; macOS covers Clang. One summary job, `ci-ok`, passes only when every job passed, and branch protection requires it with the three CodeQL analyses.
- **The release script no longer repeats CI.** The local `make check`, the second `make check` and cross-build on the merged commit, and the 90-minute fuzz campaign are gone. The squash-merge commit is checked to have the same tree as the PR head that passed CI. The Docker cross-build still runs locally, because the size tables are committed with the release. A release takes about 20 minutes, most of it waiting for CI.
- **One command, one approval.** `tools/make_release.sh` is now `tools/release.sh` (also `make release`), documented in `tools/release.md` and `--help`. It runs local CI (`make validate`, `make m0-check`, after the cross-build) before anything is pushed, opens the release PR and waits for GitHub CI, then asks once: hardware checks done or waived. Nothing is merged, tagged or published before that answer, and nothing stops after it. `--yes` skips the prompt.
- **One release check everywhere.** `tools/release_verify.sh` is the version, manifest and notes check used by the release script, by CI on a release PR and by `release.yml` on the tag. The tool setup for CI is in two shared actions (`.github/actions/host-tools`, `.github/actions/registry-tools`), so the workflows cannot drift apart again.
- **Release tests rehearse a whole release.** A sandboxed run goes from preflight to published against a simulated GitHub: PR, squash merge on the sandbox origin, tag, release run and registries.

### Credits
- The diagnosis and the CI and release changes were done with Anthropic's Claude (Claude Code), under the maintainer's direction and review.

## [0.4.0] - 2026-12-02

**One release for every channel.** GitHub Releases, the Arduino Library Manager, PlatformIO and the ESP Component Registry all get 0.4.0. The Arduino Library Manager never indexed 0.3.1 to 0.3.5, so Arduino users move from 0.3.0 straight to 0.4.0. See [docs/migration-0.4.md](docs/migration-0.4.md); almost every change is a compile error that points at the line to fix.

### Breaking
- **Platform callbacks receive the instance.** The output, error, backspace, pass-through and mode-change callbacks now take `XELP*` first, the way command handlers already did: `void out(XELP*, char)`, `void bksp(XELP*)`, `void thr(XELP*, char)`, `void mode(XELP*, int)`. One function can serve any number of consoles.
- **Setters are arity-checked.** `XELP_SET_FN_OUT`, `_ERR`, `_BKSP`, `_THR` and `_EMCHG` reject a 0.3.x callback with a hard compile error on every C89 compiler, not a warning. They no longer take `0`; use the new `XELP_CLR_FN_*` macros to unbind (XelpInit already clears every callback).
- **Number parsing is wider and renamed.** `XelpParseNum`, `XelpNextInt`, `XelpArgInt` and `XelpArgvInt` became `XelpStrToNum`, `XelpNextNum`, `XelpArgNum` and `XelpArgvNum`, typed `XELPNUM` (default `long`). `XelpStr2Int` is removed: it returned 0 on bad input, so it could not tell `"0"` from garbage. Out-of-range input returns the new `XELP_E_OVERFLOW` (was `XELP_E_ERR`), and leading and trailing spaces and tabs are trimmed.
- **Table pointers are `const`.** Non-const tables still assign; code that wrote through `mpCLIModeFuncs` or `mpKeyModeFuncs` does not compile.
- **One stop rule for tables.** Every walk ends at the first null function pointer. CLI dispatch used to stop at the first null name. An entry with a function but no name is skipped.
- **Default handler only when no name matched.** A matched handler returning `XELP_E_CMDNOTFOUND` keeps that result and the line goes no further (it used to reach the default handler too). With no table set, the default handler and help still run, and r0 is always written.
- **Built-in `help`.** The core answers `help` (`XELP_HELP_CMD`) when the table has no entry of that name. `#undef XELP_HELP_CMD` restores the old behavior.
- **An overlong typed line is discarded, not truncated.** A line longer than the buffer used to run as its first `XELP_CMDBUFSZ - 1` characters. It is now dropped at ENTER: R0 is `XELP_E_CMDBUFFULL`, nothing is dispatched, the line is not saved to history, and the characters that did not fit are not echoed.
- **CTRL-P always reaches CLI.** It used to be ignored when no CLI table was set, which could leave a console with only a default handler stuck in KEY mode.
- **ESC enters KEY mode with only a default key handler.** It used to need a key table, although `XelpExecKC` already dispatched to a default key handler without one.
- **C++ wrapper split and rebuilt.** The portable wrapper is `XelpCLI` in `XelpCLI.h` (pure C++11, includes only `xelp.h`). The Arduino layer is `XelpArduino` in `XelpArduino.h` (an Arduino `Print` bound to a `Stream`, with `begin()` and `poll()`). `begin(about, fn)` on the portable wrapper is now `init(about, fn)`, and it fully resets the console. `commands({...})`, `keyCommands({...})`, `XELP_MAX_CLI_CMDS`, `XELP_MAX_KEY_CMDS`, `setCommands()` and `argInt()` are removed; commands are plain functions bound with `cmd<&fn>`. `onUnknown` receives the raw line and returns `XELPRESULT`; with no hook, an unknown command leaves `XELP_E_CMDNOTFOUND` in `r0()`.

### Added
- **Application context pointer.** `mpAppPtr`, with `XELP_SET_APP_PTR` / `XELP_GET_APP_PTR` in C and `setAppPtr()` / `appPtr()` in C++: a borrowed pointer to per-console application data (a port, a session, permissions).
- **Integer output without printf.** `XelpOutNum` / `XelpOutUNum` with `XELP_NUM_HEX`, `XELP_NUM_PFX`, `XELP_NUM_ZPAD` and a field width, division-free, through the console's output (`XELP_ENABLE_NUMOUT`, on by default, in FULL). Decimal and `0x` hex output round-trip through the parsers across the full range.
- **Unsigned parsing.** `XelpStrToUNum` for values up to `XELPUNUM_MAX`. `XELPNUM`/`XELPUNUM` can be set to `int` on parts where 32-bit arithmetic is costly.
- **Error channel.** `XelpErr()` writes to the error callback, which ignores mute; `XELP_ERR_FALLBACK` decides where text goes when none is set. (`mpfErr` was settable before but never called.)
- **`XelpCopy()`** copies a configured instance, mid-line or not, rebasing its internal buffer pointers, with no `memcpy`.
- **`XelpDiscardInput()`** silently cancels a partial line or key sequence, for transports that drop bytes or reconnect.
- **`XELP_HELP_CMD`, `XELP_HELP_CMD_STR`, `XELP_HELP_MAXSTR`** settings.
- **C++:** `cmd<&fn>` / `key<&fn>` (one compile-time trampoline per function, nothing stored per entry, tables stay `const`), `from()`, `commands()`, `keys()`, `split`/`argNum`/`argStr`/`argIs`, `print`/`println` for text, spans, characters and integers, `printNum`/`printUNum`, `echo()`, `outputEnable()`, `err()`, `discardInput()`, copy/assignment/move. Floats are rejected by name in the portable wrapper. `XelpArduino` gives full Arduino `Print` per console.
- **`examples/cpp/`**: copy-ready C++ consoles for POSIX, Arduino serial, ESP32 USB-plus-BLE, ESP-IDF, the Pico SDK and bare metal, sharing byte-identical `commands.cpp`, with one platform file marked `PORT:`. Tested on the host (transcript and 100% line coverage of the shared commands) and built on the real toolchains.
- **`docs/migration-0.4.md`** and **`docs/cpp-guide.md`**.
- **Gates:** `make check` (validate, the pinned Arduino matrix with strict arduino-lint, the ESP-IDF/Pico SDK/bare-metal examples in pinned Docker images, `m0-check`, and CodeQL), `make tests-cpp` (g++ and clang++, C++11 and C++17, freestanding), `make tests-profiles`, `make tests-sanitize` (the C suite in every profile and the C++ suite under ASan and UBSan, every report fatal), `make tests-compile` (including the must-not-compile cases), `make symcheck` (`xelp.o` has zero undefined symbols in every profile at every optimization level, with GCC, Clang and Cortex-M0), `make m0-check` (C and C++ apps linked on Cortex-M0 with `-nostdlib` and no libgcc), and `make tests-release`. `make lint` adds ShellCheck on every script and actionlint on the workflows. `make gh-settings` (first in `make check`, and in the release preflight) reads the GitHub settings CI depends on, so a mismatch fails locally before a push. CodeQL (C/C++, Actions and Python, as an advanced setup), the Arduino build and the SDK examples run in CI.

### Fixed
- **#21** - the C++ wrapper did not compile under C++11 (inline static members), which broke Arduino ESP32 2.x (gnu++11). It also never built on AVR (it needed `<initializer_list>`).
- **#22** - `help` had to be written by every application; it is built in.
- **#23** - the 16-command and 8-key caps came from the wrapper copying tables; there is no copy and no cap.
- **#24** - the wrapper's output stream and unknown-command hook were static, so they were shared by every instance; everything is per instance.
- **#25** - the ESP32 BLE examples called xelp from the NimBLE task while `loop()` drove the same console. The new `examples/cpp/esp32-arduino-ble` hands BLE input to the one owner task through a bounded ring that drops a damaged command cleanly on overflow or disconnect; `esp32c6-wifi` uses the same handoff. The BLE connection state moved into the same handoff, under its lock, so no flag is shared between the NimBLE task and `loop()`, and a quick reconnect is seen as a reset followed by the new session. Input that arrives while disconnected is ignored under the same lock, so it never reaches a command.
- **Arduino Library Manager stuck at 0.3.0.** Every release since 0.3.1 was rejected for symlinks under `examples/`. They are gone, and `make validate` fails on any tracked symlink.
- **Null-function table entries.** A named entry with a null function made dispatch call a null pointer; help and dispatch also stopped at different places.
- **Help truncated every string at 255 characters.**
- **Backspace ran while muted** in append-only builds, and **DEL (0x7F)**, which most terminals send for Backspace, was inserted as a character there.
- **Copying an instance** left the copy's line-buffer pointers inside the original.
- **Runtime division in the core.** The number parser and the history ring used `/` and `%`, which pull library divide helpers into Cortex-M0, AVR and MSP430 builds. Both are now division-free.
- **`-O3` build warning on ARM and AVR** ("may be used uninitialized" in dispatch).
- **The release workflow ran a third-party action with write access** from a movable tag; it now uses the preinstalled `gh` CLI, every action is pinned by commit SHA, and token permissions are minimal.
- **Stale coverage counters** could make `make tests` report a bogus percentage after `xelp.o` was rebuilt.
- **`make sizes` (`dev/size_profiles.sh`) misreported profiles.** It never turned off the number formatter, and it rewrote one override header at a fixed path, which Docker Desktop could serve from cache, so some Cortex-M0 rows repeated the previous row. Each row now gets its own header with every feature off except those it names, and a failed compile prints `FAIL`.
- **Gates that could pass falsely.** `make lint` ignored cppcheck's exit status, and cppcheck never analyzed `xelp.c` (its preprocessor mis-evaluated a number-width `#error`; that check is now a type-level check except on cc65). `tests-profiles` could lose a failing test's exit status in a pipe. The coverage gate passed when `bc` was missing or gcov printed no figure. The makefile's `CC=gcc` overrode `CC` from the environment, so CI's clang leg built with gcc; `CC` is now honored and coverage uses the matching gcov (`llvm-cov gcov` for clang).
- **Test fixtures with undefined behavior**, found by the new sanitizer gate: C tests wrote through an uninitialized capture index, and a C++ test read past the end of a string.
- **Release evidence could be credited without the gates.** A tag already on origin skipped the candidate and hardware steps, and a shortened `FUZZ_RELEASE_TIME` still recorded the candidate as verified. Both steps now run unless this SHA has its own record, a short fuzz run is never credited, and the hardware answer (done, or an explicit waiver) is written to the candidate record.
- **CodeQL default setup conflicted with `codeql.yml`.** GitHub rejects an advanced setup's results while default setup is on. Default setup is now turned off and `make gh-settings` checks it; Python, which only default setup scanned, moved into `codeql.yml` and `make codeql`.
- **`posix-simple` example:** `^` computed AND, division by zero crashed, and two statements ended in commas.

### Removed
- `XelpStr2Int`, `XelpParseNum`, `XelpNextInt`, `XelpArgInt`, `XelpArgvInt` (renamed or replaced, see Breaking).
- C++: `commands({...})`, `keyCommands({...})`, `setCommands()`, `setKeyCommands()`, `argInt()`, `output(Stream&)`, `poll(Stream&)` on the portable wrapper, `XELP_MAX_CLI_CMDS`, `XELP_MAX_KEY_CMDS`.
- Examples `arduino-cpp`, `pico-cli-arduino`, `posix-simple-cpp` and `esp32-ble-cli`, replaced by `examples/cpp/`.

### Size notes
Measured against 0.3.5 on every cross-build target (`.text` bytes, `-Os`); the published tables are regenerated at release. KEY and CLI exclude the number formatter, FULL includes it.

| Target | KEY | CLI | FULL |
|---|---|---|---|
| ARM Thumb | 600 -> 466 | 2630 -> 3189 | 3587 -> 4578 |
| AVR (ATmega328P) | 998 -> 814 | 4402 -> 5447 | 5859 -> 7681 |
| MSP430 | 782 -> 588 | 3532 -> 4534 | 4700 -> 6278 |
| Xtensa LX7 (ESP32-S3) | 620 -> 444 | 2652 -> 3187 | 3645 -> 4562 |
| RISC-V rv32 | 746 -> 580 | 3140 -> 3710 | 4250 -> 5330 |

- **KEY-only builds are smaller** on every target: the number parsers now belong to CLI builds only.
- **CLI builds grow** by the wider signed and unsigned parsers (with overflow checks and no division), built-in help, the error channel, `XelpCopy`, `XelpDiscardInput` and overlong-line handling. FULL also adds the number formatter. Size was measured at every step but was not a design veto.
- **Linked size** (Cortex-M0, two consoles, linked with `-nostdlib` and no libgcc): the C app is 3432 bytes of flash on 0.4.0. The same app on 0.3.5 does not link without libgcc (`__aeabi_idiv`), and is 3540 bytes with it. The C++ two-console app is 4273 bytes on 0.4.0; on 0.3.5 the C++ wrapper could not be built freestanding at all.
- **New rows:** the size tables now include MCS-51 (8051, SDCC) and 6502 (cc65).

### Credits
- The review, design and implementation of this release were done with substantial help from AI assistants: Anthropic's Claude (Claude Code) and OpenAI's Codex reviewed the issues and the plan, and Claude wrote most of the code, tests, tooling and documentation under the maintainer's direction and review.

## [0.3.5] - 2026-08-01

**No library code changes.** `src/xelp.c` and `src/xelp.h` are byte-identical to
0.3.4 apart from the version macro; compiled sizes are unchanged on every
target. This release exists to fix and verify the publishing pipeline, which
can only be exercised by tagging a real release.

### Fixed
- **ESP-IDF Component Registry publishing from CI.** `compote component upload`
  was called without `--namespace`, so it defaulted to the `espressif`
  namespace and POSTed to `components/espressif/xelp` instead of
  `components/deftio/xelp`. Locally the correct namespace came from
  `default_namespace` in `~/.espressif/idf_component_manager.yml`, which does
  not exist on a CI runner — so the workflow had failed on every release since
  0.3.2 while hand-publishing quietly covered for it. Fixed in both
  `.github/workflows/release.yml` and `tools/make_release.sh`.
- **`tmp/` excluded from the published component.** `compote` reads only
  `files.exclude` in `idf_component.yml`, not `.gitignore`. Packing from a
  working tree containing the gitignored `tmp/` scratch directory produced a
  1.27 MB archive instead of 209 KB, carrying local build scratch and compiled
  probe binaries. CI was never affected (clean checkout); local packs were.
- **Release notes could silently be empty.** The workflow extracted everything
  between the first `## [` heading and the next one, so an empty
  `## [Unreleased]` above the version heading yielded no notes, and a
  boilerplate fallback hid it. Extraction now anchors on the `## [X.Y.Z]`
  heading for the version being released and **fails the release** rather than
  publishing placeholder notes.

### Notes
- The GitHub Actions bumps (`actions/checkout` v6 → v7, `actions/setup-python`
  v5 → v7) and the dependabot grouping of `github-actions` updates into a
  single PR both shipped in **0.3.4** but were not recorded in its changelog
  entry. Noted here for the record; 0.3.4's entry is left as released.
  Neither breaking change affects this repo: checkout v7 restricts fork-PR
  checkout for `pull_request_target` / `workflow_run` (these workflows trigger
  on `push` and `pull_request`), and setup-python v7 removes the `pip-install`
  input (unused).

## [0.3.4] - 2026-08-01

### Fixed
- **History recall broken on unsigned-`char` targets**
  ([#18](https://github.com/deftio/xelp/issues/18)). `mHistBrowse` was declared
  plain `char`, whose signedness is implementation-defined. On targets where
  `char` is unsigned — most ARM Linux and embedded MCU toolchains, or any build
  using `-funsigned-char` — the `-1` "not browsing" sentinel stored as `255`
  and the `== -1` test could never fire. The first-UP branch was skipped, the
  browse index ran backwards from 255, and the ring-slot modulo returned
  unrelated slots, so users had to press UP three or more times to recall a
  single stored command. Reported by @XiaoMu-712.

### Changed
- **History ring indices are now `int`** (`mHistWrite`, `mHistCount`,
  `mHistBrowse`, `mHistSavedLen`), replacing `char`. `int` is the native
  register width on 16/32/64-bit targets, so the byte-wide fields bought
  nothing: they cost sign-extend and mask operations on every access and were
  padded back to word alignment anyway. Using `int` fixes #18 at the type
  level, removes the undocumented `XELP_HIST_DEPTH <= 127` and
  `XELP_CMDBUFSZ <= 128` ceilings, and let six casts be deleted from the ring
  arithmetic — simpler logic and, on most targets, slightly smaller code.

### Size notes
- FULL-profile builds grow on targets where plain `char` is unsigned (ARM
  Thumb 3463 → 3587 bytes, AArch64 6987 → 7099). This is restored
  functionality, not overhead: the `mHistBrowse == -1` test was provably false
  there, so compilers dead-code-eliminated the entire first-UP branch. Earlier
  releases were smaller on those targets because part of the history feature
  was never emitted. Targets where `char` is signed (x86, m68k, MIPS) are flat
  or slightly smaller.
- KEY and CLI profile builds are byte-identical to 0.3.3 on every target,
  since history is not compiled into them.
- The size tables in `README.md` and `pages/index.html` were regenerated from
  a full cross-compile for this release and are accurate as of 0.3.4. Some
  size figures quoted in earlier releases and in older release notes were
  never refreshed and understate the real numbers; they are left as-is as a
  historical record rather than retroactively corrected.

### Added
- `make tests-unsigned-char` builds and runs the full unit suite with
  `-funsigned-char`, and is now part of `make validate`. x86 and Apple ARM64
  both default `char` to signed, so the existing build matrix never exercised
  the unsigned case that #18 depended on. Guards the remaining plain-`char`
  fields against the same bug class.
- `test_HistoryBrowseSentinel` — 9 regression cases pinning the browse
  sentinel and exact UP/DOWN press counts across empty, partial, exactly-full,
  and wrapped history rings.

## [0.3.3] - 2026-05-12

### Added
- **Structured argc/argv parsing** (`XELP_ENABLE_ARGV`): new `XelpBuf2Argv`
  function tokenizes a command line into a null-terminated `argv[]` array with
  quote stripping, escape processing, and configurable max arguments
  (`XELP_ARGV_MAX`, default 8). Uses a per-instance scratch buffer
  (`mArgvBuf`). ~530–700 bytes on ARM Thumb.
- `XELP_PARSE_ARGV(ths, args, len)` convenience macro: declares `argc` and
  `argv` locals and calls `XelpBuf2Argv` in one line. Returns `XELP_E_ERR`
  on tokenization failure. Recommended for new command handlers that need
  multiple arguments.
- `XelpArgvInt(argv, argc, n, &val)` — get argument N as an integer from an
  argv array. Wraps `XelpParseNum`. Returns `XELP_E_ERR` if index is out of
  range or parse fails.
- `XelpArgvStr(argv, argc, n, &s, &slen)` — get argument N as a
  null-terminated string pointer and length from an argv array.
- `XELP_ARGVBUFSZ` compile-time define: decouples the argv scratch buffer
  size from `XELP_CMDBUFSZ`. Defaults to `XELP_CMDBUFSZ` (zero binary
  change for existing users). Override to a larger value when variable
  expansion or long script lines may produce arguments longer than the CLI
  input buffer.
- `XELP_ESC_MAP` compile-time define: packed key-value pairs for escape
  expansion inside double-quoted arguments (`XelpBuf2Argv`). Default maps
  `\n` → newline (0x0A) and `\t` → tab (0x09). Set to `""` to disable.
- `XELP_ENTER_CR` / `XELP_ENTER_LF` compile-time defines: independently
  enable `\r` and `\n` as ENTER keys in interactive input
  (`XelpParseKey`). Both enabled by default. Script parsing always uses
  `\n`.
- Fuzz harness for `XelpBuf2Argv` (`tests/fuzz/fuzz_buf2argv.c`).
- **ESP32 BLE CLI example** (`examples/esp32-ble-cli/`): dual-instance xelp
  demo with one CLI on USB Serial and one on BLE (Nordic UART Service).
  Both instances share the same command table. Includes Web Bluetooth
  terminal (`web/index.html`), Makefile, and cross-instance messaging
  (`sendmsg` command). Compatible with any BLE-capable ESP32 variant.
  Requires NimBLE-Arduino library.
- `rgb` command in esp32-ble-cli for direct RGB NeoPixel color control on
  boards like Unexpected Maker ProS3/TinyS3/FeatherS3.
- `sendmsg <serial|ble> <text>` cross-instance messaging command in
  esp32-ble-cli, with thread-safe deferred delivery via loop().
- Drip-feed BLE notification pacing (one 20-byte chunk per connection
  interval) for reliable output over Nordic UART Service.
- Deferred serial banner (press Enter to show) to avoid USB CDC boot
  truncation on ESP32-S3.

### Changed
- Updated READMEs for arduino, arduino-cpp, esp32-wifi, pico-cli, and
  pico-cli-arduino examples with arduino-cli compile/upload/monitor
  commands.
- `xelpcfg.h` refactored from `#ifdef / #else` pattern to `#ifndef` guards
  with `xelp_ovr.h` included after defaults. Allows selective override
  without supplying every define. Existing `XELP_CONFIG_OVERRIDE` usage
  works unchanged.
- `XelpBuf2Argv`, `XelpArgvInt`, `XelpArgvStr` signatures use
  `const char **argv` (was `char **argv`) for const-correctness.
- Test suite expanded to 50 units, 693 test cases (from 47/598).

### Fixed
- `\r` stripping in Web Bluetooth terminals (`esp32-ble-cli` and
  `esp32c6-wifi`) to prevent line overwrite in browsers.
- `dev/size_profiles.sh`: all profiles reported identical sizes because the
  `#define`-only override header was ignored by `#ifndef` guards. Fixed by
  emitting `#undef` for all 7 feature flags before each profile's defines.

## [0.3.2] - 2026-04-26

### Added
- **Command history** (`XELP_ENABLE_HISTORY`): UP/DOWN arrow recall of
  previously entered commands using a fixed-slot ring buffer. Requires
  `XELP_ENABLE_CLI` and `XELP_ENABLE_LINE_EDIT`. Configurable depth via
  `XELP_HIST_DEPTH` (default 4). Consecutive duplicate suppression, empty
  command filtering, in-progress line save/restore on browse.
  RAM cost: `XELP_HIST_DEPTH * XELP_CMDBUFSZ + XELP_CMDBUFSZ + 4` bytes
  per instance. Code cost: ~420 bytes on ARM Thumb (`-Os`).
- `XelpArgInt(args, len, n, &val)` -- get argument N as an integer in one
  call. Wraps `XelpTokN` + `XelpParseNum`. ~108 bytes ARM Thumb (combined
  with XelpArgStr).
- `XelpArgStr(args, len, n, &s, &slen)` -- get argument N as a string
  span (pointer + length) in one call. Wraps `XelpTokN`.

### Fixed
- `XELPKEY_BKSP` was defined as 0x07 (BEL), not 0x08 (ASCII BS). Added
  `XELPKEY_BS` (0x08) and both backspace paths in `XelpParseKey` now
  accept 0x07, 0x08, and 0x7F (DEL).

### Changed
- Test suite expanded to 47 units, 598 test cases (from 39/531).
- `dev/size_profiles.sh` updated with profile 10 (Full + history).

## [0.3.1] - 2026-04-26

### Changed
- **Function naming convention**: all public functions renamed from
  `XELP` prefix to `Xelp` prefix (e.g. `XELPInit` -> `XelpInit`,
  `XELPOut` -> `XelpOut`). Types, macros, and constants retain the
  `XELP` prefix.
- Replaced `int mEchoState` (unused) with `char mOutEnable` +
  `char mEchoChar` in `XELP` struct (saves 2 bytes).
- Internal macros `_PUTC`, `_ECHO`, `_CURSOR` converted to static
  functions for code size reduction (~28 bytes saved).
- `_xelpKeyAccum` rewritten as table-driven switch on `mKeyLen`.
- `_xelpPrintKeyName` rewritten to table-driven approach (~219 bytes
  saved).
- `XelpParseKey` refactored: cursor movement collapsed into
  `_xelpCursorMove` helper, ENTER handling extracted to
  `_xelpHandleEnter` helper.
- Test suite expanded to 39 units, 531 test cases (from 36/477).
- **BREAKING:** KEY command function signature changed from
  `XELPRESULT fn(XELP *ths, int key)` to
  `XELPRESULT fn(XELP *ths, XELPKEYCODE key)`.
  `XELPKEYCODE` is `unsigned long`, so single-char keys still work
  unchanged, but multi-byte ANSI sequences are now dispatched as a
  single packed value.
- **BREAKING:** `XELPKeyFuncMapEntry.mKey` changed from `char` to
  `XELPKEYCODE`. Use `XELP_KEYCODE_UP`, `XELP_KEYCODE_LEFT`, etc.
  for multi-byte keys. Single-char keys (`'?'`, `'h'`, etc.) are
  unchanged.
- Default `XELP_REGS_SZ` changed from 1 to 4 (4 callee-clobbers-all
  return registers per instance). Minimum clamped to 4.
- `tools/compactbuilds-docker.sh` rewritten: builds each target in
  three configurations (KEY / CLI / FULL), grouped by word size.

### Added
- **Single-line editing** (`XELP_ENABLE_LINE_EDIT`): left/right cursor
  movement, Home/End, insert-at-cursor, Delete. Eliminates garbage
  `[A` characters when users press arrow keys. ~800-1000 bytes on ARM
  Thumb.
- **Multi-byte key accumulator** in `XelpParseKey`: recognizes ANSI
  escape sequences (arrow keys, Home/End, Delete, Insert, PgUp/PgDn)
  and dispatches them as `XELPKEYCODE` values.
- `XELPKEYCODE` type (`unsigned long`) and named key macros:
  `XELP_KEYCODE_UP`, `XELP_KEYCODE_DOWN`, `XELP_KEYCODE_LEFT`,
  `XELP_KEYCODE_RIGHT`, `XELP_KEYCODE_HOME`, `XELP_KEYCODE_END`,
  `XELP_KEYCODE_INS`, `XELP_KEYCODE_KDEL`, `XELP_KEYCODE_PGUP`,
  `XELP_KEYCODE_PGDN`.
- Key code accessor macros: `XELP_KC_B0`-`XELP_KC_B3`,
  `XELP_KC_IS_MULTI`.
- `XELP_R0`-`XELP_R3` accessor macros for register access
- `r0()`-`r3()` methods on C++ `XelpCLI` wrapper (`XelpArduino.h`)
- `divmod` example command demonstrating multi-register returns
- Register tests (9 cases covering init, dispatch, macros, survival)
- Fuzz testing: libFuzzer harnesses for `XelpParseKey` and `XelpParse`
  (`tests/fuzz/`). Seed corpora included. `make fuzz` target.
- Multi-instance stress test verifying no shared state between
  interleaved XELP instances (5 test sections, 50-round stress loop).
- PlatformIO CI job in GitHub Actions (builds for Uno, Mega, ESP32).
- Cross-build Docker tooling: added `extract_size.py` for robust
  multi-format size extraction (ELF, SDCC .rel, SDCC .map, Intel HEX).
  18 targets now produce real sizes across KEY/CLI/FULL configurations.
- **Output control**: `mOutEnable` (char) gates all output; `mEchoChar`
  (char) controls echo during interactive input (normal, off, or mask
  character). Macros: `XELP_SET_OUT_ENABLE`, `XELP_GET_OUT_ENABLE`,
  `XELP_SET_ECHO`, `XELP_GET_ECHO`. Constants: `XELP_ECHO_NORMAL`,
  `XELP_ECHO_OFF`.
- `XelpPutc` function: single-character output respecting `mOutEnable`.
- `XelpArgs` sequential argument iterator: `XelpArgsInit`,
  `XelpNextTok`, `XelpNextInt`, `XelpArgCount`. O(1) per token
  alternative to `XelpTokN`.
- `dev/size_profiles.sh`: reusable build profile size reporting tool
  using Docker cross-compilation (ARM Cortex-M0 Thumb) with host GCC
  fallback.

### Fixed
- **SEGV in XelpTokLineXB**: buffer exhaustion in `_PS_ESCA` state
  (CLI escape char at end of input) returned `XELP_S_OK` with
  uninitialized `tok->s`, causing crash in `XelpStrEq` during command
  dispatch. Found by fuzz testing.
- **KEY-only build failure**: `XELP_XB_INIT(ths->mCmdXB,...)` in
  `XelpInit` was not guarded by `#ifdef XELP_ENABLE_CLI`, preventing
  KEY-only configurations from compiling.

## [0.3.0] - 2026-04-19

### Overview

v0.3.0 is a breaking API change that passes the `XELP *` instance pointer
to every user-defined CLI and KEY command function. Previously, command
handlers had no way to know which xelp instance invoked them, forcing
multi-instance designs to use hardcoded global pointers or separate
functions per instance. Now every command receives `ths` as its first
parameter, giving it direct access to `XELPOut()`, registers (`mR[]`),
and all other instance state.

**Why now:** v0.2.6 just shipped and the Arduino Library Manager hasn't
indexed it yet, making this the ideal window for a breaking change before
the user base grows further. This change is also a prerequisite for the
planned scripting extensions (subroutine calls, control flow) which
require commands to interact with interpreter state.

**Migration:** add `XELP *ths` as the first parameter to every CLI
command function and every KEY handler function. Replace any hardcoded
`&myGlobalInstance` pointers with `ths`. Functions that don't need
instance access can simply `(void)ths;`.

**Code size impact:** ~3-5% increase across all targets (48-189 bytes
depending on architecture) due to the extra pointer argument at 4
internal dispatch call sites. The `XELP` struct size is unchanged.

**Before:**

```c
XELPRESULT cmd_hello(const char *args, int len) {
    XELPOut(&cli, "Hello!\n", 0);        /* hardcoded global */
    return XELP_S_OK;
}

XELPRESULT key_help(int c) {
    return XELPHelp(&cli);               /* hardcoded global */
}
```

**After:**

```c
XELPRESULT cmd_hello(XELP *ths, const char *args, int len) {
    XELPOut(ths, "Hello!\n", 0);         /* works with any instance */
    return XELP_S_OK;
}

XELPRESULT key_help(XELP *ths, int c) {
    return XELPHelp(ths);                /* works with any instance */
}
```

### Changed
- **BREAKING:** CLI command function signature changed from
  `XELPRESULT fn(const char *args, int len)` to
  `XELPRESULT fn(XELP *ths, const char *args, int len)`.
- **BREAKING:** KEY command function signature changed from
  `XELPRESULT fn(int key)` to
  `XELPRESULT fn(XELP *ths, int key)`.
- **BREAKING:** Default handler signatures changed similarly:
  `mpfDefCLI` now takes `(XELP *, const char *, int)`,
  `mpfDefKey` now takes `(XELP *, int)`.
- `XELP` struct now uses a named tag (`struct XELP_tag`) to allow
  forward declaration in function pointer typedefs. The `XELP` typedef
  is unchanged -- no user code changes needed for the struct itself.
- Multi-instance example rewritten: eliminated per-instance command
  duplicates (`cmd_help_a`/`cmd_help_b`, `cmd_status_b`). A single
  `cmd_status()` now works correctly with any instance via `ths`.
- Updated all 7 example files, unit tests, and documentation.
- **BREAKING:** XelpBuf macro names normalized to SCREAMING_CASE for
  consistency with the rest of the API:
  `XELP_XBInit` -> `XELP_XB_INIT`,
  `XELP_XBInitPtrs` -> `XELP_XB_INIT_PTRS`,
  `XELP_XBInitBP` -> `XELP_XB_INIT_BP`,
  `XELP_XBPCopy` -> `XELP_XB_COPY`,
  `XELP_XBGetBufPtr` -> `XELP_XB_PTR`,
  `XELP_XBBufLen` -> `XELP_XB_LEN`,
  `XELP_XBGetPos` -> `XELP_XB_POS`,
  `XELP_XBPUTC` -> `XELP_XB_PUTC`,
  `XELP_XBPUTC_RAW` -> `XELP_XB_PUTC_RAW`,
  `XELP_XBGETC` -> `XELP_XB_GETC`,
  `XELP_XBTOP` -> `XELP_XB_TOP`,
  `XELPOutXB` -> `XELP_XB_OUT`.
  Removed unused `XELP_XBGetBuf` macro.

### Added
- Cross-compilation targets: m68k (Motorola 68000), RISC-V rv32,
  Xtensa LX106 (ESP8266/Tensilica) added to Docker crossbuild tooling
  and README size table.

## [0.2.3] - 2026-04-17

### Fixed
- Fixed 10 bugs across xelp.h, xelp.c, xelpcfg.h:
  - `XELPOutXB` macro parentheses
  - `XELP_XBGETC` macro read from wrong pointer
  - `_XOUTC` macro used GCC-only statement expressions
  - `XELPOut` with maxlen=0 printed nothing (now prints until null)
  - `XELPStr2Int` and `XELPParseNum` did not handle uppercase hex (A-F)
  - Duplicate `XELP_T_OK` macro definition
  - `XELP_STACK_OPS` / `XELP_STACK_MACHINE` name mismatch in xelpcfg.h
  - C89-incompatible `//` comment in xelpcfg.h
- Fixed `XELPTokLineXB` phantom line bug: tokenizer returned `XELP_S_OK`
  for trailing whitespace/newlines after last command, causing spurious
  command dispatch and incorrect default handler invocations
- Fixed 7 bugs in unit tests (unreachable code, wrong fields, stubs, etc.)
- Fixed all remaining `//` comments in src/ for C89 compliance
- Removed stale DEBUG code block and dead comments from xelp.c

### Changed
- **API naming consistency**: all public functions now use `XELP` prefix
  - `XelpNumToks` -> `XELPNumToks`
  - `XelpParseNum` -> `XELPParseNum`
  - `XelpBufCmp` -> `XELPBufCmp`
- **Status code naming**: all uppercase per C convention
  - `XELP_W_Warn` -> `XELP_W_WARN`
  - `XELP_E_Err` -> `XELP_E_ERR`
  - `XELP_E_CmdBufFull` -> `XELP_E_CMDBUFFULL`
  - `XELP_E_CmdNotFound` -> `XELP_E_CMDNOTFOUND`
- `XELP_VERSION` format changed from 16-bit (`0xMMmm`) to 32-bit (`0x00MMmmpp`)
  with accessor macros `XELP_VER_MAJOR`, `XELP_VER_MINOR`, `XELP_VER_PATCH`
- Reorganized repository structure (pages/, docs/, tools/, dev/)
- Replaced defunct Travis CI with GitHub Actions CI
- Updated `.gitignore` for build artifacts
- Rewrote README.md
- `XELP_VERSION` in xelp.h is now the sole version source of truth

### Added
- Default command handlers: `mpfDefKey` and `mpfDefCLI` function pointers
  called when no matching key/command is found, with setter macros
  `XELP_SET_FN_DEF_KEY` and `XELP_SET_FN_DEF_CLI`
- 100% line coverage of xelp.c (269 test cases across 21 units)
- Comprehensive buffer boundary tests (20 cases verifying buffer limits
  are never exceeded across ParseKey, ParseXB, Parse, and XelpBuf macros)
- Stress and hardening tests for malformed input
- Default handler tests (22 cases covering KEY and CLI handlers)
- Makefile `coverage` target
- Markdown documentation: API reference, configuration guide, porting guide
- Docker cross-compilation tooling (`tools/crossbuild.sh`)
- Banner generator tool (`tools/generate_banner.py`)
- Release script (`tools/make_release.sh`)
- Bare-metal and multi-instance examples
- `CONTRIBUTING.md`, `CHANGELOG.md`

## [0.2.1] - 2024-06-05

### Added
- `XelpParseNum` function for safer string-to-integer conversion
- Arduino C example (`examples/arduino/`)
- `XelpBufCmp` buffer comparison with multiple comparison modes
- `XELPFindTok` token search function

### Changed
- Expanded unit test coverage

## [0.2.0] - 2024-02-25

### Added
- Initial public release on GitHub
- Char-at-a-time CLI parser with KEY, CLI, and THRU modes
- Tokenizer with quoted strings, escape sequences, comments
- Command dispatch for both single-key and CLI modes
- Multi-instance support with no global state
- No dynamic memory allocation
- Platform abstraction layer (5 function pointers)
- Compile-time feature selection via `xelpcfg.h`
- Posix example with ncurses
- Unit tests with jumpbug framework
- Support for 8-bit through 64-bit architectures
