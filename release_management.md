# Release Management

Reference for building, testing, and releasing xelp.

## Version Source of Truth

The `XELP_VERSION` macro in `src/xelp.h` is the single source of truth:

```c
#define XELP_VERSION      (0x00000302UL) /* 32-bit: 0x00MMmmpp */
#define XELP_VER_MAJOR(v) (((v) >> 16) & 0xFF)
#define XELP_VER_MINOR(v) (((v) >>  8) & 0xFF)
#define XELP_VER_PATCH(v) ( (v)        & 0xFF)
```

The 32-bit hex format encodes `0x00MMmmpp` (major.minor.patch), one byte
each. Example: `0x00010000` = version 1.0.0, `0x00000302` = version 0.3.2.
Accessor macros resolve to constants at compile time on all targets.

The build tool `tools/extract_version.c` reads the version via the C
preprocessor and writes `build/xelp_version.yaml`.  All scripts and CI
workflows use this tool instead of parsing `xelp.h` with regex.

```bash
make version   # compile + run, writes build/xelp_version.yaml
```

## Quick Reference

### Local development (fast, no Docker)

| Command | Purpose |
| --- | --- |
| `make validate` | Lint (cppcheck, ShellCheck, actionlint), C and C++ tests, profiles, sanitizers, compile tests, symcheck, examples, release-script tests -- the everyday check |
| `make check` | `gh-settings` + `validate` + `arduino` + `sdk-examples` + `m0-check` + `codeql` -- run before pushing |
| `make gh-settings` | GitHub settings CI depends on: CodeQL default setup off, branch protection requires the CI jobs (read-only, uses gh) |
| `make tests` | Unit tests + gcov only |
| `make tests-unsigned-char` | Unit tests built with `-funsigned-char` (also run by `validate`) |
| `make tests-profiles` | Unit tests rebuilt in each `tests/profiles/` feature profile (also run by `validate`) |
| `make tests-sanitize` | C and C++ unit suites (and every profile) under ASan + UBSan (also run by `validate`) |
| `make tests-release` | Release-script tests against real-shaped GitHub responses (also run by `validate`) |
| `make tests-compile` | Must-compile and must-fail-to-compile files in `tests/compile/` (also run by `validate`) |
| `make tests-config` | Every spelling of every feature switch, and programs built with settings that differ from `xelp.c` under ASan/UBSan (also run by `validate`) |
| `make tests-cpp` | C++ wrapper tests: g++ and clang++, C++11/17, freestanding (also run by `validate`) |
| `make symcheck` | No undefined symbols in a standalone `xelp.o` (also run by `validate`) |
| `make cpp-examples` | `examples/cpp` checks: identical commands, transcript, coverage (also run by `validate`) |
| `make arduino` | Arduino examples on the pinned board matrix + arduino-lint |
| `make sdk-examples` | ESP-IDF, Pico SDK and bare-metal C++ examples in pinned Docker images |
| `make m0-check` | Cortex-M0: symcheck `--m0` and `-nostdlib` C and C++ links (Docker) |
| `make codeql` | CodeQL with the same configuration as CI (C/C++, Actions, Python) |
| `make examples` | Build all examples (no interactive launch) |
| `make example` | Build + run posix ncurses example (interactive) |
| `make coverage` | Tests + coverage summary |
| `make funcsizes` | Per-function compiled sizes (x86-32, ARM32) |
| `make sizes` | Feature profile compiled sizes (ARM + host) |
| `make fuzz` | Fuzz testing with libFuzzer (requires clang) |
| `make version` | Extract version to build/xelp_version.yaml |
| `make clean` | Remove build artifacts (keeps the pinned tool caches) |
| `make clean-cache` | Remove the pinned tool caches (Arduino cores, arduino-lint) |
| `make clean-all` | Clean tests + all examples |

### Pre-release (validate + update size tables, requires Docker)

| Command | Purpose |
| --- | --- |
| `make prerelease` | Validate + Docker cross-compile + update README size tables |

Runs `make validate`, then `tools/crossbuild.sh` (Docker), then
`tools/update_sizes.sh` to patch the compiled-size tables in README.md
and pages/index.html. Does not tag, push, or publish.

### Full release

| Command | Purpose |
| --- | --- |
| `./tools/release.sh` | Full release: local CI, PR, GitHub CI, one approval, then published (`--yes`: no prompt) |
| `./tools/release.sh --validate` | Local CI only: Docker cross-build, `make validate`, `make m0-check` (no git, no push) |
| `bash tools/release.sh --release-local` | Full flow, creates GH release locally (fallback) |
| `bash tools/crossbuild.sh` | Docker cross-compile only (standalone, writes `build/sizes.csv`) |

The release needs Docker for the cross-build that produces the size tables;
it stops if Docker is not running. Day-to-day development uses
`make validate`.

## Development Workflow

```bash
git checkout -b dev-my-feature master
# ... make changes ...
make validate                   # tests + examples, zero warnings
make coverage                   # check coverage didn't drop
make check                      # before pushing: gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql
```

## Release Workflow

1. Bump `XELP_VERSION` in `src/xelp.h`
2. Add `## [X.Y.Z] - unreleased` notes to `CHANGELOG.md` and
   `<h2>vX.Y.Z (unreleased)</h2>` to `pages/releases.html`
3. Commit on a release branch
4. Run the release script:
   ```bash
   ./tools/release.sh
   ```

The script checks identity, settings and published versions; syncs
manifests, badges and size tables (Docker cross-build); runs local CI
(`make validate`, `make m0-check`); commits, pushes and opens the PR; and
waits for GitHub CI. Then it asks once (hardware checks done or waived).
After the approval it squash-merges, checks the merged tree is the one CI
passed, tags, and waits for `release.yml` and the registries. About 20
minutes, most of it CI.

For local validation only (no git, no PR):

```bash
bash tools/release.sh --validate
```

For manual fallback (e.g. GitHub Actions unavailable):

```bash
bash tools/release.sh --release-local
```

See `tools/release.md` for full documentation and troubleshooting.

## Branching Model

| Branch | Purpose | Merges to |
| --- | --- | --- |
| `master` | Stable, release-ready code | -- |
| `dev-*` / `feature-*` | Feature development | `master` via PR |
| `fix-*` | Bug fixes | `master` via PR |

Rules:
- `master` is always buildable with all tests passing
- All changes reach `master` through pull requests
- PRs require passing CI (`ci-ok` and CodeQL) on an up-to-date branch before merge
- Tag releases on `master` after merge

## CI / GitHub Actions

### Build CI (`.github/workflows/ci.yml`)

Runs on every push and PR to `master`. All jobs run in parallel, so CI
takes a few minutes:

- **build-and-test** - `make validate` on Ubuntu GCC and macOS Clang,
  including the coverage gate and `tests-unsigned-char`.
- **arduino** - `make arduino`, one job per core in the pinned matrix;
  the AVR job also runs arduino-lint.
- **fuzz** - `make fuzz-release`, one minute per parser harness.
- **m0-check** - Cortex-M0 symcheck and `-nostdlib` links.
- **package** - PlatformIO and ESP-IDF packs with the release's pinned
  tools, and `tools/release_verify.sh` on a release tree.
- **sdk-examples** - ESP-IDF, Pico SDK and bare metal, only when `src/`,
  `examples/cpp/` or their build files change.
- **ci-ok** - passes only when every job above passed (sdk-examples may be
  skipped). Branch protection requires it, so a conditional job can still
  gate merges.

The tool setup is shared through `.github/actions/host-tools` and
`.github/actions/registry-tools`. Every job runs a make target, and
`make check` runs them locally.

### CodeQL (`.github/workflows/codeql.yml`)

Runs on every push and PR to `master` and weekly, with the same
configuration and CLI version as `make codeql`: C/C++, Actions and
Python (the `tools/` scripts).

This is an advanced setup. GitHub rejects its results, and the Analyze
jobs fail, while CodeQL default setup is enabled on the repository, so
default setup stays off.

### Repository settings CI depends on

Two GitHub settings decide whether CI can pass and whether a merge can
complete. `make gh-settings` (first in `make check`) and the release
script's preflight both read them and fail before anything is pushed:

- **CodeQL default setup** - must be off (Settings > Code security).
- **Branch protection on `master`** - the required status checks must be
  exactly the checks in `tools/release-required-checks.txt` (`ci-ok` and
  the three CodeQL analyses), the same list the release script waits for,
  with "require branches to be up to date" on.

When a CI job is added or removed, add it to `ci-ok`'s `needs` list;
`make tests-release` fails if a ci.yml job is missing there, and checks
the required list against the workflows.

### Release CI (`.github/workflows/release.yml`)

Runs when a version tag (`v*`) is pushed. It publishes and does not
re-test: the tagged commit is on `master`, where CI already passed.

1. `tools/release_verify.sh --tag`: the tag matches `XELP_VERSION`, the
   manifests and dated notes agree, and the commit is on `master`
2. Creates the GitHub Release with the notes from `CHANGELOG.md`
3. Publishes to PlatformIO and the ESP-IDF registry

This means the release flow is:

```bash
bash tools/release.sh               # full release (includes tag + push)
# release.yml publishes; the script waits for the run and the registries
```

Or for full local control (if GitHub Actions is unavailable):

```bash
bash tools/release.sh --release-local   # creates tag + release via gh CLI
```

## Cross-Compilation

```bash
bash tools/crossbuild.sh                    # Docker-based, all targets -> build/sizes.csv
bash tools/crossbuild.sh --build            # force rebuild the Docker image
```

The cross-build is also run automatically as part of `release.sh`.
See `tools/README_TOOLS.md` for details.
