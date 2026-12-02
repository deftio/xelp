#!/usr/bin/env bash
#
# run_release_tests.sh -- resume tests for tools/make_release.sh.
#
# Each case builds a throwaway sandbox: a temp git repo whose "origin" is a
# local bare repository, with stub gh, curl, make, docker, pio and compote
# (and a logging git wrapper) first on PATH.  The case sources
# make_release.sh with MAKE_RELEASE_SOURCED=1 and drives the same state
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
SCRIPT="$REPO/tools/make_release.sh"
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
    for pat in "Continue without CI" "tag -d" "push origin :refs" "--delete \"\$VER_TAG\"" \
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
    rc=0
    ( do_commit_pipeline_changes "$date" < /dev/null ) || rc=$?
    assert_ne "$rc" 0 "date changes require confirmation"
    g diff HEAD --exit-code || die_case "declining preparation must leave files alone"
    do_commit_pipeline_changes "$date" <<< y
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

t_rerun_after_one_registry_published_ci() {
    load_script
    export STUB_PIO_VERSIONS="0.3.5 0.4.0" STUB_IDF_VERSIONS="0.3.5" STUB_ARDUINO_VERSIONS="0.3.5 0.4.0"
    export STUB_GH_RUN="123 completed failure"
    export STUB_GH_JOB_PIO="801 completed success" STUB_GH_JOB_IDF="802 completed failure"
    local rc=0
    do_registries <<< $'y\ny' || rc=$?
    assert_ne "$rc" 0 "IDF still absent after the bounded wait"
    assert_log "gh run view 123 -R deftio/xelp --log-failed"
    assert_log "gh run rerun 123 -R deftio/xelp --failed"
    assert_eq "$(grep -c 'gh run rerun' "$STUB_LOG")" 1 "offered once"
    assert_nolog "pio pkg publish"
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

t_release_workflow_failure_offers_rerun() {
    load_script
    export STUB_GH_RUN="77 completed failure"
    local rc=0
    ( printf 'y\ny\ny\n' | do_wait_release ) > "$SANDBOX/rel.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "no release appears in the stub"
    assert_log "gh run view 77 -R deftio/xelp --log-failed"
    assert_log "gh run rerun 77 -R deftio/xelp --failed"
    assert_nolog "git tag"
    assert_nolog "git push"
    grep -q "publish step failed" "$SANDBOX/rel.out" || die_case "failed log not printed"
}

t_release_exists_skips() {
    load_script
    export STUB_GH_RELEASE_URL="https://github.com/deftio/xelp/releases/tag/v0.4.0"
    do_wait_release < /dev/null || die_case "existing release must be skipped"
    assert_eq "$REG_GITHUB" published
    assert_nolog "gh release create"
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
    # green, real-shaped: passes
    ( do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || { cat "$SANDBOX/ci.out"; die_case "green PR checks"; }
    # one required job still running (gh exits 8): times out, never passes
    fixture_variant pr-checks-green.json '(.[] | select(.name == "arduino")) |= (.bucket = "pending" | .state = "IN_PROGRESS")' "$f"
    rc=0; ( STUB_GH_PR_CHECKS_JSON="$f" STUB_GH_PR_CHECKS_RC=8 do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "pending required check"
    grep -q "Timed out" "$SANDBOX/ci.out" || die_case "no timeout failure"
    grep -q "arduino: pending" "$SANDBOX/ci.out" || die_case "pending job not named"
    # a required job that never started (missing): times out
    fixture_variant pr-checks-green.json 'map(select(.name != "sdk-examples"))' "$f"
    rc=0; ( STUB_GH_PR_CHECKS_JSON="$f" do_wait_pr_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "missing required check"
    grep -q "sdk-examples: missing" "$SANDBOX/ci.out" || die_case "missing job not named"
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
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "arduino")).conclusion = "failure"' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a failed check run fails"
    grep -q "\[arduino\]" "$SANDBOX/ci.out" || die_case "failed job not named"
    # a job outside the list failed: still a failure
    fixture_variant check-runs-green.json '.check_runs += [.check_runs[0] | .name = "extra-job" | .conclusion = "timed_out"]' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "an unlisted failed check fails"
    # a required job skipped: fails
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "sdk-examples")).conclusion = "skipped"' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "a skipped required check fails"
    grep -q "sdk-examples: skipped" "$SANDBOX/ci.out" || die_case "skipped job not named"
    # a required job still running: times out
    fixture_variant check-runs-green.json '(.check_runs[] | select(.name == "Analyze (actions)")) |= (.status = "in_progress" | .conclusion = null | .completed_at = null)' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "running checks time out"
    grep -q "Analyze (actions): pending" "$SANDBOX/ci.out" || die_case "running job not named"
    # a required job missing (only the unrelated CodeQL run reported): times out
    fixture_variant check-runs-green.json '.check_runs |= map(select(.name == "CodeQL")) | .total_count = 1' "$f"
    rc=0; ( STUB_GH_CHECKRUNS_JSON="$f" do_wait_commit_ci < /dev/null ) > "$SANDBOX/ci.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "missing required checks"
    grep -q "build-and-test (ubuntu-latest, gcc): missing" "$SANDBOX/ci.out" || die_case "missing job not named"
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
    fixture_variant required-status-checks.json '.contexts -= ["arduino"]' "$f"
    rc=0; STUB_GH_PROTECTION_JSON="$f" bash "$chk" deftio/xelp > "$SANDBOX/gs.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "required job missing from protection"
    grep -q "^ *arduino$" "$SANDBOX/gs.out" || die_case "missing job not named"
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

# Release evidence: the gate is credited (verified_sha) only with the full
# fuzz budget, and the hardware answer is recorded either way.  A remote
# tag no longer skips these steps (t_no_skip_paths checks the old text).
t_release_evidence() {
    load_script
    STATE_DIR="$RELEASE_STATE_DIR"
    mkdir -p tools
    printf '#!/bin/bash\nmkdir -p build && echo "t,a,b" > build/sizes.csv\n' > tools/crossbuild.sh
    g add tools/crossbuild.sh && g commit -q -m "crossbuild stub"
    PINNED_SHA=$(g rev-parse HEAD)
    WT="$SANDBOX/wt"
    g worktree add -q --detach "$WT" "$PINNED_SHA" || die_case "worktree"
    mkdir -p "$WT/build/linksize" && echo "c-this flash=1" > "$WT/build/linksize/report.txt"
    local rc rec="$STATE_DIR/candidate-0.4.0.txt"
    : > "$STUB_LOG"
    rc=0; ( FUZZ_RELEASE_TIME=60 do_verify_candidate ) > "$SANDBOX/v.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "short fuzz run must not credit the release"
    assert_log "FUZZ_RELEASE_TIME=60"
    grep -q "release_gate: NOT CREDITED" "$rec" || die_case "record does not say not credited"
    assert_eq "$(state_get verified_sha)" "" "verified_sha after a short run"
    rc=0; ( FUZZ_RELEASE_TIME=abc do_verify_candidate ) > "$SANDBOX/v.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "non-numeric fuzz time"
    ( do_verify_candidate ) > "$SANDBOX/v.out" 2>&1 || { cat "$SANDBOX/v.out"; die_case "full budget"; }
    assert_log "FUZZ_RELEASE_TIME=1800"
    grep -q "release_gate: credited" "$rec" || die_case "record does not say credited"
    assert_eq "$(state_get verified_sha)" "$PINNED_SHA" "verified_sha after the full run"
    rc=0; ( printf 'n\nn\n' | do_hardware_confirm ) > "$SANDBOX/h.out" 2>&1 || rc=$?
    assert_ne "$rc" 0 "no hardware and no waiver aborts"
    assert_eq "$(state_get hardware_sha)" "" "hardware_sha after abort"
    ( printf 'n\ny\n' | do_hardware_confirm ) > "$SANDBOX/h.out" 2>&1 || die_case "waiver accepted"
    grep -q "hardware: WAIVED by maintainer" "$rec" || die_case "waiver not recorded"
    assert_eq "$(state_get hardware_sha)" "$PINNED_SHA" "hardware_sha after waiver"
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
    sed "s/0\.4\.0/$v/g" CHANGELOG.md > CHANGELOG.tmp && mv CHANGELOG.tmp CHANGELOG.md
    printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    verify_tree_version "$(pwd)" "$v" || die_case "matching tree"
    printf '<h2>v%s (unreleased)</h2>\n' "$v" > pages/releases.html
    if verify_tree_version "$(pwd)" "$v" >/dev/null; then die_case "pinned release page must be dated"; fi
    printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    printf 'version=0.0.1\n' > library.properties
    if verify_tree_version "$(pwd)" "$v" > /dev/null; then die_case "manifest mismatch must fail"; fi
}

t_confirm_eof_aborts() {
    load_script
    local rc=0
    ( confirm "Go?" < /dev/null ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "EOF must not authorize"
    rc=0; ( printf '\n' | confirm "Go?" ) > /dev/null 2>&1 || rc=$?
    assert_ne "$rc" 0 "bare Enter must not authorize"
    ( printf 'y\n' | confirm "Go?" ) > /dev/null 2>&1 || die_case "'y' authorizes"
}

# Full script (main flow), sandboxed: everything already done -> the re-run
# verifies and reports, with no outward action and no prompt (stdin closed).
t_full_rerun_when_published() {
    mkdir -p tools src
    cp "$SCRIPT" "$REPO/tools/check_published_versions.sh" "$REPO/tools/extract_version.c" \
       "$REPO/tools/release-required-checks.txt" "$REPO/tools/gh-settings-check.sh" \
       "$REPO/tools/release_metadata.py" tools/
    cp "$REPO"/src/*.h src/
    local v sha rc=0
    v=$(gcc tools/extract_version.c -Isrc -o "$SANDBOX/ev" && "$SANDBOX/ev" | sed -n 's/^version: "\(.*\)"/\1/p')
    printf '{\n    "version": "%s"\n}\n' "$v" > library.json
    printf 'version=%s\n' "$v" > library.properties
    printf 'version: "%s"\n' "$v" > idf_component.yml
    printf '# Changelog\n\n## [%s] - 2026-12-01\n\n- new\n' "$v" > CHANGELOG.md
    mkdir -p pages && printf '<h2>v%s (2026-12-01)</h2>\n' "$v" > pages/releases.html
    g add -A && g commit -q -m "Release $v (#40)" && g push -q origin master
    sha=$(g rev-parse HEAD)
    g tag -a "v$v" -m "Release $v" "$sha" && g push -q origin "refs/tags/v$v"
    printf 'pr=40\npinned_sha=%s\nverified_sha=%s\nhardware_sha=%s\n' "$sha" "$sha" "$sha" > "$RELEASE_STATE_DIR/state-$v"
    export STUB_PUBLISH_VERSION="$v"
    export STUB_PIO_VERSIONS="0.3.5 $v" STUB_IDF_VERSIONS="0.3.5 $v" STUB_ARDUINO_VERSIONS="0.3.5"
    export STUB_GH_RELEASES="v0.3.5 v$v" STUB_GH_RELEASE_URL="https://github.com/deftio/xelp/releases/tag/v$v"
    : > "$STUB_LOG"
    bash tools/make_release.sh < /dev/null > "$SANDBOX/full.out" 2>&1 || rc=$?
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

# -----------------------------------------------------------------------

echo "make_release.sh resume tests ($(basename "$BASH"), $BASH_VERSION)"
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
run_case "re-run after one registry published (CI job)"   t_rerun_after_one_registry_published_ci
run_case "registry query failing: unknown, not published" t_registry_query_failure_is_unknown
run_case "release.yml failed: log + rerun --failed"       t_release_workflow_failure_offers_rerun
run_case "GitHub Release exists: skipped"                 t_release_exists_skips
run_case "done: Arduino pending is not a failure"         t_done_arduino_pending_ok
run_case "PR CI timeout fails, no continue prompt"        t_pr_ci_timeout_fails
run_case "CI on pinned commit required"                   t_commit_ci
run_case "required checks match the workflows"            t_required_checks_match_workflows
run_case "GitHub settings: default setup, protection"     t_gh_settings
run_case "release gate credited only with full evidence"  t_release_evidence
run_case "pinned commit recorded from PR merge"           t_pin_release_commit
run_case "pinned tree version and manifests verified"     t_verify_tree_version
run_case "confirm needs an explicit y"                    t_confirm_eof_aborts
run_case "full script re-run when all is published"     t_full_rerun_when_published

collect_results

echo ""
echo "release tests: $PASSED passed, $FAILED failed"
[ $FAILED -eq 0 ] || { echo "failed:$FAILED_NAMES"; exit 1; }
