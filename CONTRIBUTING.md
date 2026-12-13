# Contributing to Xelp

Thanks for your interest in contributing. Xelp is a small, focused,
embedded-targeted CLI and script interpreter library. We want to keep it
small, portable, and reliable — so the bar for new features is "does
every embedded C programmer want this?" and the bar for bug fixes is
"are you making something that used to work wrong now work right?"

Everyone taking part follows the [Code of Conduct](CODE_OF_CONDUCT.md).
Report security problems privately, as [SECURITY.md](SECURITY.md) describes,
not in a public issue.

## Quick start

```bash
git clone https://github.com/deftio/xelp.git
cd xelp
make validate      # lint, C and C++ tests, build all examples
make check         # gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql (before pushing)
make clean         # remove build artifacts
```

All tests should pass on a clean checkout. If they don't, stop and
file an issue — we don't accept PRs on top of a broken baseline.

## What we welcome

- **Bug fixes** backed by a failing test case that now passes.
- **New test cases** for edge-case behavior that isn't yet covered.
- **Platform ports** (new compilers, new architectures) — especially
  if you can demonstrate the test suite passing on the new target.
- **Documentation fixes** in README.md, inline in headers, or in
  `docs/`.
- **Size optimizations** for specific embedded targets, gated behind
  `#ifdef` so the generic path stays readable.

## What we're cautious about

- **New public functions**: we try to keep the API surface small.
  Open an issue to discuss before writing the code.
- **Dependencies**: the library intentionally has zero dependencies.
  Anything that requires `<stdio.h>`, `<string.h>`, dynamic allocation,
  or a C++ runtime is a hard no for the core library. `make symcheck`
  fails if `xelp.o` references any external symbol, including ones the
  compiler inserts on its own (`memcpy`, `memset`, division helpers).
  The C++ wrapper (`src/XelpCLI.h`) follows the same rule: no heap, no
  `std::` types, no exceptions, no RTTI, no function-local statics with
  run-time initialization (`make tests-cpp` checks).
- **Portability breaks**: the library is meant to compile on tiny C89
  toolchains (8051, MSP430, AVR, old ARM) as well as modern x64/ARM64
  hosts. Don't use GCC extensions, don't use VLAs, don't assume
  specific int sizes without checking.
- **Style rewrites**: we're not going to accept a PR that moves
  braces around or renames variables for aesthetic reasons.

## Ground rules for pull requests

### 1. Every behavior change needs a test

If you change what a function returns for any input, you must add or
update a test case in `tests/xelp_unit_tests.c` that covers the change.
Changes to the C++ wrapper need a case in `tests/xelp_cpp_tests.cpp`.
A change that only applies in some feature profile may need a profile
directory under `tests/profiles/`.

### 2. No dynamic memory

The core library must never call `malloc`, `free`, `new`, `delete`, or
any other dynamic allocator. All state lives in the `XELP` instance
struct or is statically allocated by the user.

### 3. C89/C90 compatibility

The core `src/` files must compile under C89/C90. This means:
- No `//` comments in `.h` or `.c` files (use `/* */`)
- No mixed declarations and code
- No C99-only features in the core

### 4. Portable type usage

Use `int` for general values (xelp already does this intentionally
for portability across 8-bit to 64-bit targets). The `XELPREG` typedef
in `xelpcfg.h` allows users to override the register type for their
platform, and `XELPNUM` / `XELPUNUM` set the number type used by the
number parsers and formatters.

### 5. No globals

All state must go through the `XELP` instance pointer. Multiple
instances must be able to run independently with separate state.

### 6. Commit message format

```
component: short imperative summary (<= 72 chars)

Longer explanation if needed. Wrap at 72 chars. Explain what
changed and WHY, not just what.

Fixes #123  (if applicable)
```

Examples:
- `parser: fix buffer overflow on max-length command input`
- `tokenizer: handle escaped semicolons in quoted strings`
- `tests: add edge-case coverage for backspace at buffer start`

Avoid: `update stuff`, `fix`, `wip`, `clean up code`.

## Building and testing

```bash
make validate           # the everyday check (see below)
make check              # gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql -- run before pushing
make tests              # unit tests + gcov only
make tests-unsigned-char # unit tests built with -funsigned-char
make tests-profiles     # unit tests rebuilt in each tests/profiles/ feature profile
make tests-sanitize     # C and C++ suites (and every profile) under ASan + UBSan
make m0-check           # Cortex-M0 symcheck plus -nostdlib C and C++ links (Docker)
make tests-compile      # must-compile and must-fail-to-compile files in tests/compile/
make tests-config       # every spelling of every switch; apps built with other settings than xelp.c
make tests-cpp          # C++ wrapper: g++ and clang++, C++11/17, freestanding, Arduino stub
make symcheck           # no undefined symbols in a standalone xelp.o
make cpp-examples       # examples/cpp: identical shared commands, transcript, coverage
make arduino            # Arduino examples on the pinned board matrix + arduino-lint
make sdk-examples       # ESP-IDF, Pico SDK and bare-metal C++ examples (Docker)
make codeql             # CodeQL with the CI configuration (needs the CodeQL CLI)
make examples           # build all examples (no interactive launch)
make coverage           # tests + coverage summary
make funcsizes          # per-function compiled sizes (x86-32, ARM32)
make sizes              # feature profile compiled sizes (ARM + host)
make version            # extract and print library version
make fuzz               # fuzz testing with libFuzzer (requires clang)
make clean-all          # remove all build artifacts including examples
```

`make validate` is the everyday check. It runs lint (cppcheck, plus
ShellCheck on every script, actionlint on the workflows and the README link check), the C unit
tests with `-Werror` and the coverage gate, `tests-unsigned-char`,
`tests-profiles`, `tests-sanitize`, `tests-compile`, `tests-config`, `tests-cpp`,
`symcheck`, the example builds, `cpp-examples` and `tests-release`,
confirming zero warnings everywhere. `CC` from the environment or the
command line is honored (`CC=clang make validate`).

Before pushing, run `make check`. It first runs `gh-settings`, which
reads the GitHub settings CI depends on (CodeQL default setup off,
branch protection requiring the CI jobs) so a settings problem fails
locally instead of in CI. Then it runs `validate`, `arduino`,
`sdk-examples`, `m0-check` and `codeql`, which are the other jobs CI runs.
They need extra
tools (gh, Arduino board cores, Docker, the CodeQL CLI), so they are
kept out of `validate`. See [docs/testing.md](docs/testing.md).

It also runs the suite a second time under `-funsigned-char`
(`make tests-unsigned-char`). Plain `char` signedness is
implementation-defined; x86 and Apple ARM64 default to signed, while most
ARM Linux and embedded MCU toolchains default to unsigned. Without that
second build, no host in the CI matrix exercises the unsigned case -- which
is how issue #18 (broken history recall on ARM) shipped undetected.

Before a release, run:

```bash
make prerelease         # validate + Docker cross-compile + update README size tables
```

This chains `make validate`, `tools/crossbuild.sh` (Docker), and
`tools/update_sizes.sh` to patch the compiled-size tables in README.md
and pages/index.html. Does not tag, push, or publish.

The test suite uses the jumpbug framework. All tests must pass with
**zero compiler warnings** and **100% line coverage** of `xelp.c`
before a PR will be accepted.

The full `xelp.c.gcov` file is written to `build/` for line-by-line
details. Don't let coverage drop when adding new code -- add tests.

## Compile-time configuration

Xelp's feature set is controlled by `#define` flags in `src/xelpcfg.h`.
When adding new optional features:

1. Gate the feature behind a `#define XELP_ENABLE_*` flag.
2. Ensure the library still compiles and tests pass with the feature
   disabled.
3. Document the code size impact in the PR description.

## Branching and pull requests

`master` is the release-ready branch and is **protected**. Only
maintainers can merge to master. All changes go through pull requests.

```
master              (protected -- maintainer merge only)
  └── dev-feature   (your working branch)
```

Workflow:

1. Fork or clone the repo.
2. Create a feature branch from `master`:
   ```bash
   git checkout -b dev-my-feature master
   ```
3. Make your changes. Ensure `make validate` passes with zero warnings
   and coverage doesn't drop.
4. Push your branch and open a PR against `master`.
5. CI will run automatically, in a few minutes (`make validate` on
   Ubuntu GCC and macOS Clang, plus the Arduino, fuzz, M0, package, SDK
   example and CodeQL jobs). All checks must pass.
6. A maintainer will review and merge.

## Release process

Releases are driven by `XELP_VERSION` in `src/xelp.h` -- this is the
single source of truth for the version number. The hex format encodes
`0x00MMmmpp` (major.minor.patch), e.g. `0x00000201` = version 0.2.1.

Only maintainers create releases. The process is:

1. Bump `XELP_VERSION` in `src/xelp.h`
2. Add the notes under `## [X.Y.Z] - unreleased` in `CHANGELOG.md`, and
   `<h2>vX.Y.Z (unreleased)</h2>` in `pages/releases.html`
3. Commit on a release branch
4. Run the release script:
   ```bash
   ./tools/release.sh              # full release
   ./tools/release.sh --validate   # local CI only
   ```
   It syncs manifests, badges and size tables (Docker), runs local CI,
   pushes and opens the PR, waits for GitHub CI, and asks once. After
   that it merges, tags and publishes without stopping.
5. The tag push runs `release.yml`, which checks the tag and publishes
   the GitHub Release, PlatformIO and ESP-IDF packages.

See `release_management.md` for full details.

## CI

Every push and PR to `master` triggers GitHub Actions
(`.github/workflows/ci.yml`):

- **build-and-test**: `make validate` (with the coverage gate) on Ubuntu GCC and macOS Clang
- **arduino**: `make arduino`, one job per core in the pinned matrix
- **fuzz**: each parser harness for one minute
- **m0-check**: Cortex-M0 symcheck and `-nostdlib` links
- **package**: PlatformIO and ESP-IDF packs of the library
- **sdk-examples**: `make sdk-examples` in pinned Docker images, when `src/` or `examples/cpp/` change
- **ci-ok**: the one required CI check; passes only when every job above did
- **CodeQL** (`.github/workflows/codeql.yml`): C/C++, Actions and Python, same configuration as `make codeql`. It is an advanced setup, so GitHub's CodeQL default setup must stay off (`make gh-settings` checks).

Each job runs a make target you can run locally, and `make check` runs
them all.

Tag pushes (`v*`) trigger the release workflow
(`.github/workflows/release.yml`). It checks that the tag, version,
manifests and notes agree and that the commit is on `master`, then
creates the GitHub Release and publishes to PlatformIO and ESP-IDF.

## License

By contributing you agree that your work will be released under the
same BSD 2-Clause license as the rest of the library. Don't include
code that you didn't write unless it is compatibly licensed and
attributed.

## Code of conduct

Be kind. Assume good faith. Keep discussion focused on the code.

## Questions?

Open an issue. We'd rather answer a question up front than merge a
PR that has to be reverted.
