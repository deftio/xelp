#!/usr/bin/env bash
# compile-tests.sh -- positive and negative compile tests in tests/compile/.
# Run via `make tests-compile` (part of `make validate`).
#
# Each file states what must happen on its first line:
#   /* expect: ok      -- must compile cleanly as strict C89 (C++11 for .cpp)
#   /* expect: error   -- must FAIL to compile in a permissive build, with no
#                         -Werror and no extra warning flags, so the failure
#                         is a hard error every user gets, not a warning.
#                         An optional "match: <regex>" on the same line pins
#                         the diagnostic, so a file cannot pass by failing
#                         for an unrelated reason.
# Every file is tried with each available compiler (cc, a real GCC, clang).

set -uo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/compile-tests"
mkdir -p "$OUT"

compilers_c=""
for c in cc clang gcc-15 gcc-14 gcc-13 gcc; do
    command -v "$c" >/dev/null 2>&1 || continue
    real="$("$c" --version 2>/dev/null | head -1)"
    case " $compilers_c " in *" $c "*) continue ;; esac
    # skip duplicates that are the same compiler under another name
    dup=0
    for k in $compilers_c; do
        [ "$("$k" --version 2>/dev/null | head -1)" = "$real" ] && dup=1
    done
    [ "$dup" -eq 0 ] && compilers_c="$compilers_c $c"
done

fails=0
for f in "$REPO"/tests/compile/*; do
    base="$(basename "$f")"
    expect="$(head -1 "$f" | sed -n 's/.*expect: *\([a-z]*\).*/\1/p')"
    match="$(head -1 "$f" | sed -n 's/.*match: *\(.*[^ */]\).*/\1/p')"
    case "$base" in
        *.cpp) list="c++ clang++" ; mode=cpp ;;
        *.c)   list="$compilers_c" ; mode=c ;;
        *) continue ;;
    esac
    for cc in $list; do
        command -v "$cc" >/dev/null 2>&1 || continue
        log="$OUT/$base.$cc.log"
        if [ "$expect" = "ok" ]; then
            if [ "$mode" = c ]; then
                flags=(-std=c89 -pedantic -Wall -Wextra -Werror)
            else
                flags=(-std=c++11 -Wall -Wextra -Wpedantic -Werror)
            fi
        else
            flags=()   # permissive: the error must not depend on warning flags
        fi
        if "$cc" ${flags[@]+"${flags[@]}"} -I"$REPO/src" -c "$f" -o "$OUT/$base.$cc.o" > "$log" 2>&1; then
            got=ok
        else
            got=error
        fi
        if [ "$got" = error ] && [ "$expect" = error ] && [ -n "$match" ] \
                && ! grep -Eq "$match" "$log"; then
            echo "  FAIL  $base ($cc): failed, but not with '$match'"
            grep -v "overriding deployment version" "$log" | head -8
            fails=$((fails + 1)); continue
        fi
        if [ "$got" = "$expect" ]; then
            echo "  ok    $base ($cc): $expect"
        else
            echo "  FAIL  $base ($cc): expected $expect, got $got"
            grep -v "overriding deployment version" "$log" | head -8
            fails=$((fails + 1))
        fi
    done
done

if [ "$fails" -ne 0 ]; then echo "=== tests-compile: $fails failure(s) ==="; exit 1; fi
echo "=== tests-compile: passed ==="
