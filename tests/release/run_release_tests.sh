#!/usr/bin/env bash
#
# run_release_tests.sh -- resume tests for tools/release.sh.
#
# Each case builds a throwaway sandbox: a temp git repo whose "origin" is a
# local bare repository, with stub gh, curl, make, docker, pio and compote
# (and a logging git wrapper) first on PATH.  The case sources
# release.sh with MAKE_RELEASE_SOURCED=1 and drives the same state
# functions the real flow uses.  Offline, a few seconds, and it never
# touches this repository's refs: GIT_ALLOW_PROTOCOL=file blocks every
# network transport and the git wrapper refuses to run outside the sandbox.
#
# Usage: bash tests/release/run_release_tests.sh   (or: make tests-release)
#
# Variables such as VER_STRING, MODE and WT are read by the sourced script.
# shellcheck disable=SC2034

# Run under macOS /bin/bash 3.2 when present: the release script must work there.
if [ -z "${RELEASE_TESTS_REEXEC:-}" ] && [ -x /bin/bash ]; then
    RELEASE_TESTS_REEXEC=1 exec /bin/bash "$0" "$@"
fi

set -u

HERE="$(cd "$(dirname "$0")" && pwd -P)"
REPO="$(cd "$HERE/../.." && pwd -P)"
SCRIPT="$REPO/tools/release.sh"
REAL_GIT="$(command -v git)"
export REAL_GIT

TMP_BASE="$(cd "${TMPDIR:-/tmp}" && pwd -P)"
# Every sandbox lives under one root, removed on exit.
ROOT="$(cd "$(mktemp -d "$TMP_BASE/xelp-release-test.XXXXXX")" && pwd -P)"
PASSED=0
FAILED=0
FAILED_NAMES=""

cleanup() {
    wait
    case "$ROOT" in "$TMP_BASE"/xelp-release-test.*) rm -rf "$ROOT" ;; esac
}
trap cleanup EXIT

# -----------------------------------------------------------------------
# Sandbox
# -----------------------------------------------------------------------

g() { "$REAL_GIT" "$@"; }

# The git fixture (bare origin + work clone, two commits) is built once and
# copied into each case's sandbox; only the insteadOf path is rewritten.
TEMPLATE=""
build_template() {
    TEMPLATE="$ROOT/template"
    mkdir -p "$TEMPLATE/home"
    printf '[user]\n\tname = deftio\n\temail = deftio@example.invalid\n[init]\n\tdefaultBranch = master\n[tag]\n\tgpgSign = false\n[commit]\n\tgpgSign = false\n' > "$TEMPLATE/home/gitconfig"
    # The template is built in a subshell on purpose: its git environment
    # must not leak into the runner (each case sets its own in new_sandbox).
    # shellcheck disable=SC2030
    (
        export HOME="$TEMPLATE/home" GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$TEMPLATE/home/gitconfig" GIT_ALLOW_PROTOCOL=file
        g init -q --bare "$TEMPLATE/origin.git"
        g init -q "$TEMPLATE/work"
        cd "$TEMPLATE/work" || exit 1
        g config core.hooksPath /dev/null
        g remote add origin https://github.com/deftio/xelp.git
        g config "url.$TEMPLATE/origin.git.insteadOf" https://github.com/deftio/xelp.git
        printf 'build/\n.claude/\n' > .gitignore
        printf '# Changelog\n\n## [0.3.5] - 2026-08-01\n\n- old\n' > CHANGELOG.md
        g add -A && g commit -q -m "c1"
        printf '# Changelog\n\n## [0.4.0] - 2026-12-01\n\n- new\n\n## [0.3.5] - 2026-08-01\n\n- old\n' > CHANGELOG.md
        mkdir -p pages && printf '<h2>v0.4.0 (2026-12-01)</h2>\n' > pages/releases.html
        g add -A && g commit -q -m "Release 0.4.0 (#30)"
        g push -q origin master
    ) || return 1
    C1=$(g -C "$TEMPLATE/work" rev-parse HEAD~1)
    C2=$(g -C "$TEMPLATE/work" rev-parse HEAD)
    export C1 C2
}

new_sandbox() {
    SANDBOX="$(cd "$(mktemp -d "$ROOT/case.XXXXXX")" && pwd -P)"
    export SANDBOX
    cp -Rp "$TEMPLATE/home" "$TEMPLATE/origin.git" "$TEMPLATE/work" "$SANDBOX/" || return 1
    mkdir -p "$SANDBOX/bin" "$SANDBOX/stub-state" "$SANDBOX/state"
    cp "$HERE"/stubs/* "$SANDBOX/bin/"
    chmod +x "$SANDBOX"/bin/*

    # shellcheck disable=SC2031  # set here for this case, not inherited from the template subshell
    export HOME="$SANDBOX/home"
    # shellcheck disable=SC2031
    export GIT_CONFIG_NOSYSTEM=1
    # shellcheck disable=SC2031
    export GIT_CONFIG_GLOBAL="$SANDBOX/home/gitconfig"
    # shellcheck disable=SC2031
    export GIT_ALLOW_PROTOCOL=file
    export GIT_TERMINAL_PROMPT=0
    export STUB_LOG="$SANDBOX/calls.log"
    export STUB_STATE="$SANDBOX/stub-state"
    export STUB_PUBLISH_VERSION=0.4.0
    export STUB_FIXTURES="$HERE/fixtures"
    export RELEASE_STATE_DIR="$SANDBOX/state"
    export RELEASE_POLL_SECS=0 RELEASE_POLL_MAX=2
    export RELEASE_QUERY_RETRIES=1 RELEASE_QUERY_RETRY_SECS=0
    : > "$STUB_LOG"
    g -C "$SANDBOX/work" config --unset-all "url.$TEMPLATE/origin.git.insteadOf"
    g -C "$SANDBOX/work" config "url.$SANDBOX/origin.git.insteadOf" https://github.com/deftio/xelp.git
    export PATH="$SANDBOX/bin:$BASE_PATH"
}

# Source the release script and set the version/candidate a case works on.
load_script() {
    # shellcheck disable=SC1090
    MAKE_RELEASE_SOURCED=1 . "$SCRIPT"
    VER_STRING=0.4.0
    VER_TAG=v0.4.0
    REPO_SLUG=deftio/xelp
    PINNED_SHA="$C2"
    MODE=full
}

# -----------------------------------------------------------------------
# Assertions (used inside a case's subshell; exit on failure)
# -----------------------------------------------------------------------

die_case() { echo "  ASSERT: $*"; exit 1; }
assert_eq()    { [ "$1" = "$2" ] || die_case "expected '$2', got '$1'${3:+ ($3)}"; }
assert_ne()    { [ "$1" != "$2" ] || die_case "did not expect '$2'${3:+ ($3)}"; }
assert_log()   { grep -qF -- "$1" "$STUB_LOG" || die_case "call log lacks: $1"; }
assert_nolog() { if grep -qF -- "$1" "$STUB_LOG"; then die_case "call log has unexpected: $1"; fi; }
assert_out()   { grep -qF -- "$1" "$OUT" || die_case "output lacks: $1"; }
remote_tag()   { g -C "$SANDBOX/work" ls-remote --tags origin | awk -v r="refs/tags/$1^{}" '$2==r{print $1}'; }

# -----------------------------------------------------------------------
# Runner
# -----------------------------------------------------------------------

# Cases run in parallel batches (each in its own sandbox and subshell);
# results are collected in order.
RESULTS=""
CASE_N=0
CASE_NAMES=""
JOBS="${RELEASE_TEST_JOBS:-8}"

run_case_inner() {
    local name="$1" fn="$2" rc
    new_sandbox || { echo "FAIL  $name (sandbox setup)"; return 1; }
    OUT="$SANDBOX/case.out"
    export OUT
    ( cd "$SANDBOX/work" && "$fn" ) > "$OUT" 2>&1
    rc=$?
    if [ $rc -eq 0 ]; then
        echo "PASS  $name"
        [ -n "${RELEASE_TEST_VERBOSE:-}" ] && sed 's/^/      | /' "$OUT"
    else
        echo "FAIL  $name"
        sed 's/^/      | /' "$OUT" | tail -25
    fi
    return $rc
}

run_case() {
    CASE_N=$((CASE_N + 1))
    CASE_NAMES="$CASE_NAMES $2"
    local n; n=$(printf '%03d' "$CASE_N")
    ( run_case_inner "$1" "$2" > "$RESULTS/$n.out" 2>&1; echo $? > "$RESULTS/$n.rc" ) &
    if [ $((CASE_N % JOBS)) -eq 0 ]; then wait; fi
}

collect_results() {
    wait
    local f n i=0 fn
    for f in "$RESULTS"/*.out; do
        i=$((i + 1))
        n="${f%.out}"
        cat "$f"
        if [ "$(cat "$n.rc" 2>/dev/null)" = 0 ]; then
            PASSED=$((PASSED + 1))
        else
            FAILED=$((FAILED + 1))
            fn=$(echo "$CASE_NAMES" | awk -v i="$i" '{print $i}')
            FAILED_NAMES="$FAILED_NAMES $fn"
        fi
    done
}

# -----------------------------------------------------------------------
# Cases
# -----------------------------------------------------------------------

t_syntax_bash32() {
    if [ -x /bin/bash ]; then /bin/bash -n "$SCRIPT" || die_case "/bin/bash -n failed"; fi
    bash -n "$SCRIPT" || die_case "bash -n failed"
    local before; before=$(pwd)
    load_script
    assert_eq "$(pwd)" "$before" "sourcing must not cd or run the flow"
    [ ! -d build ] || die_case "sourcing created build/"
}

t_no_skip_paths() {
    local pat
    for pat in "Continue without CI" "tag -d" "push origin :refs" "--delete \"\$VER_TAG\"" "--branch \"\$VER_TAG\"" \
               "Skipping." "skipping cross" "Nothing to do" "ran before it was pushed"; do
        if grep -qF -- "$pat" "$SCRIPT"; then die_case "script still contains '$pat'"; fi
    done
    if grep -nE 'git (commit|tag)[^#]*(Co-Authored|Generated with)' "$SCRIPT"; then
        die_case "script adds an attribution trailer"
    fi
}

t_version_compare() {
    load_script
    assert_eq "$(ver_cmp 0.4.0 0.3.5)" 1
    assert_eq "$(ver_cmp 0.3.5 0.4.0)" -1
    assert_eq "$(ver_cmp 0.4.0 0.4.0)" 0
    assert_eq "$(ver_cmp 0.10.0 0.9.9)" 1 "numeric, not lexical"
    is_semver 0.4.0 || die_case "0.4.0 is semver"
    if is_semver 0.4; then die_case "0.4 is not X.Y.Z"; fi
}

t_release_metadata() {
    load_script
    release_metadata check . 0.4.0 || die_case "dated headings accepted"
    assert_eq "$(release_metadata notes . 0.4.0)" "- new" "extract only this release"
    if release_metadata plan . 0.5.0; then die_case "missing heading must fail"; fi
    printf '<h2>v0.4.0 (unreleased)</h2>\n' > pages/releases.html
    if release_metadata check . 0.4.0; then die_case "undated release page must fail"; fi
    assert_eq "$(release_metadata plan . 0.4.0)" 2026-12-01 "reuse the changelog date"
    if release_metadata stamp . 0.4.0 --date 2027-01-01; then die_case "cannot change an existing date"; fi
    release_metadata stamp . 0.4.0 --date 2026-12-01
    g diff --exit-code || die_case "resumed stamp reproduces matching headings"
    printf '<h2>v0.4.0 (2026-11-30)</h2>\n' > pages/releases.html
    if release_metadata plan . 0.4.0; then die_case "mismatched dates must fail"; fi
    printf '<h2>v0.4.0 (2026-11-31)</h2>\n' > pages/releases.html
    if release_metadata plan . 0.4.0; then die_case "invalid calendar date must fail"; fi
    printf '<h2>v0.4.0 (2026-12-01)</h2>\n<h2>v0.4.0 (unreleased)</h2>\n' > pages/releases.html
    if release_metadata check . 0.4.0; then die_case "duplicate release heading must fail"; fi
    printf '<h2>v0.4.0 (2026-12-01)</h2>\n' > pages/releases.html
    printf '## [0.4.0] - 2026-12-01\n\n## [0.3.5] - 2026-08-01\n\n- old\n' > CHANGELOG.md
    if release_metadata notes . 0.4.0; then die_case "empty notes must fail"; fi
}

t_prepare_release_metadata() {
    load_script
    g checkout -qb release-test
    local date rc=0
    printf '## [0.4.0] - unreleased\n\n- new\n\n## [0.3.5] - 2026-08-01\n\n- old\n' > CHANGELOG.md
    printf '<h2>v0.4.0 (unreleased)</h2>\n<p>Release summary.</p>\n' > pages/releases.html
    ( plan_release_metadata ) || rc=$?
    assert_ne "$rc" 0 "uncommitted release notes must not be collected by the tool"
    g add CHANGELOG.md pages/releases.html && g commit -qm "Release notes"
    date=$(plan_release_metadata) || die_case "the committed draft is ready"
    assert_eq "$date" "$(date -u +%F)" "propose today's UTC date"
    if release_metadata check . 0.4.0; then die_case "cannot tag a draft"; fi
    do_commit_pipeline_changes "$date" < /dev/null
    assert_eq "$(g status --porcelain)" "" "prep leaves a clean tree"
    assert_eq "$(g diff HEAD~ HEAD --numstat | wc -l | tr -d ' ')" 2 "commit exactly the two release files"
    assert_eq "$(g diff HEAD~ HEAD --format= -U0 | sed -n 's/^+\([^+]\)/\1/p')" \
        "$(printf '## [0.4.0] - %s\n<h2>v0.4.0 (%s)</h2>' "$date" "$date")" "only change headings"
    release_metadata check . 0.4.0 || die_case "prepared metadata accepted"
    assert_eq "$(plan_release_metadata)" "" "resume does not restamp the headings"
}

t_release_metadata_conflict() {
    load_script
    g branch release-test
    printf '<h2>v0.4.0 (2026-11-30)</h2>\n<p>Upstream edit.</p>\n' > pages/releases.html
    g add pages/releases.html && g commit -qm "Edit release history upstream" && g push -q origin master
    g checkout -q release-test
    printf '<h2>v0.4.0 (2026-12-02)</h2>\n<p>Release branch edit.</p>\n' > pages/releases.html
    g add pages/releases.html && g commit -qm "Edit release history on the branch"
    BRANCH=release-test
    local rc=0
    ( do_push_branch < /dev/null ) || rc=$?
    assert_ne "$rc" 0 "release page conflict must stop the release"
    assert_eq "$(g diff --name-only --diff-filter=U)" pages/releases.html "leave the conflict for the maintainer"
    assert_nolog "git checkout --ours"
    assert_nolog "git push"
}

t_claude_files() {
    load_script
    check_claude_files || die_case "clean repo passes"
    mkdir -p .claude && echo '{}' > .claude/settings.json
    check_claude_files || die_case "ignored, untracked .claude passes"
    g add -f .claude/settings.json
    if check_claude_files; then die_case "staged .claude must fail"; fi
    g commit -q -m "oops"
    if check_claude_files; then die_case "tracked .claude must fail"; fi
    g rm -q --cached .claude/settings.json && g commit -q -m "untrack"
    printf 'build/\n' > .gitignore
    if check_claude_files; then die_case ".gitignore without .claude/ must fail"; fi
}

t_identity() {
    load_script
    REPO_SLUG=""
    check_identity >/dev/null || die_case "deftio/deftio/deftio passes"
    assert_eq "$REPO_SLUG" deftio/xelp
    STUB_GH_LOGIN=manu-lf check_identity >/dev/null && die_case "wrong gh account must fail"
    STUB_GH_USER_FAIL=1 check_identity >/dev/null && die_case "gh query failure must fail"
    g config user.name someone
    check_identity >/dev/null && die_case "wrong git user must fail"
    g config user.name deftio
    g config remote.origin.url https://github.com/manu-lf/xelp.git
    check_identity >/dev/null && die_case "wrong origin owner must fail"
    return 0
}

t_ai_attribution() {
    load_script
    if has_ai_attribution HEAD; then die_case "plain commit flagged"; fi
    g commit -q --allow-empty -m "x" -m "Co-Authored-By: Someone <a@b.c>"
    has_ai_attribution HEAD || die_case "co-author trailer not detected"
    g commit -q --allow-empty -m "y" -m "Generated with a tool"
    has_ai_attribution HEAD || die_case "'Generated with' not detected"
}

t_state_roundtrip() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    assert_eq "$(state_get pinned_sha)" ""
    state_set pr 30
    state_set pinned_sha "$C2"
    state_set pr 31
    assert_eq "$(state_get pr)" 31
    assert_eq "$(state_get pinned_sha)" "$C2"
    assert_eq "$(grep -c '^pr=' "$(state_file)")" 1
}

t_tag_states() {
    load_script
    local st
    st=$(tag_state v0.4.0 "$C2"); assert_eq "${st%% *}" none
    g tag -a v0.4.0 -m t "$C2"
    st=$(tag_state v0.4.0 "$C2"); assert_eq "${st%% *}" local-only
    g push -q origin refs/tags/v0.4.0
    st=$(tag_state v0.4.0 "$C2"); assert_eq "${st%% *}" remote
    g tag -d v0.4.0 >/dev/null
    st=$(tag_state v0.4.0 "$C2"); assert_eq "${st%% *}" remote "remote only, local deleted"
    st=$(tag_state v0.4.0 ""); assert_eq "${st%% *}" conflict "a tag with no pinned commit recorded"
    st=$(tag_state v0.4.0 "$C1"); assert_eq "${st%% *}" conflict "remote tag on another commit"
    g tag -a v0.4.1 -m t "$C1"
    st=$(tag_state v0.4.1 "$C2"); assert_eq "${st%% *}" conflict "local tag on another commit"
    st=$(STUB_GIT_LSREMOTE_FAIL=1 tag_state v0.4.0 "$C2"); assert_eq "${st%% *}" query-failed
}

t_rerun_after_local_tag_only() {
    load_script
    g tag -a v0.4.0 -m "Release 0.4.0" "$C2"
    : > "$STUB_LOG"
    printf 'y\n' | do_tag || die_case "do_tag failed"
    assert_log "git push origin refs/tags/v0.4.0"
    assert_nolog "git tag -a"
    assert_eq "$(remote_tag v0.4.0)" "$C2" "origin tag on pinned commit"
}

t_rerun_after_remote_tag() {
    load_script
    g tag -a v0.4.0 -m "Release 0.4.0" "$C2"
    g push -q origin refs/tags/v0.4.0
    : > "$STUB_LOG"
    do_tag < /dev/null || die_case "do_tag must continue without prompting"
    assert_nolog "git push"
    assert_nolog "git tag -a"
}

t_new_tag_created_and_pushed() {
    load_script
    printf 'y\n' | do_tag || die_case "do_tag failed"
    assert_log "git tag -a v0.4.0 -m Release 0.4.0 $C2"
    assert_log "git push origin refs/tags/v0.4.0"
    assert_eq "$(remote_tag v0.4.0)" "$C2"
}

t_tag_declined_pushes_nothing() {
    load_script
    local rc=0
    ( printf 'n\n' | do_tag ) || rc=$?
    assert_ne "$rc" 0
    assert_nolog "git push"
    assert_eq "$(remote_tag v0.4.0)" ""
}

t_tag_on_wrong_commit_stops() {
    load_script
    g tag -a v0.4.0 -m "Release 0.4.0" "$C1"
    g push -q origin refs/tags/v0.4.0
    : > "$STUB_LOG"
    local rc=0
    ( printf 'y\ny\n' | do_tag ) > "$SANDBOX/tag.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "must stop"
    grep -q "never moves or" "$SANDBOX/tag.out" || die_case "no conflict report"
    assert_nolog "git push"
    assert_nolog "git tag -a"
    assert_nolog "git tag -d"
    assert_eq "$(remote_tag v0.4.0)" "$C1" "tag untouched"
}

t_tag_query_failure_stops() {
    load_script
    local rc=0
    ( export STUB_GIT_LSREMOTE_FAIL=1; printf 'y\n' | do_tag ) || rc=$?
    assert_ne "$rc" 0
    assert_nolog "git tag -a"
    assert_nolog "git push"
}

t_registry_states() {
    load_script
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS=404 STUB_ARDUINO_VERSIONS="0.3.4"
    assert_eq "$(registry_state pio 0.4.0)" published
    assert_eq "$(registry_state idf 0.4.0)" absent "404 = not registered"
    assert_eq "$(registry_state arduino 0.4.0)" absent "gzipped index parsed"
    STUB_ARDUINO_VERSIONS="0.3.4 0.4.0"
    assert_eq "$(registry_state arduino 0.4.0)" published
    STUB_IDF_VERSIONS=fail
    assert_eq "$(registry_state idf 0.4.0)" unknown "query failure is unknown"
    STUB_ARDUINO_VERSIONS=404
    assert_eq "$(registry_state arduino 0.4.0)" unknown "the Arduino index must exist"
}

t_preflight_versions() {
    load_script
    export STUB_PIO_VERSIONS="0.3.5" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.4"
    export STUB_GH_RELEASES="v0.3.4 v0.3.5"
    local rc
    rc=0; preflight_versions 0.4.0 no || rc=$?;  assert_eq $rc 0 "new version advances all"
    rc=0; STUB_PIO_VERSIONS="0.3.5 0.5.0" preflight_versions 0.4.0 no || rc=$?; assert_eq $rc 1 "newer published halts"
    rc=0; STUB_IDF_VERSIONS=fail preflight_versions 0.4.0 no || rc=$?; assert_eq $rc 2 "query failure is unknown"
    rc=0; STUB_PIO_VERSIONS="0.3.5 0.4.0" preflight_versions 0.4.0 yes || rc=$?; assert_eq $rc 0 "equal on valid resume"
    rc=0; STUB_PIO_VERSIONS="0.3.5 0.4.0" preflight_versions 0.4.0 no || rc=$?; assert_eq $rc 1 "equal without pinned tag halts"
    rc=0; STUB_GH_RELEASES_FAIL=1 preflight_versions 0.4.0 no || rc=$?; assert_eq $rc 2 "github query failure is unknown"
}

t_preflight_resume_with_remote_tag() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    state_set pinned_sha "$C2"
    g tag -a v0.4.0 -m "Release 0.4.0" "$C2" && g push -q origin refs/tags/v0.4.0
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.4"
    export STUB_GH_RELEASES="v0.3.5 v0.4.0"
    fixture_variant release-runs.json "(.[0].headSha = \"$C2\")" "$SANDBOX/runs.json"
    export STUB_GH_RUNS_JSON="$SANDBOX/runs.json"
    PINNED_SHA=""
    do_preflight < /dev/null || die_case "resume preflight failed"
    assert_eq "$PINNED_SHA" "$C2" "pinned commit loaded from state"
}

t_preflight_wrong_tag_stops() {
    load_script
    g tag -a v0.4.0 -m "Release 0.4.0" "$C1" && g push -q origin refs/tags/v0.4.0
    export STUB_PIO_VERSIONS="0.3.5" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.4"
    local rc=0
    ( do_preflight < /dev/null ) > "$SANDBOX/pf.out" 2>&1 || rc=$?
    assert_ne "$rc" 0
    grep -q "never moves or deletes" "$SANDBOX/pf.out" || die_case "no conflict report"
}

t_preflight_newer_published_stops() {
    load_script
    export STUB_PIO_VERSIONS="0.3.5" STUB_IDF_VERSIONS="0.3.5 0.4.1" STUB_ARDUINO_VERSIONS="0.3.4"
    local rc=0
    ( do_preflight < /dev/null ) > "$SANDBOX/pf.out" 2>&1 || rc=$?
    assert_ne "$rc" 0
    grep -q "newer version 0.4.1" "$SANDBOX/pf.out" || die_case "no newer-version report"
}

t_rerun_after_one_registry_published_local() {
    load_script
    MODE=release-local
    WT="$SANDBOX/work"
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.5"
    do_registries <<< $'y\ny\ny' || die_case "registries should complete"
    assert_nolog "pio pkg publish"
    assert_log "compote component upload --name xelp --namespace deftio"
    assert_eq "$REG_PIO" published
    assert_eq "$REG_IDF" published
    assert_eq "$REG_ARDUINO" pending "Arduino not indexed yet is pending"
}

# release.yml succeeded (the uploads ran); a registry that does not list the
# version yet is waited on, bounded, with no re-run and no local publish.
t_registry_waits_after_release_run() {
    load_script
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.5 0.4.0"
    local rc=0
    do_registries < /dev/null > "$SANDBOX/reg.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "IDF still absent after the bounded wait"
    grep -q "idf: uploaded by release.yml, waiting for the registry" "$SANDBOX/reg.out" || die_case "no wait report"
    assert_nolog "gh run rerun"
    assert_nolog "pio pkg publish"
    assert_nolog "compote"
    assert_nolog "git tag"
    assert_eq "$REG_PIO" published
    assert_eq "$REG_IDF" absent
    assert_eq "$REG_ARDUINO" published
}

t_registry_query_failure_is_unknown() {
    load_script
    MODE=release-local
    WT="$SANDBOX/work"
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS=fail STUB_ARDUINO_VERSIONS=fail
    local rc=0
    do_registries <<< $'y\ny' > "$SANDBOX/reg.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "unknown is not done"
    assert_eq "$REG_IDF" unknown
    assert_eq "$REG_ARDUINO" unknown
    grep -q "idf: query failed -- unknown, not counted as published" "$SANDBOX/reg.out" || die_case "no unknown report"
    assert_nolog "compote"
    assert_nolog "gh run rerun"
}

# The run lookup against real gh output (fixtures/release-runs.json, captured
# from deftio/xelp): runs are matched by tag and commit, never by --branch.
t_release_run_lookup() {
    load_script
    assert_eq "$(release_run_info v0.3.5 86fb2b10e296a20d1906851bfe962220f6d7acdc)" "30695278563 completed success"
    assert_eq "$(release_run_info v0.4.0 7c1d5bfcf87ba2a34dc4d5644dd3a603d5cacd51)" "46932713957 completed failure"
    assert_eq "$(release_run_info)" "" "v0.4.0 on another commit is not this release"
    assert_eq "$(release_run_info v0.3.5 7c1d5bfcf87ba2a34dc4d5644dd3a603d5cacd51)" "" "tag and commit must both match"
    assert_eq "$(STUB_GH_RUNS=fail release_run_info)" "" "query failure finds nothing"
    assert_nolog "--branch"
    # no run for the pinned commit: waits, then times out (never success)
    local rc=0
    ( do_wait_release < /dev/null ) > "$SANDBOX/rel.out" 2>&1 || rc=$?
    assert_ne "$rc" 0
    grep -q "No release.yml run for v0.4.0 at $C2 yet" "$SANDBOX/rel.out" || die_case "no wait report"
    grep -q "Timed out waiting for release.yml" "$SANDBOX/rel.out" || die_case "no timeout"
    # a successful run without a GitHub Release is a failure
    fixture_variant release-runs.json "(.[0].headSha = \"$C2\") | (.[0].conclusion = \"success\")" "$SANDBOX/runs.json"
    rc=0; ( STUB_GH_RUNS_JSON="$SANDBOX/runs.json" do_wait_release < /dev/null ) > "$SANDBOX/rel.out" 2>&1 || rc=$?
    assert_ne "$rc" 0
    grep -q "succeeded but there is no GitHub Release" "$SANDBOX/rel.out" || die_case "missing release not reported"
}

# Preflight tries the lookup on the latest published release before any push.
t_release_run_lookup_preflight() {
    load_script
    g tag -a v0.3.5 -m t "$C1" && g push -q origin refs/tags/v0.3.5
    export STUB_GH_RELEASES="v0.3.4 v0.3.5"
    fixture_variant release-runs.json "(.[1].headSha = \"$C1\")" "$SANDBOX/runs.json"
    STUB_GH_RUNS_JSON="$SANDBOX/runs.json" check_release_run_lookup > "$SANDBOX/lk.out" 2>&1 \
        || { cat "$SANDBOX/lk.out"; die_case "lookup finds the v0.3.5 run"; }
    grep -q "release.yml run for v0.3.5: 30695278563 completed success" "$SANDBOX/lk.out" || die_case "run not reported"
    local rc=0
    check_release_run_lookup > "$SANDBOX/lk.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a lookup that finds no run for a published tag stops the release"
}

# A failed release run stops the script at once with the failed jobs and log.
# The next run of the script re-runs the failed jobs once; a second failure
# stops for good.  Nothing is moved or re-tagged.
t_release_run_failed() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    fixture_variant release-runs.json "(.[0].headSha = \"$C2\")" "$SANDBOX/runs.json"
    export STUB_GH_RUNS_JSON="$SANDBOX/runs.json"
    local rc=0
    ( do_wait_release < /dev/null ) > "$SANDBOX/rel.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a failed release run stops"
    grep -q "Release workflow run 46932713957: failure (failed: validate)" "$SANDBOX/rel.out" || die_case "failed job not named"
    grep -q "publish step failed" "$SANDBOX/rel.out" || die_case "failed log not printed"
    assert_nolog "gh run rerun"
    assert_eq "$(state_get failed_run)" 46932713957
    rc=0; ( do_wait_release < /dev/null ) > "$SANDBOX/rel.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "the stub run stays failed"
    assert_eq "$(grep -c 'gh run rerun 46932713957 -R deftio/xelp --failed' "$STUB_LOG")" 1 "re-run once on the next invocation"
    grep -q "failed again after a re-run" "$SANDBOX/rel.out" || die_case "second failure not final"
    rc=0; ( do_wait_release < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0
    assert_eq "$(grep -c 'gh run rerun' "$STUB_LOG")" 1 "never re-run twice"
    assert_nolog "git tag"
    assert_nolog "git push"
}

# A finished, successful run with its Release: nothing to create or re-run.
# The Release alone is not enough: the uploads run after it in release.yml.
t_release_exists_skips() {
    load_script
    export STUB_GH_RELEASE_URL="https://github.com/deftio/xelp/releases/tag/v0.4.0"
    local rc=0
    ( do_wait_release < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "a Release without a finished run is not done"
    fixture_variant release-runs.json "(.[0].headSha = \"$C2\") | (.[0].conclusion = \"success\")" "$SANDBOX/runs.json"
    STUB_GH_RUNS_JSON="$SANDBOX/runs.json" do_wait_release < /dev/null || die_case "finished run with its Release"
    assert_eq "$REG_GITHUB" published
    assert_nolog "gh release create"
    assert_nolog "gh run rerun"
}

t_done_arduino_pending_ok() {
    load_script
    mkdir -p tools && cp "$REPO/tools/check_published_versions.sh" "$REPO/tools/extract_version.c" tools/
    mkdir -p src && cp "$REPO"/src/*.h src/
    export STUB_PIO_VERSIONS="0.4.0" STUB_IDF_VERSIONS="0.4.0" STUB_ARDUINO_VERSIONS="0.3.5"
    REG_GITHUB=published REG_PIO=published REG_IDF=published REG_ARDUINO=pending
    do_done 0 > "$SANDBOX/done.out" 2>&1 || die_case "pending Arduino must not fail"
    grep -q "Arduino Library Mgr:   pending" "$SANDBOX/done.out" || die_case "pending not reported"
    REG_IDF=unknown
    local rc=0
    ( do_done 0 ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "unknown registry is not done"
}

# Write a variant of a fixture: $1 fixture, $2 jq filter, $3 output file.
fixture_variant() { jq "$2" "$HERE/fixtures/$1" > "$3" || die_case "fixture filter failed: $2"; }

t_pr_ci_timeout_fails() {
    load_script
    PR_NUM=30
    local rc f="$SANDBOX/pr.json"
    # green, real-shaped (sdk-examples skipped by its path filter): passes and
    # records the head commit CI tested
    ( STUB_GH_PR_HEAD="$C2" do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || { cat "$SANDBOX/ci.out"; die_case "green PR checks"; }
    assert_eq "$(state_get ci_head)" "$C2" "tested head recorded"
    # green but the head cannot be read: not success
    rc=0; ( do_wait_pr_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "no head commit, no record"
    # one required job still running (gh exits 8): times out, never passes
    fixture_variant pr-checks-green.json '(.[] | select(.name == "ci-ok")) |= (.bucket = "pending" | .state = "IN_PROGRESS")' "$f"
    rc=0; ( STUB_GH_PR_CHECKS_JSON="$f" STUB_GH_PR_CHECKS_RC=8 do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "pending required check"
    grep -q "Timed out" "$SANDBOX/ci.out" || die_case "no timeout failure"
    grep -q "ci-ok: pending" "$SANDBOX/ci.out" || die_case "pending job not named"
    # a required job that never started (missing): times out
    fixture_variant pr-checks-green.json 'map(select(.name != "ci-ok"))' "$f"
    rc=0; ( STUB_GH_PR_CHECKS_JSON="$f" do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "missing required check"
    grep -q "ci-ok: missing" "$SANDBOX/ci.out" || die_case "missing job not named"
    # a failed job: fails at once, named
    fixture_variant pr-checks-green.json '(.[] | select(.name == "Analyze (c-cpp)")) |= (.bucket = "fail" | .state = "FAILURE")' "$f"
    rc=0; ( STUB_GH_PR_CHECKS_JSON="$f" STUB_GH_PR_CHECKS_RC=1 do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "failed check"
    grep -q "CI failed on PR #30: \[Analyze (c-cpp)\]" "$SANDBOX/ci.out" || die_case "failed job not named"
    # no checks at all: retried, never success
    rc=0; ( STUB_GH_PR_CHECKS=none do_wait_pr_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "no checks is not success"
}

t_commit_ci() {
    load_script
    local rc f="$SANDBOX/runs.json"
    # green, real-shaped (the neutral CodeQL run is not a failure)
    ( do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || { cat "$SANDBOX/ci.out"; die_case "green CI passes"; }
    grep -q "gh api repos/deftio/xelp/commits/$C2/check-runs?filter=latest" "$STUB_LOG" || die_case "query not sent for the pinned SHA"
    # a required job failed
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "arduino (avr-1.8.7)")).conclusion = "failure"' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a failed check run fails"
    grep -q "\[arduino (avr-1.8.7)\]" "$SANDBOX/ci.out" || die_case "failed job not named"
    # a job outside the list failed: still a failure
    fixture_variant check-runs-green.json '.check_runs += [.check_runs[0] | .name = "extra-job" | .conclusion = "timed_out"]' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "an unlisted failed check fails"
    # a required job skipped: fails
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "ci-ok")).conclusion = "skipped"' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a skipped required check fails"
    grep -q "ci-ok: skipped" "$SANDBOX/ci.out" || die_case "skipped job not named"
    # a required job still running: times out
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "Analyze (actions)")) |= (.status = "in_progress" | .conclusion = null | .completed_at = null)' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "running checks time out"
    grep -q "Analyze (actions): pending" "$SANDBOX/ci.out" || die_case "running job not named"
    # a required job missing (only the unrelated CodeQL run reported): times out
    fixture_variant check-runs-green.json '.check_runs |= map(select(.name == "CodeQL")) | .total_count = 1' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "missing required checks"
    grep -q "ci-ok: missing" "$SANDBOX/ci.out" || die_case "missing job not named"
    # no check runs at all
    fixture_variant check-runs-green.json '.check_runs = [] | .total_count = 0' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "no check runs is not success"
    # query failure: never success
    rc=0; ( STUB_GH_CHECKRUNS=fail do_wait_commit_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "query failure is never success"
}

# The required-check list must name jobs that the workflows actually define:
# for "job (a, b)" the job id (or its name: prefix) exists and each matrix
# value appears in that workflow.
t_required_checks_match_workflows() {
    local line base vals v wf found
    while IFS= read -r line; do
        case "$line" in ''|'#'*) continue ;; esac
        base="${line%% (*}"
        vals=""; [ "$base" != "$line" ] && { vals="${line#* (}"; vals="${vals%)}"; }
        found=""
        for wf in "$REPO"/.github/workflows/*.yml; do
            if grep -Eq "^  ${base}:[[:space:]]*\$" "$wf" || grep -Fq "name: ${base} (" "$wf"; then found="$wf"; break; fi
        done
        [ -n "$found" ] || die_case "required check '$line': no job '$base' in .github/workflows"
        if [ -n "$vals" ]; then
            local IFS=','
            for v in $vals; do
                v="${v# }"
                grep -Fq "$v" "$found" || die_case "required check '$line': '$v' not in $(basename "$found")"
            done
            unset IFS
        fi
    done < "$REPO/tools/release-required-checks.txt"
    # ci-ok gates merges for all of ci.yml: it needs every other job there and
    # runs even when one fails (if: always()), or a failure would skip it.
    local ci="$REPO/.github/workflows/ci.yml" jobs needs
    jobs=$(awk '/^jobs:/ { f = 1; next } f && /^  [A-Za-z0-9_-]+:[[:space:]]*$/ { sub(/^  /, ""); sub(/:.*/, ""); print }' "$ci" \
        | grep -vx ci-ok | sort)
    needs=$(sed -n '/^  ci-ok:/,/^  [^ ]/p' "$ci" | sed -n 's/^    needs: \[\(.*\)\]/\1/p' | tr ',' '\n' | tr -d ' ' | sort)
    [ -n "$jobs" ] || die_case "no jobs parsed from ci.yml"
    assert_eq "$needs" "$jobs" "ci-ok needs every ci.yml job"
    sed -n '/^  ci-ok:/,/^  [^ ]/p' "$ci" | grep -q '^    if: always()' || die_case "ci-ok must run with if: always()"
}

# GitHub settings that would make CI fail or block: CodeQL default setup on
# (codeql.yml results rejected), branch protection out of step with
# release-required-checks.txt.  Checked in preflight, before any push.
t_gh_settings() {
    local chk="$REPO/tools/gh-settings-check.sh" f="$SANDBOX/gs.json" rc
    bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || { cat "$SANDBOX/gs.out"; die_case "green settings"; }
    fixture_variant default-setup-off.json '.state = "configured" | .languages = ["actions","c-cpp","python"]' "$f"
    rc=0; STUB_GH_DEFAULT_SETUP_JSON="$f" bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "default setup on"
    grep -q "default setup is 'configured'" "$SANDBOX/gs.out" || die_case "default setup not named"
    fixture_variant required-status-checks.json '.contexts -= ["ci-ok"]' "$f"
    rc=0; STUB_GH_PROTECTION_JSON="$f" bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "required job missing from protection"
    grep -q "^ *ci-ok$" "$SANDBOX/gs.out" || die_case "missing job not named"
    fixture_variant required-status-checks.json '.contexts += ["build (old)"]' "$f"
    rc=0; STUB_GH_PROTECTION_JSON="$f" bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "protection requires an unknown check"
    grep -q "build (old)" "$SANDBOX/gs.out" || die_case "extra check not named"
    rc=0; STUB_GH_DEFAULT_SETUP_JSON=/nonexistent bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "query failure must fail"
    # preflight stops on it, before any outward step
    load_script
    export STUB_PIO_VERSIONS="0.3.5" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.4"
    fixture_variant default-setup-off.json '.state = "configured"' "$f"
    : > "$STUB_LOG"
    rc=0; ( STUB_GH_DEFAULT_SETUP_JSON="$f" do_preflight < /dev/null ) > "$SANDBOX/pf.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "preflight with default setup on"
    grep -q "GitHub settings would make CI fail" "$SANDBOX/pf.out" || die_case "preflight did not report settings"
    assert_nolog "git push"
}

# The one prompt comes after CI: hardware done or waived, and go.  Anything
# else aborts with nothing merged.  --yes approves and records a waiver.
t_hardware_and_approval() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    local rc=0
    ( printf 'n\n' | approve_release ) > "$SANDBOX/a.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "any other answer aborts"
    assert_eq "$(state_get hardware)" "" "nothing recorded after abort"
    rc=0; ( approve_release < /dev/null ) > "$SANDBOX/a.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "EOF aborts"
    ( printf 'd\n' | { approve_release && confirm "Merge?" && confirm "Tag?"; } ) > "$SANDBOX/a.out" 2>&1 \
        || die_case "after approval every confirm proceeds without input"
    grep -q "Tag? -> yes (approved)" "$SANDBOX/a.out" || die_case "auto-approval not shown"
    case "$(state_get hardware)" in done*) ;; *) die_case "hardware done not recorded" ;; esac
    ( printf 'w\n' | approve_release ) > "$SANDBOX/a.out" 2>&1 || die_case "waiver approves"
    case "$(state_get hardware)" in WAIVED*) ;; *) die_case "waiver not recorded" ;; esac
    ( AUTO_YES=yes; approve_release < /dev/null ) > "$SANDBOX/a.out" 2>&1 || die_case "--yes approves without input"
    grep -q -- "--yes: approved" "$SANDBOX/a.out" || die_case "--yes not reported"
}

# The squash merge commit is not re-tested when its tree is the PR head tree
# CI passed; any other tree waits for CI on the pinned commit.
t_tested_tree() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    g checkout -qb release-test "$C2"
    g commit -q --allow-empty -m "PR head, same tree as the merge"
    state_set ci_head "$(g rev-parse HEAD)"
    : > "$STUB_LOG"
    do_check_tested_tree > "$SANDBOX/t.out" 2>&1 || { cat "$SANDBOX/t.out"; die_case "same tree passes"; }
    assert_nolog "check-runs"
    echo x > extra && g add extra && g commit -qm "different tree"
    state_set ci_head "$(g rev-parse HEAD)"
    do_check_tested_tree > "$SANDBOX/t.out" 2>&1 || { cat "$SANDBOX/t.out"; die_case "fallback to CI on the commit"; }
    grep -q "differs from the tested PR head tree" "$SANDBOX/t.out" || die_case "difference not reported"
    assert_log "commits/$C2/check-runs"
    local rc=0
    ( STUB_GH_CHECKRUNS=fail do_check_tested_tree < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "a different tree with no CI result never passes"
}

t_pin_release_commit() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    PINNED_SHA=""
    PR_NUM=30
    ON_MASTER=false
    export STUB_GH_PR_VIEW="MERGED $C2"
    do_pin_release_commit < /dev/null || die_case "pin failed"
    assert_eq "$(state_get pinned_sha)" "$C2"
    local rc=0
    ( STUB_GH_PR_VIEW="MERGED $C1" do_pin_release_commit < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "a different merge commit than the recorded one stops"
    assert_eq "$(state_get pinned_sha)" "$C2" "recorded pin unchanged"
}

t_verify_tree_version() {
    load_script
    mkdir -p tools src
    cp "$REPO/tools/extract_version.c" tools/ && cp "$REPO"/src/*.h src/
    local v
    v=$(gcc tools/extract_version.c -Isrc -o "$SANDBOX/ev" && "$SANDBOX/ev" | sed -n 's/^version: "\(.*\)"/\1/p')
    printf '{\n    "version": "%s"\n}\n' "$v" > library.json
    printf 'version=%s\n' "$v" > library.properties
    printf 'version: "%s"\n' "$v" > idf_component.yml
    printf 'project(xelp\n    VERSION %s\n    LANGUAGES C\n)\n' "$v" > CMakeLists.txt
    sed "s/0\.4\.0/$v/g" CHANGELOG.md > CHANGELOG.tmp && mv CHANGELOG.tmp CHANGELOG.md
    printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    verify_tree_version "$(pwd)" "$v" || die_case "matching tree"
    printf '<h2>v%s (unreleased)</h2>\n' "$v" > pages/releases.html
    if verify_tree_version "$(pwd)" "$v" >/dev/null; then die_case "pinned release page must be dated"; fi
    printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    printf 'version=0.0.1\n' > library.properties
    if verify_tree_version "$(pwd)" "$v" > /dev/null; then die_case "manifest mismatch must fail"; fi
    printf 'version=%s\n' "$v" > library.properties
    verify_tree_version "$(pwd)" "$v" > /dev/null || die_case "restored tree"
    printf 'project(xelp\n    VERSION 0.4.0\n    LANGUAGES C\n)\n' > CMakeLists.txt
    if verify_tree_version "$(pwd)" "$v" > /dev/null; then die_case "CMakeLists.txt mismatch must fail"; fi
}

t_confirm_eof_aborts() {
    load_script
    local rc=0
    ( confirm "Go?" < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "EOF must not authorize"
    rc=0; ( printf '\n' | confirm "Go?" ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "bare Enter must not authorize"
    rc=0; ( ask_yn "Go?" < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "ask_yn: EOF must not authorize"
    ( printf 'y\n' | confirm "Go?" ) > /dev/null 2>&1 || die_case "'y' authorizes"
}

# Full script (main flow), sandboxed: everything already done -> the re-run
# verifies and reports, with no outward action and no prompt (stdin closed).
t_full_rerun_when_published() {
    mkdir -p tools src
    cp "$SCRIPT" "$REPO/tools/check_published_versions.sh" "$REPO/tools/extract_version.c" \
       "$REPO/tools/release-required-checks.txt" "$REPO/tools/gh-settings-check.sh" \
       "$REPO/tools/release_metadata.py" "$REPO/tools/release_verify.sh" tools/
    cp "$REPO"/src/*.h src/
    local v sha rc=0
    v=$(gcc tools/extract_version.c -Isrc -o "$SANDBOX/ev" && "$SANDBOX/ev" | sed -n 's/^version: "\(.*\)"/\1/p')
    printf '{\n    "version": "%s"\n}\n' "$v" > library.json
    printf 'version=%s\n' "$v" > library.properties
    printf 'version: "%s"\n' "$v" > idf_component.yml
    printf 'project(xelp\n    VERSION %s\n    LANGUAGES C\n)\n' "$v" > CMakeLists.txt
    printf '# Changelog\n\n## [%s] - 2026-12-01\n\n- new\n' "$v" > CHANGELOG.md
    mkdir -p pages && printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    g add -A && g commit -q -m "Release $v (#40)" && g push -q origin master
    sha=$(g rev-parse HEAD)
    g tag -a "v$v" -m "Release $v" "$sha" && g push -q origin "refs/tags/v$v"
    printf 'pr=40\npinned_sha=%s\nhardware=done\n' "$sha" > "$RELEASE_STATE_DIR/state-$v"
    fixture_variant release-runs.json "(.[1].headBranch = \"v$v\") | (.[1].headSha = \"$sha\") | [.[1]]" "$SANDBOX/runs.json"
    export STUB_GH_RUNS_JSON="$SANDBOX/runs.json"
    export STUB_PUBLISH_VERSION="$v"
    export STUB_PIO_VERSIONS="0.3.5 $v" STUB_IDF_VERSIONS="0.3.5 $v" STUB_ARDUINO_VERSIONS="0.3.5"
    export STUB_GH_RELEASES="v0.3.5 v$v" STUB_GH_RELEASE_URL="https://github.com/deftio/xelp/releases/tag/v$v"
    : > "$STUB_LOG"
    bash tools/release.sh < /dev/null > "$SANDBOX/full.out" 2>&1 || rc=$?
    [ $rc -eq 0 ] || { tail -30 "$SANDBOX/full.out"; die_case "full re-run exited $rc"; }
    grep -q "Arduino Library Mgr:   pending" "$SANDBOX/full.out" || die_case "Arduino pending not reported"
    grep -q "released: v$v on $sha" "$SANDBOX/full.out" || die_case "no final report"
    assert_log "git worktree add --detach"
    assert_nolog "git push"
    assert_nolog "git tag -a"
    assert_nolog "gh run rerun"
    assert_nolog "gh pr merge"
    assert_nolog "pio "
    assert_nolog "compote"
    assert_nolog "make check"
    cat "$SANDBOX/full.out"
}

# Full script, a new release from start to published, against the gh
# simulator (STUB_GH_SIM): one answer, after CI, and no other input.
# The squash merge, the tag and the release run happen on the sandbox origin.
t_full_new_release() {
    mkdir -p tools src pages
    cp "$SCRIPT" "$REPO/tools/check_published_versions.sh" "$REPO/tools/extract_version.c" \
       "$REPO/tools/release-required-checks.txt" "$REPO/tools/gh-settings-check.sh" \
       "$REPO/tools/release_metadata.py" "$REPO/tools/release_verify.sh" "$REPO/tools/update_badges.py" tools/
    cp "$REPO"/src/*.h src/
    # The Docker cross-build and the size-table update, as stubs that change
    # only what the real ones change.
    printf '#!/bin/bash\nmkdir -p build && echo "target,key,cli,full" > build/sizes.csv\n' > tools/crossbuild.sh
    local v sha rc=0 today
    v=$(gcc tools/extract_version.c -Isrc -o "$SANDBOX/ev" && "$SANDBOX/ev" | sed -n 's/^version: "\(.*\)"/\1/p')
    printf '#!/bin/bash\nsed -i.bak "s/sizes: old/sizes: new/" README.md && rm -f README.md.bak\nmkdir -p dev/sizes && echo "{\\"version\\": \\"%s\\"}" > dev/sizes/xelp-%s-sizes.json\n' "$v" "$v" > tools/update_sizes.sh
    today=$(date -u +%F)
    printf '{\n    "version": "0.3.5"\n}\n' > library.json
    printf 'version=0.3.5\n' > library.properties
    printf 'version: "0.3.5"\n' > idf_component.yml
    printf 'project(xelp\n    VERSION 0.3.5\n    LANGUAGES C\n)\n' > CMakeLists.txt
    printf '# Changelog\n\n## [%s] - unreleased\n\n- new\n\n## [0.3.5] - 2026-08-01\n\n- old\n' "$v" > CHANGELOG.md
    printf '<h2>v%s (unreleased)</h2>\n<h2>v0.3.5 (2026-08-01)</h2>\n' "$v" > pages/releases.html
    printf '![v](https://img.shields.io/badge/version-0.3.5-blue.svg)\nsizes: old\n' > README.md
    printf '<img src="https://img.shields.io/badge/version-0.3.5-blue.svg">\n' > pages/index.html
    g add -A && g commit -q -m "Prepare $v" && g push -q origin master
    g checkout -qb "release-$v"
    export STUB_GH_SIM=1 STUB_PUBLISH_VERSION="$v"
    export STUB_PIO_VERSIONS="0.3.5" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.5"
    export STUB_GH_RELEASES="v0.3.5"
    : > "$STUB_LOG"
    printf 'd\n' | bash tools/release.sh > "$SANDBOX/full.out" 2>&1 || rc=$?
    [ $rc -eq 0 ] || { tail -40 "$SANDBOX/full.out"; die_case "new release exited $rc"; }
    sha=$(g -C "$SANDBOX/work" rev-parse origin/master)
    assert_eq "$(remote_tag "v$v")" "$sha" "tag on the squash-merge commit"
    assert_eq "$(g log -1 --format=%s "$sha")" "Release $v (#41)"
    if has_trailer=$(g log -1 --format=%B "$sha" | grep -iE 'co-authored-by|generated with'); then
        die_case "attribution on the release commit: $has_trailer"
    fi
    g show "$sha:CHANGELOG.md" | grep -qxF "## [$v] - $today" || die_case "notes not dated $today"
    g show "$sha:pages/releases.html" | grep -qxF "<h2>v$v ($today)</h2>" || die_case "release page not dated"
    g show "$sha:library.properties" | grep -qxF "version=$v" || die_case "manifest not synced"
    g show "$sha:CMakeLists.txt" | grep -qxF "    VERSION $v" || die_case "CMakeLists.txt not synced"
    g show "$sha:README.md" | grep -q "version-$v-blue" || die_case "badge not updated"
    g show "$sha:README.md" | grep -q "sizes: new" || die_case "size tables not updated"
    g show "$sha:dev/sizes/xelp-$v-sizes.json" | grep -q "\"$v\"" || die_case "size snapshot not committed"
    grep -q "Tree .* of $sha is the tree of PR head" "$SANDBOX/full.out" || die_case "tested tree not confirmed"
    grep -q "release.yml run 9.* succeeded" "$SANDBOX/full.out" || die_case "release run not seen"
    grep -q "released: v$v on $sha" "$SANDBOX/full.out" || die_case "no final report"
    assert_eq "$(grep -c -- '-> yes (approved)' "$SANDBOX/full.out")" 2 "merge and tag ran on the one approval"
    # order: local CI before the push, the approval after GitHub CI and before the merge
    local order
    order=$(grep -n -e '\$ make validate' -e 'git push -u origin' -e 'Approve release' -e 'gh pr merge' "$SANDBOX/full.out" | cut -d: -f1 | tr '\n' ' ')
    assert_eq "$(echo "$order" | tr ' ' '\n' | grep -c .)" 4 "each step appears once: $order"
    [ "$(echo "$order" | tr ' ' '\n' | grep . | sort -n | tr '\n' ' ')" = "$order" ] || die_case "out of order: $order"
    assert_log "make validate"
    assert_log "make m0-check"
    assert_nolog "--branch"
    assert_nolog "make check"
    assert_nolog "make arduino"
    assert_nolog "fuzz"
    assert_nolog "gh run rerun"
    assert_nolog "check-runs"
    cat "$SANDBOX/full.out"
}

# -----------------------------------------------------------------------

echo "release.sh resume tests ($(basename "$BASH"), $BASH_VERSION)"
BASE_PATH="$PATH"
build_template || { echo "FAIL  fixture setup"; exit 1; }
RESULTS="$ROOT/results"
mkdir -p "$RESULTS"
run_case "bash 3.2 syntax; sourcing runs no flow"         t_syntax_bash32
run_case "no CI/Docker skip paths, no tag deletion"       t_no_skip_paths
run_case "version compare"                                t_version_compare
run_case "release date and notes validation"              t_release_metadata
run_case "release dates prepared at the commit prompt"    t_prepare_release_metadata
run_case "release metadata merge conflict needs review"   t_release_metadata_conflict
run_case ".claude/ tracked or staged is rejected"         t_claude_files
run_case "identity: gh, git user, origin owner"           t_identity
run_case "attribution trailers detected"                  t_ai_attribution
run_case "state file round trip"                          t_state_roundtrip
run_case "tag states"                                     t_tag_states
run_case "re-run after local tag only: pushes it"         t_rerun_after_local_tag_only
run_case "re-run after remote tag: continues"             t_rerun_after_remote_tag
run_case "no tag: create on pinned commit and push"       t_new_tag_created_and_pushed
run_case "tag declined: nothing pushed"                   t_tag_declined_pushes_nothing
run_case "tag on wrong commit: stops, tag untouched"      t_tag_on_wrong_commit_stops
run_case "tag query failure: stops"                       t_tag_query_failure_stops
run_case "registry states published/absent/unknown"       t_registry_states
run_case "preflight versions advance / halt / unknown"    t_preflight_versions
run_case "preflight resume with remote tag"               t_preflight_resume_with_remote_tag
run_case "preflight: tag on wrong commit stops"           t_preflight_wrong_tag_stops
run_case "preflight: newer published version stops"      t_preflight_newer_published_stops
run_case "re-run after one registry published (local)"    t_rerun_after_one_registry_published_local
run_case "registries: wait after release.yml, no re-run"  t_registry_waits_after_release_run
run_case "registry query failing: unknown, not published" t_registry_query_failure_is_unknown
run_case "release.yml run found by tag + commit (real)"  t_release_run_lookup
run_case "preflight tries the run lookup on a release"   t_release_run_lookup_preflight
run_case "release.yml failed: stop with log, re-run once" t_release_run_failed
run_case "Release exists: done only when the run is"      t_release_exists_skips
run_case "done: Arduino pending is not a failure"         t_done_arduino_pending_ok
run_case "PR CI timeout fails, no continue prompt"        t_pr_ci_timeout_fails
run_case "CI on pinned commit required"                   t_commit_ci
run_case "merged tree is the tree CI passed"              t_tested_tree
run_case "required checks match the workflows"            t_required_checks_match_workflows
run_case "GitHub settings: default setup, protection"     t_gh_settings
run_case "hardware answer and one approval up front"     t_hardware_and_approval
run_case "pinned commit recorded from PR merge"           t_pin_release_commit
run_case "pinned tree version and manifests verified"     t_verify_tree_version
run_case "confirm needs an explicit y"                    t_confirm_eof_aborts
run_case "full script re-run when all is published"     t_full_rerun_when_published
run_case "full script: new release, start to published"  t_full_new_release

collect_results

echo ""
echo "release tests: $PASSED passed, $FAILED failed"
[ $FAILED -eq 0 ] || { echo "failed:$FAILED_NAMES"; exit 1; }
