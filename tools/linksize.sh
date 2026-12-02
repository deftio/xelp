#!/usr/bin/env bash
# linksize.sh -- link two small Cortex-M0 apps with -nostdlib and report
# linked flash and RAM, for this checkout and for 0.3.5 (git tag v0.3.5).
#
#   C app:   two consoles on two UARTs, callbacks, number parsing, history
#   C++ app: two consoles, one const table, three cmd<&fn> commands
#
# -nostdlib with no -lgcc proves xelp needs no C library and no compiler
# runtime helpers.  0.3.5 needed libgcc's divide helpers on Cortex-M0, so its
# builds are linked with -lgcc and that is reported.
#
# Exit status: non-zero when either app fails to compile or link against
# this checkout (or Docker fails).  The 0.3.5 rows are a baseline for the
# size comparison only; their failures are expected and reported, not fatal.
# Run via `make m0-check` (part of `make check`).
set -uo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/linksize"
IMG="xelp-crossbuild:latest"
docker image inspect "$IMG" >/dev/null 2>&1 || {
    echo "linksize: Docker image $IMG missing (bash tools/crossbuild.sh --image builds it)" >&2; exit 1; }
mkdir -p "$OUT"
rm -rf "${OUT:?}/v035"
mkdir -p "$OUT/v035/src"
for f in xelp.c xelp.h xelpcfg.h XelpArduino.h; do
    git -C "$REPO" show "v0.3.5:src/$f" > "$OUT/v035/src/$f" 2>/dev/null \
        || git -C "$REPO" show "86fb2b1:src/$f" > "$OUT/v035/src/$f"
done
# shellcheck disable=SC2016  # the script runs inside the container, expanded there
docker run --rm --platform linux/amd64 -v "$REPO:/w:ro" -v "$OUT:/o" "$IMG" sh -c '
F="-mcpu=cortex-m0 -mthumb -Os -ffunction-sections -fdata-sections -ffreestanding -fno-stack-protector"
L="-nostdlib -nostartfiles -Wl,--gc-sections -T /w/tools/linksize/link.ld"
CXXF="-fno-exceptions -fno-rtti -fno-threadsafe-statics"
cd /o || exit 1
one() {   # label src-dir cxx-std app extra-link; returns 0 linked, 1 setup, 2 compile, 3 link
    label=$1; src=$2; std=$3; app=$4; extra=$5
    arm-none-eabi-gcc $F -c /w/tools/linksize/startup.c -o s.o || return 1
    arm-none-eabi-gcc $F -std=c89 -I"$src" -c "$src/xelp.c" -o x.o || return 1
    case $app in
        *.c)   arm-none-eabi-gcc $F -std=c89 -I"$src" -c "/w/tools/linksize/$app" -o a.o 2> "$label.cc.log" ;;
        *.cpp) arm-none-eabi-g++ $F $CXXF -std="$std" -I"$src" -c "/w/tools/linksize/$app" -o a.o 2> "$label.cc.log" ;;
    esac || { echo "$label COMPILE-FAILED $(grep -o "fatal error: [^:]*" "$label.cc.log" | head -1)"; return 2; }
    if arm-none-eabi-g++ $F $L s.o a.o x.o $extra -o "$label.elf" 2> "$label.link.log"; then
        set -- $(arm-none-eabi-size "$label.elf" | awk "NR==2{print \$1, \$2, \$3}")
        echo "$label flash=$(($1 + $2)) ram=$(($2 + $3)) $extra"
        return 0
    fi
    echo "$label LINK-FAILED $(grep -o "undefined reference to .[^ ]*" "$label.link.log" | sort -u | tr "\n" " ")"
    return 3
}
fail=0
one c-this     /w/src      c89   app_c.c         "" || fail=1
one cpp-this   /w/src      c++11 app_cpp.cpp     "" || fail=1
one c-0.3.5    /o/v035/src c89   app_c.c         "" || true
one c-0.3.5    /o/v035/src c89   app_c.c         "-lgcc" || true
one cpp-0.3.5  /o/v035/src c++17 app_cpp_035.cpp "-lgcc" || true
exit $fail
' | tee "$OUT/report.txt"
rc=$?
if [ $rc -ne 0 ]; then
    echo "=== linksize: this checkout does not link freestanding on Cortex-M0 (see above) ===" >&2
    exit 1
fi
echo "=== linksize: this checkout links with -nostdlib on Cortex-M0 (report: build/linksize/report.txt) ==="
