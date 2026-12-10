# xelp 0.4.2 size optimization possibilities

2026-12-07 · Baseline `58b8675` · Notes for a future release

The strongest first experiment is a compact mapping from decoded keys to
editor actions. The strongest opportunity on classic AVR is to measure and
reduce the linked SRAM cost of read-only tables. The current tokenizer is
already compact, and the editor earns its space by making Enter, Backspace,
history, and mode changes predictable across transports.

## What fits today

These are fresh builds of the same source on four embedded targets. The code
figures use the Berkeley `text` column of `llvm-size` on `xelp.o`, which
includes read-only data. RAM is `sizeof(XELP)`, measured with a separate
object probe. Values are bytes, shown as **code / RAM per instance**. The
builds use GCC `-std=c89 -Os -ffreestanding -fno-stack-protector` and
the project’s [build profiles](../docs/build-profiles.md). CLI with history
enables only `XELP_ENABLE_HISTORY` on top of CLI. The default line buffer is
64 bytes and history holds four entries.

| Target | KEY only | CLI | CLI with history | FULL |
|---|---:|---:|---:|---:|
| RP2040, Cortex-M0+, GCC 14.3 | 468 / 64 | 3,549 / 160 | 4,089 / 496 | 4,866 / 564 |
| ESP32-S3, Xtensa, GCC 14.2 | 549 / 64 | 3,675 / 160 | 4,163 / 496 | 5,026 / 564 |
| ESP32-C3, `rv32imc`, GCC 14.2 | 640 / 64 | 4,358 / 160 | 4,988 / 496 | 6,012 / 564 |
| ATmega328P, AVR, GCC 7.3 | 972 / 33 | 6,227 / 113 | 7,185 / 441 | 8,455 / 507 |

The same toolchains and flags put FULL in `v0.4.1` at 4,402, 4,562, 5,388,
and 7,589 bytes in that order. The 0.4.2 increases are 464, 464, 624, and 866
bytes. The final aligned-help change alone adds 124, 112, 180, and 208
bytes compared with `2baaaf0` in these FULL builds. The [release size
snapshot](sizes/xelp-0.4.2-sizes.json) uses its own toolchain matrix.

### Which features move the needle

Each row changes one feature relative to CLI. CLI already includes KEY,
line editing, and help. The code deltas are independent builds. Compiler
inlining and section layout can change when features are combined.

| Change from CLI | RP2040 | ESP32-S3 | ESP32-C3 | ATmega328P |
|---|---:|---:|---:|---:|
| Add history | +540 | +488 | +630 | +958 |
| Use tab-separated help (`XELP_HELP_PAD=0`) | −156 | −112 | −192 | −232 |
| Compile out help | −685 | −679 | −902 | −921 |
| Compile out KEY | −454 | −436 | −526 | −624 |
| Use append-only CLI | −600 | −604 | −742 | −942 |
| Add argv | +349 | +441 | +506 | +491 |
| Add integer formatting | +384 | +382 | +482 | +695 |
| Add THR | +44 | +40 | +36 | +70 |

History costs 336 bytes per 32-bit instance and 328 on AVR. The ring and
saved draft account for 320 bytes. Two 64-byte entries bring CLI with
history down to 368 bytes per 32-bit instance and 313 on AVR. Two entries
with a 32-byte buffer bring those totals to 240 and 185. The shorter buffer
limits the command to 31 characters. Argv adds its own 64-byte scratch
buffer at the default size. [Instance fields](../src/xelp.h#L306)

### Count linked SRAM on AVR

The object probe reported zero `.data` plus `.bss` in all four builds.
On the sampled ATmega328P toolchain, the `avr5.x` linker script places
ordinary `.rodata` into `.data`, with its initializer stored in flash.
A linked CLI test with one console, one CLI command and one KEY command
used **300 bytes of initialized SRAM**, of which **237 bytes came from
`xelp.o`** in the link map. The core portion included 102 bytes for the
tokenizer tables and 78 bytes for the key-name codes, abbreviations, and
hex digits. The same app also used 115 bytes of BSS: a 113-byte instance
and two application bytes. On this AVR configuration, 113 bytes is the
instance size and 415 bytes is the linked static SRAM for the test app.

The AVR test app linked at 5,506 flash bytes with section GC and 4,802
with LTO. FULL linked at 6,524 and 5,656 bytes respectively. Flash is
linked `text + data` and includes startup and the test app. This app
parses one number and prints via `XelpPutc`, so section GC can drop argv
and the formatter even when FULL compiles them. The checked-in
[two-console C probe](../tools/linksize/app_c.c) also linked on Cortex-M0+
at 3,334 bytes for CLI and 3,898 for FULL with section GC and `-nostdlib`.
That Cortex-M0+ compiler build has LTO disabled. These are small link
probes with different app code and stack needs.

## Where to work in the source

The overall design is good embedded C. The port boundary is small, handlers
already get their instance, and the tokenizer keeps ROM spans read-only.
`XelpParseKey` has accumulated more concerns than any other hot path. It
handles byte assembly, CR/LF pairing, mode switching, then the CLI editor.
The conditional builds and exact output rules make it worth improving in
small steps. The RP2040 history build puts `XelpParseKey` at 1,148 bytes
including inlined helpers. AVR puts it at 2,370. The tokenizer loop and
its tables total 274 and 394 bytes respectively. Symbol sizes point to
areas to investigate and include whatever the compiler chose to inline.
[Key input](../src/xelp.c#L1239) · [Tokenizer tables and loop](../src/xelp.c#L766)

1. **Encode the CLI key-to-action mapping compactly.** The multi-byte
   switch compares packed codes that share the same prefix. Try a small
   byte-based map or a grouped switch that checks the shared CSI prefix
   once, distinguishes the short forms from the numbered `~` forms, and
   returns an editor action. Left, Right, Home, End, Delete, and history
   Up/Down fit this model. The alternate Home and End sequences can share
   an action. Keep the mapping within CLI so KEY bindings still see their
   public `XELPKEYCODE` values and THR keeps its decoded-byte behavior. If
   the mapping helps, compare a compact byte-class transition table for
   `_xelpKeyAccum` against the existing decoder. In both experiments,
   check whether the compiler’s current switch lowering already wins on
   a target. Use action IDs so a table need not store function pointers.
   [Decoder](../src/xelp.c#L154) · [CLI dispatch](../src/xelp.c#L1318)
2. **Share the deletion and redraw operations.** Backspace and forward
   Delete shift the tail left and redraw it. Try sharing that operation
   and its byte count. Keep the tail Backspace callback, boundary no-ops,
   and the exact cursor and erase bytes. Preserve masking in every path
   that redraws text. The existing redraw helper already distinguishes
   insertion from deletion. Compare the compiler’s inlined and
   out-of-line forms in the actual profiles. The history navigation table
   can select older or newer. The ring, saved draft, overflow marks, and
   mask suppression belong in explicit history code where those rules
   are visible. [Redraw](../src/xelp.c#L200) · [History](../src/xelp.c#L281)
   · [Backspace](../src/xelp.c#L1168)
3. **Separate help lookup from help layout.** There is already a useful
   compact profile through `XELP_HELP_PAD=0`. To shrink aligned help,
   compare the current packed-key label search with a prefix-and-suffix
   lookup. Check whether measuring names can share that representation
   and avoid running the emitter with output temporarily muted on the
   first pass. Cap the width in the measurement pass and see whether that
   simplifies the row writer. Verify unknown-key formatting, named keys,
   `XELP_HELP_MAXSTR`, muted output, and help shadowing. If labels and the
   editor share a mapping, compile the editor and help independently so
   their disabled features still disappear. [Help formatting](../src/xelp.c#L335)
   · [Help table walks](../src/xelp.c#L527)
4. **Prototype program-memory reads for core tables on AVR.** The linked
   SRAM result justifies a targeted comparison on the ATmega328P. Start
   with fixed internal tables such as the tokenizer’s 102 bytes and the
   key-name data. Compare SRAM saved with flash and byte-processing costs.
   Keep the platform-specific access internal while the normal C89 path
   continues to use plain `const` tables. Application-provided command
   tables and strings have their own pointer contract. Any support for
   reading those from a different address space would need a separate
   API decision and a matching example. Reserve one measurement for a
   linked map on a classic AVR and one for the ordinary Thumb build.
   [Porting guide](../docs/porting.md)
5. **Look at argument and number overhead once the editor is measured.**
   The tokenizer determines spans, while `XelpBuf2Argv` materializes
   unquoted and unescaped strings into per-instance scratch. Try sharing
   only the character decisions that are genuinely identical. An argv
   implementation that copies and decodes in one pass is also worth a
   measurement. Preserve raw spans, exact escaping, capacity failures,
   and the lifetime of returned pointers. C++ `cmd<&fn>` relies on this
   path. On AVR the numeric parser alone was about 700 bytes in the
   sampled object. The existing 16-bit numeric override saves 278 bytes
   in CLI and 436 in FULL there, with a corresponding reduction in
   supported range. That makes it a valid application build choice. Core
   changes should preserve the default range, overflow results, ROM
   input, and freestanding linkage. [Argv](../src/xelp.c#L1044)
   · [Numeric conversion](../src/xelp.c#L1405)

For per-instance RAM, try the existing history depth and buffer settings
first. Only consider a new history representation when the product needs
long lines and several entries under a tighter budget. A length-packed
ring needs a byte budget and a policy for evicting entries. Changing
pointer-based editor fields to offsets could reduce instance metadata and
simplify `XelpCopy`. It also changes the public struct layout and may add
address arithmetic to the hot path. Treat it as a separately measured ABI
proposal, with mid-line copies and the whole supported buffer-size range
in its tests. [Copy](../src/xelp.c#L472) · [Configuration](../docs/configuration.md)

## How to judge a future change

- Compare one change at a time on RP2040/Thumb, RV32, and AVR, with
  Xtensa as an additional check. Record flags, the commit, object code and
  read-only bytes, linked flash, linked static RAM, and `sizeof(XELP)`.
  Record stack separately where the compiler can report it.
  Use identical application entry points and include an argv-using C++
  build when taking a FULL measurement. Report section GC and LTO
  separately when both toolchains support them.
- For an editor change, compare exact byte transcripts and return
  registers using the [terminal rules](../docs/terminal.md). Include CR/LF
  across a switch, incomplete Esc and CSI handling, Home/End aliases,
  deletion at and inside the tail, tab and padded help, masked redraws,
  overflow, draft recovery, and independent consoles. Exercise the
  append-only, history-off, and KEY/THR build profiles as well as FULL.
- Keep strict C89, no heap, mutable globals, blocking, runtime division,
  or new compiler runtime dependencies. Keep transport and application
  state with the caller. Run the freestanding link checks and the relevant
  fuzz harnesses when changing dispatch or tokenization. Preserve the
  editor and parser boundaries so [XelpScript](xelp-script-0.5.x.md) can
  reuse command dispatch without adding script-only work to the key path.

The first pass can be a small action-mapping experiment and a linked AVR
memory experiment. A repeatable saving of a few hundred bytes with clearer
code is a good outcome. The report should show where the savings land so
the project can make a deliberate trade across targets and profiles.

## Where a key-input state machine could help

The lexical parser and the terminal operate on different input. The
tokenizer reads a command or script span. The terminal reads one byte at
a time, reports decoded keys, and applies the active mode. Keep the
experiments small enough to measure each of these decisions separately.

| Layer | What a table could express | What to check |
|---|---|---|
| Bytes to decoded keys | Byte classes and transitions for idle, Esc lookahead, SS3, CSI, and draining an overlong sequence | Count the classifier, table, and action code together. Esc lookahead uses the following byte twice on some paths. Preserve the packed keycodes and exact treatment of malformed and incomplete sequences. |
| CLI keys to editor actions | Share an action across aliases, such as `Esc [ H`, `Esc [ 1 ~`, and `Esc [ 7 ~` for Home | Object and link sizes support this direction. Compare encodings for the small action set, including the SRAM effect of read-only tables on classic AVR. |
| CLI, KEY, and THR routing | A mode/event table could choose a handler after a key is decoded | CLI must be compiled in, KEY must have a table or default handler, and THR must have a callback. The switch also depends on the current mode and must preserve callback ordering and CR/LF pairing. Keep the three routes visible while measuring the decoder. |
| Editor and history operations | An action selects movement, deletion, recall, or another edit | The action still needs bounds, redraw, and state checks. Compare shared work in Backspace and Delete separately. For history RAM, compare the ring and saved-draft representation separately from dispatch. |

Pay particular attention to the seam before mode dispatch. Bare Esc
may request KEY mode and cause the following byte to be reprocessed.
The LF after a CR that submitted a CLI line is consumed even when the
command switched modes. CR received in KEY or THR leaves the following
LF available. For a wider table experiment, compare the byte decoder on
its own before combining it with the mode or editor decisions.
[Escape sequences](../docs/terminal.md#keys-xelp-recognizes)
· [Enter behavior](../docs/terminal.md#cli-typing-and-editing-a-line)

## Experiments on `dev-size-reduction`

The measured baseline was released tag `v0.4.2` (`8efacf5`). The
subsequent prompt fix at `bab66d0` leaves the multi-byte dispatch block
intact. The figures below are from the release baseline. Each experiment
substituted one block in the CLI editing path and used the released
tokenizer, byte decoder, mode routing, and public keycodes. The excerpts
show the relevant blocks inside `XelpParseKey`.

### 1. Switch on the suffix

Check the shared `Esc [` prefix once. Compare only the upper bytes in
the switch. The packed code for `Esc [ 1 ~` is `0x7E315B1BUL`, so the
suffix is `0x7e31`. The single-letter suffix for Right is `'C'`.

```c
if ((keycode & 0xffffUL) == 0x5b1bUL) {
    switch (keycode >> 16) {
        case (XELP_KEYCODE_RIGHT >> 16):
            _xelpCursorMove(ths, +1, 0);
            break;
        case (0x7E315B1BUL >> 16):
        case (0x7E375B1BUL >> 16):
        case (XELP_KEYCODE_HOME >> 16):
            _xelpCursorMove(ths, -1, 1);
            break;
        /* Other cases use the same suffix comparison. */
    }
}
```

This produced small savings on some targets and slightly larger builds
on others. Cortex-M0+ GCC chose a switch representation that calls
`__gnu_thumb1_case_shi`. Inspecting the undefined symbols matters here
because the object size alone omits the cost of that helper and the link
depends on it being present.

### 2. Look up an editor action, then switch on it

Use one eight-byte table for letter suffixes `A` through `H` and one for
numbered suffixes `1~` through `8~`. Unused positions map to `E_NONE`.
Up and Down map to `E_NONE` when history is compiled out. Each Home or
End alias maps to a common action. This excerpt omits the other cases
after the lookup.

```c
enum { E_NONE, E_UP, E_DOWN, E_RIGHT, E_LEFT, E_HOME, E_END, E_DELETE };
static const unsigned char short_actions[] = {
#ifdef XELP_ENABLE_HISTORY
    E_UP, E_DOWN,
#else
    E_NONE, E_NONE,
#endif
    E_RIGHT, E_LEFT, E_NONE, E_END, E_NONE, E_HOME
};
static const unsigned char numbered_actions[] = {
    E_HOME, E_NONE, E_DELETE, E_END, E_NONE, E_NONE, E_HOME, E_END
};
XELPKEYCODE suffix = keycode >> 16;
unsigned char action = E_NONE;

if ((keycode & 0xffffUL) == 0x5b1bUL) {
    if (suffix >= 'A' && suffix <= 'H') {
        action = short_actions[suffix - 'A'];
    } else if (suffix >= 0x7e31UL && suffix <= 0x7e38UL) {
        action = numbered_actions[suffix - 0x7e31UL];
    }
}

switch (action) {
    case E_RIGHT: _xelpCursorMove(ths, +1, 0); break;
    case E_HOME:  _xelpCursorMove(ths, -1, 1); break;
    /* Other editor actions follow here. */
}
```

The map made aliases easier to read. Switching on dense action IDs
still brought in a compiler helper. Cortex-M0+ emitted
`__gnu_thumb1_case_uqi`, and AVR emitted `__tablejump2__` with history.

### 3. Look up an editor action and dispatch with direct branches

Keep the table entries and lookup from experiment 2 and reorder the
action IDs as shown below. For the four cursor actions, odd IDs move
left and even IDs move right. Home and End form the upper half of that
range, which requests movement to the line boundary. Delete and
history still run the existing operations.

```c
enum { E_NONE, E_LEFT, E_RIGHT, E_HOME, E_END, E_DELETE, E_UP, E_DOWN };
/* Same table declarations and lookup as experiment 2. */

if (action > E_NONE && action <= E_END) {
    _xelpCursorMove(ths, (action & 1) ? -1 : 1, action >= E_HOME);
} else if (action == E_DELETE) {
    if (ths->mCur < ths->mCmdXB.p) {
        int tail = (int)(ths->mCmdXB.p - ths->mCur - 1);
        _xelp_memmove(ths->mCur, ths->mCur + 1, tail);
        ths->mCmdXB.p--;
        _xelpRedrawFromCursor(ths, 1);
    }
}
#ifdef XELP_ENABLE_HISTORY
else if (action >= E_UP) {
    _xelpHistRecall(ths, action == E_UP ? -1 : 1);
}
#endif
```

This was the strongest version on every sampled target. Sharing a
cursor call across four actions and using direct conditions avoided new
undefined symbols relative to the baseline on all four targets. The
Cortex-M0+ test app linked with `-nostdlib`. The two tables cost 16 bytes
of linked SRAM on the ATmega328P because its linker placed them in
`.data`.

### Measurements and checks

Each cell lists **CLI / CLI with history / FULL** in that order. The
baseline column shows released object bytes, including read-only data.
The experiment columns show the change in bytes. Builds used the same
target compilers and options as the measurements above, including
`-std=c89 -Os -ffreestanding -fno-stack-protector`.

| Target | Released object sizes | Suffix switch | Action switch | Direct actions |
|---|---:|---:|---:|---:|
| RP2040 | 3,541 / 4,077 / 4,854 | −16 / −32 / −32 | −28 / −28 / −28 | **−60 / −72 / −72** |
| ESP32-S3 | 3,663 / 4,151 / 5,014 | −12 / +12 / +12 | −8 / −8 / −8 | **−84 / −80 / −72** |
| ESP32-C3 | 4,334 / 4,964 / 5,988 | +2 / +14 / +14 | +6 / −4 / −4 | **−50 / −100 / −100** |
| ATmega328P | 6,209 / 7,167 / 8,437 | −22 / −6 / −2 | −40 / −50 / −46 | **−112 / −190 / −182** |

All three experiments matched the baseline pass counts in the host unit
suite with `-funsigned-char`. The default build passed 2,501 assertions,
line editing without history passed 2,427, and append-only passed 2,372.
The linked tests below measured direct actions with `--gc-sections`.
They used the same [two-console Cortex-M0+ probe](../tools/linksize/app_c.c)
and one-console AVR probe described above.

| Target | Linked flash saved, CLI / CLI with history / FULL | Linked static RAM change |
|---|---:|---:|
| RP2040, `-nostdlib` | 56 / 72 / 68 B | 0 B |
| ATmega328P | 112 / 190 / 182 B | +16 B from the tables in `.data` |

The current scratch harness is `tmp/xelp-size-key-probe.py`. It compiles
each variant against the source in the checkout and checks its undefined
symbols. Rebuild the baseline and candidates together when changing
revisions or compiler flags.

### Further experiments before choosing an approach

| Experiment | What would make it worthwhile |
|---|---|
| Encode the action map with immediate values or a smaller packed table | Keep the direct version’s code-size savings and reclaim some or all of the 16 bytes of linked AVR SRAM. Measure the decoding instructions alongside the bytes saved by packing. |
| Use AVR program-memory reads for the action map | Keep the AVR RAM saving with an internal platform-specific access path. Measure the same build with larger existing tables in program memory separately, since those tables have a different payoff. |
| Compare a small byte-class state table with `_xelpKeyAccum` | Reduce the complete decoder footprint on representative targets and reproduce the exact decoded key stream across malformed input, split sequences, and mode changes. Check the KEY-only and THR-only objects for extra data or work. |
| Share the tail shift and redraw for Backspace and forward Delete | Save code with byte-for-byte display equivalence. Include tail Backspace callbacks, masked middle edits, cursor boundaries, and overflow recovery. |

Keep the variants in scratch while gathering this evidence. Select the
implementation after comparing representative links, the full terminal
matrix, and freestanding symbols together.

## Results of the size pass (December 2026)

The experiments above were taken further on `dev-size-reduction` for
0.4.3. The figures here are object `text + data` for
`xelp.o` with `-std=c89 -Os -ffreestanding -fno-stack-protector
-ffunction-sections -fdata-sections`, measured with the Arduino-bundled
compilers (rp2040 pqt-gcc for Cortex-M0, esp32 3.3.8 for RV32 and LX7,
avr-gcc 7.3.0 for the ATmega328P). The baseline is 0.4.3 before the pass
(`bab66d0`).

| Target | KEY only | CLI | CLI + line edit + help + KEY | Everything on |
|---|---:|---:|---:|---:|
| Cortex-M0 | 470 → 454 | 2,162 → 2,012 | 3,551 → 3,237 | 4,865 → 4,378 (−487, 10%) |
| RV32 (ESP32-C3) | 640 → 640 | 2,600 → 2,502 | 4,340 → 4,058 | 5,996 → 5,483 (−513, 9%) |
| Xtensa LX7 (ESP32-S3) | 540 → 549 | 2,265 → 2,147 | 3,631 → 3,335 | 4,974 → 4,573 (−401, 8%) |
| ATmega328P | 972 → 930 | 4,204 → 3,776 | 6,235 → 5,505 | 8,451 → 7,308 (−1,143, 14%) |

These are the figures after the review fixes below, which gave back 80
bytes on Cortex-M0 and 124 on AVR. `make sizes` (Cortex-M0, its own
flags) reports everything on at 4,370 bytes against 4,914 in 0.4.2.
`sizeof(XELP)` dropped 4 bytes on 32-bit targets in every profile, and the
AVR read-only data that `avr5.x` copies into SRAM dropped from 299 to 226
bytes. What a console sends is unchanged, except that a mute made by a
callback partway through a redraw now applies from the next byte.

### What worked

Savings are for everything on, as Cortex-M0 / RV32 / LX7 / AVR, each
measured on top of the changes before it, before the review fixes. The
argv and string-output rows lost part of their saving to those fixes; see
the resolutions below.

| Change | Saved | What it is |
|---|---:|---|
| Field order in `XELP` | 206 / 82 / 53 / 332 | Small, hot fields first, buffers last. The 64-byte line buffer used to sit ahead of `mpfOut` and the mode, so every access needed an extra address computation: Thumb `ldrb` reaches offset 31 and `ldr` 124, AVR `ldd` 63, and RV32C and Xtensa narrow loads are similar. No API change; the binary layout differs. |
| One splice for all line edits | 151 / 311 / 195 / 423 | `_xelpSplice(at, del, src, n)` replaced the redraw helper, the erase-line helper and the separate insert, Backspace, Delete and Ctrl+U code. History recall is two splices (blank, then type), which keeps the bytes sent identical to before. |
| Editor actions as bit flags | (with the splice) | One table maps a key's CSI byte to flags, tested with `&`. Aliases such as `ESC [ 1 ~` and `ESC [ 7 ~` for Home are table rows. |
| Numbers | 73 / 79 / 63 / 263 | Parser: one run-time limit, and overflow caught by unsigned wraparound (`r > U/base` before the multiply, `sum < t` after the add) instead of three precomputed quotient and remainder pairs. Formatter: one loop for decimal and hex, writing digits into a small buffer by repeated subtraction, with hex digits computed rather than looked up. |
| argv in one pass | 52 / 66 / 72 / 58 | `XelpBuf2Argv` decoded straight from the line into `mArgvBuf`, without the copy. This broke input that lives in `mArgvBuf` itself and was reverted to copy-then-decode; see the review findings. |
| History | 44 / 42 / 41 / 80 | Up and Down are one `b += dir` step. Position `count` is the saved draft, so the first Up starts there and Down back to it restores the draft. |
| Tokenizer table packing | 32 / 42 / 37 / 64 | Two bytes per entry (flags in the high nibble, next state in the low) instead of three. 94 bytes to 62, and fewer bytes in AVR SRAM. |
| `XelpOut` and `XelpErr` share a loop | 20 / 16 / −4 / 40 | One `_xelpPuts(fn, msg, maxlen)`. |
| Help key names | 11 / 17 / 7 / 13 | Looked up by the same CSI byte as the editor (`"AUp" "BDn" ...`), hex digits computed. |

### What did not work

These were built, measured and checked for identical behavior, then
dropped:

- **Table-driven key decoder** - a state-by-byte-class action table for
  `_xelpKeyAccum`, behaving identically to the hand-written decoder. It
  was 42 to 76 bytes larger, and on Cortex-M0 it brought back
  `__gnu_thumb1_case_*`. The decoder has too many special cases (Esc
  lookahead that reprocesses a byte, SS3, draining an overlong sequence)
  for a uniform table to pay. The tokenizer, which has few actions and
  many states, is the shape a table suits.
- **Switching on action codes** - in every form tried, GCC's if-to-switch
  and jump-threading passes turned `act == X` chains on small values into
  a jump table, which on Cortex-M0 calls `__gnu_thumb1_case_shi` or
  `_uqi`. Testing bits avoids that and reads as well.
- **Overwriting the old line on history recall** - drawing the new entry
  over the old one, then blanking only the leftover cells, saves 20 to 66
  more bytes and sends fewer bytes over the wire. It changes the byte
  stream, so it was left out; it remains an option for a release that
  can change the terminal transcripts.
- **Merging cursor movement and redraw into one `_xelpShow`** - the first
  version emitted the wrong blank and backspace pairs, and a correct one
  was larger on RV32 and Xtensa.
- **A tighter number parser, a simpler `XelpBufCmp`, the mode switch as
  guarded `if`s** - each neutral, or smaller on one target and larger on
  another (for example `XelpBufCmp` −6 on M0, +20 on AVR).

Two options that would save more were not taken because they change what
a user sees: tab-separated help as the default (`XELP_HELP_PAD=0`, about
156 bytes on M0) and the overwrite-style history redraw above.

### Lessons for the next pass

- **Look at data layout before code.** The struct reorder saved more on
  Cortex-M0 than any code change and touched no logic. Keep new small
  fields above the buffers in `xelp.h`.
- **The compiler decides whether a helper is needed, not the source.**
  The same source can need `__gnu_thumb1_case_*` with one GCC and not
  another. xelp's rule is about the source (no libc, no division), and
  `make m0-check` is what proves the shipped flags produce no helper.
  Prefer bit tests over equality chains in dispatch code. If a user's
  toolchain does emit a switch helper, linking libgcc (the default) or
  `-fno-jump-tables` resolves it; see the porting guide.
- **Code shape can trip toolchain bugs.** An earlier form of the splice's
  last two loops made avr-gcc 7.3 with LTO emit a short branch that could
  not reach its target (`relocation truncated to fit: R_AVR_7_PCREL`),
  and two Arduino AVR sketches failed to link. The object-only checks
  passed; only `make arduino` caught it. Run the Arduino matrix on any
  size change, and expect to reshape a loop rather than fix the compiler.
- **Measure against a pinned baseline.** Measuring a variant `xelp.c`
  against whatever `xelp.h` is in `src/` silently changes the baseline
  once the header changes. Keep the baseline's `.c` and `.h` together.
- **Differential testing only covers what the driver does.** The
  transcript driver used well-behaved callbacks and separate input
  buffers, so it could not see the three bugs the review found: a
  callback that changes echo or the output callback mid-write, and argv
  input that lives in the scratch buffer. Each now has a driver or a
  property fuzz (below). When a change reads state once that the old code
  read per byte, or stops copying its input, test the callers that change
  that state or alias that buffer.
- **Differential testing finds regressions early.** Each variant was run
  against the baseline on the same random byte streams in all 18
  profiles (20,000 streams each), plus 1.2 million number cases, 2
  million argv lines and 3 million `XelpBufCmp` cases, comparing output
  bytes and return values. It caught the overwrite-style history change
  immediately. The harness (`drv.c`, `diff.py`, `numdrv.c`, `argvdrv.c`,
  `cmpdrv.c`, `sz.py`) was kept in `tmp/sizeopt/`; it is worth moving
  into `tools/` if another size pass is planned.
- **Readable and small usually agree.** The table-driven decoder was the
  one case where a "cleverer" structure cost bytes. Making the edit table
  a list of key and action pairs, and giving the tokenizer table a
  `_PSM()` macro, cost nothing on M0 and RV32.

### Where the bytes are now

Roughly, with everything on and Cortex-M0: the line editor and history
about 1,000 bytes, number parsing and formatting about 600, help about
560, and the tokenizer with dispatch about 450. A further 1 KB on M0 is
not available without removing or changing features. The remaining
candidates are the two behavior changes above, AVR program-memory reads
for the tokenizer and key tables (SRAM, not flash), and a packed history
ring for RAM (see [packed history](#where-to-work-in-the-source)).

### Review findings before merge

The review compared the size-pass working tree (`xelp.c` blob `f02f52a`,
`xelp.h` blob `18449ac`) with `bab66d0`. The release size table for this
work shows FULL down **604 bytes on ARM Thumb** and **1,255 bytes on
ATmega328P**. Keep the hot fields before the buffers and the named
editor actions. The saved `make check` run passed all 21 terminal rules
and reported 100% line coverage. Targeted comparisons exercised callback
and scratch-buffer behavior beyond that run. [Release size table](../README.md#compiled-sizes)

| Priority | Finding | Suggested fix and check |
|---|---|---|
| High | `_xelpSplice()` snapshots editor visibility, then reads the live echo setting as it redraws. A synthetic test confirmed that restoring normal echo from the output callback could expose a character from a marked line. The baseline suppressed the remaining editor text. | Reuse the mask-aware echo path for text replay. Preserve visibility checks on cursor and erase output as well. Add a TIO-11 test that changes echo during a redraw and checks the emitted bytes. [Splice](../src/xelp.c#L227) · [TIO-11](../docs/terminal.md#echo-mask-and-mute) |
| Medium | The one-pass `XelpBuf2Argv()` can overwrite an unread separator when input starts at the instance scratch buffer. In a targeted comparison, passing a previous token containing `first second` returned two tokens in both builds. The baseline produced `[first] [second]` and the optimized version produced `[first] []`. The new path also computes `args + len` before handling empty or out-of-range lengths. | Preserve scratch-backed input, including spans at the start and at later offsets. Form the end pointer after validation. Compare token counts and contents for these cases, along with normal ROM input and length boundaries. [Argv implementation](../src/xelp.c#L1023) · [Scratch lifetime](../docs/api-reference.md#xelpbuf2argv) |
| Medium | History save and draft save now pass pointers into separate arrays to `_xelp_memmove()`. Its `dst < src` comparison is defined for the shifts within the line buffer. The elements of the separate history and line arrays have no such portable ordering. This finding came from source review. | Use a forward copy for the disjoint history and draft buffers. Keep the overlap helper for in-line shifts. Recheck empty drafts, restore, and ring wrap with the existing history tests. [Copy helper](../src/xelp.c#L115) · [History save and recall](../src/xelp.c#L263) |
| Medium | The shared `_xelpPuts()` captures the normal output callback. Clearing it after the first byte of a three-byte `XelpOut()` call stopped the baseline after one byte. The optimized version called it for all three. | Preserve the normal output path’s per-byte callback lookup. Cover clearing and replacing that callback during emission. Keep the error channel and its fallback behavior explicit. [String output](../src/xelp.c#L401) · [TIO-13](../docs/terminal.md#echo-mask-and-mute) |
| Low | The documented parser generator still emits three-byte entries and offsets. The core now reads packed two-byte entries. | Teach the generator to emit the packed representation and matching offsets, then compare its output with the checked-in table. [Generator](../tools/xelp_parser_sm_gen.py#L170) · [Packed tokenizer](../src/xelp.c#L752) |

### Formatter stack tradeoff

The shared number formatter saves flash and stages its digits in a local
buffer. These are the formatter’s own stack frames from GCC `-Os
-fstack-usage`, with the default number type. Measure the full call path
separately when selecting a stack budget.

| Target | `bab66d0` | Size pass | Change |
|---|---:|---:|---:|
| ATmega328P | 24 B | 38 B | +14 B |
| Cortex-M0 | 48 B | 64 B | +16 B |

Fix the behavior findings, then rerun the same size matrix and linked
checks to see how much of the saving survives. Record the formatter stack
cost alongside flash and instance RAM. [Formatter](../src/xelp.c#L1468)

### Resolutions of the review findings

All four behavior findings were reproduced first, then fixed, and each
fix has a test that fails on the pre-fix code.

| Finding | Fix | Test |
|---|---|---|
| Splice read the live echo after a single visibility check | `_xelpSplice` sends every byte through `_ECHO` or `_CURSOR`, which check visibility and the mask per byte, and keeps no snapshot. | Unit test (TIO-11): masked line, the callback restores normal echo on the first redraw byte; only `*` goes out. A property fuzz (`tmp/sizeopt/maskfuzz.c`) types 1 million random edit streams into a masked line while the callback changes echo and mute at random, under ASan and UBSan, and checks that no secret letter goes out while the line is marked: 0.4.3 0 leaks, the pre-fix code 54,028, the fix 0. The same fuzz with history off and in the append-only editor: 0. |
| argv overwrote scratch-backed input; `args + len` formed before validation | Back to copy-then-decode: a forward copy to the start of `mArgvBuf` (safe for that overlap), decode in place, decide the stop before the token's null can overwrite the separator. The end pointer is formed after the length checks. Documented that a token can be split again. | Unit test: re-split a quoted token at the start and at an offset, `;`/`#`/newline after plain and quoted tokens, zero and negative lengths. Differential driver (`argvdrv2.c`): 2 million random lines, each followed by up to three in-place re-splits of its own tokens, 4.9 million results identical to 0.4.3; the pre-fix code differs. The libFuzzer harness `fuzz_buf2argv` now re-splits a token in place and aborts unless it matches a split of a copy; it found the pre-fix bug within seconds. |
| `_xelp_memmove` compared pointers into different arrays | New `_xelp_copy` (forward copy, no pointer comparison) for history save, the draft save, the splice insert and argv. `_xelp_memmove` is documented as same-buffer only. | Existing history tests (empty drafts, restore, ring wrap) and the transcript differential. |
| `_xelpPuts` captured the output callback | It looks the callback up for every byte, for both channels; a cleared callback sends nothing more. | Unit tests (TIO-13): clear the output callback after the first byte (one byte out), replace it (the rest goes to the new one), clear the error callback mid-string (no crash; 0.4.3 would have called a null pointer here). |
| Generator emitted three-byte entries | The generator writes `_PSM()` entries and byte offsets, rejects flags or states over 4 bits and states without a final default, and `--check` compares its tables with `xelp.c`. `make lint` runs the check. The bracket table needs a fifth flag bit, so it is reported, not written. | The check fails on a changed entry and on a changed offset, and the generated text matches `xelp.c` byte for byte. |

One behavior differs from 0.4.3 on purpose. When the output callback mutes
output partway through a redraw, 0.4.3 still sent that redraw's raw
cursor and blank bytes, because it checked visibility once. Now nothing
more goes out. The terminal contract says mute silences redraws, so this
follows it; it is in the changelog and in [TIO-08 and
TIO-11](../docs/terminal.md#echo-mask-and-mute).

The fixes cost 80 bytes on Cortex-M0 everything-on (4,298 to 4,378),
mostly argv's copy and stop check (+52 non-inlined) and the per-byte
callback lookup (+10). KEY only on Xtensa is now 9 bytes over 0.4.3,
from the shared string loop; separate loops for `XelpOut` and `XelpErr`
measured within a few bytes either way, so the shared loop stayed.

### Formatter stack, measured

The formatter's own frame from `-fstack-usage`, with the default number
type:

| Target | 0.4.3 | Shared loop, 12-byte buffer | Buffer sized to the digit count (kept) | No buffer, two passes |
|---|---:|---:|---:|---:|
| Cortex-M0 | 48 B | 64 B | 64 B | 64 B |
| ATmega328P | 24 B | 38 B | 36 B | 36 B |

Removing the buffer entirely does not shrink the frame: the growth is
register spills in the shared decimal and hex loop, not the digits. The
two-pass version also cost 28 bytes of flash on Cortex-M0 and 198 on AVR.
The buffer is now sized by `_XELP_NPOW10` (10 bytes for a 32-bit number),
which is the real maximum, since a number never has more hex digits than
decimal ones. The cost to record is +16 bytes of stack on Cortex-M0 and
+12 on AVR, during `XelpOutNum` and `XelpOutUNum` only.

### Second review round

A second review of `cbc61f0` raised four points. Each was checked against
the code and the 0.4.2 tree before acting.

| Finding | Resolution |
|---|---|
| The struct reorder changes the binary layout | Kept. xelp ships only as source, so its compatibility promise is source-level: code that builds against 0.4.2 still builds and behaves the same. Field offsets and `sizeof(XELP)` already differ between feature profiles. The changelog says to reach fields by name and rebuild xelp with its own header. |
| A build without CLI lost the prompt setters | Fixed. `xelpcfg.h` no longer removes `XELP_CLI_PROMPT` when CLI is off, so KEY-only and THR-only builds keep `mpPrompt`, `XELP_SET_VAL_CLI_PROMPT` and `setPrompt()` as in 0.4.2 (4 bytes of RAM on 32-bit, no code). The terminal-profile check for KEY-only, THR-only and no-CLI fails to compile on the old config. That `XelpInit` now reads the prompt setting once, not at every prompt, is in the changelog. |
| String output walked a message with no callback | Fixed. `_xelpPuts` stops as soon as the callback is missing. Nothing else runs between bytes, so a missing callback cannot come back, and the output is the same. No size change on Cortex-M0. |
| Stale demo WASM and a wrong RAM line | The demo is rebuilt from this source (9388 bytes, was 10350), with the same transcript as the 0.4.2 module in Node. It was stale because `tools/build_web_demo.sh` is not called by any build or release step. The changelog RAM line now matches the size report: 4 bytes less on 32-bit in every profile, 8 on 64-bit, unchanged on 8- and 16-bit. |

Lesson: the size pass checked behavior with a differential test, but
source compatibility needs its own check in every profile. A must-compile
test for each public setter in the reduced profiles would have caught the
prompt regression when it was introduced.
