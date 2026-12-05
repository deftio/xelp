# XelpScript 0.5.x design discussion

Discussion snapshot from 2026-12-03. The experimental branch starts at
[`v0.4.1`](https://github.com/deftio/xelp/tree/v0.4.1) (`fe88dde`). This
records the grammar we have been discussing, the tradeoffs behind it, and the
ideas that still need a decision. Every XelpScript example here sketches
proposed behavior. For the released API, see the [API reference](../docs/api-reference.md)
and [0.4 migration guide](../docs/migration-0.4.md).

## What this is for

Give an embedded console enough programming to read a device, save a value,
and choose the next command. The same text should work as a read-only source
string in ROM and be easy to try one line at a time at the console. A named
script is a name bound to a source string. It can use the same commands the
operator types, including device operations already written in C or C++.

The influences fit together. CP/M and DOS suggest `command args` at the prompt
and command files. Commodore BASIC suggests named state, immediate use, and
control flow you can read at a glance. Lisp suggests `(command args)` for
composing calls. The `_` prefix identifies language builtins in a program that
also uses application verbs. This keeps the syntax readable without asking the
author to track a data stack or learn operator precedence.

Use the xelp constraints as design limits. C89, read-only source, fixed storage,
independent instances, no heap, no mutable globals, no libc or compiler runtime
dependencies in the core, and no internal blocking or locks. The application
continues to serialize access to each instance. The size goal is **at most
10,000 bytes total linked flash on ARM Thumb and RV32**. The stricter decimal
reading of 10 KB is the proposed measurement convention.

## One call shape from the prompt to a ROM script

At statement level, these two spellings perform the same invocation.

```text
_add 2 3
(_add 2 3)
```

In argument position, parentheses delimit a child invocation. Its single value
becomes one argument to its parent. Builtins, C handlers, and named script
bodies share that contract. Changing the implementation behind a name can
leave the calling script exactly as written.

```text
_print (_add 2 3)
_set total (_add 2 3)
report (_add 2 4) (_mul 4 5)
_set _stuff (_add (_add 2 4) (_mul 4 5))
```

The first line prints `5`. The second stores `5` in `total`. The third passes
two arguments, `6` and `20`, to an application command named `report`. In the
fourth, the outer `_add` receives those same values and returns `26` to `_set`.
Each argument call runs once, left to right. The parent keeps the first value
available while the second child executes.

A call always begins with a literal command name. The outer pair in
`((_add 2 4) (_mul 4 5))` lacks one. Report a syntax error before evaluating
either child. A result can fill an argument position. A result never becomes
the command name, new syntax, or several arguments. The grammar needs no
anonymous grouping, implicit sequence result, or computed command name.
Quoted text can contain literal `$` and parentheses.

At the prompt, plain command entry keeps its 0.4.1 meaning. One possible
integration is an explicit `script` command that submits the rest of a line to
the script interpreter. An application can expose a named ROM routine with a
command such as `run cooling`. The entry-point spelling remains open. The same
script grammar applies once the input is submitted. An editor, persistence for
interactively defined scripts, and multiline prompt buffering can each be
considered separately from running ROM scripts and trying standalone lines.

## Names, values, and arguments

| Form | Meaning |
| --- | --- |
| `total` | Literal word. In the first argument to `_set`, it names the destination. |
| `$total` | Read the current value of the named slot. |
| `@1` | Proposed spelling for the current call's first argument. |
| `(_add 2 3)` | Invoke `_add` and deliver its value if the enclosing command needs one. |
| `"$total"` | Quoted text with a literal dollar sign. |

```text
_set total 5
_set doubled (_add $total $total)
_print $doubled
_print doubled
_set total (_add $total 1)
```

Read the last line as “write `total` using the old value of `$total` plus
one.” `_set` accepts a name and a value. It receives computed arguments by the
same rule as `_print`, `report`, or an application command such as
`fan (_add $base 5)`. Its own job is to store the value. This gives a simple
rule for `$` and answers how a value survives to the next line. **A child
passes a value within one statement. `_set` carries it across statements.**
An undefined `$name` is an error. A standalone call's unused value expires at
the end of the statement. `_print (call args)` is the explicit way to show it.

The small starting point is one signed integer per variable. `XELPNUM` is the
natural candidate because it already determines how xelp parses numbers. Bare
words and quoted text still serve as input arguments to commands such as
`fan on` and `echo "fan started"`. Storing arbitrary text, typed string
results, lists, and arrays calls for a separate decision about their lifetime
and memory costs. A generic last-value pseudo-variable such as `$_` can wait
until there is a demonstrated use for exposing it alongside named slots.

## A successful call can return a value

Each invocation has two parts to its outcome. `XELPRESULT` is the status.
The value is an optional integer with an explicit presence indicator.

| Call | Status | Value |
| --- | --- | --- |
| `_add 2 3` | `XELP_S_OK` | `5` |
| `_sub 2 3` | `XELP_S_OK` | `-1` |
| `_sub 3 3` | `XELP_S_OK` | `0` |
| `fan on` | `XELP_S_OK` | Absent |
| `_add 2 bogus` | Error | Absent |

`-1` can be a valid computed value even though `XELP_E_ERR` has that bit
pattern. Zero can be a value, an OK status, or the result of a false numeric
comparison in their respective places. Neither number encodes absence. A
successful command with no value is valid as a statement. In a value
position, a failed child propagates its status and a successful child with no
value produces a missing-value error. The parent is invoked only after all
the arguments it needs are available. Output remains a side effect.

For a named script, an explicit `_return value` publishes a value and exits
the call. Reaching the end completes the call without a value. A trailing
diagnostic command therefore has no bearing on the routine's result. For
example, a source string registered as `adjusted_temp` could contain this.

```text
_return (_add (read_temp @1) $offset)
```

Call it as `adjusted_temp 0`, `(adjusted_temp 0)`, or
`_set temp (adjusted_temp 0)`. Each call gets its own arguments. In that
example `$offset` can be a persistent console variable seeded at the prompt.
A C handler continues to return `XELPRESULT`. It needs an explicit way to
publish a value to the current script call if it promises one. The exact C
surface is open. An automatic read from `r1` cannot tell whether the handler
actually wrote it. `r0` remains status, and `r1`–`r3` retain their existing
register convention.

## Branching and readable ROM programs

The grammar should be able to express this kind of program without a label,
an operator precedence table, or a script-defined helper. Prefix comparisons
such as `_ge` use the same call rule as arithmetic. Their proposed results
are numeric `0` or `1`.

```text
# cooling, a ROM script body. read_temp is a C command.
_set temp (read_temp 0)
_if (_ge $temp $limit) _then
    fan on
_else
    fan off
_endif
```

An inline spelling such as `_if (_ge $temp $limit) _then fan on` is useful at
the prompt. Inline versus block delimiters, block nesting, and the exact
condition rule remain grammar choices. The behavioral requirement is that
`_if` chooses the branch before running its commands or evaluating nested
calls in them. Ordinary calls evaluate their arguments eagerly, including
two sensor reads passed to `_add`. Conditional bodies execute selectively.
A syntax or capacity error must never turn a truncated call into a different
device command. Side effects of calls that completed earlier are already
visible to the application.

Branching and variables are the starting point. A bounded `repeat` is an
option if a useful ROM program needs a loop. A full builtin catalog, general
`goto`, `switch`, operator aliases, routine declarations at the prompt,
recursion, and multiple returns can be discussed as individual features. The
first representative programs should determine what the feature actually
needs.

## Per-instance slots and call frames

The current discussion points toward fixed buffers in the script-enabled
instance. A caller-owned context attached to a console is an alternative
placement for the same state if it keeps the existing core easier to use.
`mpAppPtr` remains borrowed application data. The language rules depend on
instance lifetime and call lifetime, independent of this placement.

- **Persistent named slots** live across prompt commands and ROM runs on a
  console. Eight slots with 12 bytes for the name and a four-byte integer
  would take about 128 bytes on a 32-bit target before other state. A copied
  name survives reuse of the input line buffer. Replacing an integer can use
  its existing slot. Undefined names and a full table are explicit errors.
  Eight is an illustrative slot count.
- **The return stack** holds bounded call frames. A frame remembers where to
  resume in the caller's source, its arguments, and where to deliver the
  outcome. A saved cursor into a borrowed source string is enough to describe
  a script return location. A child delivers at most one value. The caller may
  retain several completed arguments while later children run, as in
  `(_add (read_temp 0) (read_temp 1))`.
- **A local-variable stack** can give a call temporary named slots if real
  scripts need them. A frame remembers its starting mark so returning can
  release the whole local region together. Decide local declaration and
  shadowing rules before adding locals. Positional arguments and temporary
  results already cover the first examples. Persistent console variables have
  their own lifetime.

The useful distinction is one in-flight outcome from a child versus several
argument values already held by its parent. Delivering a result directly to
its consumer avoids searching a stack of loosely associated results. It also
gives an unambiguous lifetime to an unused value. The byte layout, nesting
limit, and scratch budgets can follow the example programs. A bound is only
useful if overflow is reported and a later prompt command can still run.

## Argument handling in the releases and experiments

**Released `v0.4.1`.** The registered CLI and default handler signatures take
`XELP *`, a `const char *` raw line span, and its length. Arg zero is the
command name. Handlers can use `XelpArgNum` and `XelpArgStr` for indexed access,
`XelpArgs` with `XelpNextTok` or `XelpNextNum` for sequential access, or
`XelpBuf2Argv` for decoded, NUL-terminated argv when `XELP_ENABLE_ARGV` is
enabled. The C++ wrapper also adapts argv-style handlers while preserving raw
C table entries. The argv scratch belongs to that instance and can be reused
on the next conversion. `XelpParse` runs flat ROM-safe command sequences and
reports parser completion. Individual dispatch status goes to `r0`.
See [the public header](../src/xelp.h), [current dispatch](../src/xelp.c), and
[the argument APIs](../docs/api-reference.md#xelpargs----sequential-argument-iterator).

**Older design note on master.** [`arg_parse_updates.md`](arg_parse_updates.md)
explains why direct indexed helpers were chosen in the first place. A small
command can read one argument without an argv buffer. Walking many arguments
usefully switches to an iterator. The note uses the old `XelpArgInt`,
`XelpNextInt`, and `XelpParseNum` names. `v0.4.1` uses `XelpArgNum`,
`XelpNextNum`, and `XelpStrToNum` with `XELPNUM`. It retains the core decision
to make argv a choice at the handler boundary.

**Shared native-argv fork (`37cb455`).** The two experimental branches diverged
after a draft that changed registered CLI and unknown-command callbacks to
`(XELP *, int argc, const char **argv)`. Dispatch supplied decoded,
NUL-terminated words in scratch without writing to the source. That made C
handlers direct and exposed an easy place to substitute script variables. It
also meant that even an ordinary CLI call depended on token capacity, scratch
size, and the tokenizer's interpretation of its tail. A callback that wanted
the original line needed another channel. The `XelpBuf *argv` span array in
[`xelp-todo.md`](xelp-todo.md#040-breaking-handler-signature-change-argcargv)
was a different proposal. The native-argv branch used a `const char **`
array of decoded strings. The initial dispatch ignored the tokenizer's return
status. Capacity failures should be tested at the dispatch boundary as well as
in the tokenizer. See [native argv draft](https://github.com/deftio/xelp/blob/37cb455/src/xelp.c#L672-L759).

| Branch | What actually changed | Lesson for 0.5.x |
| --- | --- | --- |
| `experimental/0.4.0-script-engine` (`bf2df22`) | Fuller implementation with native argv, a per-instance `mArgv` pointer array, and `XELP_ARGV_CAP` derived from `XELP_ARGVBUFSZ / sizeof(const char *)`. Argv decoding became internal to normal CLI dispatch, and leftover public `XelpBuf2Argv` declarations and code were under the old disabled feature guard. Line editing became intrinsic to CLI and history was renamed. Script dispatch added a fixed arena, typed INT/STR variables, frames, C-registered ROM bodies, runtime `_func`, flow, `XelpCallProc`, and script fuzzing. | This is the branch to mine for scripts, C↔script examples, and cases. Its parenthesis pass repeatedly converted results to text, spliced them into the line, and tokenized again. The result could take on a new syntactic role. Keep argument boundaries as values inside the evaluator. [Branch status](https://github.com/deftio/xelp/blob/bf2df22/dev/BRANCH_STATUS.md) · [Evaluator](https://github.com/deftio/xelp/blob/bf2df22/src/xelp.c#L2418-L2531) |
| `experimental/0.4.1-script-design` (`9c56532`) | Partial restart with native argv, `XELP_ARGV_MAX`, a local argv pointer array, and per-CLI token storage. It retained line editing and history switches and kept the legacy public argv declarations and implementation behind their explicit guard. This differs from the shipped opt-in argv model because the experimental dispatch still parsed argv internally. Its script loop expands `$` after tokenization and shows integer/string storage and frame operations. It lacks the full prototype's parenthesized evaluator and named-call machinery. | The design documents are stronger than the partial implementation as a grammar reference. The source's shared `_xelpVarScratch` is a concrete reason to verify multi-instance behavior in examples with nested calls. The partial evaluator also leaves arguments as text after expansion. [Branch status](https://github.com/deftio/xelp/blob/9c56532/dev/BRANCH_STATUS.md) · [Dispatch](https://github.com/deftio/xelp/blob/9c56532/src/xelp.c#L726-L759) · [Expansion scratch](https://github.com/deftio/xelp/blob/9c56532/src/xelp.c#L1038-L1074) |

The proposed compatibility boundary is simple. Preserve 0.4.1's plain CLI
behavior and callback signature. Inside XelpScript, keep parsed integers,
variable references, and evaluated child values as arguments. A script call to
an existing raw-span handler can supply an explicitly adapted command tail
when values need rendering. Bytes from literals must preserve their argument
boundaries, and a computed value must never be rescanned as a command head.
App handlers that need the original script source, cases where a span can be
passed through directly, and the exact way a C callback publishes a result
deserve separate examples before choosing an API. The builtin path can use
the integers directly. A parent's pending arguments must survive another
conversion on the same instance, so a per-console argv scratch buffer alone
cannot own them. A public `XelpCall` ABI can remain a separate design question.

## How the grammar evolved

1. **[Proposal 1](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_proposal1.md#L57-L147)**
   already had `_set x 10`, `$x`, and `_if / _else / _endif`. Math named its
   destination (`_add result $a $b`), and a proc could put a computed answer
   in `r0` for `$?`. It used shell-style `$1` for positional arguments. A
   call that produces a value can now feed `_set` or any other consumer by
   the same rule. `r0` keeps its shipped meaning.
2. **[Proposal 2](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_proposal2.md#L72-L189)**
   is closest to the current grammar. It separated literal words, `$name`,
   `@1`, and one typed value per argument call. It specified left-to-right
   evaluation and a parent-owned return slot in its
   [two-stack design](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_proposal2.md#L561-L619).
   Its [grammar sketch](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_proposal2.md#L918-L964)
   let a subcall occur in the first word syntactically. Requiring a literal
   command name makes `((...) (...))` a syntax error.
3. **[Proposal 3](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_proposal3.md#L38-L94)**
   made status and the returned value separate and unified C handlers and
   named scripts from the caller's point of view. It also proposed a breaking
   `XelpCall` C API and described `(...)` as value-position only. The current
   draft takes the language-level uniformity, preserves the released C
   callback signature, and makes a whole parenthesized call equivalent to an
   ordinary statement at the prompt.
4. **[The prototype reference](https://github.com/deftio/xelp/blob/bf2df22/docs/xelp-script.md)**
   has the closest examples, including `_set area (_mul (_add $w 1) $h)` and
   `_return` in named ROM source. Its substitution could turn a standalone
   `(_add 2 3)` into a dispatch attempt for command `5`.
   The [May redesign discussion](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_discuss_2026_05_30.md)
   already identified the large stack scratch, interleaved result/frame
   lookup, arena fragmentation on type changes, and monolithic builtin list.
   Its later section also considered arrays and multiple returns. The current
   discussion favors fixed integer slots, frame-owned temporary values, and
   a single optional result.

The [older requirements' return section](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_script_requirements.md#L613-L624)
is useful for reviewing result lifetimes, status isolation, and the distinction
between output and values. It allowed a deterministic NIL result and specified
an arena layout. Our working grammar instead reports a missing value when a
parent requires an integer. The archived requirements contain more features
than the current proposal and are useful as precedent and test material.

## Size evidence and what to demonstrate next

| Target | `v0.4.1` CLI object | `v0.4.1` FULL object | Older experimental SCRIPT object |
| --- | ---: | ---: | ---: |
| ARM Thumb | 3,189 B | 4,578 B | 9,200 B |
| RV32 | 3,710 B | 5,330 B | 10,970 B |

The [published release table](../README.md#compiled-sizes)
and [prototype reference](https://github.com/deftio/xelp/blob/bf2df22/docs/xelp-script.md#L609-L620)
measure different profiles. The old prototype is evidence that a richer engine
consumed the budget. The present work has no measured script size.
At a 10,000-byte cap, the published FULL object leaves 5,422 B on Thumb and
4,670 B on RV32 before linked-image differences. An incremental 2–3 KB
interpreter is a design budget to test. A linked flash measurement should
include read-only tables and strings and the minimum fixture startup and
commands. Report per-instance RAM and stack separately. The existing
[Cortex-M0 link probe](../tools/linksize.sh) shows how xelp checks freestanding
linkage. A representative RV32 link would give the corresponding size check.

Useful demonstrations for the next design pass are one command that produces
an integer, one side-effect-only command, one named ROM script, and the same
line submitted at the prompt. Try multiple child operands, `0` and `-1` as
values, missing values, undefined variables, conflicting quotes, malformed
call heads, exhausted capacity, and two interleaved consoles. A conditional
test should make it observable whether a skipped branch did any work. These
examples can settle the remaining user-facing choices before freezing a
grammar or choosing C accessors, control limits, and frame sizes.

## Review of the existing `dev/` notes

These are recommendations for a future cleanup. The goal is to make it clear
which files describe the released library, which record a useful alternative,
and which are historical plans whose work is already covered elsewhere.

| File on the 0.4.1 base | Suggested disposition | Reason |
| --- | --- | --- |
| [`arg_parse_updates.md`](arg_parse_updates.md) | Keep the argument-API rationale. | The const-span, sequential-iterator, and direct-access tradeoffs are still useful. Treat the API spellings, size estimates, comparisons with other libraries, and scheduling language as dated. The shipped header and migration guide describe the current names and behavior. |
| [`manu_xelp_notes_legacy.md`](manu_xelp_notes_legacy.md) | Keep as primary project history. | It is already labeled historical. The sections on mtcl and C/script calling capture the original goals of named source strings, C as native vocabulary, instance-owned RAM, ROM safety, and command-shaped input. The early signatures and the proposed heap, register, and stack-machine forms are design artifacts. |
| [`xelp_script.md`](xelp_script.md) | Keep excerpts as historical script research. Retire it as the working specification. | The script workflows are rich, especially board bring-up, calibration from the prompt, ROM functions, and the C-loop example in §17. Other sections propose `$1`, `proc`, `$?` as data, a managed arena, relocation via `memcpy`, or a VM relationship. The overlapping revisions make whole-file reuse risky. Use this discussion for the current grammar and return boundary. |
| [`xelp_vm.md`](xelp_vm.md) | Park as a separate design. | The bytecode format, binary front ends, and DSP use cases have a different purpose. Its cooperative step idea and source-position thinking can be useful when comparing responsiveness. The opcode set, VM registers, shared variable table, and estimates belong to that concept. |
| [`cursor-gpt-feedback.md`](cursor-gpt-feedback.md) | Archive the 0.3.3 review. Keep selected cases when relevant. | Much of the review concerns the old C++ wrapper, old number parser, metadata, and missing tests. The distinction between `XelpParse` completion and `r0` still matters, and current ESC accumulation still depends on a following byte. ROM-safe parsing, quoted spans, and overflow remain worthwhile regression cases. Use the current sources to judge each issue. |
| [`xelp-todo.md`](xelp-todo.md) | Retire as the active roadmap. Triage the remaining independent ideas. | It still proposes replacing the C callback with span-array argv, describes a single C++ header, and points at the old script spec. Tab completion, terminal helpers, and a browser demo can each be considered on their own merits. The old checked boxes and release status are historical. |
| [`arduino-example-todo.md`](arduino-example-todo.md) | Retire as an implementation checklist. | The live CLI example and its [README](../examples/arduino-live-cli/README.md) cover the project it proposed. `XelpAddCommand`, the old parser suggestions, and the CI setup assume a different implementation. Keep the hardware/article outline only if it is still useful for writing. |
| [`todo_0.3.1.md`](todo_0.3.1.md) | Fully stale as a task list. | The file marks the release work complete. The target counts, history behavior, and release/CI sequence describe that release. Use the changelog for the history and current tooling for instructions. |
| [`xelp-plan-2025.md`](xelp-plan-2025.md) | Fully superseded as an engineering plan. | It assumes the old project layout, proposes unified KEY/CLI command entries, and sketches a different scripting and Forth direction. Current docs, tests, separate dispatch tables, and the 0.5.x discussion are the references for those areas now. Keep the file only as a modernization record if desired. |
| [`size_profiles.sh`](size_profiles.sh) | Keep as active tooling. | This is the script behind `make sizes` and is referenced by the README and API docs. Its object-size comparisons are useful during design. The proposed Thumb/RV32 cap calls for a separate linked-image measurement. |

The older branches already preserve the longer proposal set. There is no need
to duplicate it on the new branch to use it as evidence. The following are
the most relevant files to keep reachable by their historical refs.

- The two **branch status notes** help orient a reader. Where they describe
  public argv differently, the source guards and dispatch path are the
  authority. [Full engine](https://github.com/deftio/xelp/blob/bf2df22/dev/BRANCH_STATUS.md)
  · [Partial restart](https://github.com/deftio/xelp/blob/9c56532/dev/BRANCH_STATUS.md)
- **Proposal 2, the May redesign discussion, and the prototype reference** are
  the best material to revisit for grammar, frame ownership, and actual usage.
  **Proposal 3** helps explain the status/value boundary and the reasons a
  unified C ABI was considered. Proposal 1 and the implementation sketch are
  historical alternatives with earlier API assumptions.
- Keep the **requirements, review feedback, and truthiness catalog** as test
  inputs. Save the issues about argument lifetime, ignored parse errors,
  zero versus absence, failing early, and leaving an instance usable. Treat
  branch-era flags, string coercion rules, mandatory arena layout, and the old
  tier plan as historical decisions. [Old gate list](https://github.com/deftio/xelp/blob/9c56532/dev/issues.md)
  · [Truthiness cases](https://github.com/deftio/xelp/blob/9c56532/dev/xelp_truthiness_trap_catalog.md)
- **`resources_0.4.0.md`** is useful for seeing how the experiments split
  object, instance RAM, and peak stack cost. Its tables describe its branch
  shapes. Use the published 0.4.1 measurements as the baseline for this work.
  [Experimental resource notes](https://github.com/deftio/xelp/blob/9c56532/dev/resources_0.4.0.md)
