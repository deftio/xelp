# Release Process

How to ship a release of xelp: bump the version, write the notes, and run
`./tools/release.sh`. The script runs local CI, opens the release PR and
waits for GitHub CI, then asks once. After that it merges, tags and
publishes without stopping. A release takes about 20 minutes, most of it
CI; `--yes` skips the prompt.

Every step checks the current state first, so **re-running the same command
after any failure picks up where it stopped**. The script never tags a tree
that CI did not pass, never deletes or moves a tag, and never adds a
co-author or "Generated with" line to a commit.

## Prerequisites

All required; a missing tool stops the script with the install command.

- **Tools** - `gcc`, `make`, `python3`, `curl`, `jq`.
- **gh** - the `gh` CLI with `deftio` as the active account
  (`gh auth switch -u deftio`; check with `gh auth status`).
- **git identity** - `deftio` for this repository (`git config --local user.name`).
- **Docker, running** - for the cross-build that produces the size tables.
- **`--release-local` only** - `pio` (`pip install platformio`, `pio account login`)
  and `compote` (`pip install idf-component-manager`).

## Quick version

```bash
# Release (resumes from recorded state); one prompt, after CI passes
./tools/release.sh                # same as: make release

# The same with no prompt (hardware checks recorded as waived)
./tools/release.sh --yes

# Local CI only: cross-build, make validate, make m0-check (no git, no network)
./tools/release.sh --validate

# Create the GitHub Release and publish PlatformIO / ESP-IDF from this
# machine instead of release.yml
./tools/release.sh --release-local
```

## Before you start

These are the only manual steps, and they are the release content itself.

1. Bump `XELP_VERSION` in `src/xelp.h` (single source of truth).
2. In `CHANGELOG.md`, add `## [X.Y.Z] - unreleased` with the notes for that version.
3. Add `<h2>vX.Y.Z (unreleased)</h2>` with the release summary to `pages/releases.html`.
4. Commit those changes on a release branch (not `master`).

The script syncs `library.json`, `library.properties`, `idf_component.yml`,
the badges and the size tables, and dates both release headings with today's
UTC date. If a heading already has a date, the script keeps it; two existing
dates must agree.

## What the script does

The script runs these steps in order. It stops only at step 7, where it
asks for the approval. Nothing is merged, tagged or published before it.

| Step | What happens |
|------|--------------|
| 1. Extract version | `extract_version.c` reads `XELP_VERSION` via the preprocessor. |
| 2. Preflight | The gh account, `git user.name` and origin owner are all `deftio`. GitHub settings (`tools/gh-settings-check.sh`), no `.claude/` files, tag state and published versions are checked. The `release.yml` run lookup is tried against the latest published release: if it cannot find that run, the release would be unwatchable, so it stops here, before any push. |
| 3. Sync | Manifests, badges, and the size tables from the Docker cross-build (`tools/crossbuild.sh`, `tools/update_sizes.sh`), which compiles every target. |
| 4. Local CI | `make validate` (strict build, lint, every test, 100% line coverage) and `make m0-check` (Cortex-M0 links). A failure stops before anything is pushed. |
| 5. Commit, PR | Dates the release headings, commits the generated files, pushes the branch and opens "Release X.Y.Z". Stops if a hook adds a co-author or "Generated with" line. |
| 6. GitHub CI | Waits for the required checks (`tools/release-required-checks.txt`: `ci-ok` and the three CodeQL analyses). Any failed check stops the release. Records the PR head commit that passed. |
| 7. Approval | The one prompt: `d` (hardware checks done) or `w` (waived) approves; anything else aborts. The answer is recorded in the state file. `--yes` approves and records a waiver. |
| 8. Merge | `gh pr merge --squash` with an explicit subject and body, so no branch-commit trailers are collected. |
| 9. Pin | Records the merge commit as the **pinned release commit**. |
| 10. Verify | In a clean checkout of the pinned commit, `tools/release_verify.sh` checks that `xelp.h`, the manifests and the dated notes agree, and the commit carries no attribution. The pinned commit's tree must be the tree of the PR head that passed CI. Branch protection requires an up-to-date branch, so it always is; if not, the script waits for CI on the pinned commit itself. |
| 11. Tag | `vX.Y.Z` on the pinned commit, pushed. **Point of no return:** the Arduino Library Manager reads tags directly. |
| 12. Release run | Waits for the `release.yml` run on that tag and commit to succeed. A failed run stops the script at once with the failed jobs and their log. |
| 13. Registries | Waits for PlatformIO and ESP-IDF to list X.Y.Z (the index can lag the upload by a few minutes). Arduino may show as pending; it is indexed about hourly. |
| 14. Done | Runs `check_published_versions.sh` and reports every channel. |

If you start on `master` with no release PR, both headings must already be
dated; the PR steps are skipped and the script pins `origin/master`, then
waits for CI on it.

## What CI runs

Every job in `ci.yml` runs in parallel on every PR. `ci-ok` passes only when
every other job passed, and it is the one CI check branch protection requires.

* **build-and-test** - `make validate` on Ubuntu GCC and macOS Clang: lint
  (cppcheck, shellcheck, actionlint), unit tests, unsigned char, profiles,
  sanitizers, compile tests, the C++ wrapper, symcheck, examples, the
  release-script tests and the 100% line-coverage gate.
* **arduino** - one job per core in `tools/arduino-matrix.txt`, and
  arduino-lint in strict mode.
* **fuzz** - each parser harness for one minute, seeded from
  `tests/fuzz/corpus_*`.
* **m0-check** - Cortex-M0 symbol check and `-nostdlib` links.
* **package** - packs the library with the pinned PlatformIO and ESP-IDF
  tools, and runs `tools/release_verify.sh` when the tree is a release.
* **sdk-examples** - the ESP-IDF, Pico SDK and bare-metal C++ examples, only
  when `src/`, `examples/cpp/` or their build files change.

`release.yml` runs no tests. It checks the tag with `release_verify.sh --tag`
(tag, version, manifests and notes agree, and the commit is on master), then
creates the GitHub Release and uploads to PlatformIO and ESP-IDF. The tool
setup lives in `.github/actions/`, so CI and the release use the same tools.

## Resume state

The script records its progress here.

| What | Where |
|------|-------|
| State (`pr`, `ci_head`, `pinned_sha`, `hardware`, `failed_run`, `rerun_run`) | `.git/xelp-release/state-X.Y.Z` |
| Run logs | `.git/xelp-release/logs/` |
| Release notes, the checkout of the pinned commit | `build/release/` |

State and logs live under `.git/` so `make clean` cannot lose them.
`RELEASE_STATE_DIR` overrides the location.

## What each re-run does

Re-run the same command after fixing the cause.

| Where it stopped | What a re-run does |
|------------------|--------------------|
| Preflight | Repeats it from scratch. |
| Local CI failed | Fix, commit, re-run: syncs again (idempotent) and reruns local CI. |
| Approval declined | Re-run when ready; it waits for CI again and asks again. |
| Push or PR creation | Pushes only commits origin lacks; reuses the open PR. |
| PR CI failed | Fix, push, re-run. A timeout resumes polling. |
| PR merged, script stopped | Reads `pr` from state, sees it merged and pins its merge commit. |
| Tag created locally, push failed | Pushes the existing local tag (it is on the pinned commit). |
| Tag on origin | No approval needed; continues with the release run. |
| `release.yml` failed | First re-run: re-runs the failed jobs of that run once (for a registry outage, or a token fixed in the repository secrets). A second failure needs a fix in the repository and a new patch version. The tag is never deleted or re-pushed. |
| Registries not listed yet | Resumes waiting. |

## Published-version checks

Channels: tags on origin, GitHub Releases, PlatformIO, the ESP-IDF registry
and the Arduino Library Manager index. A failed query is never read as
"absent".

| Result | New release | Resume |
|--------|-------------|--------|
| Older versions only (or not registered: HTTP 404 from PIO/IDF) | Continue | Continue |
| X.Y.Z already published | Stop: bump the version | Continue only if tag `vX.Y.Z` is on the pinned commit |
| Newer version published | Stop | Stop |
| Query failed after retries | Stop: state unknown, re-run later | Stop: state unknown, re-run later |

## Tag states

Checked locally and with `git ls-remote --tags origin`.

| State | Action |
|-------|--------|
| No tag | Create annotated `vX.Y.Z` on the pinned commit and push |
| Tag on the pinned commit, local only | Push it |
| Tag on the pinned commit, on origin | Continue |
| Tag on any other commit, or a tag with no pinned commit recorded | Stop and report both SHAs. Nothing is moved or deleted. |
| `ls-remote` failed | Stop: state unknown |

If the state file was lost but the existing tag is the intended release,
record it and re-run: `echo pinned_sha=<sha> >> .git/xelp-release/state-X.Y.Z`.

## Long fuzz campaign

CI fuzzes each harness for a minute on every PR. After a parser change, run
the long campaign by hand: `make fuzz-release` runs `fuzz-parse`,
`fuzz-parsekey` and `fuzz-buf2argv` for `FUZZ_RELEASE_TIME` seconds each
(default 1800) with libFuzzer, ASan and UBSan and `-fno-sanitize-recover=all`.
It fails on any crash, timeout, leak or sanitizer report. Logs go to
`build/fuzz/release-<harness>.log`; the tracked seed corpora are never
modified.

## Testing the script

`make tests-release` (part of `make validate`, so it runs in CI) runs
`tests/release/run_release_tests.sh`. It sources the script and drives it
against stub `gh`, `curl`, `make`, `docker`, `pio` and `compote`, and a
throwaway git repository whose origin is a local bare repository. It runs
offline under `/bin/bash` 3.2 in a few seconds and never touches this
repository's refs.

* **Real data** - the `gh` stub serves JSON captured from deftio/xelp
  (`tests/release/fixtures/`), and applies the script's own `--jq`, so the
  script's queries are tested against what GitHub actually returns.
* **A whole release** - one case runs the script from preflight to published
  against a simulated GitHub: the PR, a real squash merge on the sandbox
  origin, the tag, the release run and the registries.
* **Recovery** - re-runs after a local-only tag, a remote tag, a failed
  release run and a registry that has not listed the version yet, a tag on
  the wrong commit, and failing queries.

## Version format

`XELP_VERSION` is a 32-bit hex constant `0x00MMmmpp`. The script requires
three-component `X.Y.Z` and tags `vX.Y.Z`.

See `release_management.md` for the versioning and branching model.

## Arduino Library Manager

xelp is registered in https://github.com/arduino/library-registry. New
versions are picked up from GitHub tags, about hourly, with no manual step.
A moved or re-pushed tag is rejected by the indexer, which is why CI runs
every Arduino check on the PR and the script never moves a tag.
