#!/usr/bin/env bash
# release_verify.sh -- is this tree a consistent release of one version?
#
# One check, run in three places so a release tree is judged the same way
# everywhere:
#   tools/release.sh   on the pinned commit, before tagging
#   ci.yml (package job)    on every PR, when the tree is a release tree
#   release.yml (verify)    on the pushed tag, before anything is published
#
# It checks that src/xelp.h, library.json, library.properties,
# idf_component.yml and CMakeLists.txt carry the same version, and that CHANGELOG.md and
# pages/releases.html have one dated heading for it with non-empty notes.
#
# Usage:
#   release_verify.sh DIR VERSION        the tree in DIR is release VERSION
#   release_verify.sh --if-release DIR   check DIR only if its notes for the
#                                        xelp.h version are dated (a release
#                                        tree); otherwise report and pass
#   release_verify.sh --tag TAG DIR      DIR is the checkout of TAG: also
#                                        TAG == v<xelp.h version> and the
#                                        commit is on origin/$DEFAULT_BRANCH (master)
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

mode=exact tag=""
case "${1:-}" in
    --if-release) mode=if-release; shift ;;
    --tag)        mode=tag; tag="${2:-}"; shift 2 ;;
esac
dir="${1:-}"
[ -n "$dir" ] && [ -d "$dir" ] || { echo "usage: release_verify.sh [--if-release | --tag TAG] DIR [VERSION]" >&2; exit 2; }

# Version from xelp.h through the C preprocessor (tools/extract_version.c).
src_version() {
    local bin
    bin="$(mktemp "${TMPDIR:-/tmp}/xelp-extract-version.XXXXXX")" || return 1
    if ! gcc "$dir/tools/extract_version.c" -I"$dir/src" -o "$bin" >/dev/null 2>&1; then
        rm -f "$bin"; echo "  could not build tools/extract_version.c in $dir" >&2; return 1
    fi
    "$bin" | sed -n 's/^version: "\(.*\)"/\1/p'
    rm -f "$bin"
}

ver="${2:-}"
if [ "$mode" != exact ] || [ -z "$ver" ]; then
    ver=$(src_version) || exit 1
fi
[ -n "$ver" ] || { echo "  no version in $dir/src/xelp.h" >&2; exit 1; }

metadata() { python3 "$HERE/release_metadata.py" "$@"; }

if [ "$mode" = if-release ]; then
    # `plan` prints a date when a heading is still "unreleased", fails when
    # a heading is missing, and prints nothing when both are dated.
    if ! out=$(metadata plan "$dir" "$ver" 2>/dev/null) || [ -n "$out" ]; then
        echo "release_verify: $ver is not a dated release in this tree; release checks skipped."
        exit 0
    fi
    echo "release_verify: $ver is dated; checking it as a release tree."
fi

ok=0
bad() { echo "  FAIL: $*"; ok=1; }

got=$(src_version) || exit 1
[ "$got" = "$ver" ] || bad "src/xelp.h is $got, expected $ver"
lj=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['version'])" "$dir/library.json" 2>/dev/null || true)
[ "$lj" = "$ver" ] || bad "library.json is '$lj', expected $ver"
lp=$(sed -n 's/^version=//p' "$dir/library.properties" 2>/dev/null || true)
[ "$lp" = "$ver" ] || bad "library.properties is '$lp', expected $ver"
idf=$(sed -n 's/^version: "\(.*\)"/\1/p' "$dir/idf_component.yml" 2>/dev/null || true)
[ "$idf" = "$ver" ] || bad "idf_component.yml is '$idf', expected $ver"
cm=$(sed -n 's/^    VERSION \([0-9][0-9.]*\)$/\1/p' "$dir/CMakeLists.txt" 2>/dev/null || true)
[ "$cm" = "$ver" ] || bad "CMakeLists.txt project VERSION is '$cm', expected $ver"
metadata check "$dir" "$ver" || ok=1

if [ "$mode" = tag ]; then
    [ "$tag" = "v$ver" ] || bad "tag is '$tag', but src/xelp.h is $ver (expected v$ver)"
    # The tagged commit must be on the default branch: every commit there
    # passed CI (branch protection requires ci-ok on an up-to-date branch).
    branch="${DEFAULT_BRANCH:-master}"
    if ! git -C "$dir" fetch -q origin "$branch" 2>/dev/null; then
        bad "could not fetch origin/$branch"
    elif ! git -C "$dir" merge-base --is-ancestor HEAD FETCH_HEAD; then
        bad "$tag ($(git -C "$dir" rev-parse --short HEAD)) is not on origin/$branch"
    fi
fi

if [ $ok -ne 0 ]; then
    echo "release_verify: $dir is not a consistent $ver release."
    exit 1
fi
echo "release_verify: $ver -- xelp.h, manifests and dated notes agree${tag:+; $tag is on the default branch}."
