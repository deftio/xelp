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
# Also writes build/sizes.json and build/sizes.md (tools/size_tables.py).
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

CSV="${1:-$REPO_ROOT/build/sizes.csv}"
DRY_RUN=0
if [ "$1" = "--dry-run" ]; then
    DRY_RUN=1
    CSV="${2:-$REPO_ROOT/build/sizes.csv}"
fi

if [ ! -f "$CSV" ]; then
    echo "Error: $CSV not found."
    echo "Run 'bash tools/crossbuild.sh' first to generate it."
    exit 1
fi

echo "Reading $CSV ..."

# --- Generate the tables (tools/size_tables.py owns the format) -----------
# Rows are sorted by width (8, 16, 32, 64), then KEY code size.

MD_TABLE=$(python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --md) || { echo "Error: size_tables.py failed."; exit 1; }
HTML_TABLE=$(python3 "$SCRIPT_DIR/size_tables.py" "$CSV" --html) || { echo "Error: size_tables.py failed."; exit 1; }
ROW_COUNT=$(($(echo "$MD_TABLE" | wc -l) - 2))
echo "Found $ROW_COUNT targets."
python3 "$SCRIPT_DIR/size_tables.py" "$CSV"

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
VER=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['version'])" "$JSON")
mkdir -p "$REPO_ROOT/dev/sizes"
if [ $DRY_RUN -eq 1 ]; then
    echo "  DRY-RUN dev/sizes/xelp-$VER-sizes.json (would write)"
else
    cp "$JSON" "$REPO_ROOT/dev/sizes/xelp-$VER-sizes.json"
    echo "  UPDATED dev/sizes/xelp-$VER-sizes.json"
fi

echo ""
echo "Done."
