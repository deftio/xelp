#!/usr/bin/env bash
# sdk-examples.sh -- build the examples/cpp ESP-IDF, Pico SDK and bare-metal
# examples against this checkout, in pinned Docker images.  `make sdk-examples`.
#
#   esp-idf    official espressif/idf image, pinned by digest; xelp resolves
#              to this checkout through main/idf_component.yml (path:), and
#              the build is checked to have used that path.
#   pico-sdk   tools/Dockerfile.pico (Ubuntu by digest, Pico SDK by commit)
#   bare-metal arm-none-eabi-gcc in the xelp-crossbuild image, linked with
#              -nostdlib: proves the C++ example needs no C or C++ library.
#
# Images are pulled or built once and reused.  Never skips: a missing Docker
# fails.

set -uo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$REPO/build/sdk-examples"
mkdir -p "$OUT"
cd "$REPO" || exit 1

IDF_IMAGE="espressif/idf:v5.4.4@sha256:9ce51d4ace496845678065dc86f8e55fb9c25fc9f01f45597042afa7ed546926"
PICO_IMAGE="xelp-pico:$(shasum -a 256 tools/Dockerfile.pico 2>/dev/null | cut -c1-12 || sha256sum tools/Dockerfile.pico | cut -c1-12)"
CROSS_IMAGE="xelp-crossbuild:latest"
FILTER="${1:-}"

if ! { command -v docker >/dev/null 2>&1 && docker info >/dev/null 2>&1; }; then
    echo "sdk-examples: Docker is required (and must be running)." >&2; exit 1
fi

fails=0
want() { [ -z "$FILTER" ] || [ "$FILTER" = "$1" ]; }
pass() { echo "  ok    $*"; }
fail() { echo "  FAIL  $*"; fails=$((fails + 1)); }

# Build from a clean copy of the files git would commit (tracked, plus new
# files that are not ignored), with working-tree changes,
# so stale build output in the checkout can never leak into the images.
SNAP="$OUT/src"
rm -rf "$SNAP"; mkdir -p "$SNAP/xelp"
git ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do [ -e "$f" ] && printf '%s\0' "$f"; done \
    | xargs -0 tar -cf - | tar -xf - -C "$SNAP/xelp"

if want esp-idf; then
    echo "--- esp-idf ($IDF_IMAGE) ---"
    log="$OUT/esp-idf.log"
    if docker run --rm --platform linux/amd64 -v "$SNAP/xelp:/xelp" -w /xelp/examples/cpp/esp-idf \
            "$IDF_IMAGE" bash -c 'idf.py set-target esp32s3 && idf.py build && cat dependencies.lock' > "$log" 2>&1; then
        if grep -Eq "path: .*(\.\./\.\./\.\./\.\.|/xelp)" "$log" && grep -q "source:" "$log" \
                && ! grep -q "components.espressif.com" <(sed -n '/xelp:/,/version:/p' "$log"); then
            pass "esp-idf builds against this checkout (dependencies.lock: local path)"
        else
            fail "esp-idf built, but xelp did not resolve to the local path"; grep -A6 "xelp:" "$log" | head -20
        fi
    else
        fail "esp-idf build (log: $log)"; grep -E "error|Error" "$log" | head -20
    fi
fi

if want pico-sdk; then
    echo "--- pico-sdk ($PICO_IMAGE) ---"
    if ! docker image inspect "$PICO_IMAGE" >/dev/null 2>&1; then
        docker build --platform linux/amd64 -t "$PICO_IMAGE" -f tools/Dockerfile.pico tools > "$OUT/pico-image.log" 2>&1 \
            || { fail "pico image build (log: $OUT/pico-image.log)"; tail -20 "$OUT/pico-image.log"; }
    fi
    log="$OUT/pico-sdk.log"
    if docker run --rm --platform linux/amd64 -v "$SNAP/xelp:/xelp" "$PICO_IMAGE" bash -c \
            'mkdir -p /tmp/b && cd /tmp/b && cmake /xelp/examples/cpp/pico-sdk -DPICO_BOARD=pico && make -j4 && ls -l xelp_example.uf2' \
            > "$log" 2>&1; then
        pass "pico-sdk builds (xelp_example.uf2)"
    else
        fail "pico-sdk build (log: $log)"; grep -E "error|Error" "$log" | head -20
    fi
fi

if want bare-metal; then
    echo "--- bare-metal (arm-none-eabi, -nostdlib) ---"
    log="$OUT/bare-metal.log"
    if docker run --rm --platform linux/amd64 -v "$SNAP/xelp:/xelp" "$CROSS_IMAGE" sh -c '
            set -e; cd /tmp
            F="-mcpu=cortex-m0 -mthumb -Os -ffunction-sections -fdata-sections -ffreestanding -fno-stack-protector"
            arm-none-eabi-gcc $F -std=c89 -I/xelp/src -c /xelp/src/xelp.c -o xelp.o
            for f in platform commands; do
                arm-none-eabi-g++ $F -std=c++11 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
                    -I/xelp/src -I/xelp/examples/cpp/bare-metal -c /xelp/examples/cpp/bare-metal/$f.cpp -o $f.o
            done
            arm-none-eabi-g++ $F -nostdlib -nostartfiles -Wl,--gc-sections -Wl,-e,main \
                platform.o commands.o xelp.o -o example.elf
            arm-none-eabi-size example.elf' > "$log" 2>&1; then
        pass "bare-metal links with -nostdlib: $(awk 'NR==2{print "text="$1" data="$2" bss="$3}' "$log")"
    else
        fail "bare-metal build (log: $log)"; tail -20 "$log"
    fi
fi

if [ "$fails" -ne 0 ]; then echo "=== sdk-examples: $fails failure(s) ==="; exit 1; fi
echo "=== sdk-examples: passed ==="
