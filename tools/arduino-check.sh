#!/usr/bin/env bash
# arduino-check.sh -- compile every Arduino example against a pinned matrix
# and lint the library for Arduino Library Manager.  Run via `make arduino`.
#
# Everything arduino-cli installs goes under build/arduino/, one isolated
# data + user directory per env in tools/arduino-matrix.txt, so the result
# does not depend on anything installed on this machine.  The first run
# downloads the pinned cores (a few GB); later runs reuse them.
#
# Usage:  bash tools/arduino-check.sh [env-or-sketch-filter]
#
# Fails (never skips) when a tool is missing, a core or library cannot be
# installed, a sketch does not compile, a warning points into src/ or
# examples/, or arduino-lint reports anything.

set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
MATRIX="$REPO/tools/arduino-matrix.txt"
OUT="$REPO/build/arduino"
FILTER="${1:-}"

ARDUINO_CLI_VERSION="1.4.1"
ARDUINO_LINT_VERSION="1.3.0"

die() { echo "arduino-check: $*" >&2; exit 1; }

command -v arduino-cli >/dev/null 2>&1 || die "arduino-cli not found.
  Install it (official): brew install arduino-cli
  or: curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh -s ${ARDUINO_CLI_VERSION}"
have_cli="$(arduino-cli version | sed -n 's/.*Version: \([0-9.]*\).*/\1/p')"
if [ "$have_cli" != "$ARDUINO_CLI_VERSION" ]; then
    echo "arduino-check: warning: arduino-cli $have_cli, matrix is pinned to $ARDUINO_CLI_VERSION" >&2
fi

LINT="$REPO/build/tools/arduino-lint"
[ -x "$LINT" ] || LINT="$(command -v arduino-lint || true)"
[ -n "$LINT" ] || die "arduino-lint not found.
  Install the pinned official release: bash tools/get-arduino-lint.sh"
have_lint="$("$LINT" --version | awk '{print $1}')"
[ "$have_lint" = "$ARDUINO_LINT_VERSION" ] || \
    die "arduino-lint $have_lint found, $ARDUINO_LINT_VERSION required (bash tools/get-arduino-lint.sh)"

mkdir -p "$OUT/downloads"

# --- read the matrix (bash 3.2 compatible: no associative arrays) ----------
env_field() { awk -v e="$1" -v c="$2" '$1=="env" && $2==e {print $c}' "$MATRIX"; }
BUILDS=()
while read -r kind a b c d; do
    case "$kind" in
        ''|\#*) continue ;;
        env)   ;;
        build) [ -n "$(env_field "$a" 3)" ] || die "matrix: build row uses unknown env '$a'"
               # shellcheck disable=SC2086  # $d is "libs [extra flags]", split on purpose
               set -- $d; libs="$1"; shift; xf="${*:-}"
               BUILDS+=("$a|$b|$c|$libs|$xf") ;;
        *)     die "matrix: unknown line kind '$kind'" ;;
    esac
done < "$MATRIX"

cfg_for() { echo "$OUT/$1/arduino-cli.yaml"; }

prepare_env() {
    local env="$1" plat url cfg
    plat="$(env_field "$1" 3)"; url="$(env_field "$1" 4)"
    cfg="$(cfg_for "$env")"
    mkdir -p "$OUT/$env/data" "$OUT/$env/user"
    {
        echo "directories:"
        echo "  data: $OUT/$env/data"
        echo "  downloads: $OUT/downloads"
        echo "  user: $OUT/$env/user"
        echo "board_manager:"
        if [ "$url" = "-" ]; then echo "  additional_urls: []"
        else echo "  additional_urls: [\"$url\"]"; fi
        echo "library:"
        echo "  enable_unsafe_install: false"
        echo "updater:"
        echo "  enable_notification: false"
    } > "$cfg"
    local stamp="$OUT/$env/.installed-$plat"
    if [ ! -f "$stamp" ]; then
        echo "--- [$env] installing $plat (first run only; log: $OUT/$env/install.log) ---"
        { arduino-cli --config-file "$cfg" core update-index \
            || arduino-cli --config-file "$cfg" core update-index; } >> "$OUT/$env/install.log" 2>&1 \
            || die "[$env] board index download failed (see $OUT/$env/install.log)"
        { arduino-cli --config-file "$cfg" core install "$plat" \
            || arduino-cli --config-file "$cfg" core install "$plat"; } >> "$OUT/$env/install.log" 2>&1 \
            || die "[$env] core install failed: $plat (see $OUT/$env/install.log)"
        touch "$stamp"
    fi
}

prepare_libs() {
    local env="$1" libs="$2" cfg lib
    [ "$libs" = "-" ] && return 0
    cfg="$(cfg_for "$env")"
    IFS=',' read -ra L <<< "$libs"
    for lib in "${L[@]}"; do
        local stamp="$OUT/$env/.lib-$lib"
        if [ ! -f "$stamp" ]; then
            echo "--- [$env] installing library $lib ---"
            arduino-cli --config-file "$cfg" lib update-index >> "$OUT/$env/install.log" 2>&1
            arduino-cli --config-file "$cfg" lib install "$lib" --no-deps >> "$OUT/$env/install.log" 2>&1 \
                || die "[$env] library install failed: $lib (see $OUT/$env/install.log)"
            touch "$stamp"
        fi
    done
}

# --- compile ---------------------------------------------------------------
fails=0
ran=0
PREPARED=" "
for row in "${BUILDS[@]}"; do
    IFS='|' read -r env sketch fqbn libs xfail <<< "$row"
    if [ -n "$FILTER" ] && [[ "$env" != *"$FILTER"* ]] && [[ "$sketch" != *"$FILTER"* ]]; then
        continue
    fi
    [ -d "$REPO/examples/$sketch" ] || die "matrix: examples/$sketch does not exist"
    case "$PREPARED" in *" $env "*) ;; *) prepare_env "$env"; PREPARED="$PREPARED$env " ;; esac
    prepare_libs "$env" "$libs"

    log="$OUT/$env/logs/${sketch//\//_}.log"
    mkdir -p "$(dirname "$log")"
    echo "--- [$env] $sketch ($fqbn) ---"
    ran=$((ran + 1))
    if ! arduino-cli --config-file "$(cfg_for "$env")" compile \
            --fqbn "$fqbn" --warnings all \
            --library "$REPO" \
            --build-path "$OUT/$env/out/${sketch//\//_}" \
            "$REPO/examples/$sketch" > "$log" 2>&1; then
        if [ -n "$xfail" ]; then
            if grep -Eq "${xfail#xfail:}" "$log"; then
                echo "  expected failure (${xfail#xfail:})"
                continue
            fi
            echo "FAIL: expected failure, but with a different error (full log: $log)"
            grep -E "error:" "$log" | head -20 || tail -20 "$log"
            fails=$((fails + 1))
            continue
        fi
        echo "FAIL: compile error (full log: $log)"
        grep -E "error:" "$log" | head -20 || tail -20 "$log"
        fails=$((fails + 1))
        continue
    fi
    if [ -n "$xfail" ]; then
        echo "FAIL: marked xfail but compiled; remove the xfail from the matrix"
        fails=$((fails + 1))
        continue
    fi
    ours="$(grep -E "warning:" "$log" \
            | grep -E "^($REPO/)?(src|examples)/|^$REPO/(src|examples)/" || true)"
    if [ -n "$ours" ]; then
        echo "FAIL: warnings in xelp sources (full log: $log)"
        echo "$ours" | sort -u | head -20
        fails=$((fails + 1))
        continue
    fi
    echo "  ok"
done

[ -n "$FILTER" ] && [ "$ran" -eq 0 ] && die "filter '$FILTER' matched no matrix rows"

# --- library lint ------------------------------------------------------------
# A full run always lints; a filtered run (one CI job per core) lints when
# ARDUINO_LINT=1, so exactly one of the parallel jobs does it.
if [ -z "$FILTER" ] || [ -n "${ARDUINO_LINT:-}" ]; then
    echo "--- arduino-lint $ARDUINO_LINT_VERSION (library-manager update, strict) ---"
    # Lint the tracked files only, in a folder named like the library, the
    # same view the Library Manager indexer gets from a tag.  Untracked build
    # output (dist/, build/) is not part of a release and is not linted.
    snap="$OUT/lint/xelp"
    rm -rf "$OUT/lint"; mkdir -p "$snap"
    (cd "$REPO" && git ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do
        if [ -e "$f" ] || [ -L "$f" ]; then printf '%s\0' "$f"; fi
     done | xargs -0 tar -cf - ) | tar -xf - -C "$snap"
    if ! "$LINT" --library-manager update --compliance strict --recursive=false \
            --project-type library "$snap"; then
        echo "FAIL: arduino-lint"
        fails=$((fails + 1))
    fi
fi

if [ "$fails" -ne 0 ]; then
    echo "=== make arduino: $fails failure(s) ==="
    exit 1
fi
echo "=== make arduino: $ran sketch build(s) passed${FILTER:+ (filter: $FILTER)} ==="
