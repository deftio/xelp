#!/usr/bin/env bash
# cpp-examples-check.sh -- checks for examples/cpp/ (run by `make validate`).
#
#   1. commands.h and commands.cpp are byte-identical in every example, so a
#      user can lift any one example out whole and the commands never drift.
#   2. Every platform file marks its port-specific lines with PORT:.
#   3. The shared commands, built on the host with a capture port, produce
#      tests/cpp/commands_expected.txt from tests/cpp/commands_session.txt,
#      with 100% line coverage of commands.cpp.
#   4. The posix example, run end to end on the same session, produces the
#      same transcript.
#   5. The esp32-arduino-ble receive handoff (ble_link.h) passes its host
#      tests: overflow, CRLF, disconnect and reconnect never let a damaged
#      command run.
# The version printed by `info` is replaced by @VERSION@ before comparing.

set -uo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/cpp-examples"
mkdir -p "$OUT"
cd "$REPO" || exit 1
fails=0
pass() { echo "  ok    $*"; }
fail() { echo "  FAIL  $*"; fails=$((fails + 1)); }

REF=examples/cpp/posix
echo "--- examples/cpp: shared commands are identical everywhere ---"
for f in commands.h commands.cpp; do
    while IFS= read -r copy; do
        if cmp -s "$REF/$f" "$copy"; then pass "$copy"; else fail "$copy differs from $REF/$f"; fi
    done < <(find examples/cpp -name "$f" ! -path "$REF/*" | sort)
done

if cmp -s examples/cpp/esp32-arduino-ble/ble_link.h examples/esp32c6-wifi/ble_link.h; then
    pass "examples/esp32c6-wifi/ble_link.h"
else
    fail "examples/esp32c6-wifi/ble_link.h differs from examples/cpp/esp32-arduino-ble/ble_link.h"
fi

echo "--- examples/cpp: platform files mark PORT: lines ---"
while IFS= read -r p; do
    if grep -q "PORT:" "$p"; then pass "$p"; else fail "$p has no PORT: markers"; fi
done < <(find examples/cpp \( -name 'platform.cpp' -o -name '*.ino' \) | sort)

norm() { sed -E 's/xelp [0-9]+\.[0-9]+\.[0-9]+/xelp @VERSION@/'; }

echo "--- examples/cpp: host transcript with coverage ---"
CXX="${CXX:-c++}"
rm -f "$OUT"/*.gcda "$OUT"/*.gcno
CC_C="${CC:-cc}"
(cd "$OUT" && "$CC_C" -std=c89 -Wall -Wextra -Werror -O0 -I"$REPO/src" -c "$REPO/src/xelp.c" -o xelp.o \
    && "$CXX" -std=c++11 -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti --coverage -O0 \
    -I"$REPO/src" -I"$REPO/$REF" "$REPO/tests/cpp/commands_transcript.cpp" "$REPO/$REF/commands.cpp" \
    xelp.o -o transcript) || { fail "transcript build"; exit 1; }
if "$OUT/transcript" tests/cpp/commands_session.txt > "$OUT/transcript.raw"; then pass "transcript run (LED state restored)"
else fail "transcript run"; fi
norm < "$OUT/transcript.raw" > "$OUT/transcript.txt"
if diff -u tests/cpp/commands_expected.txt "$OUT/transcript.txt" > "$OUT/transcript.diff"; then
    pass "transcript matches tests/cpp/commands_expected.txt"
else
    fail "transcript differs (see $OUT/transcript.diff)"; head -40 "$OUT/transcript.diff"
fi
cov="$(cd "$OUT" && gcov -n transcript-commands.gcda 2>/dev/null \
       | awk '/File .*examples\/cpp\/posix\/commands.cpp/{f=1} f && /Lines executed/{print; exit}')"
pct="$(echo "$cov" | sed -n 's/.*executed:\([0-9.]*\)%.*/\1/p')"
if [ "$pct" = "100.00" ]; then pass "commands.cpp line coverage 100%"
else fail "commands.cpp line coverage ${pct:-unknown}% (need 100%)"; fi

echo "--- examples/cpp/esp32-arduino-ble: BLE handoff (ble_link.h) ---"
if "$CXX" -std=c++11 -Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti -I"$REPO/src" \
        -I"$REPO/examples/cpp/esp32-arduino-ble" "$REPO/tests/cpp/ble_link_tests.cpp" "$OUT/xelp.o" \
        -o "$OUT/ble_link_tests" 2> "$OUT/ble_link.log" && "$OUT/ble_link_tests" > "$OUT/ble_link.run" 2>&1; then
    pass "$(tail -1 "$OUT/ble_link.run")"
else
    fail "ble_link tests"; cat "$OUT/ble_link.log" "$OUT/ble_link.run" 2>/dev/null | head -20
fi

echo "--- examples/cpp/posix: end to end on the same session ---"
if make -s -C "$REF" BUILD="$OUT/posix" > "$OUT/posix-build.log" 2>&1; then
    "$OUT/posix/xelp-example" < tests/cpp/commands_session.txt | norm > "$OUT/posix.txt"
    if diff -u tests/cpp/commands_expected.txt "$OUT/posix.txt" > "$OUT/posix.diff"; then
        pass "posix example transcript matches"
    else
        fail "posix example transcript differs (see $OUT/posix.diff)"; head -40 "$OUT/posix.diff"
    fi
else
    fail "posix example build"; tail -20 "$OUT/posix-build.log"
fi

if [ "$fails" -ne 0 ]; then echo "=== examples/cpp: $fails failure(s) ==="; exit 1; fi
echo "=== examples/cpp: passed ==="
