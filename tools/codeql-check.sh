#!/usr/bin/env bash
# codeql-check.sh -- run CodeQL locally with the same config and queries as
# CI, and fail on any result.  Run via `make codeql`.
#
#   c-cpp    database traced from a clean default build of the C and C++ sources
#   actions  the workflow files under .github/
#   python   the scripts under tools/ (no build)
#
# Results go to build/codeql/{cpp,actions,python}.sarif, with a one-line summary
# per finding.  The CLI version is pinned in tools/codeql-version.txt.

set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/codeql"
CONFIG="$REPO/.github/codeql/codeql-config.yml"
WANT="$(tr -d '[:space:]' < "$REPO/tools/codeql-version.txt")"
# The C/C++ database is traced from these make targets.
CPP_BUILD="${CODEQL_CPP_BUILD:-codeql-build}"

command -v codeql >/dev/null 2>&1 || {
    echo "codeql: CodeQL CLI not found." >&2
    echo "  Install the official GitHub bundle: brew install --cask codeql" >&2
    echo "  (or https://github.com/github/codeql-action/releases/tag/codeql-bundle-v$WANT)" >&2
    exit 1; }
HAVE="$(codeql version --format=terse)"
if [ "$HAVE" != "$WANT" ]; then
    echo "codeql: warning: local CLI is $HAVE, CI is pinned to $WANT" >&2
fi

rm -rf "$OUT"; mkdir -p "$OUT"
cd "$REPO"

echo "--- CodeQL c-cpp: tracing 'make $CPP_BUILD' in a fresh object dir ---"
codeql database create "$OUT/db-cpp" --language=c-cpp --source-root="$REPO" \
    --command="make BUILD_DIR=build/codeql/obj $CPP_BUILD" > "$OUT/create-cpp.log" 2>&1 \
    || { tail -30 "$OUT/create-cpp.log"; exit 1; }
codeql database analyze "$OUT/db-cpp" "$REPO/.github/codeql/cpp.qls" --format=sarif-latest \
    --output="$OUT/cpp.sarif" --threads=0 > "$OUT/analyze-cpp.log" 2>&1 \
    || { tail -30 "$OUT/analyze-cpp.log"; exit 1; }

echo "--- CodeQL actions: .github/workflows ---"
# Extraction only needs the config's paths-ignore.  The shared config sets
# disable-default-queries (CI passes the .qls as `queries:`), and the CLI
# refuses a config with no queries at database create, so extract with the
# same config minus that one line.  The queries still come only from
# actions.qls in the analyze step below.
command grep -v '^disable-default-queries:' "$CONFIG" > "$OUT/extract-config.yml"
codeql database create "$OUT/db-actions" --language=actions --source-root="$REPO" \
    --codescanning-config="$OUT/extract-config.yml" > "$OUT/create-actions.log" 2>&1 \
    || { tail -30 "$OUT/create-actions.log"; exit 1; }
codeql database analyze "$OUT/db-actions" "$REPO/.github/codeql/actions.qls" --format=sarif-latest \
    --output="$OUT/actions.sarif" --threads=0 > "$OUT/analyze-actions.log" 2>&1 \
    || { tail -30 "$OUT/analyze-actions.log"; exit 1; }

echo "--- CodeQL python: tools/ scripts ---"
codeql database create "$OUT/db-python" --language=python --source-root="$REPO" \
    --codescanning-config="$OUT/extract-config.yml" > "$OUT/create-python.log" 2>&1 \
    || { tail -30 "$OUT/create-python.log"; exit 1; }
codeql database analyze "$OUT/db-python" "$REPO/.github/codeql/python.qls" --format=sarif-latest \
    --output="$OUT/python.sarif" --threads=0 > "$OUT/analyze-python.log" 2>&1 \
    || { tail -30 "$OUT/analyze-python.log"; exit 1; }

python3 -I - "$OUT/cpp.sarif" "$OUT/actions.sarif" "$OUT/python.sarif" <<'PY'
import json, sys
total = 0
for path in sys.argv[1:]:
    for run in json.load(open(path))["runs"]:
        for r in run.get("results", []):
            loc = r["locations"][0]["physicalLocation"]
            f = loc["artifactLocation"]["uri"]
            line = loc.get("region", {}).get("startLine", 0)
            msg = r["message"]["text"].splitlines()[0][:110]
            print(f"  {f}:{line}  [{r['ruleId']}]  {msg}")
            total += 1
print(f"=== make codeql: {total} finding(s) ===")
sys.exit(1 if total else 0)
PY
