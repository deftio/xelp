#!/usr/bin/env bash
#
# tools/release.sh -- release xelp: one command, one approval.
#
#   ./tools/release.sh            release the version in src/xelp.h
#   ./tools/release.sh --yes      the same, with no prompt at all
#   ./tools/release.sh --validate local CI only (no git, no network)
#   ./tools/release.sh --help
#
# Before running (the release content is the only manual work):
#   1. Bump XELP_VERSION in src/xelp.h (the single source of truth).
#   2. Add "## [X.Y.Z] - unreleased" notes to CHANGELOG.md and
#      "<h2>vX.Y.Z (unreleased)</h2>" to pages/releases.html.
#   3. Commit on a branch (not master), and run this script from it.
#
# What it does, in order (each step checks its state first, so running the
# same command again after any failure resumes where it stopped):
#   preflight  gh account, git identity and origin owner are deftio; GitHub
#              settings; no .claude/ files; tags and published versions;
#              the release.yml run lookup works on the last release.
#   sync       manifests (library.json, library.properties,
#              idf_component.yml, CMakeLists.txt), README/pages badges, size tables from the
#              Docker cross-build, release dates.
#   local CI   make validate (strict build, lint, every test, 100% line
#              coverage) and make m0-check (Cortex-M0 links); the
#              cross-build above compiles every target.
#   PR         commits the generated files, pushes the branch, opens the
#              release PR and waits for GitHub CI (ci-ok and CodeQL).
#   approval   the one prompt: hardware checks done or waived, and go.
#   publish    squash-merge, check the merged tree is the one CI passed,
#              tag vX.Y.Z, wait for release.yml (GitHub Release, PlatformIO,
#              ESP-IDF) and the registries; Arduino indexes the tag hourly.
#
# Nothing is merged, tagged or published before the approval.  The script
# never deletes or moves a tag and never adds attribution trailers.
#
# Needs: gcc, make, python3, curl, jq, gh (logged in as deftio), Docker
# running.  Full documentation: tools/release.md.  Resume state and logs:
# .git/xelp-release/.  Tests: make tests-release (tests/release/).
#
# Bash 3.2 compatible (macOS /bin/bash).

set -euo pipefail

# -----------------------------------------------------------------------
# Settings
# -----------------------------------------------------------------------

RELEASE_OWNER="deftio"            # GitHub account and git identity for xelp
POLL_SECS="${RELEASE_POLL_SECS:-30}"
POLL_MAX="${RELEASE_POLL_MAX:-40}"
QUERY_RETRIES="${RELEASE_QUERY_RETRIES:-3}"
QUERY_RETRY_SECS="${RELEASE_QUERY_RETRY_SECS:-10}"
QUERY_TIMEOUT="${RELEASE_QUERY_TIMEOUT:-120}"

PIO_URL="https://api.registry.platformio.org/v3/packages/deftio/library/xelp"
IDF_URL="https://components.espressif.com/api/components/deftio/xelp"
ARDUINO_URL="https://downloads.arduino.cc/libraries/library_index.json.gz"

# Generated files eligible for automatic conflict resolution. Release dates
# are also committed by the tool, but conflicts in their files need review.
# The size step also writes this release's snapshot, dev/sizes/xelp-X.Y.Z-sizes.json
# (size_snapshot below); any other change in dev/sizes/ is the developer's.
PIPELINE_FILES="README.md pages/index.html library.json library.properties idf_component.yml CMakeLists.txt"
# Pipeline files that also hold build logic: committed by the tool, but a
# merge conflict in them needs review instead of keeping ours.
PIPELINE_REVIEW_FILES="CMakeLists.txt"
RELEASE_METADATA_FILES=(CHANGELOG.md pages/releases.html)
RELEASE_METADATA_TOOL="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/release_metadata.py"

STEP=0
MODE="full"
# Set once the maintainer approves the release (after CI passes); every
# later confirm() then proceeds without stopping.  --yes approves up front.
RELEASE_APPROVED=no
AUTO_YES=no
BRANCH=""
ON_MASTER=false
PR_NUM=""
VER_STRING=""
VER_TAG=""
VER_HEX=""
REPO_SLUG=""
PINNED_SHA=""
STATE_DIR="${RELEASE_STATE_DIR:-}"
WT=""
LOG_FILE="${LOG_FILE:-}"
REG_GITHUB="unknown"
REG_PIO="unknown"
REG_IDF="unknown"
REG_ARDUINO="unknown"

# -----------------------------------------------------------------------
# Helpers
# -----------------------------------------------------------------------

step_header() {
    STEP=$((STEP + 1))
    echo ""
    echo "===[ Step $STEP: $1 ]==="
}

# Explicit confirmation: only "y"/"yes" continues.  Enter, EOF or anything
# else aborts, so a non-interactive run can never authorize an outward step.
# ask_yn PROMPT: 0 on an explicit y, 1 on anything else; EOF aborts.
ask_yn() {
    local answer=""
    echo ""
    if ! read -r -p "  $1 [y/N] " answer; then
        echo ""
        echo "  No answer (EOF). Aborted."
        exit 1
    fi
    case "$answer" in [Yy]|[Yy][Ee][Ss]) return 0 ;; *) return 1 ;; esac
}

confirm() {
    local prompt="${1:-Continue?}" answer=""
    echo ""
    if [ "$RELEASE_APPROVED" = yes ]; then
        echo "  $prompt -> yes (approved)"
        return 0
    fi
    if ! read -r -p "  $prompt [y/N] " answer; then
        echo ""
        echo "  No answer (EOF). Aborted."
        exit 1
    fi
    case "$answer" in
        [Yy]|[Yy][Ee][Ss]) return 0 ;;
        *)
            echo "  Aborted by user. Re-run to continue from this step."
            exit 1
            ;;
    esac
}

fail() {
    echo "" >&2
    echo "  FAIL: $1" >&2
    echo "" >&2
    echo "  The release pipeline stopped at step $STEP." >&2
    echo "  Fix the issue above and re-run: bash tools/release.sh${MODE_ARG:-}" >&2
    echo "  Re-running resumes from the recorded state." >&2
    [ -n "$LOG_FILE" ] && echo "  Log: $LOG_FILE" >&2
    exit 1
}

pass() {
    echo "  PASS: $1"
}

# Print a command before running it so the user sees exactly what executes.
run_cmd() {
    echo "  \$ $*"
    "$@"
}

require_tool() {
    command -v "$1" >/dev/null 2>&1 || fail "$1 not found.
  Install: $2"
}

poll_sleep() {
    [ "$POLL_SECS" -gt 0 ] && sleep "$POLL_SECS"
    return 0
}

# -----------------------------------------------------------------------
# Version helpers
# -----------------------------------------------------------------------

is_semver() {
    echo "$1" | grep -qE '^[0-9]+\.[0-9]+\.[0-9]+$'
}

# ver_cmp A B -> prints -1, 0 or 1
ver_cmp() {
    awk -v a="$1" -v b="$2" 'BEGIN {
        split(a, x, "."); split(b, y, ".");
        for (i = 1; i <= 3; i++) {
            if (x[i] + 0 < y[i] + 0) { print -1; exit }
            if (x[i] + 0 > y[i] + 0) { print 1; exit }
        }
        print 0 }'
}

# -----------------------------------------------------------------------
# Resume state: key=value lines in $STATE_DIR/state-X.Y.Z
# -----------------------------------------------------------------------

state_init() {
    if [ -z "$STATE_DIR" ]; then
        local gd
        gd=$(git rev-parse --git-common-dir)
        STATE_DIR="$(cd "$gd" && pwd)/xelp-release"
    fi
    mkdir -p "$STATE_DIR"
}

state_file() {
    echo "$STATE_DIR/state-$VER_STRING"
}

state_get() {
    local f
    f=$(state_file)
    [ -f "$f" ] || return 0
    sed -n "s/^$1=//p" "$f" | tail -1
}

state_set() {
    local f tmp
    f=$(state_file)
    mkdir -p "$STATE_DIR"
    touch "$f"
    tmp="$f.tmp.$$"
    grep -v "^$1=" "$f" > "$tmp" || true
    echo "$1=$2" >> "$tmp"
    mv "$tmp" "$f"
}

# -----------------------------------------------------------------------
# Preflight checks (return non-zero with a message; callers fail)
# -----------------------------------------------------------------------

# owner/name from the raw origin URL (not rewritten by insteadOf).
origin_slug() {
    git config --get remote.origin.url 2>/dev/null \
        | sed -e 's#^.*github\.com[:/]##' -e 's#\.git$##' -e 's#/$##'
}

check_identity() {
    local login name email slug owner ok=0
    if ! login=$(gh api user --jq .login 2>/dev/null) || [ -z "$login" ]; then
        echo "  Could not query the gh account (gh api user). Check: gh auth status"
        return 1
    fi
    name=$(git config user.name 2>/dev/null || true)
    email=$(git config user.email 2>/dev/null || true)
    slug=$(origin_slug)
    owner="${slug%%/*}"
    echo "  gh account:     $login"
    echo "  git user.name:  ${name:-<unset>} <${email:-unset}>"
    echo "  origin:         ${slug:-<none>}"
    [ "$login" = "$RELEASE_OWNER" ] || { echo "  gh account is '$login', expected '$RELEASE_OWNER' (gh auth switch -u $RELEASE_OWNER)"; ok=1; }
    [ "$name" = "$RELEASE_OWNER" ] || { echo "  git user.name is '$name', expected '$RELEASE_OWNER' (git config --local user.name ...)"; ok=1; }
    [ "$owner" = "$RELEASE_OWNER" ] || { echo "  origin owner is '$owner', expected '$RELEASE_OWNER'"; ok=1; }
    if [ $ok -ne 0 ]; then
        echo "  Identity does not match the entity that owns this repository."
        echo "  Stop and confirm the right account before releasing."
        return 1
    fi
    REPO_SLUG="$slug"
    return 0
}

release_metadata() {
    python3 "$RELEASE_METADATA_TOOL" "$@"
}
RELEASE_VERIFY="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/release_verify.sh"

check_claude_files() {
    local tracked staged
    tracked=$(git ls-files .claude 2>/dev/null || true)
    staged=$(git diff --cached --name-only 2>/dev/null | grep '^\.claude/' || true)
    if [ -n "$tracked" ] || [ -n "$staged" ]; then
        echo "  .claude/ files must never be in the repository:"
        # shellcheck disable=SC2001
        [ -n "$tracked" ] && echo "$tracked" | sed 's/^/    tracked: /'
        # shellcheck disable=SC2001
        [ -n "$staged" ] && echo "$staged" | sed 's/^/    staged:  /'
        echo "  Untrack with: git rm --cached -r .claude  (keeps the local copy)"
        return 1
    fi
    if ! git check-ignore -q .claude/settings.json 2>/dev/null; then
        echo "  .gitignore does not ignore the whole .claude/ directory. Add '.claude/'."
        return 1
    fi
    return 0
}

# has_ai_attribution REV -> 0 if the commit message carries a co-author or
# "Generated with" line.  Release commits carry the maintainer alone.
has_ai_attribution() {
    git log -1 --format=%B "$1" 2>/dev/null \
        | grep -qiE '^[[:space:]]*co-authored-by:|^[^[:alnum:]]*generated with'
}

# -----------------------------------------------------------------------
# Published versions: query_versions CHANNEL
#   prints one version per line; returns 0 on a successful query (an empty
#   list is confirmed absence) and 1 when the query failed (unknown).
# -----------------------------------------------------------------------

parse_versions() {
    python3 - "$1" "$2" <<'PY'
import sys, json, gzip
kind, path = sys.argv[1], sys.argv[2]
raw = open(path, 'rb').read()
if raw[:2] == b'\x1f\x8b':
    raw = gzip.decompress(raw)
d = json.loads(raw.decode('utf-8'))
vs = []
if kind == 'pio':
    vs = [v.get('name') for v in d.get('versions', []) or []]
    latest = (d.get('version') or {}).get('name')
    if latest:
        vs.append(latest)
elif kind == 'idf':
    vs = [v.get('version') for v in d.get('versions', []) or []]
elif kind == 'arduino':
    vs = [l.get('version') for l in d.get('libraries', []) if l.get('name') == 'xelp']
for v in sorted(set(x for x in vs if x)):
    print(v)
PY
}

registry_url() {
    case "$1" in
        pio)     echo "$PIO_URL" ;;
        idf)     echo "$IDF_URL" ;;
        arduino) echo "$ARDUINO_URL" ;;
    esac
}

query_versions() {
    local ch="$1" out tmp code
    case "$ch" in
        github)
            out=$(gh release list -R "$REPO_SLUG" --limit 200 --json tagName --jq '.[].tagName' 2>/dev/null) || return 1
            echo "$out" | sed -n 's/^v//p'
            ;;
        tags)
            out=$(git ls-remote --tags origin 2>/dev/null) || return 1
            echo "$out" | awk '{print $2}' | sed -n 's#^refs/tags/v\([0-9][0-9.]*\)$#\1#p'
            ;;
        pio|idf|arduino)
            tmp=$(mktemp "${TMPDIR:-/tmp}/xelp-release-query.XXXXXX")
            if ! code=$(curl -sS -L --max-time "$QUERY_TIMEOUT" -o "$tmp" -w '%{http_code}' "$(registry_url "$ch")" 2>/dev/null); then
                rm -f "$tmp"
                return 1
            fi
            case "$code" in
                200)
                    if ! parse_versions "$ch" "$tmp"; then rm -f "$tmp"; return 1; fi ;;
                404)
                    # Package not registered: confirmed absence for PIO and
                    # IDF; the Arduino index itself must always exist.
                    if [ "$ch" = "arduino" ]; then rm -f "$tmp"; return 1; fi ;;
                *)
                    rm -f "$tmp"; return 1 ;;
            esac
            rm -f "$tmp"
            ;;
        *) return 1 ;;
    esac
    return 0
}

query_versions_retry() {
    local i=1 out
    while [ $i -le "$QUERY_RETRIES" ]; do
        if out=$(query_versions "$1"); then
            [ -n "$out" ] && echo "$out"
            return 0
        fi
        [ $i -lt "$QUERY_RETRIES" ] && [ "$QUERY_RETRY_SECS" -gt 0 ] && sleep "$QUERY_RETRY_SECS"
        i=$((i + 1))
    done
    return 1
}

# registry_state CHANNEL VER -> published | absent | unknown
registry_state() {
    local vs
    if ! vs=$(query_versions_retry "$1"); then
        echo unknown
        return 0
    fi
    if printf '%s\n' "$vs" | grep -qxF "$2"; then
        echo published
    else
        echo absent
    fi
}

# check_channel_versions CHANNEL VER RESUMABLE(yes|no)
#   0 = VER advances the channel (or equals it on a valid resume)
#   1 = halt: newer version published, or VER already published without the
#       pinned tag
#   2 = halt: query failed, state unknown
check_channel_versions() {
    local ch="$1" ver="$2" resumable="$3" vs v c newer="" equal=no latest=""
    if ! vs=$(query_versions_retry "$ch"); then
        echo "  $ch: query failed -- state unknown (not treated as absent)."
        return 2
    fi
    for v in $vs; do
        is_semver "$v" || continue
        c=$(ver_cmp "$v" "$ver")
        [ "$c" = "1" ] && newer="$v"
        [ "$c" = "0" ] && equal=yes
        if [ -z "$latest" ] || [ "$(ver_cmp "$v" "$latest")" = "1" ]; then latest="$v"; fi
    done
    if [ -n "$newer" ]; then
        echo "  $ch: newer version $newer is already published (releasing $ver)."
        return 1
    fi
    if [ "$equal" = yes ]; then
        if [ "$resumable" = yes ]; then
            echo "  $ch: $ver present -- valid resume, tag v$ver is on the pinned commit."
            return 0
        fi
        echo "  $ch: $ver is already published but tag v$ver is not on a pinned release commit."
        echo "        Bump XELP_VERSION in src/xelp.h for a new release."
        return 1
    fi
    echo "  $ch: latest ${latest:-none}; $ver advances it."
    return 0
}

# preflight_versions VER RESUMABLE -> 0 ok, 1 conflict, 2 unknown
preflight_versions() {
    local ch rc worst=0
    for ch in tags github pio idf arduino; do
        rc=0
        check_channel_versions "$ch" "$1" "$2" || rc=$?
        if [ $rc -eq 1 ]; then worst=1; fi
        if [ $rc -eq 2 ] && [ $worst -eq 0 ]; then worst=2; fi
    done
    return $worst
}

# -----------------------------------------------------------------------
# Tag state: tag_state TAG PINNED_SHA
#   prints "STATE LOCAL_SHA REMOTE_SHA" ("-" for none), STATE one of
#   none | local-only | remote | conflict | query-failed
# -----------------------------------------------------------------------

tag_state() {
    local tag="$1" pinned="$2" lsha rsha out st
    lsha=$(git rev-parse -q --verify "refs/tags/$tag^{commit}" 2>/dev/null || true)
    if ! out=$(git ls-remote --tags origin 2>/dev/null); then
        echo "query-failed ${lsha:--} -"
        return 0
    fi
    rsha=$(echo "$out" | awk -v r="refs/tags/$tag^{}" '$2 == r { print $1 }')
    [ -n "$rsha" ] || rsha=$(echo "$out" | awk -v r="refs/tags/$tag" '$2 == r { print $1 }')
    if [ -z "$lsha" ] && [ -z "$rsha" ]; then
        st=none
    elif [ -n "$lsha" ] && [ "$lsha" != "$pinned" ]; then
        st=conflict
    elif [ -n "$rsha" ] && [ "$rsha" != "$pinned" ]; then
        st=conflict
    elif [ -n "$rsha" ]; then
        st=remote
    else
        st=local-only
    fi
    echo "$st ${lsha:--} ${rsha:--}"
}

# -----------------------------------------------------------------------
# Step: extract version
# -----------------------------------------------------------------------

do_extract_version() {
    step_header "Extract version from xelp.h"

    mkdir -p build
    run_cmd gcc tools/extract_version.c -Isrc -o build/extract_version \
        || fail "Could not compile extract_version.c."
    run_cmd build/extract_version build/xelp_version.yaml \
        || fail "extract_version failed to write build/xelp_version.yaml."

    VER_HEX=$(sed -n 's/^version_hex: "\(.*\)"/\1/p' build/xelp_version.yaml)
    VER_STRING=$(sed -n 's/^version: "\(.*\)"/\1/p' build/xelp_version.yaml)
    VER_TAG=$(sed -n 's/^tag: "\(.*\)"/\1/p' build/xelp_version.yaml)

    [ -n "$VER_STRING" ] || fail "No version string in build/xelp_version.yaml."
    is_semver "$VER_STRING" || fail "Version '$VER_STRING' is not X.Y.Z."

    echo "  Version: $VER_STRING ($VER_HEX)"
    echo "  Tag:     $VER_TAG"
}

# verify_tree_version DIR VER -> xelp.h, manifests and release notes in DIR
# agree on VER.  The same check runs in CI (package job) and release.yml.
verify_tree_version() {
    bash "$RELEASE_VERIFY" "$1" "$2"
}

# -----------------------------------------------------------------------
# Step: preflight
# -----------------------------------------------------------------------

do_preflight() {
    step_header "Preflight: identity, GitHub settings, .claude/, tags, published versions"

    check_identity || fail "Identity check failed."
    pass "gh account, git identity and origin owner are $RELEASE_OWNER."

    bash "$GH_SETTINGS_CHECK" "$REPO_SLUG" \
        || fail "GitHub settings would make CI fail or block the merge (see above)."
    pass "CodeQL default setup is off; branch protection requires the release's CI jobs."

    check_claude_files || fail ".claude/ check failed."
    pass "No tracked or staged .claude/ files."

    check_release_run_lookup || fail "The release.yml run lookup does not work against real data."
    pass "release.yml runs can be found for a published tag."

    state_init
    PINNED_SHA=$(state_get pinned_sha)
    PR_NUM=$(state_get pr)
    echo "  State file: $(state_file)"
    if [ -n "$PINNED_SHA" ]; then
        echo "  Resuming: pinned release commit $PINNED_SHA"
    elif [ -n "$PR_NUM" ]; then
        echo "  Resuming: release PR #$PR_NUM"
    else
        echo "  New release (no recorded state)."
    fi

    local st lsha rsha resumable=no rc=0
    read -r st lsha rsha <<EOF
$(tag_state "$VER_TAG" "$PINNED_SHA")
EOF
    case "$st" in
        query-failed)
            fail "Could not list tags on origin (git ls-remote --tags origin).
  The tag state is unknown; re-run when origin is reachable." ;;
        conflict)
            fail "Tag $VER_TAG already exists on a commit that is not the pinned release commit.
  local:  $lsha
  origin: $rsha
  pinned: ${PINNED_SHA:-<none recorded>}
  The script never moves or deletes a tag.  If $VER_TAG was released
  from that commit, bump XELP_VERSION.  If it is the intended candidate
  and only the state was lost, record it with:
    echo pinned_sha=<sha> >> $(state_file)" ;;
        local-only|remote)
            resumable=yes
            echo "  Tag $VER_TAG: $st on the pinned commit." ;;
        none)
            echo "  Tag $VER_TAG: not created yet." ;;
    esac

    preflight_versions "$VER_STRING" "$resumable" || rc=$?
    case $rc in
        0) pass "Version $VER_STRING is consistent with every published channel." ;;
        1) fail "A channel already has $VER_STRING or a newer version (see above)." ;;
        *) fail "A version query failed; published state unknown (see above).
  Re-run when the registry is reachable." ;;
    esac
}

# -----------------------------------------------------------------------
# Step: sync manifests and badges
# -----------------------------------------------------------------------

do_sync_manifests() {
    step_header "Sync version in library.json, library.properties, idf_component.yml, CMakeLists.txt"

    local ver="$VER_STRING"

    if [ -f library.json ]; then
        local cur_lj
        cur_lj=$(python3 -c "import json; print(json.load(open('library.json'))['version'])" 2>/dev/null || true)
        if [ "$cur_lj" = "$ver" ]; then
            pass "library.json already at $ver"
        else
            echo "  library.json: $cur_lj -> $ver"
            python3 -c "
import json, pathlib
p = pathlib.Path('library.json')
d = json.loads(p.read_text())
d['version'] = '$ver'
p.write_text(json.dumps(d, indent=4) + '\n')
"
            pass "library.json updated to $ver"
        fi
    fi

    if [ -f library.properties ]; then
        local cur_lp
        cur_lp=$(sed -n 's/^version=//p' library.properties)
        if [ "$cur_lp" = "$ver" ]; then
            pass "library.properties already at $ver"
        else
            echo "  library.properties: $cur_lp -> $ver"
            sed -i.bak "s/^version=.*/version=$ver/" library.properties
            rm -f library.properties.bak
            pass "library.properties updated to $ver"
        fi
    fi

    if [ -f idf_component.yml ]; then
        local cur_idf
        cur_idf=$(sed -n 's/^version: "\(.*\)"/\1/p' idf_component.yml)
        if [ "$cur_idf" = "$ver" ]; then
            pass "idf_component.yml already at $ver"
        else
            echo "  idf_component.yml: $cur_idf -> $ver"
            sed -i.bak "s/^version: \".*\"/version: \"$ver\"/" idf_component.yml
            rm -f idf_component.yml.bak
            pass "idf_component.yml updated to $ver"
        fi
    fi

    if [ -f CMakeLists.txt ]; then
        local cur_cm
        cur_cm=$(sed -n 's/^    VERSION \([0-9][0-9.]*\)$/\1/p' CMakeLists.txt)
        if [ "$cur_cm" = "$ver" ]; then
            pass "CMakeLists.txt already at $ver"
        else
            echo "  CMakeLists.txt: $cur_cm -> $ver"
            sed -i.bak "s/^    VERSION [0-9][0-9.]*$/    VERSION $ver/" CMakeLists.txt
            rm -f CMakeLists.txt.bak
            pass "CMakeLists.txt updated to $ver"
        fi
    fi
}

do_update_badges() {
    step_header "Update version badges in README.md and pages/index.html"
    [ -f build/xelp_version.yaml ] || fail "build/xelp_version.yaml not found."
    run_cmd python3 tools/update_badges.py
    pass "Badges updated."
}

# -----------------------------------------------------------------------
# Step: local gates (make check + Docker cross-build).  No skip paths.
# -----------------------------------------------------------------------

require_docker() {
    require_tool docker "Docker Desktop: https://docs.docker.com/desktop/ (brew install --cask docker)"
    docker info >/dev/null 2>&1 || fail "Docker is installed but the daemon is not running.
  Start Docker Desktop and re-run."
}


# The size snapshot this release's size step writes (tools/update_sizes.sh).
size_snapshot() { echo "dev/sizes/xelp-$VER_STRING-sizes.json"; }

# Size tables come from the Docker cross-build, so they cannot be made in
# CI and committed back; they are the one build step the release runs here.
do_sizes() {
    step_header "Size tables from the Docker cross-build"
    require_docker
    run_cmd bash tools/crossbuild.sh || fail "Docker cross-build failed."
    [ -f build/sizes.csv ] || fail "Cross-build did not produce build/sizes.csv."
    run_cmd bash tools/update_sizes.sh || fail "update_sizes.sh failed."
    [ -f "$(size_snapshot)" ] || fail "update_sizes.sh did not write $(size_snapshot)."
    pass "Size tables and $(size_snapshot) updated from build/sizes.csv."
}

# -----------------------------------------------------------------------
# Step: the questions, all at the start
# -----------------------------------------------------------------------

# The one prompt, after local and GitHub CI have passed: hardware checks
# (the one thing CI cannot run) done or waived, and go.  The answer is
# recorded in the state file.  --yes records the hardware checks as waived.
approve_release() {
    [ "$RELEASE_APPROVED" = yes ] && return 0
    step_header "Approve release $VER_STRING"
    echo "  Local CI and GitHub CI passed. Approving does all of this, without stopping:"
    echo "    - squash-merge the release PR, tag $VER_TAG on the merge commit"
    echo "    - GitHub Release, PlatformIO and ESP-IDF (release.yml);"
    echo "      the Arduino Library Manager indexes the tag within about an hour"
    echo "  Hardware checks (CI cannot run these): README transcripts; ESP32-S3"
    echo "  USB + BLE (make hw-esp32s3); ESP-IDF example; Arduino serial on AVR and"
    echo "  RP2040; Pico SDK."
    local answer="" hw
    if [ "$AUTO_YES" = yes ]; then
        answer=w
        echo "  --yes: approved; hardware checks recorded as waived."
    else
        echo ""
        if ! read -r -p "  Release xelp $VER_STRING? [d]one with hardware checks / [w]aive them / anything else aborts: " answer; then
            echo ""; echo "  No answer (EOF). Aborted; nothing was merged or published."; exit 1
        fi
    fi
    case "$answer" in
        [Dd]|[Dd][Oo][Nn][Ee]) hw="done" ;;
        [Ww]|[Ww][Aa][Ii][Vv][Ee]) hw="WAIVED" ;;
        *) echo "  Aborted; nothing was merged or published. Re-run to resume."; exit 1 ;;
    esac
    state_set hardware "$hw $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
    RELEASE_APPROVED=yes
    pass "Approved (hardware checks: $hw)."
}

# Local CI on the release tree, before anything is pushed: the same strict
# build, lint and tests as GitHub CI's build-and-test job, and the Cortex-M0
# links.  The cross-build in do_sizes already compiled every target.
do_local_ci() {
    step_header "Local CI: make validate, make m0-check"
    run_cmd make validate || fail "make validate failed. Fix it and re-run."
    run_cmd make m0-check || fail "make m0-check failed. Fix it and re-run."
    pass "Local CI passed."
}

# -----------------------------------------------------------------------
# Step: commit pipeline changes
# -----------------------------------------------------------------------

plan_release_metadata() {
    local proposed status
    status=$(git status --porcelain -- "${RELEASE_METADATA_FILES[@]}") || return 1
    [ -z "$status" ] || fail "Commit the release notes and release page before preparing the date."
    proposed=$(release_metadata plan . "$VER_STRING") || fail "Release metadata is not ready."
    if [ -n "$proposed" ] && $ON_MASTER; then
        fail "Start from a release branch to date the release notes in a PR."
    fi
    printf '%s' "$proposed"
}

do_commit_pipeline_changes() {
    step_header "Commit pipeline-generated changes"

    local release_date="${1:-}" status generated
    # -uall lists a new snapshot by its path, not as an untracked dev/ directory.
    status=$(git status --porcelain -uall)
    generated="$PIPELINE_FILES $(size_snapshot)"
    if [ -z "$status" ] && [ -z "$release_date" ]; then
        pass "Working tree is clean -- nothing to commit."
        return 0
    fi

    local unexpected="" to_commit="" line file known found
    while IFS= read -r line && [ -n "$line" ]; do
        file="${line:3}"
        found=false
        for known in $generated; do
            if [ "$file" = "$known" ]; then found=true; break; fi
        done
        if $found; then
            to_commit="$to_commit $file"
        else
            unexpected="$unexpected $file"
        fi
    done <<< "$status"

    if [ -n "$unexpected" ]; then
        echo ""
        echo "  Unexpected uncommitted files:"
        for f in $unexpected; do echo "    $f"; done
        fail "Commit or stash these files before running the release pipeline.
  Only pipeline-generated files ($generated) are auto-committed."
    fi

    if [ -n "$to_commit" ]; then
        echo "  Modified by pipeline:"
        for f in $to_commit; do echo "    $f"; done
    fi
    if [ -n "$release_date" ]; then
        echo "  Set the $VER_STRING release date to $release_date in ${RELEASE_METADATA_FILES[*]}."
    fi

    if [ -n "$release_date" ]; then
        release_metadata stamp . "$VER_STRING" --date "$release_date" \
            || fail "Could not set the release date."
        run_cmd git add -- "${RELEASE_METADATA_FILES[@]}"
    fi
    if [ -n "$to_commit" ]; then
        # shellcheck disable=SC2086
        run_cmd git add -- $to_commit
    fi
    check_claude_files || fail ".claude/ files are staged."
    run_cmd git commit -m "prepare release metadata for $VER_STRING"
    if has_ai_attribution HEAD; then
        fail "The pipeline commit carries a co-author or 'Generated with' line
  (a commit hook added it).  Release commits carry the maintainer alone.
  Fix the hook, amend the message, and re-run."
    fi
    pass "Committed pipeline-generated changes."
}

detect_branch() {
    BRANCH=$(git rev-parse --abbrev-ref HEAD)
    echo "  Branch: $BRANCH"
    if [ "$BRANCH" = "master" ] || [ "$BRANCH" = "main" ]; then
        ON_MASTER=true
        echo "  On $BRANCH -- no release PR; origin/master is pinned directly."
    fi
}

do_check_git() {
    step_header "Check git state"
    detect_branch
    if [ -n "$(git status --porcelain)" ]; then
        run_cmd git status --short
        fail "Working tree is dirty. Commit or stash before releasing."
    fi
    pass "Working tree is clean."
}

# -----------------------------------------------------------------------
# Step: push branch, open PR, wait for CI, merge
# -----------------------------------------------------------------------

do_push_branch() {
    step_header "Push $BRANCH to origin"

    run_cmd git fetch origin master

    if ! $ON_MASTER; then
        if git merge-base --is-ancestor origin/master HEAD; then
            pass "Branch already contains all of origin/master."
        else
            echo "  Branch is behind origin/master. Merging origin/master..."
            if ! run_cmd git merge origin/master --no-edit; then
                local conflicted all_known=true cfile known found
                conflicted=$(git diff --name-only --diff-filter=U)
                while IFS= read -r cfile; do
                    [ -z "$cfile" ] && continue
                    found=false
                    for known in $PIPELINE_FILES; do
                        if [ "$cfile" = "$known" ]; then found=true; break; fi
                    done
                    for known in $PIPELINE_REVIEW_FILES; do
                        if [ "$cfile" = "$known" ]; then found=false; break; fi
                    done
                    if ! $found; then all_known=false; break; fi
                done <<< "$conflicted"

                if $all_known && [ -n "$conflicted" ]; then
                    echo "  Auto-resolving pipeline file conflicts (keeping ours)..."
                    while IFS= read -r cfile; do
                        [ -z "$cfile" ] && continue
                        run_cmd git checkout --ours "$cfile"
                        run_cmd git add "$cfile"
                    done <<< "$conflicted"
                    run_cmd git commit --no-edit
                    pass "Auto-resolved pipeline file conflicts."
                else
                    fail "Merge conflict in files that require review. Resolve manually and re-run."
                fi
            else
                pass "Merged origin/master into $BRANCH."
            fi
        fi
    fi

    release_metadata check . "$VER_STRING" || fail "Release metadata is invalid after syncing with origin/master."

    if git rev-parse --verify "origin/$BRANCH" >/dev/null 2>&1; then
        local ahead
        ahead=$(git rev-list --count "origin/$BRANCH..HEAD" 2>/dev/null || echo "0")
        if [ "$ahead" -eq 0 ]; then
            pass "$BRANCH is up to date with origin."
            return 0
        fi
        echo "  $ahead commit(s) ahead of origin/$BRANCH."
    else
        echo "  Remote branch origin/$BRANCH does not exist yet."
    fi

    run_cmd git push -u origin "$BRANCH"
    pass "Pushed."
}

do_open_pr() {
    $ON_MASTER && return 0
    step_header "Open PR to master"

    local existing
    existing=$(gh pr list --head "$BRANCH" --base master --state open --json number --jq '.[0].number' 2>/dev/null || true)
    if [ -n "$existing" ]; then
        PR_NUM="$existing"
        echo "  PR #$PR_NUM already exists."
        state_set pr "$PR_NUM"
        return 0
    fi

    echo "  No open PR found for $BRANCH -> master; opening one."
    local pr_url
    pr_url=$(gh pr create --base master --head "$BRANCH" \
        --title "Release $VER_STRING" \
        --body "Release $VER_STRING. See CHANGELOG.md for details.")
    PR_NUM=$(gh pr view "$pr_url" --json number --jq '.number')
    state_set pr "$PR_NUM"
    echo "  Created: $pr_url"
}

# -----------------------------------------------------------------------
# CI verdicts.  Both CI waits turn GitHub's answer into one line per check,
# "name<TAB>pass|skip|pending|fail", and ci_verdict judges those lines
# against tools/release-required-checks.txt.
# -----------------------------------------------------------------------
REQUIRED_CHECKS_FILE="${RELEASE_REQUIRED_CHECKS:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/release-required-checks.txt}"
# CodeQL default setup and branch protection (read-only check; same list).
GH_SETTINGS_CHECK="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/gh-settings-check.sh"

# gh api .../commits/SHA/check-runs  ->  name, verdict
CI_JQ_CHECK_RUNS='.check_runs[] | [.name,
  (if .status != "completed" then "pending"
   elif .conclusion == "success" then "pass"
   elif .conclusion == "skipped" or .conclusion == "neutral" then "skip"
   else "fail" end)] | @tsv'

# gh pr checks --json name,bucket  ->  name, verdict
CI_JQ_PR_CHECKS='.[] | [.name,
  (if .bucket == "pass" then "pass"
   elif .bucket == "skipping" then "skip"
   elif .bucket == "pending" then "pending"
   else "fail" end)] | @tsv'

# stdin: name<TAB>verdict lines.  Prints one of
#   pass                    every required check passed, nothing failed
#   fail [name] ...         a check failed, or a required check was skipped
#   pending [name: state]   a required check is missing or still running
ci_verdict() {
    [ -r "$REQUIRED_CHECKS_FILE" ] || { echo "fail [required-checks list missing: $REQUIRED_CHECKS_FILE]"; return 0; }
    awk -F'\t' -v req="$REQUIRED_CHECKS_FILE" '
        BEGIN {
            while ((getline l < req) > 0) {
                if (l ~ /^[ \t]*(#|$)/) continue
                n++; want[n] = l
            }
            if (n == 0) { print "fail [required-checks list is empty]"; exit }
        }
        NF >= 2 { st[$1] = $2 }
        END {
            if (n == 0) exit
            for (k in st) if (st[k] == "fail") f = f " [" k "]"
            for (i = 1; i <= n; i++)
                if ((want[i] in st) && st[want[i]] == "skip") f = f " [" want[i] ": skipped]"
            if (f != "") { print "fail" f; exit }
            for (i = 1; i <= n; i++)
                if (!(want[i] in st)) p = p " [" want[i] ": missing]"
                else if (st[want[i]] != "pass") p = p " [" want[i] ": " st[want[i]] "]"
            print (p == "" ? "pass" : "pending" p)
        }'
}

# Required: a timeout fails; re-running resumes polling.
do_wait_pr_ci() {
    $ON_MASTER && return 0
    step_header "Wait for CI on PR #$PR_NUM (required)"

    local attempts=0 rows verdict
    while [ $attempts -lt "$POLL_MAX" ]; do
        attempts=$((attempts + 1))
        # gh pr checks exits non-zero while checks are pending or failing, so
        # its status says nothing about the query: an empty result is
        # "unknown" and is retried, never success.
        rows=$(gh pr checks "$PR_NUM" --json name,bucket --jq "$CI_JQ_PR_CHECKS" 2>/dev/null || true)
        if [ -z "$rows" ]; then
            echo "  PR checks not available yet ($attempts/$POLL_MAX) -- not treated as success."
            poll_sleep
            continue
        fi
        verdict=$(printf '%s\n' "$rows" | ci_verdict)
        case "$verdict" in
            fail*) fail "CI failed on PR #$PR_NUM:${verdict#fail}
  Check: gh pr checks $PR_NUM ; fix, push, and re-run." ;;
            pass)
                # The tree CI passed; the merge commit must carry the same one.
                local head
                head=$(gh pr view "$PR_NUM" --json headRefOid --jq .headRefOid 2>/dev/null || true)
                [ -n "$head" ] || fail "Could not read the head commit of PR #$PR_NUM."
                state_set ci_head "$head"
                pass "All required CI checks passed on PR #$PR_NUM (head $head)."
                return 0 ;;
        esac
        echo "  waiting:${verdict#pending} ($attempts/$POLL_MAX)"
        poll_sleep
    done
    fail "Timed out waiting for CI on PR #$PR_NUM.
  CI is required; re-running resumes polling."
}

do_merge_pr() {
    $ON_MASTER && return 0
    step_header "Squash-merge PR #$PR_NUM"

    local pr_state
    pr_state=$(gh pr view "$PR_NUM" --json state --jq '.state' 2>/dev/null || true)
    if [ "$pr_state" = "MERGED" ]; then
        pass "PR #$PR_NUM is already merged."
        return 0
    fi
    [ "$pr_state" = "CLOSED" ] && fail "PR #$PR_NUM was closed without merging."

    # Explicit subject and body: the squash commit must not collect
    # trailers from the branch commits.
    local subject body
    subject="Release $VER_STRING (#$PR_NUM)"
    body="Release $VER_STRING. See CHANGELOG.md for details."

    confirm "Squash-merge PR #$PR_NUM into master as '$subject'?"
    if run_cmd gh pr merge "$PR_NUM" --squash --delete-branch --subject "$subject" --body "$body"; then
        pass "PR merged (squash)."
        return 0
    fi
    echo "  Direct merge blocked (branch protection?). Enabling auto-merge..."
    if run_cmd gh pr merge "$PR_NUM" --auto --squash --delete-branch --subject "$subject" --body "$body"; then
        pass "Auto-merge enabled."
        return 0
    fi
    fail "Could not merge PR #$PR_NUM. Merge it manually with a plain message, then re-run."
}

# Record the merge commit of the release PR: the pinned release commit.
do_pin_release_commit() {
    step_header "Pin the release commit"

    local sha=""
    if $ON_MASTER && [ -z "$PR_NUM" ]; then
        run_cmd git fetch origin master
        sha=$(git rev-parse origin/master)
        [ "$(git rev-parse HEAD)" = "$sha" ] || fail "Local master is not at origin/master ($sha). Sync it and re-run."
        confirm "Pin origin/master $sha as the $VER_STRING release commit?"
    else
        local attempts=0 info st oid
        while [ $attempts -lt "$POLL_MAX" ]; do
            attempts=$((attempts + 1))
            info=$(gh pr view "$PR_NUM" --json state,mergeCommit --jq '.state + " " + (.mergeCommit.oid // "")' 2>/dev/null || true)
            st="${info%% *}"
            oid="${info#* }"
            [ "$oid" = "$info" ] && oid=""
            if [ "$st" = "MERGED" ] && [ -n "$oid" ]; then sha="$oid"; break; fi
            [ "$st" = "CLOSED" ] && fail "PR #$PR_NUM was closed without merging."
            echo "  PR state: ${st:-unknown} ($attempts/$POLL_MAX)"
            poll_sleep
        done
        [ -n "$sha" ] || fail "Timed out waiting for PR #$PR_NUM to merge. Re-running resumes polling."
    fi

    local recorded
    recorded=$(state_get pinned_sha)
    if [ -n "$recorded" ] && [ "$recorded" != "$sha" ]; then
        fail "Recorded pinned commit $recorded differs from $sha. Investigate before continuing."
    fi
    state_set pinned_sha "$sha"
    PINNED_SHA="$sha"
    pass "Pinned release commit: $PINNED_SHA (recorded in $(state_file))"
}

# After the merge, bring the local master up to origin (as before).
do_switch_master() {
    $ON_MASTER && return 0
    step_header "Switch to master"
    run_cmd git checkout master
    run_cmd git fetch origin master
    # Fast-forward only. A local master with commits origin does not have
    # is never reset: stop and let the maintainer decide.
    if git merge-base --is-ancestor HEAD origin/master 2>/dev/null; then
        run_cmd git merge --ff-only origin/master
    else
        fail "Local master has commits that are not on origin/master. Move or push them, then re-run (nothing was reset)."
    fi
    BRANCH="master"
    ON_MASTER=true
    pass "On master at $(git rev-parse --short HEAD)."
}

# -----------------------------------------------------------------------
# Step: verify the pinned candidate in a clean checkout
# -----------------------------------------------------------------------

do_candidate_checkout() {
    step_header "Clean checkout of the pinned commit"

    run_cmd git fetch origin master
    git cat-file -e "$PINNED_SHA^{commit}" 2>/dev/null \
        || fail "Pinned commit $PINNED_SHA is not available locally."
    git merge-base --is-ancestor "$PINNED_SHA" origin/master \
        || fail "Pinned commit $PINNED_SHA is not on origin/master."

    WT="$(pwd)/build/release/wt-$VER_STRING"
    mkdir -p build/release
    if [ -d "$WT" ] && [ "$(git -C "$WT" rev-parse HEAD 2>/dev/null || true)" = "$PINNED_SHA" ] \
        && [ -z "$(git -C "$WT" status --porcelain 2>/dev/null)" ]; then
        pass "Reusing clean checkout $WT at $PINNED_SHA."
    else
        if [ -e "$WT" ]; then
            run_cmd git worktree remove --force "$WT" \
                || fail "$WT exists and is not a removable worktree. Remove it and re-run."
        fi
        git worktree prune
        run_cmd git worktree add --detach "$WT" "$PINNED_SHA" || fail "git worktree add failed."
    fi
    # Reuse the pinned tool caches (Arduino cores, arduino-lint): downloads,
    # not sources.  Untracked in the worktree, so the checkout stays clean.
    mkdir -p "$WT/build"
    local d
    for d in arduino tools; do
        if [ -d "build/$d" ] && [ ! -e "$WT/build/$d" ]; then
            ln -s "$(pwd)/build/$d" "$WT/build/$d"
        fi
    done

    verify_tree_version "$WT" "$VER_STRING" \
        || fail "The pinned commit's version, manifests or release metadata do not match $VER_STRING."
    if has_ai_attribution "$PINNED_SHA"; then
        fail "Pinned commit $PINNED_SHA carries a co-author or 'Generated with' line.
  Release commits carry the maintainer alone; it cannot be tagged."
    fi
    pass "Pinned commit $PINNED_SHA: xelp.h, manifests and release metadata are $VER_STRING."
}

# CI on the pinned commit itself (master push).  Used when there is no PR
# record to compare against.  Required: a timeout fails.
do_wait_commit_ci() {
    step_header "Wait for CI on the pinned commit (required)"

    local attempts=0 rows verdict
    while [ $attempts -lt "$POLL_MAX" ]; do
        attempts=$((attempts + 1))
        if ! rows=$(gh api "repos/$REPO_SLUG/commits/$PINNED_SHA/check-runs?filter=latest&per_page=100" \
                --jq "$CI_JQ_CHECK_RUNS" 2>/dev/null); then
            echo "  check-runs query failed ($attempts/$POLL_MAX) -- not treated as success."
            poll_sleep
            continue
        fi
        verdict=$(printf '%s\n' "$rows" | ci_verdict)
        case "$verdict" in
            fail*) fail "CI failed on $PINNED_SHA:${verdict#fail}
  Check: https://github.com/$REPO_SLUG/actions" ;;
            pass) pass "All required CI checks passed on $PINNED_SHA."; return 0 ;;
        esac
        echo "  waiting:${verdict#pending} ($attempts/$POLL_MAX)"
        poll_sleep
    done
    fail "Timed out waiting for CI on $PINNED_SHA. CI is required; re-running resumes polling."
}

# The squash merge makes a new commit, but with an up-to-date branch (branch
# protection requires it) its tree is the PR head's tree, which CI passed.
# Same tree, same files: nothing to re-test.  Any difference, or no record of
# the tested head, falls back to waiting for CI on the pinned commit.
do_check_tested_tree() {
    step_header "Pinned commit has the tree CI passed"
    local head pinned_tree head_tree
    head=$(state_get ci_head)
    if [ -n "$head" ] && git cat-file -e "$head^{commit}" 2>/dev/null; then
        pinned_tree=$(git rev-parse "$PINNED_SHA^{tree}")
        head_tree=$(git rev-parse "$head^{tree}")
        if [ "$pinned_tree" = "$head_tree" ]; then
            pass "Tree $pinned_tree of $PINNED_SHA is the tree of PR head $head, which passed CI."
            return 0
        fi
        echo "  Pinned tree $pinned_tree differs from the tested PR head tree $head_tree."
    else
        echo "  No tested PR head recorded for this commit."
    fi
    do_wait_commit_ci
}

# -----------------------------------------------------------------------
# Step: tag (the point of no return for Arduino Library Manager)
# -----------------------------------------------------------------------

do_tag() {
    step_header "Tag $VER_TAG on the pinned commit"

    local st lsha rsha
    read -r st lsha rsha <<EOF
$(tag_state "$VER_TAG" "$PINNED_SHA")
EOF
    echo "  Tag state: $st (local $lsha, origin $rsha, pinned $PINNED_SHA)"
    case "$st" in
        query-failed)
            fail "Could not list tags on origin; tag state unknown. Re-run when reachable." ;;
        conflict)
            fail "Tag $VER_TAG exists on another commit (local $lsha, origin $rsha).
  Pinned release commit is $PINNED_SHA.  The script never moves or
  deletes a tag; resolve this by hand." ;;
        remote)
            pass "Tag $VER_TAG is on origin at the pinned commit."
            return 0 ;;
        local-only)
            echo "  Tag $VER_TAG exists locally on the pinned commit but not on origin."
            confirm "Push tag $VER_TAG to origin (triggers release.yml)?"
            run_cmd git push origin "refs/tags/$VER_TAG" || fail "Tag push failed. Re-run to retry the push." ;;
        none)
            confirm "Create annotated tag $VER_TAG on $PINNED_SHA and push it (triggers release.yml)?"
            run_cmd git tag -a "$VER_TAG" -m "Release $VER_STRING" "$PINNED_SHA" || fail "git tag failed."
            run_cmd git push origin "refs/tags/$VER_TAG" || fail "Tag push failed. Re-run to retry the push." ;;
    esac

    read -r st lsha rsha <<EOF
$(tag_state "$VER_TAG" "$PINNED_SHA")
EOF
    [ "$st" = "remote" ] || fail "After the push the tag state is '$st', not 'remote'. Re-run to retry."
    pass "Tag $VER_TAG pushed on $PINNED_SHA."
}

# -----------------------------------------------------------------------
# Step: GitHub Release
# -----------------------------------------------------------------------

# "ID STATUS CONCLUSION" of the latest release.yml run for the tag on the
# pinned commit, or empty.  `gh run list --branch <tag>` matches nothing (the
# API's branch filter ignores tag refs), so runs are selected by the fields
# GitHub reports for a tag push: headBranch is the tag, headSha the commit.
# shellcheck disable=SC2016  # $tag and $sha are jq variables
RELEASE_RUN_JQ='[.[] | select(.headBranch == $tag and .headSha == $sha)][0]
  | if . == null then empty else "\(.databaseId) \(.status) \(.conclusion // "")" end'
# release_run_info [TAG SHA]  (default: this release's tag and pinned commit)
release_run_info() {
    local tag="${1:-$VER_TAG}" sha="${2:-$PINNED_SHA}" runs
    runs=$(gh run list -R "$REPO_SLUG" --workflow release.yml --event push --limit 50 \
        --json databaseId,status,conclusion,headBranch,headSha 2>/dev/null) || return 0
    printf '%s' "$runs" | jq -r --arg tag "$tag" --arg sha "$sha" "$RELEASE_RUN_JQ" 2>/dev/null || true
}

# The run lookup the release waits on, tried against the latest published
# release before anything is pushed: a lookup that cannot find that run
# would not find this one either.
check_release_run_lookup() {
    local vs v latest="" sha info
    vs=$(query_versions_retry github) || { echo "  Could not list GitHub releases."; return 1; }
    for v in $vs; do
        is_semver "$v" || continue
        if [ -z "$latest" ] || [ "$(ver_cmp "$v" "$latest")" = 1 ]; then latest="$v"; fi
    done
    if [ -z "$latest" ]; then
        echo "  No published release to try the release.yml run lookup on."
        return 0
    fi
    sha=$(git ls-remote origin "refs/tags/v$latest^{}" 2>/dev/null | awk '{print $1}')
    [ -n "$sha" ] || sha=$(git ls-remote origin "refs/tags/v$latest" 2>/dev/null | awk '{print $1}')
    if [ -z "$sha" ]; then
        echo "  Tag v$latest is not on origin; release.yml run lookup not tried."
        return 0
    fi
    info=$(release_run_info "v$latest" "$sha")
    if [ -z "$info" ]; then
        echo "  The release.yml run lookup found no run for v$latest at $sha."
        echo "  The release could not be watched; fix release_run_info first."
        return 1
    fi
    echo "  release.yml run for v$latest: $info"
}

github_release_url() {
    gh release view "$VER_TAG" -R "$REPO_SLUG" --json url --jq '.url' 2>/dev/null || true
}

# A failed release run stops the script at once with the failing jobs and
# their log.  Running the script again re-runs the failed jobs, once per run
# (a registry outage or an expired token fixed in the repo secrets); a second
# failure needs a fix in the repository and a new patch version.
release_run_failed() {
    local run_id="$1" concl="$2" jobs
    jobs=$(gh run view "$run_id" -R "$REPO_SLUG" --json jobs \
        --jq '[.jobs[] | select(.conclusion != "success" and .conclusion != "skipped") | .name] | join(", ")' 2>/dev/null || true)
    echo "  Release workflow run $run_id: $concl${jobs:+ (failed: $jobs)}"
    echo "  --- failed log (gh run view $run_id --log-failed) ---"
    gh run view "$run_id" -R "$REPO_SLUG" --log-failed 2>&1 | tail -60 || true
    echo "  ---"
    if [ "$(state_get failed_run)" = "$run_id" ] && [ "$(state_get rerun_run)" != "$run_id" ]; then
        state_set rerun_run "$run_id"
        run_cmd gh run rerun "$run_id" -R "$REPO_SLUG" --failed || fail "gh run rerun failed."
        pass "Re-running the failed jobs of run $run_id."
        return 0
    fi
    state_set failed_run "$run_id"
    if [ "$(state_get rerun_run)" = "$run_id" ]; then
        fail "Release run $run_id failed again after a re-run.  The tag stays where it is.
  Fix the cause in the repository and release a new patch version."
    fi
    fail "Release run $run_id failed.  The tag stays where it is.
  If the cause is outside the repository (registry outage, token), fix it and
  re-run: the failed jobs are re-run once.  Otherwise fix the repository and
  release a new patch version."
}

release_notes_file() {
    local out="build/release/notes-$VER_STRING.md"
    mkdir -p build/release
    release_metadata notes "${WT:-.}" "$VER_STRING" > "$out" || return 1
    echo "$out"
}

# release.yml creates the GitHub Release first and uploads to the registries
# after it, so an existing Release says nothing about the uploads: the run as
# a whole must succeed.
do_wait_release() {
    local url
    if [ "$MODE" = "release-local" ]; then
        url=$(github_release_url)
        if [ -n "$url" ]; then
            step_header "GitHub Release"
            REG_GITHUB="published"
            pass "Release exists: $url"
            return 0
        fi
        step_header "Create GitHub Release (local)"
        local notes
        notes=$(release_notes_file) || true
        [ -n "$notes" ] && [ -s "$notes" ] || fail "No CHANGELOG notes for $VER_STRING in the pinned checkout."
        confirm "Create GitHub Release $VER_TAG from this machine?"
        run_cmd gh release create "$VER_TAG" -R "$REPO_SLUG" --verify-tag \
            --title "xelp $VER_STRING" --notes-file "$notes" || fail "gh release create failed."
        REG_GITHUB="published"
        pass "Release created."
        return 0
    fi

    step_header "Wait for release.yml on $VER_TAG"
    local attempts=0 info run_id status concl
    while [ $attempts -lt "$POLL_MAX" ]; do
        attempts=$((attempts + 1))
        info=$(release_run_info)
        run_id="" status="" concl=""
        read -r run_id status concl <<EOF
$info
EOF
        if [ -z "$run_id" ]; then
            echo "  No release.yml run for $VER_TAG at $PINNED_SHA yet ($attempts/$POLL_MAX)"
        elif [ "$status" != completed ]; then
            echo "  Run $run_id: $status ($attempts/$POLL_MAX)"
        elif [ "$concl" = success ]; then
            url=$(github_release_url)
            [ -n "$url" ] || fail "Run $run_id succeeded but there is no GitHub Release for $VER_TAG."
            REG_GITHUB="published"
            pass "release.yml run $run_id succeeded: $url"
            return 0
        else
            release_run_failed "$run_id" "$concl"
            attempts=0
        fi
        poll_sleep
    done
    fail "Timed out waiting for release.yml on $VER_TAG. Re-running resumes polling.
  Check: https://github.com/$REPO_SLUG/actions/workflows/release.yml"
}

# -----------------------------------------------------------------------
# Step: registries
# -----------------------------------------------------------------------

set_reg_state() {
    case "$1" in
        pio)     REG_PIO="$2" ;;
        idf)     REG_IDF="$2" ;;
        arduino) REG_ARDUINO="$2" ;;
    esac
}

publish_local() {
    case "$1" in
        pio)
            require_tool pio "pip install platformio  (then: pio account login)"
            confirm "Publish xelp $VER_STRING to PlatformIO from the pinned checkout?"
            ( cd "${WT:-.}" && run_cmd pio pkg publish . --no-interactive ) || fail "pio pkg publish failed."
            ;;
        idf)
            require_tool compote "pip install idf-component-manager"
            confirm "Publish xelp $VER_STRING to the ESP-IDF Component Registry from the pinned checkout?"
            # --namespace is explicit: compote defaults to "espressif".
            ( cd "${WT:-.}" && run_cmd compote component pack --name xelp \
                && run_cmd compote component upload --name xelp --namespace deftio ) \
                || fail "compote pack/upload failed."
            ;;
    esac
}

# registry_step pio|idf -> 0 when published, 1 when not (yet) or unknown.
registry_step() {
    local reg="$1" attempts=0 st
    local published_local=no
    while [ $attempts -lt "$POLL_MAX" ]; do
        attempts=$((attempts + 1))
        st=$(registry_state "$reg" "$VER_STRING")
        set_reg_state "$reg" "$st"
        case "$st" in
            published)
                pass "$reg: $VER_STRING published (tag on pinned commit $PINNED_SHA)."
                return 0 ;;
            unknown)
                echo "  $reg: query failed -- unknown, not counted as published ($attempts/$POLL_MAX)"
                poll_sleep
                continue ;;
        esac

        # absent
        if [ "$MODE" = "release-local" ]; then
            if [ "$published_local" = no ]; then
                publish_local "$reg"
                published_local=yes
            else
                echo "  $reg: published locally, waiting for the registry ($attempts/$POLL_MAX)"
                poll_sleep
            fi
            continue
        fi

        # release.yml already succeeded (do_wait_release): the upload is done
        # and the registry index may lag by a few minutes.
        echo "  $reg: uploaded by release.yml, waiting for the registry to list $VER_STRING ($attempts/$POLL_MAX)"
        poll_sleep
    done
    echo "  $reg: not published after $POLL_MAX checks (state: $st)."
    return 1
}

do_registries() {
    step_header "Registries: PlatformIO, ESP-IDF, Arduino Library Manager"

    local rc=0
    registry_step pio || rc=1
    registry_step idf || rc=1

    REG_ARDUINO=$(registry_state arduino "$VER_STRING")
    case "$REG_ARDUINO" in
        published) pass "arduino: $VER_STRING indexed." ;;
        absent)    REG_ARDUINO="pending"
                   echo "  arduino: pending -- Library Manager indexes tags about hourly. Not a failure." ;;
        unknown)   echo "  arduino: query failed -- unknown (not a failure; check later)." ;;
    esac
    return $rc
}

# -----------------------------------------------------------------------
# Step: done means published
# -----------------------------------------------------------------------

do_done() {
    local registries_rc="$1"
    step_header "Published versions"
    run_cmd bash tools/check_published_versions.sh || echo "  (check_published_versions.sh reported an error)"
    echo ""
    echo "  GitHub Release:        $REG_GITHUB"
    echo "  PlatformIO:            $REG_PIO"
    echo "  ESP-IDF registry:      $REG_IDF"
    echo "  Arduino Library Mgr:   $REG_ARDUINO"
    echo ""
    if [ "$registries_rc" -ne 0 ] || [ "$REG_PIO" != published ] || [ "$REG_IDF" != published ] \
        || [ "$REG_GITHUB" != published ]; then
        fail "xelp $VER_STRING is not yet published everywhere (see above).
  Re-run to resume: published registries are skipped, the rest retried."
    fi
    echo "============================================"
    echo "  xelp $VER_STRING released: $VER_TAG on $PINNED_SHA"
    echo "============================================"
}

# -----------------------------------------------------------------------
# Main
# -----------------------------------------------------------------------

# Tests source this file for the functions above.
[ "${MAKE_RELEASE_SOURCED:-}" = 1 ] && return 0

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
cd "$REPO_ROOT"

MODE_ARG=""
for arg in "$@"; do
    case "$arg" in
        --yes|-y)        AUTO_YES=yes; MODE_ARG="$MODE_ARG --yes" ;;
        --validate)      MODE="validate"; MODE_ARG="$MODE_ARG --validate" ;;
        --release-local) MODE="release-local"; MODE_ARG="$MODE_ARG --release-local" ;;
        --help|-h)
            sed -n '3,/^# Bash 3.2/p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            echo "  --release-local  publish the GitHub Release, PlatformIO and ESP-IDF"
            echo "                   from this machine instead of release.yml (fallback)"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg"
            echo "Run with --help for usage."
            exit 1
            ;;
    esac
done

# Logs sit next to the state file: `make clean` (run by the gates) wipes build/.
state_init
mkdir -p "$STATE_DIR/logs"
LOG_FILE="$STATE_DIR/logs/release-$(date -u '+%Y%m%d-%H%M%S').log"
exec > >(tee -a "$LOG_FILE") 2>&1
echo "Log: $LOG_FILE"

echo "============================================"
echo "  xelp release pipeline"
echo "  Mode: $MODE"
echo "============================================"

require_tool gcc "Xcode command line tools: xcode-select --install"
require_tool python3 "brew install python"
require_tool make "Xcode command line tools: xcode-select --install"

do_extract_version

if [ "$MODE" = "validate" ]; then
    do_sizes
    do_local_ci
    echo ""
    echo "  Local CI passed for $VER_STRING ($VER_HEX)."
    exit 0
fi

require_tool gh "https://cli.github.com/ (brew install gh), then: gh auth login"
require_tool curl "brew install curl"

do_preflight

if [ -z "$PINNED_SHA" ]; then
    detect_branch
    if [ -n "$PR_NUM" ] && [ "$(gh pr view "$PR_NUM" --json state --jq .state 2>/dev/null || true)" = "MERGED" ]; then
        echo "  PR #$PR_NUM is already merged; pinning its merge commit."
        ON_MASTER=false
        approve_release
    else
        release_date=$(plan_release_metadata) || exit 1
        do_sync_manifests
        do_update_badges
        do_sizes
        do_local_ci
        do_commit_pipeline_changes "$release_date"
        do_check_git
        do_push_branch
        do_open_pr
        do_wait_pr_ci
        approve_release
        do_merge_pr
    fi
    do_pin_release_commit
    do_switch_master
else
    # Resuming after the merge.  Once the tag is on origin nothing outward
    # is left to approve (re-running failed release jobs is the recovery).
    read -r tag_st _ _ <<EOF
$(tag_state "$VER_TAG" "$PINNED_SHA")
EOF
    [ "$tag_st" = remote ] || approve_release
fi

do_candidate_checkout
do_check_tested_tree
do_tag
do_wait_release
REG_RC=0
do_registries || REG_RC=1
do_done "$REG_RC"
