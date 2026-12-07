#!/usr/bin/env bash
# Build the checked-in browser module. Requires Clang with wasm32 and wasm-ld.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
mkdir -p tmp
work=$(mktemp -d "$root/tmp/xelp-web-demo.XXXXXX")
trap 'rm -f "$work"/imports.txt "$work"/xelp.o "$work"/console.o "$work"/console.wasm; rmdir "$work"' EXIT

cc=${WEB_CC:-clang}
linker=${WEB_WASM_LD:-wasm-ld}
flags=(--target=wasm32 -Os -ffreestanding -fno-stack-protector -Isrc)
warnings=(-Wall -Wextra -Werror -pedantic)

printf '%s\n' board_putc board_led board_adc board_mode > "$work/imports.txt"

"$cc" "${flags[@]}" "${warnings[@]}" -std=c89 -c src/xelp.c -o "$work/xelp.o"
"$cc" "${flags[@]}" "${warnings[@]}" -std=c89 -c pages/demo/console.c -o "$work/console.o"
"$cc" "${flags[@]}" "${warnings[@]}" -std=c++11 -fsyntax-only pages/demo/console.cpp
"$linker" --no-entry --strip-all --export=demo_reset --export=demo_input \
    "--allow-undefined-file=$work/imports.txt" \
    "$work/console.o" "$work/xelp.o" -o "$work/console.wasm"

cp "$work/console.wasm" pages/demo/console.wasm
wc -c pages/demo/console.wasm
