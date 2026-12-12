#!/usr/bin/env bash
# symcheck.sh -- prove xelp.o references no external symbol.
#
# xelp has no library dependencies, so it never touches the programmer's link
# line.  Compilers can still insert calls on their own: memcpy/memset for
# struct copies or loop idioms, and arithmetic helpers (__aeabi_idiv,
# __udivsi3, ...) for runtime division on cores without a divide
# instruction.  This script compiles standalone, non-instrumented xelp.o
# objects with -ffreestanding -fno-stack-protector for every profile in
# tools/profiles.txt at -O0 -Os -O2 -O3, and lists `nm -u` for each.
#
# Usage:
#   bash tools/symcheck.sh              report only (exit 0)
#   bash tools/symcheck.sh --strict     fail if any object has an undefined symbol
#   add --m0 to also build for Cortex-M0 (arm-none-eabi-gcc in the
#   xelp-crossbuild Docker image)
#
# Compilers: a real GCC (not Apple's clang alias) and clang.  Override with
# SYMCHECK_GCC=... SYMCHECK_CLANG=...

set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/symcheck"
STRICT=0
M0=0
for a in "$@"; do
    case "$a" in
        --strict) STRICT=1 ;;
        --m0)     M0=1 ;;
        *) echo "symcheck: unknown option $a" >&2; exit 2 ;;
    esac
done

find_gcc() {
    local c version
    for c in ${SYMCHECK_GCC:-} gcc-15 gcc-14 gcc-13 gcc-12 gcc; do
        command -v "$c" >/dev/null 2>&1 || continue
        version=$("$c" --version 2>/dev/null) || continue
        if grep -qi clang <<< "${version%%$'\n'*}"; then continue; fi
        echo "$c"; return 0
    done
    return 1
}
GCC="$(find_gcc)" || { echo "symcheck: no real GCC found (Apple's gcc is clang)." >&2
    echo "  Install one: brew install gcc   (or set SYMCHECK_GCC=...)" >&2; exit 1; }
CLANG="${SYMCHECK_CLANG:-clang}"
command -v "$CLANG" >/dev/null 2>&1 || { echo "symcheck: $CLANG not found" >&2; exit 1; }

OPTS="-O0 -Os -O2 -O3"
FLAGS="-std=c89 -pedantic -Wall -Wextra -Werror -ffreestanding -fno-stack-protector"

rm -rf "$OUT"; mkdir -p "$OUT"

# Write an override header for one profile into $1.
write_ovr() {
    local dir="$1"; shift
    mkdir -p "$dir"
    {
        for f in CLI LINE_EDIT HISTORY KEY THR HELP ARGV NUMOUT; do echo "#undef XELP_ENABLE_$f"; done
        for f in "$@"; do
            case "$f" in
                HISTORY_DEPTH=*) echo "#define XELP_HIST_DEPTH ${f#HISTORY_DEPTH=}" ;;
                NUMTYPE=int) printf '%s\n' '#include <limits.h>' '#define XELPNUM int' \
                    '#define XELPUNUM unsigned int' '#define XELPNUM_MAX INT_MAX' \
                    '#define XELPNUM_MIN INT_MIN' '#define XELPUNUM_MAX UINT_MAX' ;;
                *) echo "#define XELP_ENABLE_$f 1" ;;
            esac
        done
    } > "$dir/xelp_ovr.h"
}

bad=0
report() {   # label obj-undefined-list
    if [ -n "$2" ]; then
        printf "  %-40s %s\n" "$1" "$(echo "$2" | tr -s " \n" "  ")"
        bad=$((bad + 1))
    fi
}

echo "--- xelp.o undefined symbols (gcc: $GCC, clang: $CLANG) ---"
while read -r label rest; do
    case "$label" in ''|\#*) continue ;; esac
    # shellcheck disable=SC2086  # $rest is a list of #undef names, split on purpose
    write_ovr "$OUT/ovr/$label" $rest
    for cc in "$GCC" "$CLANG"; do
        for o in $OPTS; do
            obj="$OUT/$label-$(basename "$cc")$o.o"
            # shellcheck disable=SC2086  # $FLAGS and $o are flag lists, split on purpose
            if ! "$cc" $FLAGS $o -DXELP_CONFIG_OVERRIDE -I"$OUT/ovr/$label" -I"$REPO/src" \
                    -c "$REPO/src/xelp.c" -o "$obj" 2> "$OUT/err.txt"; then
                grep -v "overriding deployment version" "$OUT/err.txt" >&2 || true
                report "$label $(basename "$cc") $o" "COMPILE-FAILED"
                continue
            fi
            report "$label $(basename "$cc") $o" "$(nm -u "$obj" | awk '{print $NF}')"
        done
    done
done < "$REPO/tools/profiles.txt"

if [ "$M0" -eq 1 ]; then
    IMG="xelp-crossbuild:latest"
    docker image inspect "$IMG" >/dev/null 2>&1 || {
        echo "symcheck: Docker image $IMG missing (bash tools/crossbuild.sh builds it)" >&2; exit 1; }
    # Cross compilers turn struct copies and byte loops into memcpy/memset
    # on their own, differently per target (RISC-V and MSP430 did at -Os
    # where the host and M0 compilers did not), so check several.
    echo "--- Cortex-M0, RV32, Xtensa LX7, MSP430 (in $IMG) ---"
    m0="$(docker run --rm --platform linux/amd64 -v "$REPO:/work:ro" -v "$OUT/ovr:/ovr:ro" "$IMG" sh -c '
        while read -r label rest; do
            case "$label" in ""|\#*) continue ;; esac
            for t in "m0:arm-none-eabi-gcc -mcpu=cortex-m0 -mthumb" \
                     "rv32:riscv64-unknown-elf-gcc -march=rv32imac -mabi=ilp32" \
                     "lx7:xtensa-esp-elf-gcc" \
                     "msp430:msp430-gcc -mmcu=msp430f149"; do
                tag=${t%%:*}; cc=${t#*:}
                for o in -O0 -Os -O2 -O3; do
                    $cc '"$FLAGS"' $o -DXELP_CONFIG_OVERRIDE \
                        -I/ovr/$label -I/work/src -c /work/src/xelp.c -o /tmp/x.o || { echo "$label $tag $o|COMPILE-FAILED"; continue; }
                    echo "$label $tag $o|$(nm -u /tmp/x.o | awk "{print \$NF}" | tr "\n" " ")"
                done
            done
        done < /work/tools/profiles.txt')"
    while IFS='|' read -r lab syms; do
        report "$lab" "$syms"
    done <<< "$m0"
fi

if [ "$bad" -eq 0 ]; then
    echo "=== symcheck: every object has zero undefined symbols ==="
    exit 0
fi
echo "=== symcheck: $bad object(s) reference external symbols ==="
[ "$STRICT" -eq 1 ] && exit 1
exit 0
