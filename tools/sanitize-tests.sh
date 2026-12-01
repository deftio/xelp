#!/usr/bin/env bash
# sanitize-tests.sh -- the C unit suite and the C++ wrapper suite built with
# AddressSanitizer and UndefinedBehaviorSanitizer, every report fatal.
# Run via `make tests-sanitize` (part of `make validate`).
#
# The plain test builds cannot see a fixture that reads past a string or
# writes through an uninitialized index: the bytes land somewhere and the
# assertions still pass.  Here any such access stops the run.
#
# Compiler: SAN_CC / SAN_CXX, default clang / clang++ (Apple clang and
# Linux clang both ship both sanitizers).

set -uo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO" || exit 1
OUT="$REPO/build/sanitize"
mkdir -p "$OUT"

SAN_CC="${SAN_CC:-clang}"
SAN_CXX="${SAN_CXX:-clang++}"
# shellcheck disable=SC2054  # the comma belongs to -fsanitize=, not an array separator
SAN=(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1)
export ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:halt_on_error=1"   # LSan is unsupported on macOS
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"

fails=0
run() {   # $1 = label, $2 = binary, $3 = pass marker
    local log="$OUT/$1.log"
    if (cd "$OUT" && "$2" > "$log" 2>&1) && grep -q "$3" "$log" \
            && ! grep -Eq 'runtime error:|ERROR: AddressSanitizer' "$log"; then
        echo "  ok    $1 ($(grep -E 'Total Cases' "$log" | head -1 | sed 's/^ *//'))"
    else
        echo "  FAIL  $1 (log: $log)"
        grep -E -A12 'runtime error:|ERROR: AddressSanitizer' "$log" | head -30
        fails=$((fails + 1))
    fi
}

echo "--- sanitized unit tests ($("$SAN_CC" --version | head -1)) ---"

# C suite, default (FULL) configuration and unsigned char.
for variant in default unsigned-char; do
    extra=(); [ "$variant" = unsigned-char ] && extra=(-funsigned-char)
    if "$SAN_CC" "${SAN[@]}" ${extra[@]+"${extra[@]}"} -Wall -Wextra -Werror -Isrc \
            src/xelp.c tests/jumpbug_unit_test_fw.c tests/xelp_unit_tests.c \
            -o "$OUT/c-$variant" > "$OUT/c-$variant.build.log" 2>&1; then
        run "c-$variant" "$OUT/c-$variant" "Tests passed"
    else
        echo "  FAIL  c-$variant build"; head -20 "$OUT/c-$variant.build.log"; fails=$((fails + 1))
    fi
done

# C suite in every feature profile (tests/profiles/*/xelp_ovr.h).
for d in tests/profiles/*/; do
    n="$(basename "$d")"
    if "$SAN_CC" "${SAN[@]}" -Wall -Wextra -Werror -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc \
            src/xelp.c tests/jumpbug_unit_test_fw.c tests/xelp_unit_tests.c \
            -o "$OUT/c-profile-$n" > "$OUT/c-profile-$n.build.log" 2>&1; then
        run "c-profile-$n" "$OUT/c-profile-$n" "Tests passed"
    else
        echo "  FAIL  c-profile-$n build"; head -20 "$OUT/c-profile-$n.build.log"; fails=$((fails + 1))
    fi
done

# C++ suite: xelp.c and the test framework as C, the tests as C++11.
if "$SAN_CC" "${SAN[@]}" -Wall -Wextra -Werror -Isrc -c src/xelp.c -o "$OUT/xelp.o" > "$OUT/cpp.build.log" 2>&1 \
   && "$SAN_CC" "${SAN[@]}" -Wall -Wextra -Werror -Wno-unused-parameter -c tests/jumpbug_unit_test_fw.c \
        -o "$OUT/jumpbug.o" >> "$OUT/cpp.build.log" 2>&1 \
   && "$SAN_CXX" "${SAN[@]}" -std=c++11 -Wall -Wextra -Werror -Isrc -Itests -Itests/cpp/arduino_stub \
        tests/xelp_cpp_tests.cpp "$OUT/xelp.o" "$OUT/jumpbug.o" -o "$OUT/cpp" >> "$OUT/cpp.build.log" 2>&1; then
    run "cpp" "$OUT/cpp" "C++ tests passed"
else
    echo "  FAIL  cpp build"; head -20 "$OUT/cpp.build.log"; fails=$((fails + 1))
fi

if [ "$fails" -ne 0 ]; then echo "=== tests-sanitize: $fails failure(s) ==="; exit 1; fi
echo "=== tests-sanitize: passed (ASan + UBSan, every report fatal) ==="
