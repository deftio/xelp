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

## First measurements on `dev-size-reduction`

The experimental branch starts from released tag `v0.4.2` (`8efacf5`).
Three scratch builds changed only the CLI multi-byte key dispatch.
The tokenizer, decoder, and public keycodes were common to all three.

1. **Suffix switch.** Check the shared CSI prefix once and switch on the
   bytes after it.
2. **Indexed actions with a switch.** Look up the short and numbered
   forms in two eight-byte tables, then switch on an editor action.
3. **Indexed actions with direct dispatch.** Use the same tables and
   encode cursor direction and the move-to-boundary flag in the action
   number. Dispatch cursor movement, Delete, and history through direct
   conditions.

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

The suffix switch and action switch added `__gnu_thumb1_case_shi` and
`__gnu_thumb1_case_uqi` respectively on Cortex-M0+. The action switch also
added `__tablejump2__` on AVR with history. Direct actions added no
undefined symbols relative to the released object on any sampled target.
Its use of direct branches kept Cortex-M0+ self-contained.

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

Direct actions are the strongest variant in this first pass. The 16-byte
AVR SRAM cost matters on the same target where the flash saving is
largest. A follow-up can compare an equivalent mapping using immediate
values or AVR program-memory reads. Keep the variant in scratch while
comparing those options and running the broader terminal matrix. The
current local harness is `tmp/xelp-size-key-probe.py`.
