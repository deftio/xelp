# Testing Guide

This guide lists the make targets that test xelp, then describes the JumpBug
test framework the C unit tests use.

## Test Targets

`make validate` is the everyday check. It runs the targets below, except the
last group, and also enforces 100% line coverage of `xelp.c`.

| Target | What it checks |
|--------|----------------|
| `make tests` | C unit tests (JumpBug) with gcov coverage |
| `make tests-unsigned-char` | The unit tests rebuilt with `-funsigned-char` (see below) |
| `make tests-profiles` | The unit tests rebuilt in each feature profile under `tests/profiles/`, plus terminal profile checks |
| `make tests-terminal-profiles` | Every CLI/KEY/THR combination (including the builds without CLI) and the CR-only, LF-only and default Enter settings, with labelled checks logged to `build/terminal-profiles/` |
| `make io-contract` | Every rule in [the terminal contract](terminal.md) is indexed, and an assertion labelled with its ID ran and passed in each build that must test it (read from the test logs, so it runs last) |
| `make tests-sanitize` | The C suite (default, unsigned char, every profile) and the C++ suite under AddressSanitizer and UndefinedBehaviorSanitizer, every report fatal |
| `make tests-compile` | Files in `tests/compile/` that must compile, and files that must fail to compile |
| `make tests-config` | Every spelling of every switch (`-DX`, `=1`, `=0`, `#undef`) in C89 on each compiler, and programs in `tests/config/` built with settings that differ from `xelp.c`, which must get `XELP_E_LAYOUT` and write nothing outside their own object (ASan and UBSan where available) |
| `make tests-cpp` | The C++ wrapper with g++ and clang++, C++11 and C++17, freestanding, and against an Arduino stub |
| `make symcheck` | No undefined symbols in a standalone `xelp.o`, across profiles and optimization levels |
| `make examples` | Builds the POSIX C examples and `examples/cpp/posix` |
| `make cpp-examples` | `examples/cpp`: shared commands identical everywhere, `PORT:` markers, host transcript with 100% coverage of `commands.cpp` |
| `make tests-release` | The release script's resume and CI-gate tests, sandboxed, against real-shaped GitHub responses |
| `make lint` | cppcheck on `src/` and the POSIX examples, ShellCheck on every script, actionlint on the workflows |

These targets need extra tools (gh, board cores, Docker, the CodeQL CLI), so
they are not part of `validate`. `make check` runs `gh-settings`, then
`validate`, then the other four.

| Target | What it checks |
|--------|----------------|
| `make gh-settings` | The GitHub settings CI depends on, read with `gh` (no changes): CodeQL default setup is off, so the `codeql.yml` results are accepted, and branch protection requires exactly the jobs in `tools/release-required-checks.txt` |
| `make arduino` | Every Arduino example on the pinned board matrix, plus `arduino-lint` |
| `make sdk-examples` | The ESP-IDF, Pico SDK and bare-metal C++ examples in pinned Docker images |
| `make codeql` | CodeQL with the same configuration as CI, failing on any finding |
| `make m0-check` | In the cross-build image: `symcheck --m0` (no undefined symbols on Cortex-M0, RV32, Xtensa LX7 and MSP430, in every profile and at every optimization level), and Cortex-M0 C and C++ apps linked with `-nostdlib` and no libgcc (fails if this checkout does not link) |
| `make size-report` | Code and RAM on every cross-build architecture, compared with the previous release (information; nothing fails on size). See [Size report](#size-report) |
| `make check` | `gh-settings` + `validate` + `arduino` + `sdk-examples` + `m0-check` + `codeql`; run it before pushing |

### Feature profiles

The unit suite is compiled once per directory in `tests/profiles/`. Each
directory holds an `xelp_ovr.h`, and the suite's `#ifdef`s pick the test cases
that apply.

- **append-only** - no line editing and no history (the small-target CLI)
- **append-no-kill** - append-only, with Ctrl+U clearing turned off
- **cli-only** - KEY and THR compiled out
- **cr-only** - CR is the only Enter byte
- **edit-no-history** - line editing without history
- **err-fallback** - `XELP_ERR_FALLBACK` set to 1
- **help-maxstr** - `XELP_HELP_MAXSTR` set to 64
- **help-tab** - `XELP_HELP_PAD` set to 0: help separates name and description with a tab
- **hist-depth3** - a history depth that is not a power of two
- **lf-only** - LF is the only Enter byte
- **no-help-cmd** - built-in `help` command turned off
- **no-key** - KEY compiled out
- **no-kill** - Ctrl+U clearing turned off (`XELPKEY_KILL` undefined)
- **no-numout** - number output compiled out
- **no-thr** - THR compiled out
- **num-int** - `XELPNUM` set to `int`

To add a profile, create a new directory with an `xelp_ovr.h`. `make
tests-profiles` picks it up.

Builds without CLI (KEY only, THR only, KEY and THR) cannot run the unit
suite, which is mostly CLI tests. `tests/xelp_terminal_profiles.c` covers
them, and every other mode combination, in `make tests-terminal-profiles`.

Tests that need a mode use the suite's `T_SET_KEY`, `T_SET_DEF_KEY` and
`T_SET_THR` setters (no-ops when the mode is compiled out) and `#ifdef`
the assertions that need it. In the cr-only profile a small shim sends CR
wherever a fixture types LF for Enter, so the whole suite runs there too;
tests that check which byte is Enter call `(XelpParseKey)` to bypass it.

### Terminal contract tests

Each rule in [the terminal contract](terminal.md) has an ID such as
`TIO-07`. A test that checks a rule starts its assertion message with the
ID (`"TIO-07: Home and Delete"`) and compares output byte for byte through
the output callback. `REQUIRED` in `tools/check_terminal_rules.py` lists
the builds each rule must pass in. `make io-contract` runs the C, profile
and C++ suites first (also under `make -j`), then reads their logs and
fails when a rule has no passing assertion in one of its builds, when any
rule assertion failed (`FAIL`, or `PASSWARN` should warnings ever be allowed),
when a log is older than the sources it was built from, or when the
contract and `REQUIRED` disagree. A comment naming a rule does not count.

Each run writes its own log: the default build `xelp-test-log.yaml` at the
root (the visual report reads it there), the unsigned-char build
`build/unsigned-char/`, each profile `build/profiles/<name>/`, and each C++
compiler and standard `build/cpp/<compiler>-<std>-test-log.yaml`, where a
rule must pass in all four. The compile-time defines `XELP_TEST_LOG` and
`XELP_CPP_TEST_LOG` set a build's log path; the checker follows `BUILD_DIR`.

What the matrix covers: every mode combination builds and runs either the
unit suite (builds with CLI) or `tests/xelp_terminal_profiles.c` (builds
without it), and `REQUIRED` picks, per rule, the builds that must show a
passing assertion for it. The editor rules run in the three editor builds
(default, append-only, CLI only); mode rules in the KEY and THR terminal
profiles. When you add a rule, add its tests and its `REQUIRED` entry in
the same change.

### Size report

`make size-report` cross-compiles `xelp.c` for every architecture in
`tools/compactbuilds-docker.sh` (Docker) in three configurations: KEY only,
CLI (KEY, CLI, line editing, help) and FULL (every feature). For each it
records:

- **Code** - `.text` bytes of `xelp.o` at `-Os`, read-only tables included
- **RAM** - `sizeof(XELP)`, the bytes of one console instance, found by a
  compile-time probe so it works with every compiler
- **Static RAM** - `.data` + `.bss` of `xelp.o`: 0 on every target whose
  toolchain reports it (18 of 22). xelp's source has no mutable globals; on
  compilers that place parameters and locals in static memory (SDCC's small
  8051 model) the measurement and the source-level property differ, see
  [Porting: 8051](porting.md)

`tools/size_tables.py` writes `build/sizes.json` and `build/sizes.md`,
compares FULL with the newest earlier release in `dev/sizes/`, and lists
the 32-bit targets above a 5 KB reference line (`--reference`), as
information. The report records the version of the source it measured
(`XELP_SRC_DIR` can point the cross-build at another tree). `make
size-report` only writes `build/`; `tools/update_sizes.sh` patches the
published tables in README.md and `pages/index.html` and records this
release's `dev/sizes/xelp-X.Y.Z-sizes.json`, and refuses a report measured
from another version or with missing figures (`--dry-run` writes nothing).
The release script runs it and commits that snapshot. Stack use and
application buffers are not measured.

### Compile tests

Each file in `tests/compile/` states on its first line whether it must
compile (`expect: ok`) or fail (`expect: error`). The failing cases include
a 0.3.x-style callback passed to each `XELP_SET_FN_*` setter and a setter
given `0`. They must fail as hard errors in a build with no `-Werror`, so
every user gets the error, not a warning.

### Hardware checks

`make hw-esp32s3` flashes `examples/cpp/esp32-arduino-ble` to an attached
ESP32-S3 and checks its USB serial and BLE consoles from the host: editing
bytes, Enter, overflow recovery, interleaved consoles, reconnects and the
fresh console for a new BLE peer. It needs the board, `arduino-cli` and
Bluetooth; bleak is installed into `build/hw-venv`. See
[tests/hardware/esp32s3/README.md](../tests/hardware/esp32s3/README.md).
It is not part of `make check`.

## What is JumpBug?

JumpBug is a minimal unit-test framework designed for embedded C projects.
It compiles under C89 (strict, `-pedantic`) and later, uses no dynamic memory, and needs only a
single function-pointer for character output -- making it portable to bare-metal
targets, RTOSes, and POSIX hosts alike.

Key properties:

- **No dependencies** beyond a `putchar`-style callback.
- **Callback-based I/O** -- console and optional YAML log output are driven
  through user-supplied `int (*f)(char)` function pointers.
- **Multi-instance stats** -- a `JB_UnitTestData` struct tracks pass/fail/warn
  counts for both individual test cases and test units.
- **Optional YAML logging** -- when `JUMPBUG_LOGGING_SUPPORT` is defined (the
  default), test results are also emitted as machine-readable YAML.

## Result Codes

Every check, test function and unit returns one of these.

| Constant | Value | Meaning |
|----------|-------|---------|
| `JB_PASS` | 0 | Passed |
| `JB_PASSWARN` | any positive value | Passed with a warning |
| `JB_FAIL` | any negative value | Failed |

`JB_NOTFAIL(x)` is 1 when `x >= 0`. `JB_FAILED(x)` is 1 when `x` counts as
a failure under the current settings.

**Warnings as errors.** `JumpBug_SetWarnAsError(1)` makes every warning a
failure: the case counts as failed, its unit fails, and the build fails.
The xelp C and C++ suites turn it on, because the C suite reports a failed
check as 1 (see [Assertions](#assertions)). Warnings are always printed,
with file and line, whether or not they are errors.

## Initialization

```c
#include "jumpbug_unit_test_fw.h"

int putcharc(char x) { return putchar(x); }

JumpBug_InitGlobal("ModuleName", putcharc, flogout);
JumpBug_SetWarnAsError(1);
```

`JumpBug_InitGlobal` takes a module name, a console output function, and an
optional YAML log output function (may be `NULL`).

## Running Test Units

A *unit* groups related test cases for a single function or module.
Register each unit with `JumpBug_RunUnit`:

```c
JumpBug_RunUnit(test_MyFunction, "MyFunction");
```

`JumpBug_RunUnit` resets the unit's counters, runs the test function
(`int f(void)`), and updates the totals. A unit fails if it returns a
failing result or if any of its cases failed. With warnings as errors, a
unit that warned or ran no cases also fails.

## Assertions

### Positive checks (use these for new tests)

```c
JB_EXPECT(ok, "message")
```

Passes when `ok` is true and fails (`JB_FAIL`) when it is false. It returns
that result, logged with the file and line. In `tests/xelp_unit_tests.c`,
`T_EXPECT(ok, msg)` wraps it and returns `XELP_E_ERR` from the test on
failure:

```c
T_EXPECT(XELP_R0(cli) == XELP_S_OK, "TIO-12: Enter runs the line");
```

### `JB_ASSERT(result, msg)`

Logs `result` as given (0 pass, positive warning, negative fail) and
returns it unchanged.

Most of the existing xelp C suite uses an inverted form: the expression is
the *failure* condition, so a failed check logs 1, a warning, which the
suite's warnings-as-errors setting makes a failure:

```c
if (JB_ASSERT(actual != expected, "description"))
    return XELP_E_ERR;
```

Both forms are correct. Prefer `T_EXPECT` / `JB_EXPECT` in new code, which
reads the way the check is meant.

### Convenience macros

#### `JB_ASSERT_RET(result, msg, retval)`

Assert, and return `retval` when the result counts as a failure (negative,
or positive with warnings as errors):

```c
JB_ASSERT_RET(r != XELP_S_OK, "init failed", XELP_E_ERR);
```

#### `JB_ASSERT_EQ(actual, expected, msg)`

Equality check for `int` values (positive sense: equal passes). On failure
the framework prints both values:

```c
JB_ASSERT_EQ(result, 42, "should return 42");
```

```
FAIL tests/xelp_unit_tests.c:812: case 5: should return 42
  expected: 42, actual: 7
```

#### `JB_ASSERT_EQ_RET(actual, expected, msg, retval)`

Combines `JB_ASSERT_EQ` with return-on-fail:

```c
JB_ASSERT_EQ_RET(count, 3, "expected 3 items", XELP_E_ERR);
```

### Aliases

`JB_ASSERTX` and `LOGTEST` are aliases for `JB_ASSERT`.

## Printing Results and Build Status

After all units have run:

```c
JumpBug_PrintResults();        /* print summary to console */
int ok = JumpBug_BuildPass();  /* JB_PASS if all tests passed */
return ok;                     /* exit code 0 = CI pass */
```

`JumpBug_BuildPass` passes only when at least one case ran and every case
and unit passed. Each failure or warning is printed as it happens:

```
FAIL tests/xelp_unit_tests.c:6773: case 4: TIO-07: insert redraws the tail with no byte past the end
Failed Unit Test: TIO editing keys
```

## YAML Logging

When `JUMPBUG_LOGGING_SUPPORT` is defined (default), JumpBug emits
structured YAML to the log output function. The xelp test suite writes
this to `xelp-test-log.yaml` and the companion `jumpbug-report.html`
page renders it in a browser.

Each case records `testName`, `testFileLocation`, `testLineNo`,
`resultCode` (the value logged) and one `result`: `PASS`, `PASSWARN` or
`FAIL` (a warning that counts as an error is `FAIL`). Messages are escaped
(quotes, backslashes, newlines and control bytes), so the file is valid
YAML that any parser reads.

## Adding a New Test

1. Write a test function in `tests/xelp_unit_tests.c`:

```c
static XELPRESULT test_MyFeature(void) {
    /* setup */
    XELP x;
    XelpInit(&x, "MyFeature");

    /* test cases */
    JB_ASSERT_EQ_RET(XelpStrLen("hi"), 2, "strlen hi", XELP_E_ERR);

    return XELP_S_OK;
}
```

2. Register it in `run_tests()`:

```c
JumpBug_RunUnit(test_MyFeature, "MyFeature");
```

3. Build and run:

```
make clean && make tests
```

## Char signedness

Plain `char` signedness is implementation-defined. x86 and Apple ARM64
default to signed; most ARM Linux and embedded MCU toolchains default to
unsigned. The whole CI matrix runs on the signed-by-default hosts, so a
signedness bug can pass every job and still break on real hardware.
That is what happened in
[issue #18](https://github.com/deftio/xelp/issues/18), where the history
browse sentinel `-1` stored as `255` and never compared equal.

The suite is therefore built and run a second time with `-funsigned-char`:

```
make tests-unsigned-char
```

It is part of `make validate`, so it runs on every CI job.
When adding state variables that hold negative values or sentinels, prefer
`int` over `char`, and confirm both builds pass.

## API Quick Reference

| Function / Macro | Description |
|------------------|-------------|
| `JumpBug_InitGlobal(name, fout, flog)` | Initialize global test state |
| `JumpBug_InitStats(data, name, fout, flog)` | Initialize a `JB_UnitTestData` struct |
| `JumpBug_RunUnit(fn, name)` | Run a test unit function |
| `JumpBug_SetWarnAsError(on)` | Count warnings (positive results) as failures |
| `JB_EXPECT(ok, msg)` | Positive check: passes when `ok` is true |
| `JB_ASSERT(result, msg)` | Log a result code (0 pass, positive warning, negative fail) |
| `JB_FAILED(result)` | Is this result a failure under the current settings? |
| `JB_ASSERT_RET(result, msg, retval)` | Assert + return on fail |
| `JB_ASSERT_EQ(actual, expected, msg)` | Equality assertion with value printing |
| `JB_ASSERT_EQ_RET(actual, expected, msg, retval)` | Equality + return on fail |
| `JumpBug_PrintResults()` | Print summary to console |
| `JumpBug_BuildPass()` | Return `JB_PASS` if at least one case ran and all passed |
