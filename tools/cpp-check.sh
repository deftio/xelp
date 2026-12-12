#!/usr/bin/env bash
# cpp-check.sh -- build and run the C++ wrapper tests.  Run via `make tests-cpp`.
#
# For each compiler (a real GCC and clang++) and language level (C++11, C++17):
#   - compile tests/xelp_cpp_tests.cpp (XelpCLI.h and XelpArduino.h against
#     the Arduino stub) with -Wall -Wextra -Wpedantic -Werror -fno-exceptions
#     -fno-rtti, link it against xelp.c compiled as C, and run it;
# Compile-only checks:
#   - tests/cpp/freestanding_probe.cpp (XelpCLI.h alone) under -ffreestanding
#     -nostdinc++; every undefined symbol must be xelp's own C API: no
#     __cxa_guard_*, operator new/delete, malloc or exception runtime (the
#     static-allocation rules);
#   - XelpArduino.h under gnu++11, the language level of the ESP32 2.x core
#     (issue #21);
#   - a compact profile (ARGV off, raw and key handlers only), built and run;
#   - a build with XELP_ENABLE_NUMOUT off, and XELPNUM = int;
#   - XELP_CMD and XELP_KEY tables on XelpArduino are constexpr in gnu++11;
#   - negative checks: invalid XELP_CMD and XELP_KEY signatures (XelpCLI and
#     XelpArduino, and argv handlers with argv off), floats, a number with
#     NUMOUT off, and a type wider than XELPNUM must not compile.

set -uo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/${BUILD_DIR:-build}/cpp"
mkdir -p "$OUT"
rm -f "$OUT"/*-test-log.yaml        # each run below writes its own; none left from before
cd "$REPO" || exit 1

find_gxx() {
    local c version
    for c in ${CPPCHECK_GXX:-} g++-15 g++-14 g++-13 g++-12 g++; do
        command -v "$c" >/dev/null 2>&1 || continue
        version=$("$c" --version 2>/dev/null) || continue
        grep -qi clang <<< "${version%%$'\n'*}" && continue
        echo "$c"; return 0
    done
    return 1
}
GXX="$(find_gxx)" || { echo "tests-cpp: no real g++ found (Apple's g++ is clang)." >&2
    echo "  Install one: brew install gcc   (or set CPPCHECK_GXX=...)" >&2; exit 1; }
CLANGXX="${CPPCHECK_CLANGXX:-clang++}"
# The C compiler that matches a C++ compiler (same target and architecture:
# Homebrew GCC on an Apple-silicon Mac may be an x86_64 build).
c_for() { case "$1" in *clang++*) echo "${1%++}" ;; *g++*) echo "${1/g++/gcc}" ;; *) echo cc ;; esac; }

STRICT=(-Wall -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti)
INC=(-Isrc -Itests -Itests/cpp/arduino_stub)

fails=0
pass() { echo "  ok    $*"; }
fail() { echo "  FAIL  $*"; fails=$((fails + 1)); }
quiet() { grep -v "overriding deployment version" "$1" || true; }
tag_of() { echo "$1" | tr ' /+=' '____'; }

# Must compile: $1 label, rest = command.
must_build() {
    local label="$1"; shift
    local log; log="$OUT/$(tag_of "$label").log"
    if "$@" > "$log" 2>&1; then pass "$label"; else fail "$label"; quiet "$log" | head -15; fi
}
# Must NOT compile, with a diagnostic matching $2: $1 label, $2 regex, rest = command.
must_fail() {
    local label="$1" re="$2"; shift 2
    local log; log="$OUT/$(tag_of "$label").log"
    if "$@" > "$log" 2>&1; then
        fail "$label: compiled, but must be rejected"
    elif grep -Eq "$re" "$log"; then
        pass "$label (rejected: $re)"
    else
        fail "$label: rejected for an unexpected reason:"; quiet "$log" | head -15
    fi
}

build_c() {   # $1 = C compiler, $2 = tag, rest = extra flags
    local cc="$1" tag="$2"; shift 2
    "$cc" -std=c89 -Wall -Wextra -Werror "$@" -c src/xelp.c -o "$OUT/xelp-$tag.o" 2> "$OUT/cc.log" \
        || { quiet "$OUT/cc.log"; return 1; }
    "$cc" -Wall -Wextra -Werror -Wno-unused-parameter -c tests/jumpbug_unit_test_fw.c \
        -o "$OUT/jumpbug-$tag.o" 2> "$OUT/cc.log" || { quiet "$OUT/cc.log"; return 1; }
}

echo "--- C++ wrapper tests (g++: $GXX, clang++: $CLANGXX) ---"
for cxx in "$GXX" "$CLANGXX"; do
    ctag="$(basename "$cxx")"
    build_c "$(c_for "$cxx")" "$ctag" || { fail "$ctag: C objects"; continue; }
    for std in c++11 c++17; do
        tag="$ctag-$std"
        obj="$OUT/tests-$tag.o"
        if ! "$cxx" "-std=$std" "${STRICT[@]}" "${INC[@]}" -DXELP_CPP_TEST_LOG="\"$OUT/$tag-test-log.yaml\"" \
                -c tests/xelp_cpp_tests.cpp -o "$obj" 2> "$OUT/$tag.log"; then
            fail "$tag build"; quiet "$OUT/$tag.log" | head -20; continue
        fi
        if ! "$cxx" "$obj" "$OUT/xelp-$ctag.o" "$OUT/jumpbug-$ctag.o" -o "$OUT/tests-$tag" 2> "$OUT/$tag.link.log"; then
            fail "$tag link"; quiet "$OUT/$tag.link.log" | head; continue
        fi
        if "$OUT/tests-$tag" > "$OUT/$tag.run.log" 2>&1 \
                && grep -q "C++ tests passed" "$OUT/$tag.run.log"; then
            pass "$tag tests ($(grep -E 'Total Cases' "$OUT/$tag.run.log" | sed 's/^ *//'))"
        else
            fail "$tag tests"; grep -E "FAIL|Failed|Total" "$OUT/$tag.run.log" | head -20
        fi
    done
done

echo "--- compile-only and profile checks ---"
for cxx in "$GXX" "$CLANGXX"; do
    n="$(basename "$cxx")"
    for std in c++11 c++17; do
        fo="$OUT/freestanding-$n-$std.o"
        must_build "XelpCLI.h freestanding -nostdinc++ ($n, $std)" \
            "$cxx" "-std=$std" -O2 -ffreestanding -nostdinc++ -fno-stack-protector "${STRICT[@]}" -Isrc -c tests/cpp/freestanding_probe.cpp -o "$fo"
        # static-allocation rule: only xelp's own C API may be undefined
        if [ -f "$fo" ]; then
            other="$(nm -u "$fo" | awk '{print $NF}' | sed 's/^_//' | grep -v '^Xelp' || true)"
            if [ -n "$other" ]; then fail "wrapper pulls in runtime symbols ($n, $std): $(echo "$other" | tr "\n" " ")"
            else pass "wrapper needs nothing but the xelp C API ($n, $std)"; fi
        fi
    done
    printf '#include <Arduino.h>\n#include "XelpArduino.h"\nint xelp_arduino_probe(XelpArduino& a) { a.println(1.5, 2); return a.r0(); }\n' > "$OUT/arduino11.cpp"
    must_build "XelpArduino.h gnu++11 ($n, #21)" \
        "$cxx" -std=gnu++11 "${STRICT[@]}" -Itests/cpp/arduino_stub -Isrc -c "$OUT/arduino11.cpp" -o "$OUT/arduino11-$n.o"

    printf '#include "XelpArduino.h"\nvoid f(XelpArduino&, int, char**) {}\nextern const XelpArduino::Cmd cmds[] = { XELP_CMD(f, "f", ""), XELP_FUNC_ENTRY_LAST };\n' > "$OUT/neg_cmd.cpp"
    must_fail "XELP_CMD rejects mutable argv ($n)" "XELP_CMD handler must be" \
        "$cxx" -std=c++11 "${STRICT[@]}" "${INC[@]}" -c "$OUT/neg_cmd.cpp" -o /dev/null
    printf '#include "XelpCLI.h"\nbool f(XelpCLI&, int, const char**) { return 0; }\nextern const XelpCLI::Cmd cmds[] = { XELP_CMD(f, "f", ""), XELP_FUNC_ENTRY_LAST };\n' > "$OUT/neg_cmd_int.cpp"
    must_fail "XELP_CMD rejects a bool result ($n)" "XELP_CMD handler must be" \
        "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_cmd_int.cpp" -o /dev/null
    printf '#include "XelpCLI.h"\nclass XelpArduino;\nvoid f(XelpArduino&, int, const char**) {}\nextern const XelpCLI::Cmd cmds[] = { XELP_CMD(f, "f", ""), XELP_FUNC_ENTRY_LAST };\n' > "$OUT/neg_cmd_ard.cpp"
    must_fail "XELP_CMD rejects XelpArduino& without XelpArduino.h ($n)" "XELP_CMD handler must be" \
        "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_cmd_ard.cpp" -o /dev/null
    printf '#include "XelpCLI.h"\nvoid f(XelpCLI&, char) {}\nextern const XelpCLI::Key keys[] = { XELP_KEY(f, 0x6b, ""), XELP_FUNC_ENTRY_LAST };\n' > "$OUT/neg_key.cpp"
    must_fail "XELP_KEY rejects a char keycode ($n)" "XELP_KEY handler must be" \
        "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_key.cpp" -o /dev/null
    printf '#include "XelpArduino.h"\nbool f(XelpArduino&, XELPKEYCODE) { return 0; }\nextern const XelpArduino::Key keys[] = { XELP_KEY(f, 0x6b, ""), XELP_FUNC_ENTRY_LAST };\n' > "$OUT/neg_key_ard.cpp"
    must_fail "XELP_KEY rejects a bool result on XelpArduino ($n)" "XELP_KEY handler must be" \
        "$cxx" -std=c++11 "${STRICT[@]}" "${INC[@]}" -c "$OUT/neg_key_ard.cpp" -o /dev/null
    printf '#include <Arduino.h>\n#include "XelpArduino.h"\nvoid c(XelpArduino&, int, const char**) {}\nvoid k(XelpArduino&, XELPKEYCODE) {}\nXELP_CMD_TABLE(cmds, XELP_CMD(c, "c", ""));\nXELP_KEY_TABLE(keys, XELP_KEY(k, 0x6b, ""));\nstatic_assert(cmds[1].mFunPtr == nullptr, "CLI terminator");\nstatic_assert(keys[1].mFunPtr == nullptr, "KEY terminator");\nconst void* xelp_cmds_probe() { return cmds; }\nconst void* xelp_keys_probe() { return keys; }\n' > "$OUT/arduino_constexpr.cpp"
    must_build "XelpArduino table macros are constexpr in gnu++11 ($n)" \
        "$cxx" -std=gnu++11 "${STRICT[@]}" -Itests/cpp/arduino_stub -Isrc -c "$OUT/arduino_constexpr.cpp" -o /dev/null

    # negative: floating point and over-wide types are rejected by name
    printf '#include "XelpCLI.h"\nvoid f(XelpCLI& c) { c.print(1.5); }\n' > "$OUT/neg_float_print.cpp"
    must_fail "print(double) rejected ($n)" "deleted" "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_float_print.cpp" -o /dev/null
    printf '#include "XelpCLI.h"\nvoid f(XelpCLI& c) { c.println(2.5f); }\n' > "$OUT/neg_float_println.cpp"
    must_fail "println(float) rejected ($n)" "deleted" "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_float_println.cpp" -o /dev/null
    printf '#include "XelpCLI.h"\nvoid f(XelpCLI& c) { long long v = 1; c.println(v); }\n' > "$OUT/neg_wide.cpp"
    must_fail "type wider than XELPNUM rejected ($n)" "ambiguous|no matching|deleted" "$cxx" -std=c++11 "${STRICT[@]}" -Isrc -c "$OUT/neg_wide.cpp" -o /dev/null
done

# profile builds: an xelp_ovr.h per profile, the C core and a small C++ program
profile() {   # $1 name, $2 ovr text, $3 C++ source, [$4 = "run"]
    local d="$OUT/prof-$1"; mkdir -p "$d"
    printf '%s\n' "$2" > "$d/xelp_ovr.h"
    printf '%s\n' "$3" > "$d/main.cpp"
    local cc; cc="$(c_for "$GXX")"
    if ! "$cc" -std=c89 -Wall -Wextra -Werror -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc -c src/xelp.c -o "$d/xelp.o" 2> "$d/c.log"; then
        fail "profile $1: core"; quiet "$d/c.log" | head; return
    fi
    if ! "$GXX" -std=c++11 "${STRICT[@]}" -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc "$d/main.cpp" "$d/xelp.o" -o "$d/main" 2> "$d/cxx.log"; then
        fail "profile $1: C++"; quiet "$d/cxx.log" | head -15; return
    fi
    if "$d/main"; then pass "profile $1 builds and runs"; else fail "profile $1: run returned $?"; fi
}

COMPACT_OVR='#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_THR'
profile compact-no-argv "$COMPACT_OVR" '#include "XelpCLI.h"
static char g[64]; static int gn;
static void out(XELP*, char c) { if (gn < 63) g[gn++] = c; }
static XELPRESULT raw(XELP* x, const char* l, int n) { XelpCLI::from(x).print(l, n); return XELP_S_OK; }
static XELPRESULT k(XelpCLI& c, XELPKEYCODE) { c.r1() = 5; return XELP_S_OK; }
XELP_CMD_TABLE(cmds, XELP_CMD(raw, "raw", ""));
XELP_KEY_TABLE(keys, XELP_KEY(k, 0x6b, ""));
int main() {
    XelpCLI c; c.init("c", &out); c.commands(cmds); c.keys(keys);
    c.run("raw 1 2"); c.parseKey(XELPKEY_KEY); c.parseKey((char)0x6b);
    return (c.r0() == XELP_S_OK && c.r1() == 5 && gn > 0) ? 0 : 1;
}'

d="$OUT/prof-compact-no-argv"
printf '#include "XelpCLI.h"\nvoid f(XelpCLI&, int, const char**) {}\nextern const XelpCLI::Cmd cmds[] = { XELP_CMD(f, "f", ""), XELP_FUNC_ENTRY_LAST };\n' > "$d/neg_cmd.cpp"
must_fail "argv off: XELP_CMD rejects an argv handler" "when argv is disabled" \
    "$GXX" -std=c++11 "${STRICT[@]}" -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc -c "$d/neg_cmd.cpp" -o /dev/null

NONUM_OVR='#undef XELP_ENABLE_NUMOUT'
profile numout-off "$NONUM_OVR" '#include "XelpCLI.h"
static int gn; static void out(XELP*, char) { gn++; }
int main() { XelpCLI c; c.init("c", &out); c.println("text"); c.print((char)0x41);
    XELPNUM v; return (gn == 6 && XelpStrToNum("12", 2, &v) == XELP_S_OK && v == 12) ? 0 : 1; }'
d="$OUT/prof-numout-off"
printf '#include "XelpCLI.h"\nvoid f(XelpCLI& c) { c.println(42); }\n' > "$d/neg.cpp"
must_fail "NUMOUT off: println(42) rejected, never printed as a char" "deleted" \
    "$GXX" -std=c++11 "${STRICT[@]}" -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc -c "$d/neg.cpp" -o /dev/null

INT_OVR='#include <limits.h>
#define XELPNUM int
#define XELPUNUM unsigned int
#define XELPNUM_MAX INT_MAX
#define XELPNUM_MIN INT_MIN
#define XELPUNUM_MAX UINT_MAX'
profile xelpnum-int "$INT_OVR" '#include "XelpCLI.h"
static char g[64]; static int gn; static void out(XELP*, char c) { if (gn < 63) g[gn++] = c; }
int main() { XelpCLI c; c.init("c", &out); c.print(42); c.print(7u); c.printNum(-3, 0);
    return (gn == 5 && g[0] == 0x34 && g[3] == 0x2d) ? 0 : 1; }'
d="$OUT/prof-xelpnum-int"
printf '#include "XelpCLI.h"\nvoid f(XelpCLI& c) { long v = 1; c.println(v); }\n' > "$d/neg.cpp"
must_fail "XELPNUM=int: println(long) needs an explicit conversion" "ambiguous|no matching" \
    "$GXX" -std=c++11 "${STRICT[@]}" -DXELP_CONFIG_OVERRIDE -I"$d" -Isrc -c "$d/neg.cpp" -o /dev/null

if [ "$fails" -ne 0 ]; then echo "=== tests-cpp: $fails failure(s) ==="; exit 1; fi
echo "=== tests-cpp: passed ==="
