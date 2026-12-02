# Release Process

How to ship a release of xelp. `tools/make_release.sh` runs a series of
local gates, then the outward steps, and asks for an explicit `y` before
anything visible to others (push, PR, merge, tag, rerun, publish). Enter,
EOF or anything other than `y` aborts.

Every step checks the current state first, so **re-running the same command
after any failure picks up where it stopped**. The script never skips a
gate, never deletes or moves a tag, and never adds a co-author or
"Generated with" line to a commit.

## Prerequisites

All required; a missing tool stops the script with the install command.

- `gcc`, `make`, `python3`, `curl`
- `gh` CLI, logged in as `deftio` (`gh auth status`)
- git identity `deftio` for this repository (`git config --local user.name`)
- Docker, running (cross-build and `make sdk-examples`)
- Everything `make check` needs: `arduino-cli` and `arduino-lint`
  (`make arduino`), `codeql` (`make codeql`)
- clang with libFuzzer (`make fuzz-release`; override with `FUZZ_CC=...`)
- `--release-local` only: `pio` (`pip install platformio`, `pio account login`)
  and `compote` (`pip install idf-component-manager`)

## Quick version

```bash
# Full guided release (resumes from recorded state)
bash tools/make_release.sh

# Local gates only: make check + Docker cross-build (no git, no network)
bash tools/make_release.sh --validate

# Create the GitHub Release and publish PlatformIO / ESP-IDF from this
# machine instead of release.yml
bash tools/make_release.sh --release-local
```

## Before you start

1. Bump `XELP_VERSION` in `src/xelp.h` (single source of truth).
2. In `CHANGELOG.md`, move the `[Unreleased]` items under
   `## [X.Y.Z] - unreleased` and finish the notes for that version.
3. Add `<h2>vX.Y.Z (unreleased)</h2>` with the release summary to `pages/releases.html`.
4. Check the GitHub settings CI depends on: `make gh-settings`.
5. Commit those changes on your working branch.

The script syncs `library.json`, `library.properties`, `idf_component.yml`,
the badges and the size tables. It proposes today's UTC date for the two
release headings and sets it when you approve the preparation commit. If a
heading already has a date, the script preserves it and fills in the other
heading. Two existing dates must agree. Resolve any merge conflict in either
release file before resuming.

## What the script does

| Stage | What happens | Confirmation |
|-------|--------------|--------------|
| Extract version | `extract_version.c` reads `XELP_VERSION` via the preprocessor | No |
| Preflight | gh account, `git user.name` and origin owner are all `deftio`. Check GitHub settings, `.claude/`, tag state and published versions. For a new candidate, check for committed version headings and nonempty changelog notes before the local gates. | No |
| Sync + badges | Manifests and README/pages badges set to X.Y.Z | No |
| Local gates | `make check` (gh-settings, validate, arduino, sdk-examples, m0-check, codeql), then `bash tools/crossbuild.sh` and `update_sizes.sh`. No skip path. | No |
| Pipeline commit | Sets the same release date in the changelog and release page, and commits the generated changes. Stops if a hook adds a co-author or "Generated with" line. | Yes |
| Push, PR | Pushes the branch, opens "Release X.Y.Z" | Yes |
| PR CI | Polls `gh pr checks`. Required: a failure or timeout stops the script. | No |
| Squash-merge | `gh pr merge --squash` with an explicit subject and body, so no branch-commit trailers are collected | Yes |
| Pin | Records the PR's merge commit as the **pinned release commit** | No |
| Candidate checkout | `git worktree` of exactly the pinned SHA in `build/release/wt-X.Y.Z`. Checks `xelp.h`, manifests, matching dated release headings, nonempty changelog notes, ancestry on `origin/master`, and commit attribution. The tag workflow uses the same date and notes check. | No |
| Commit CI | Check runs on the pinned SHA must all pass. Timeout fails. | No |
| Candidate gates | In the clean checkout: `make check`, cross-build, `make fuzz-release` (30 min per harness). Recorded in `candidate-X.Y.Z.txt`. A shorter `FUZZ_RELEASE_TIME` runs the gates for development but is never credited: `verified_sha` is recorded only with the full 1800 s. Runs even when the tag is already on origin, unless this SHA is already recorded. | No |
| Hardware | You answer whether the hardware checks ran on the pinned SHA. If not, you can waive them explicitly; either answer is written to `candidate-X.Y.Z.txt` (`hardware: done` or `hardware: WAIVED`). | Yes |
| Tag | `vX.Y.Z` on the pinned SHA, pushed. **Point of no return:** Arduino Library Manager reads tags directly. | Yes |
| GitHub Release | Waits for `release.yml`. On failure prints the failed log and offers `gh run rerun --failed`. | Yes, for rerun |
| Registries | PlatformIO, ESP-IDF and Arduino Library Manager, each checked separately | Yes, for rerun/publish |
| Done | Runs `check_published_versions.sh` and reports every registry | No |

If you start on `master` with no release PR, both headings must already be
dated. The PR stages are skipped and the script pins `origin/master` after you
confirm.

## Resume state

| What | Where |
|------|-------|
| State (`pr`, `gated_head`, `pinned_sha`, `verified_sha`, `hardware_sha`) | `.git/xelp-release/state-X.Y.Z` |
| Candidate record (SHA, toolchains, gate times) and `sizes-X.Y.Z.csv` | `.git/xelp-release/` |
| Run logs | `.git/xelp-release/logs/` |
| Release notes, candidate checkout | `build/release/` |
| Fuzz logs, discoveries, crash artifacts | `build/fuzz/` in the candidate checkout |

State and logs live under `.git/` so `make clean` (which the gates run)
cannot lose the pinned commit or the log of the current run.
`RELEASE_STATE_DIR` overrides the location.

## Published-version checks

Channels: tags on origin, GitHub Releases, PlatformIO, ESP-IDF registry,
Arduino Library Manager index. Each query has three outcomes, and a failed
query is never read as "absent":

| Result | New release | Resume |
|--------|-------------|--------|
| Older versions only (or not registered: HTTP 404 from PIO/IDF) | Continue | Continue |
| X.Y.Z already published | Stop: bump the version | Continue only if tag `vX.Y.Z` resolves to the pinned commit |
| Newer version published | Stop | Stop |
| Query failed after retries | Stop: state unknown, re-run later | Stop: state unknown, re-run later |

## Tag states

Checked locally and with `git ls-remote --tags origin`:

| State | Action |
|-------|--------|
| No tag | Create annotated `vX.Y.Z` on the pinned SHA and push (after `y`) |
| Tag on pinned SHA, local only | Push it (after `y`) |
| Tag on pinned SHA, on origin | Continue |
| Tag on any other commit, or a tag with no pinned commit recorded | Stop and report both SHAs. Nothing is moved or deleted. |
| `ls-remote` failed | Stop: state unknown |

If the state file was lost but the existing tag is the intended candidate,
record it and re-run: `echo pinned_sha=<sha> >> .git/xelp-release/state-X.Y.Z`.

## Registries

After the GitHub Release exists, each registry is in one of three states:

| State | PlatformIO / ESP-IDF | Arduino Library Manager |
|-------|----------------------|-------------------------|
| Published at X.Y.Z (tag on the pinned SHA) | Skipped | Done |
| Not published | Default: wait for the `pio-publish` / `idf-publish` job in `release.yml`; if it failed, print its log and offer `gh run rerun <run> --failed`; if it succeeded but the version never appears, offer `gh run rerun <run> --job <id>`. `--release-local`: publish from the pinned checkout (`pio pkg publish`, `compote component pack/upload --namespace deftio`). | **pending**: the index is rebuilt about hourly. Not a failure. |
| Query failed / timed out | Unknown: retried, never counted as published, never published blind | Unknown: reported, not a failure |

The run finishes successfully only when the GitHub Release, PlatformIO and
ESP-IDF all show X.Y.Z. Otherwise it stops with the per-registry report and
a re-run resumes.

## What each re-run does

| Where it stopped | What a re-run does |
|------------------|--------------------|
| Preflight (identity, GitHub settings, changelog and release page, `.claude/`, version) | Repeats preflight from scratch after you fix the cause |
| Local gates failed | Syncs manifests again (idempotent) and reruns the gates. Pipeline files left dirty are expected. |
| Gates passed, later step failed before merge | Skips the gates if `HEAD` is still the recorded `gated_head` and the tree is clean; otherwise reruns them |
| Push or PR creation | Pushes only commits origin lacks; reuses the open PR |
| PR CI failed or timed out | Failure: fix, push, re-run. Timeout: resumes polling. |
| Merge pending (auto-merge) | Resumes waiting; once merged, pins the merge commit |
| PR merged, script stopped | Reads `pr` from state, sees MERGED and pins its merge commit without touching the branch |
| Pinned, candidate gates failed | Gates rerun on the same pinned SHA. A failure there means a new candidate: fix, bump if needed, and release again. |
| Candidate gates passed | `verified_sha` = pinned: gates are not repeated |
| Tag created locally, push failed | Pushes the existing local tag (it is on the pinned SHA) |
| Tag on origin | Skips candidate gates and tagging (already past the point of no return); continues with the release |
| `release.yml` failed | Prints the failed log and offers `gh run rerun --failed` on that run. The tag is never deleted or re-pushed. |
| GitHub Release timed out | Resumes polling |
| One registry published, another not | Skips the published one; waits for, reruns or (with `--release-local`) publishes the other |
| Registry query failed | Retries; reports "unknown" until a query succeeds |
| Arduino pending | Nothing to do; it appears after the next index run |

## Release fuzz campaign

`make fuzz-release` runs `fuzz-parse`, `fuzz-parsekey` and `fuzz-buf2argv`
for `FUZZ_RELEASE_TIME` seconds each (default 1800) with libFuzzer, ASan and
UBSan, built with `-fno-sanitize-recover=all`. It fails on any crash,
timeout, leak or sanitizer report. Logs go to
`build/fuzz/release-<harness>.log`; discoveries and crash artifacts stay
under `build/fuzz/`, so the tracked seed corpora are never modified.

## Testing the script

`make tests-release` (part of `make validate`) runs
`tests/release/run_release_tests.sh`. It sources the script with
`MAKE_RELEASE_SOURCED=1` and drives the same state functions against stub
`gh`, `curl`, `make`, `docker`, `pio` and `compote`, and a throwaway git
repo whose origin is a local bare repository (`GIT_ALLOW_PROTOCOL=file`). It
runs offline under `/bin/bash` 3.2 in a few seconds and never touches this
repository's refs. Cases include a re-run after a local-only tag, after a
remote tag, after one registry has published, with a tag on the wrong
commit, and with a registry query failing.

## Version format

`XELP_VERSION` is a 32-bit hex constant `0x00MMmmpp`. The script requires
three-component `X.Y.Z` and tags `vX.Y.Z`.

See `release_management.md` for the versioning and branching model.

## Arduino Library Manager

xelp is registered in https://github.com/arduino/library-registry. New
versions are picked up from GitHub tags, about hourly, with no manual step.
A moved or re-pushed tag is rejected by the indexer, which is why the script
runs every Arduino-relevant check before the tag and never moves one.
