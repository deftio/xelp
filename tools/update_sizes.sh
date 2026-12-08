#!/bin/bash
# update_sizes.sh -- Update size tables in docs from build/sizes.csv
#
# Reads build/sizes.csv (produced by crossbuild.sh / compactbuilds-docker.sh)
# and patches the size tables in:
#   - README.md           (Markdown table)
#   - pages/index.html    (HTML table)
#
# Tables are delimited by a pair of <!-- Build Size Table --> markers.
# The script wipes everything between them and inserts fresh rows.
# Rows are sorted by width (8→16→32→64), then KEY size ascending.
# Also writes build/sizes.json and build/sizes.md (tools/size_tables.py) and
# records this release's dev/sizes/xelp-X.Y.Z-sizes.json, the baseline for
# the next release.  It refuses a report measured from another source tree
# (XELP_SRC_DIR) or one with missing measurements.  --dry-run writes nothing.
#
# Usage:
#   bash tools/update_sizes.sh                      # default: build/sizes.csv
#   bash tools/update_sizes.sh path/to/sizes.csv    # explicit CSV path
#   bash tools/update_sizes.sh --dry-run             # preview without writing
#
# Run from the repository root directory.

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

DRY_RUN=0
if [ "${1:-}" = "--dry-run" ]; then
    DRY_RUN=1
    shift
fi
CSV="${1:-$REPO_ROOT/build/sizes.csv}"

if [ ! -f "$CSV" ]; then
    echo "Error: $CSV not found."
    echo "Run 'bash tools/crossbuild.sh' first to generate it."
    exit 1
fi

echo "Reading $CSV ..."

# --- Generate the tables (tools/size_tables.py owns the format) -----------
# Rows are sorted by width (8, 16, 32, 64), then KEY code size.

# The published tables describe this checkout, so the report must have been
# measured from it, and every figure must be present.
VER=$(python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --version-only) || { echo "Error: size_tables.py failed."; exit 1; }
HDR_VER=$(sed -n 's/^#define[[:space:]]*XELP_VERSION[[:space:]]*(0x\([0-9A-Fa-f]*\)UL).*/\1/p' "$REPO_ROOT/src/xelp.h")
HDR_VER=$(printf '%d.%d.%d' $((0x$HDR_VER >> 16 & 255)) $((0x$HDR_VER >> 8 & 255)) $((0x$HDR_VER & 255)))
if [ "$VER" != "$HDR_VER" ]; then
    echo "Error: $CSV was measured from xelp $VER, but this checkout is $HDR_VER."
    echo "Re-run 'bash tools/crossbuild.sh' without XELP_SRC_DIR."
    exit 1
fi

MD_TABLE=$(python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --md --require-complete) || { echo "Error: size_tables.py failed."; exit 1; }
HTML_TABLE=$(python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --html --require-complete) || { echo "Error: size_tables.py failed."; exit 1; }
ROW_COUNT=$(($(echo "$MD_TABLE" | wc -l) - 2))
echo "Found $ROW_COUNT targets, measured from xelp $VER."
if [ $DRY_RUN -eq 0 ]; then
    python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --require-complete
fi

# --- Helper: replace content between markers ------------------------------

patch_file() {
    local file="$1"
    local replacement="$2"
    local marker='<!-- Build Size Table -->'

    if [ ! -f "$file" ]; then
        echo "  SKIP $file (not found)"
        return
    fi

    if ! grep -qF "$marker" "$file"; then
        echo "  SKIP $file (no marker)"
        return
    fi

    # Write replacement to a temp file (awk -v can't handle multi-line).
    local replfile tmpfile
    replfile=$(mktemp)
    tmpfile=$(mktemp)
    printf '%s\n' "$replacement" > "$replfile"

    awk -v m="$marker" -v rf="$replfile" '
        BEGIN { seen=0 }
        index($0, m) {
            if (seen == 0) {
                print $0
                while ((getline line < rf) > 0) print line
                close(rf)
                seen=1
                next
            } else {
                print $0
                seen=2
                next
            }
        }
        seen==1 { next }
        { print }
    ' "$file" > "$tmpfile"
    rm -f "$replfile"

    if [ $DRY_RUN -eq 1 ]; then
        echo "  DRY-RUN $file (would update)"
        rm -f "$tmpfile"
    else
        mv "$tmpfile" "$file"
        echo "  UPDATED $file"
    fi
}

# --- Patch files ----------------------------------------------------------

echo ""
echo "Patching size tables ..."
patch_file "$REPO_ROOT/README.md"         "$MD_TABLE"
patch_file "$REPO_ROOT/pages/index.html"  "$HTML_TABLE"

# --- Record this release's sizes (the baseline for the next release) -------
JSON="$(dirname "$CSV")/sizes.json"
if [ $DRY_RUN -eq 1 ]; then
    echo "  DRY-RUN dev/sizes/xelp-$VER-sizes.json (would write)"
else
    mkdir -p "$REPO_ROOT/dev/sizes"
    cp "$JSON" "$REPO_ROOT/dev/sizes/xelp-$VER-sizes.json"
    echo "  UPDATED dev/sizes/xelp-$VER-sizes.json"
fi

echo ""
echo "Done."
