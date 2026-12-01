#!/usr/bin/env bash
# script-lint.sh -- ShellCheck every shell script and actionlint every
# workflow, failing on any finding (all severities).  Run by `make lint`.
#
# Scripts: tracked or new (not ignored) *.sh files, plus the release-test
# stubs.  A deliberate exception is a `# shellcheck disable=SCxxxx` line
# with its reason, next to the code it covers.
#
# A missing tool is reported and skipped locally; CI=true makes it a failure.
set -uo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO" || exit 1

fails=0
missing() {
    if [ "${CI:-}" = "true" ]; then echo "script-lint: $1 not found (required in CI)" >&2; fails=$((fails + 1))
    else echo "--- $1 not found, skipping (install: brew install $1) ---"; fi
}

if command -v shellcheck >/dev/null 2>&1; then
    files=()
    while IFS= read -r f; do [ -f "$f" ] && files+=("$f"); done < <(
        { git ls-files '*.sh'; git ls-files -o --exclude-standard '*.sh'; git ls-files tests/release/stubs;
          git ls-files -o --exclude-standard tests/release/stubs; } | sort -u)
    echo "--- shellcheck $(shellcheck --version | sed -n 's/^version: //p'): ${#files[@]} scripts ---"
    shellcheck -f gcc "${files[@]}" || fails=$((fails + 1))
else
    missing shellcheck
fi

if command -v actionlint >/dev/null 2>&1; then
    echo "--- actionlint $(actionlint --version | head -1): .github/workflows ---"
    actionlint || fails=$((fails + 1))
else
    missing actionlint
fi

[ "$fails" -eq 0 ] || { echo "=== script-lint: failed ==="; exit 1; }
echo "--- script-lint passed ---"
