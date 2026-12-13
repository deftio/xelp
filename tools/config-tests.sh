#!/usr/bin/env bash
# config-tests.sh -- settings tests that need their own compiler flags.
# Run via `make tests-config` (part of `make validate`).
#
# 1. Switch forms (issue #36, item 3).  Every on/off switch, written each
#    way a user can write it, must come out as documented:
#       not defined / empty #define / -DX / -DX=1  -> on
#       -DX=0 / #define X 0 / #undef X             -> off
#    as strict C89 with every available C compiler.
#
# 2. Layout mismatch (issue #36, item 1).  An application built with other
#    settings than xelp.o must be refused by XelpInit, with nothing written,
#    in C and through the C++ wrapper.  The C programs run under ASan and
#    UBSan when the compiler supports them.

set -uo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/config-tests"
rm -rf "$OUT"
mkdir -p "$OUT"
fails=0

compilers_c=""
for c in cc clang gcc-15 gcc-14 gcc-13 gcc; do
    command -v "$c" >/dev/null 2>&1 || continue
    real="$("$c" --version 2>/dev/null | head -1)"
    dup=0
    for k in $compilers_c; do
        [ "$("$k" --version 2>/dev/null | head -1)" = "$real" ] && dup=1
    done
    [ "$dup" -eq 0 ] && compilers_c="$compilers_c $c"
done

# ---- 1. switch forms ------------------------------------------------------
SWITCHES="XELP_ENABLE_CLI XELP_ENABLE_LINE_EDIT XELP_ENABLE_HISTORY XELP_ENABLE_ARGV
          XELP_ENABLE_KEY XELP_ENABLE_THR XELP_ENABLE_NUMOUT XELP_ENABLE_HELP
          XELP_ENTER_LF XELP_ENTER_CR"

# check_case NAME EXPECT(on|off) OVR_BODY FLAGS... : compile a file that
# includes xelp.h and fails with #error unless NAME comes out as EXPECT.
check_case() {
    local name="$1" expect="$2" ovr="$3"; shift 3
    local dir="$OUT/sw-$name-$expect-$RANDOM"
    mkdir -p "$dir"
    local ovrflag=()
    if [ -n "$ovr" ]; then
        printf '%b\n' "$ovr" > "$dir/xelp_ovr.h"
        ovrflag=(-DXELP_CONFIG_OVERRIDE -I"$dir")
    fi
    if [ "$expect" = on ]; then
        printf '#include "xelp.h"\n#ifndef %s\n#error "%s should be on"\n#endif\nint xelp_cfg_probe;\n' "$name" "$name" > "$dir/t.c"
    else
        printf '#include "xelp.h"\n#ifdef %s\n#error "%s should be off"\n#endif\nint xelp_cfg_probe;\n' "$name" "$name" > "$dir/t.c"
    fi
    for cc in $compilers_c; do
        if ! "$cc" -std=c89 -pedantic -Wall -Wextra -Werror ${ovrflag[@]+"${ovrflag[@]}"} "$@" \
                -I"$REPO/src" -c "$dir/t.c" -o "$dir/t.o" > "$dir/log" 2>&1; then
            echo "  FAIL  $name $expect ($cc) with [$* ${ovr:+ovr: $ovr}]"
            head -5 "$dir/log"
            fails=$((fails + 1))
        fi
    done
}

for s in $SWITCHES; do
    check_case "$s" on  ""
    check_case "$s" on  "" "-D$s"
    check_case "$s" on  "" "-D$s=1"
    check_case "$s" on  "" "-D$s=2"
    check_case "$s" off "" "-D$s=0"
    check_case "$s" on  "#undef $s\n#define $s"
    check_case "$s" on  "#undef $s\n#define $s 1"
    check_case "$s" off "#undef $s\n#define $s 0"
    check_case "$s" off "#undef $s"
done
# dependents follow their base, however it was turned off
for dep in XELP_ENABLE_LINE_EDIT XELP_ENABLE_HISTORY XELP_ENABLE_ARGV; do
    check_case "$dep" off "" "-DXELP_ENABLE_CLI=0"
done
check_case XELP_ENABLE_HISTORY off "" "-DXELP_ENABLE_LINE_EDIT=0"
# XELP_ENABLE_FULL forces the modes on; =0 does not
check_case XELP_ENABLE_KEY on  "#undef XELP_ENABLE_KEY" "-DXELP_ENABLE_FULL"
check_case XELP_ENABLE_KEY on  "#undef XELP_ENABLE_KEY" "-DXELP_ENABLE_FULL=1"
check_case XELP_ENABLE_KEY off "#undef XELP_ENABLE_KEY" "-DXELP_ENABLE_FULL=0"
[ "$fails" -eq 0 ] && echo "  ok    switch forms: every switch, every spelling, with:$compilers_c"

# ---- 2. layout mismatch ------------------------------------------------------
CC_MAIN="${CC:-cc}"
CXX_MAIN="${CXX:-c++}"
SAN=()
if echo 'int main(void){return 0;}' | "$CC_MAIN" -x c -fsanitize=address,undefined - -o "$OUT/san-probe" >/dev/null 2>&1; then
    SAN=("-fsanitize=address,undefined" -fno-sanitize-recover=all -fno-omit-frame-pointer)
fi
echo "  info  layout programs: ${SAN[*]:-no sanitizers (unsupported by $CC_MAIN)}"
CFLAGS_L=(-std=c89 -pedantic -Wall -Wextra -Werror -g ${SAN[@]+"${SAN[@]}"} -I"$REPO/src")
"$CC_MAIN" "${CFLAGS_L[@]}" -c "$REPO/src/xelp.c" -o "$OUT/xelp.o" || exit 1
"$CC_MAIN" "${CFLAGS_L[@]}" -c "$REPO/tests/config/layout_libview.c" -o "$OUT/libview.o" || exit 1

# run_layout NAME FLAGS... : build layout_app.c with FLAGS, link the default xelp.o, run it
run_layout() {
    local name="$1"; shift
    if ! "$CC_MAIN" "${CFLAGS_L[@]}" "$@" "$REPO/tests/config/layout_app.c" \
            "$OUT/xelp.o" "$OUT/libview.o" -o "$OUT/layout-$name" > "$OUT/layout-$name.log" 2>&1; then
        echo "  FAIL  layout $name: build"; head -5 "$OUT/layout-$name.log"; fails=$((fails + 1)); return
    fi
    if "$OUT/layout-$name" > "$OUT/layout-$name.run" 2>&1; then
        echo "  ok    layout $name: $(head -1 "$OUT/layout-$name.run" | sed 's/^ *//')"
    else
        echo "  FAIL  layout $name"; cat "$OUT/layout-$name.run"; fails=$((fails + 1))
    fi
}
run_layout match       -DEXPECT_MATCH
run_layout app-smaller -DXELP_CMDBUFSZ=16
run_layout app-bigger  -DXELP_CMDBUFSZ=256
run_layout no-history  -DXELP_ENABLE_HISTORY=0
run_layout hist-depth  -DXELP_HIST_DEPTH=8
run_layout regs        -DXELP_REGS_SZ=6
run_layout no-prompt   -DXELP_CONFIG_OVERRIDE -I"$REPO/tests/profiles/no-prompt"
run_layout lf-only     -DXELP_ENTER_CR=0
# same size, different offsets: THR's pointer moves to the argv buffer
run_layout same-size   -DEXPECT_SAME_SIZE -DXELP_ENABLE_THR=0 "-DXELP_ARGVBUFSZ=(64+sizeof(void*))"

# the C++ wrapper: init() reports the mismatch and the console stays inert
cxx_layout() {
    local name="$1"; shift
    if ! "$CXX_MAIN" -std=c++11 -Wall -Wextra -Werror -g ${SAN[@]+"${SAN[@]}"} -I"$REPO/src" "$@" \
            "$REPO/tests/config/layout_app_cpp.cpp" "$OUT/xelp.o" -o "$OUT/cpp-$name" > "$OUT/cpp-$name.log" 2>&1; then
        echo "  FAIL  C++ layout $name: build"; head -5 "$OUT/cpp-$name.log"; fails=$((fails + 1)); return
    fi
    if "$OUT/cpp-$name" > "$OUT/cpp-$name.run" 2>&1; then
        echo "  ok    C++ layout $name"
    else
        echo "  FAIL  C++ layout $name"; cat "$OUT/cpp-$name.run"; fails=$((fails + 1))
    fi
}
cxx_layout match       -DEXPECT_MATCH
cxx_layout app-smaller -DXELP_CMDBUFSZ=16
cxx_layout no-thr      -DXELP_ENABLE_THR=0

if [ "$fails" -ne 0 ]; then echo "=== tests-config: $fails failure(s) ==="; exit 1; fi
echo "=== tests-config: passed ==="
