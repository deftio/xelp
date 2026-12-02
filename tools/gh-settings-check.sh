#!/usr/bin/env bash
# gh-settings-check.sh -- check the GitHub repository settings that CI
# depends on, so a mismatch fails here before a push fails in CI.
# Run by `make check` and by the release script's preflight.  Read-only:
# it never changes a setting.
#
#   1. CodeQL default setup must be off.  .github/workflows/codeql.yml is
#      an advanced setup, and GitHub rejects its results (the Analyze jobs
#      fail) while default setup is enabled.
#   2. Branch protection on the default branch must require exactly the
#      jobs in tools/release-required-checks.txt.  A required name that no
#      job produces blocks every merge; a job left out can fail unnoticed.
#
# Usage: bash tools/gh-settings-check.sh [owner/repo]
#        (default: the origin remote).  Needs gh, logged in.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REQUIRED="${RELEASE_REQUIRED_CHECKS:-$HERE/release-required-checks.txt}"

slug="${1:-$(git config --get remote.origin.url 2>/dev/null \
    | sed -e 's#^.*github\.com[:/]##' -e 's#\.git$##' -e 's#/$##')}"
[ -n "$slug" ] || { echo "gh-settings: no origin remote; pass owner/repo" >&2; exit 1; }
command -v gh >/dev/null 2>&1 || { echo "gh-settings: gh not found (brew install gh)" >&2; exit 1; }
[ -r "$REQUIRED" ] || { echo "gh-settings: missing $REQUIRED" >&2; exit 1; }

fails=0
bad() { echo "  FAIL: $*"; fails=$((fails + 1)); }

echo "--- GitHub settings for $slug ---"

# 1. CodeQL default setup.
if ! state=$(gh api "repos/$slug/code-scanning/default-setup" --jq .state 2>/dev/null); then
    bad "could not read code scanning default setup (gh auth status; needs repo access)"
elif [ "$state" != "not-configured" ]; then
    bad "CodeQL default setup is '$state'. codeql.yml results are rejected while it is on.
        Turn it off: Settings > Code security > CodeQL analysis > ... > Disable,
        or: gh api -X PATCH repos/$slug/code-scanning/default-setup -f state=not-configured"
else
    echo "  ok: CodeQL default setup is off (codeql.yml is the only CodeQL)"
fi

# 2. Required status checks on the default branch.
if ! branch=$(gh api "repos/$slug" --jq .default_branch 2>/dev/null) || [ -z "$branch" ]; then
    bad "could not read the default branch"
elif ! have=$(gh api "repos/$slug/branches/$branch/protection/required_status_checks" \
                 --jq '.contexts[]' 2>/dev/null); then
    bad "could not read required status checks on $branch (no branch protection, or no admin access)"
else
    want=$(command grep -v -e '^#' -e '^[[:space:]]*$' "$REQUIRED" | sort -u)
    have=$(printf '%s\n' "$have" | command grep -v '^$' | sort -u)
    missing=$(comm -23 <(printf '%s\n' "$want") <(printf '%s\n' "$have"))
    extra=$(comm -13 <(printf '%s\n' "$want") <(printf '%s\n' "$have"))
    if [ -n "$missing" ]; then
        bad "$branch protection does not require these CI jobs:"
        printf '%s\n' "$missing" | sed 's/^/        /'
    fi
    if [ -n "$extra" ]; then
        bad "$branch protection requires checks that are not in $(basename "$REQUIRED") (no job may produce them, which blocks every merge):"
        printf '%s\n' "$extra" | sed 's/^/        /'
    fi
    if [ -n "$missing$extra" ]; then
        echo "        Set them (Settings > Branches, or):"
        printf '          gh api -X PATCH repos/%s/branches/%s/protection/required_status_checks -F strict=true' "$slug" "$branch"
        while IFS= read -r c; do printf " \\\\\n            -f 'contexts[]=%s'" "$c"; done <<< "$want"
        echo
    else
        echo "  ok: $branch requires exactly the $(printf '%s\n' "$want" | wc -l | tr -d ' ') jobs in $(basename "$REQUIRED")"
    fi
fi

[ "$fails" -eq 0 ] || { echo "=== gh-settings: $fails problem(s); CI would fail or block. Fix the settings above. ==="; exit 1; }
echo "--- gh-settings passed ---"
