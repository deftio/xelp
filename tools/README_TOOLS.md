# tools/

Development and build tools for the xelp library. None of these tools are
required to use xelp in your project -- they support development, testing,
and cross-compilation workflows.

## Banner Generator

**`generate_banner.py`** -- Render text as ASCII art banners and optionally
export as C `#define` macros for embedding in header files.

Requires Python 3.7+. No external dependencies.

```
# Display a banner at the terminal
python3 tools/generate_banner.py "Hello World"

# Use the compact 3-row font
python3 tools/generate_banner.py "xelp" --font small

# Read ASCII art from a file
python3 tools/generate_banner.py -f my_logo.txt

# Output as a C #define macro
python3 tools/generate_banner.py "My App" --c-macro APP_BANNER_STR

# Write C macro to a file
python3 tools/generate_banner.py "My App" --c-macro APP_BANNER_STR -o banner.h

# Output just the escaped C string (no #define wrapper)
python3 tools/generate_banner.py "test" --raw

# Pad each line to a fixed width
python3 tools/generate_banner.py "xelp" -w 40
```

Fonts:

| Font | Rows | Description |
|------|------|-------------|
| `standard` | 5 | Default. Figlet-style block letters. |
| `small` | 3 | Compact font for constrained targets. |

Run `python3 tools/generate_banner.py --help` for full usage.

---

## Cross-Compilation Size Report

**`crossbuild.sh`** -- Build a Docker image with cross-compilers and run
xelp through all of them, reporting object file and `.text` section sizes
for each target architecture.

Requires Docker.

```
# Build image and run report
bash tools/crossbuild.sh

# Only rebuild the Docker image
bash tools/crossbuild.sh --build

# Only run the report (image must already exist)
bash tools/crossbuild.sh --run
```

Targets compiled:

| Target | Compiler |
|--------|----------|
| x86-64 | GCC, Clang |
| x86-32 | GCC, TCC |
| AArch64 (ARM64) | aarch64-linux-gnu-gcc |
| ARM32 (bare metal) | arm-none-eabi-gcc |
| ARM32 Thumb | arm-none-eabi-gcc -mthumb |
| MSP430 | msp430-gcc |
| AVR5 (ATmega328P) | avr-gcc |
| AVR ATtiny85 | avr-gcc |
| Xtensa LX106 (ESP8266) | xtensa-lx106-elf-gcc |
| Xtensa LX7 (ESP32-S3) | xtensa-esp-elf-gcc |
| 68HC11 | m68hc11-gcc |
| PowerPC | powerpc-linux-gnu-gcc |

The report also writes `build/sizes.csv` (CSV with columns:
`cpu,width,compiler,key,cli,full,key_ram,cli_ram,full_ram,static_ram`) and
`build/sizes-config.txt` (the buffer sizes behind the RAM columns), then
runs `size_tables.py`. The `*_ram` columns are `sizeof(XELP)` in each
configuration, found by a compile-time binary search that works with every
compiler; `static_ram` is `.data` + `.bss` of `xelp.o` where GNU `size` can
read it. `XELP_SRC_DIR=<dir>` measures another copy of `src/` (for example
an older release checked out with `git worktree`) with these tools.

Supporting files:

- **`Dockerfile.crossbuild`** -- Docker image definition (Ubuntu 22.04 + toolchains).
- **`compactbuilds-docker.sh`** -- The script that runs inside the container.
- **`compactbuilds.sh`** -- Original host-native version (requires all
  toolchains installed locally).

---

## Feature Profile Size Report

**`../dev/size_profiles.sh`** -- Report compiled `.text` sizes across 9
feature profiles (from CLI-only to full). Uses Docker (`xelp-crossbuild:latest`)
for ARM Cortex-M0 Thumb sizes, falls back to host GCC if Docker is unavailable.

```
# From the repo root:
bash dev/size_profiles.sh

# Or via make:
make sizes
```

Output example (with Docker):

```
xelp compiled .text sizes (bytes, -Os)

ARM-M0    Host  Profile
------  ------  -------
  1396    2664  1. CLI only
  1496    2844  2. CLI + help
  1500    2876  3. CLI + key
  1874    3572  4. CLI + help + key
  1910    3616  5. CLI + help + key + thru
  1840    3584  6. CLI + line edit
  1936    3764  7. CLI + line edit + help
  2358    4452  8. CLI + LE + help + key
  2394    4496  9. Full (all features)
```

Requires the `xelp-crossbuild:latest` Docker image (see `tools/Dockerfile.crossbuild`).
Without Docker, shows host GCC sizes only.

---

## Size Table Updater

**`size_tables.py`** -- Turn `build/sizes.csv` into `build/sizes.json` and
`build/sizes.md` (code and RAM per target, the change in FULL code since
the newest earlier release in `dev/sizes/`, and a 5 KB reference line,
information only). The version is the measured source's, recorded by the
cross-build in `build/sizes-config.txt`. `--md` and `--html` print just the
table; `--version-only` prints the measured version; `--require-complete`
fails if any code or RAM figure is missing. `make size-report` runs the
cross-build, which runs this.

**`update_sizes.sh`** -- Read `build/sizes.csv` and patch the compiled-size
tables in `README.md` and `pages/index.html` (tables from
`size_tables.py`), and record the release's sizes as
`dev/sizes/xelp-X.Y.Z-sizes.json`, the next release's baseline.

Tables are delimited by a pair of `<!-- Build Size Table -->` markers.
Rows are sorted by CPU width ascending (8 → 16 → 32 → 64), then KEY size
ascending within each group.

```
# After running crossbuild.sh:
bash tools/update_sizes.sh

# Preview without writing:
bash tools/update_sizes.sh --dry-run

# Explicit CSV path:
bash tools/update_sizes.sh path/to/sizes.csv
```

---

## Parser State Machine Generator

**`xelp_parser_sm_gen.py`** -- Generate the parser state machine transition
tables used by the tokenizer in `xelp.c`.

Requires Python 3.7+.

```
# Write the table to xelp_psm_tables.c
python3 tools/xelp_parser_sm_gen.py

# Specify the output file
python3 tools/xelp_parser_sm_gen.py -p my_tables.c

# Compare the tables in xelp.c with the generator (part of make lint)
python3 tools/xelp_parser_sm_gen.py --check src/xelp.c
```

The state machine defines how the tokenizer walks through input characters,
handling whitespace, comments, quoted strings, escape sequences, and
statement terminators. The generator writes the tables in the packed form
`xelp.c` reads: two bytes per entry, built with `_PSM(ch, flags, next)`,
with the exec flags in the high nibble and the next state in the low
nibble, and a jump table of byte offsets. It refuses a table whose flags or
states need more than 4 bits, or a state without a final default (0)
entry.

To change the tokenizer, edit the table in the generator, generate it, and
paste the table and jump table into `xelp.c`. `make lint` fails if the two
disagree.

`-b FILE` also writes the experimental bracket-support table. Its bracket
end flag is `0x10`, which does not fit the packed format, so the generator
reports that instead of writing it; it needs a wider entry before it can be
used.

Supporting files:

- **`make_sm_tab.c`** -- Original C version of the state machine table
  generator (superseded by the Python version).
- **`parser-sm-table.c`** -- Generated C output from `make_sm_tab.c`.
- **`runtab.sh`** -- Convenience script to compile and run `make_sm_tab.c`.

---

## Version Extractor

**`extract_version.c`** -- Tiny C program that `#include`s `xelp.h` and
emits the version as machine-readable YAML.  The version is resolved by the
C preprocessor, not by regex -- so it is always consistent with the compiled
library.

Requires only a C compiler (gcc, clang, tcc, etc.).

```
# Via make (writes build/xelp_version.yaml)
make version

# Manually
gcc tools/extract_version.c -Isrc -o build/extract_version
build/extract_version                      # YAML to stdout
build/extract_version build/version.yaml   # YAML to file
```

Output example:

```yaml
# Auto-generated from XELP_VERSION in src/xelp.h -- do not edit
version_hex: "0x00000201"
major: 0
minor: 2
patch: 1
version: "0.2.1"
tag: "v0.2.1"
```

Used by `release.sh` and the GitHub Actions release workflow.  Any
CI/CD step that needs the version should compile and run this tool rather
than parsing `xelp.h` directly.

---

## Release Script

**`release.sh`** -- The release, one command. Runs local CI, opens the
release PR, waits for GitHub CI, asks once, then squash-merges, tags and
publishes. Uses `extract_version.c` to read the version from `xelp.h` via
the C preprocessor. `./tools/release.sh --help` prints the steps.

```
./tools/release.sh                  # release (one prompt, after CI)
./tools/release.sh --yes            # no prompt
./tools/release.sh --validate       # local CI only
./tools/release.sh --release-local  # publish from this machine (fallback)
```

See `tools/release.md` for detailed documentation and troubleshooting.

---

## Site Pages

**`build_pages.py`** -- Build the tutorial, terminal, quick-start and porting
pages from their Markdown sources in `docs/`. The tutorial uses the vendored
Highlight.js bundle to highlight labeled code fences. Links to other guides that
have a page point at the page; other repository files point at GitHub. The
terminal page also gets an "At a glance" walkthrough of keys and screens.
`make pages` writes them; `make pages-check` (part of `make check`) fails if
a page is out of date. Needs Python-Markdown (`pip install markdown`).

The same generator creates `pages/try.html` and embeds its C and C++ source
tabs from `pages/demo/`. To rebuild the module hosted by the demo, run
`bash tools/build_web_demo.sh` with a Clang that supports wasm32 and a
`wasm-ld` on `PATH`. Use `WEB_CC` and `WEB_WASM_LD` to select other paths.
The build also checks the C++ example with the wasm32 target. The checked-in
module serves directly from GitHub Pages. Building the site HTML does not
require the WebAssembly toolchain.

Rebuild the module whenever `src/` changes, or the demo shows the old
behavior; nothing checks it automatically. Without a local wasm toolchain,
the cross-build image has Clang 14 with wasm32, and Ubuntu's `lld-14`
package adds `wasm-ld`:

```bash
docker run --rm --platform linux/amd64 -v "$PWD":/w -w /w xelp-crossbuild:latest \
  bash -c 'apt-get update -qq && apt-get install -y -qq lld-14 &&
           WEB_CC=clang-14 WEB_WASM_LD=wasm-ld-14 bash tools/build_web_demo.sh'
```

Different Clang versions produce different bytes for the same source (the
0.4.2 module was rebuilt this way), so check a rebuilt module by running it,
not by comparing bytes.

## Configuration Tests

**`config-tests.sh`** (`make tests-config`, part of `make validate`) checks
the two ways settings can go wrong.

- **Switch spellings** - every `XELP_ENABLE_*`, `XELP_ENTER_LF` and
  `XELP_ENTER_CR`, written as `-DX`, `-DX=1`, `-DX=0`, `#define X 0` and
  `#undef X`, alone and with the switches that depend on it, compiled as
  C89 with `-pedantic -Werror` by each compiler found. `=0` must mean off.
- **Layout mismatch** - the programs in `tests/config/` are built with
  settings that differ from `xelp.c`'s (smaller and larger buffers, history
  depth, registers, no prompt, LF-only Enter, and an equal-sized layout with
  different offsets) and drive every entry point on an object surrounded by
  guard bytes. Each must get `XELP_E_LAYOUT` and leave the guards intact.
  They run under ASan and UBSan when the compiler supports them, in C and
  C++.

## README Link Check

**`readme-links-check.py`** (part of `make lint`) fails if `README.md` has a
relative link, or a link pinned to a version other than `src/xelp.h`'s. The
README ships in the PlatformIO, Arduino and ESP-IDF packages without
`docs/`, so its links point at `https://github.com/deftio/xelp/blob/vX.Y.Z/`.
`update_badges.py`, run by the release script, moves the pin to the new
version along with the badges.
