#!/bin/bash
# size_profiles.sh -- Report xelp compiled size across feature profiles.
#
# Runs inside the xelp-crossbuild docker image to get ARM Cortex-M0
# (Thumb) sizes. Falls back to host gcc (x86-64) if docker is unavailable.
#
# Every XELP_ENABLE_* flag is #undef'd first and only the listed ones are
# turned back on, so a row measures exactly the features it names.  These
# are Cortex-M0 (-mcpu=cortex-m0) figures; the published tables come from
# tools/crossbuild.sh (plain -mthumb) and differ by a few percent.
#
# Usage:
#   ./dev/size_profiles.sh          (from repo root)
#   make sizes                      (if wired into Makefile)

set -e

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OVR_NAME="xelp_ovr.h"

# --- Detect build environment -------------------------------------------

DOCKER_IMG="xelp-crossbuild:latest"
USE_DOCKER=0

if docker image inspect "$DOCKER_IMG" >/dev/null 2>&1; then
    USE_DOCKER=1
fi

# --- Build function -----------------------------------------------------

# Writes an override header, compiles, and prints the text size.
# Args: label flag [flag ...]
build() {
    local label="$1"; shift
    # A fresh directory per row: Docker Desktop's file sharing can serve a
    # cached copy of a header rewritten at the same path, which made rows
    # repeat the previous row's ARM size.
    local ovrdir
    ovrdir=$(mktemp -d "${TMPDIR:-/tmp}/xelp_sizes.XXXXXX")
    local ovr="$ovrdir/$OVR_NAME"

    # Undef all feature flags so #ifndef guards in xelpcfg.h don't shadow
    # the selective re-enables below.
    cat > "$ovr" << 'HEADER'
#undef XELP_ENABLE_CLI
#undef XELP_ENABLE_LINE_EDIT
#undef XELP_ENABLE_HISTORY
#undef XELP_ENABLE_KEY
#undef XELP_ENABLE_THR
#undef XELP_ENABLE_HELP
#undef XELP_ENABLE_ARGV
#undef XELP_ENABLE_NUMOUT
HEADER

    for flag in "$@"; do
        echo "#define $flag 1" >> "$ovr"
    done

    local sz_arm="" sz_host=""
    local obj="$ovrdir/xelp.o"

    if [ $USE_DOCKER -eq 1 ]; then
        sz_arm=$(docker run --rm --platform linux/amd64 \
            -v "$REPO_ROOT:/work:ro" \
            -v "$ovrdir:/ovr:ro" \
            "$DOCKER_IMG" sh -c "
                arm-none-eabi-gcc -Os -mcpu=cortex-m0 -mthumb -c \
                    -I/work/src -I/ovr -DXELP_CONFIG_OVERRIDE \
                    /work/src/xelp.c -o /tmp/out.o 2>/dev/null && \
                arm-none-eabi-size /tmp/out.o | awk 'NR==2{print \$1}'
            " 2>/dev/null) || sz_arm=""
        [ -n "$sz_arm" ] || sz_arm="FAIL"
    fi

    # Host gcc (always available, provides x86-64 or aarch64 baseline)
    if gcc -Os -c -I"$REPO_ROOT/src" -I"$ovrdir" -DXELP_CONFIG_OVERRIDE \
            "$REPO_ROOT/src/xelp.c" -o "$obj" 2>/dev/null; then
        sz_host=$(size "$obj" 2>/dev/null | awk 'NR==2{print $1}')
    fi
    [ -n "$sz_host" ] || sz_host="FAIL"

    if [ $USE_DOCKER -eq 1 ]; then
        printf "%6s  %6s  %s\n" "${sz_arm:---}" "${sz_host:---}" "$label"
    else
        printf "%6s  %s\n" "${sz_host:---}" "$label"
    fi

    rm -rf "$ovrdir"
}

# --- Print table --------------------------------------------------------

echo ""
echo "xelp compiled .text sizes (bytes, -Os)"
echo ""

if [ $USE_DOCKER -eq 1 ]; then
    printf "%6s  %6s  %s\n" "ARM-M0" "Host" "Profile"
    printf "%6s  %6s  %s\n" "------" "------" "-------"
else
    echo "(docker image '$DOCKER_IMG' not found -- showing host gcc only)"
    echo ""
    printf "%6s  %s\n" "Host" "Profile"
    printf "%6s  %s\n" "------" "-------"
fi

C=XELP_ENABLE_CLI; LE=XELP_ENABLE_LINE_EDIT; H=XELP_ENABLE_HELP
K=XELP_ENABLE_KEY; T=XELP_ENABLE_THR; A=XELP_ENABLE_ARGV
N=XELP_ENABLE_NUMOUT; HI=XELP_ENABLE_HISTORY

build "1.  KEY only"                  $K
build "2.  CLI only"                  $C
build "3.  CLI + help"                $C $H
build "4.  CLI + key"                 $C $K
build "5.  CLI + help + key"          $C $H $K
build "6.  CLI + help + key + thru"   $C $H $K $T
build "7.  CLI + line edit"           $C $LE
build "8.  CLI + LE + help"           $C $LE $H
build "9.  CLI + LE + help + key"     $C $LE $H $K
build "10. + thru"                    $C $LE $H $K $T
build "11. + argv"                    $C $LE $H $K $T $A
build "12. + number output"           $C $LE $H $K $T $A $N
build "13. + history (everything)"    $C $LE $H $K $T $A $N $HI
echo ""
