#!/usr/bin/env python3
"""size_tables.py -- turn the cross-build size data into JSON and Markdown.

Reads build/sizes.csv (written by tools/compactbuilds-docker.sh through
tools/crossbuild.sh) and build/sizes-config.txt (the buffer settings behind
the RAM figures), and writes:

  build/sizes.json   one record per target: code bytes and RAM bytes for the
                     KEY, CLI and FULL configurations, plus the settings
  build/sizes.md     the same data as a Markdown table, with a reference line

Usage:
  python3 tools/size_tables.py [CSV]            write build/sizes.json and .md
  python3 tools/size_tables.py [CSV] --md       print the Markdown table only
  python3 tools/size_tables.py [CSV] --html     print the HTML table only
  python3 tools/size_tables.py [CSV] --version-only   print the measured version
  --require-complete  fail if any code or RAM figure is missing (the release
                      tables need every one; the report alone shows n/a)
  --baseline FILE   a sizes.json from an earlier release: adds the change in
                    FULL code to each row.  By default the newest
                    dev/sizes/xelp-X.Y.Z-sizes.json older than this version
                    is used; --no-baseline turns the comparison off.
  --version V       the version to record (default: the measured source's
                    XELP_VERSION, from sizes-config.txt)

The reference line (--reference, default 5120 bytes) is information only:
it names the 32-bit targets whose FULL code is above it.  Nothing fails on
size.  Code is .text (with read-only data, as GNU size counts it);
RAM is sizeof(XELP), the bytes of one console instance.  xelp itself keeps
no static state, which the static_ram column confirms where it can be read.
"""

import argparse
import csv
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONFIGS = {
    "key": "KEY only",
    "cli": "KEY + CLI + LINE_EDIT + HELP",
    "full": "every feature: CLI, LINE_EDIT, HISTORY, HELP, KEY, THR, ARGV, NUMOUT",
}


def num(v):
    """An integer, or None for 'unavail' / FAIL / empty."""
    try:
        return int(v)
    except (TypeError, ValueError):
        return None


def vstring(v):
    return f"{(v >> 16) & 0xFF}.{(v >> 8) & 0xFF}.{v & 0xFF}"


def checkout_version():
    """XELP_VERSION of this checkout's src/xelp.h."""
    text = (ROOT / "src" / "xelp.h").read_text(encoding="utf-8")
    m = re.search(r"#define\s+XELP_VERSION\s+\(0x([0-9A-Fa-f]+)UL\)", text)
    return vstring(int(m.group(1), 16)) if m else "unknown"


def measured_version(csv_path):
    """XELP_VERSION of the source the cross-build compiled (it may be another
    tree, through XELP_SRC_DIR), as the build recorded it."""
    v = settings(csv_path).get("xelp_version")
    return vstring(v) if v is not None else None


def load(csv_path):
    rows = []
    with open(csv_path, newline="", encoding="utf-8") as f:
        for r in csv.DictReader(f):
            rows.append({
                "cpu": r["cpu"],
                "width": int(r["width"]),
                "compiler": r["compiler"],
                "code": {k: num(r.get(k)) for k in CONFIGS},
                "ram": {k: num(r.get(k + "_ram")) for k in CONFIGS},
                "static_ram": num(r.get("static_ram")),
            })
    rows.sort(key=lambda r: (r["width"], r["code"]["key"] or 0, r["cpu"]))
    return rows


def settings(csv_path):
    path = Path(csv_path).with_name("sizes-config.txt")
    out = {}
    if path.is_file():
        for part in path.read_text(encoding="utf-8").strip().split(","):
            if "=" in part:
                k, v = part.split("=", 1)
                out[k.strip()] = num(v)
    return out


def cell(v):
    return "n/a" if v is None else str(v)


def missing(rows):
    return [f"{r['cpu']} {kind} {k}" for r in rows for kind in ("code", "ram")
            for k in CONFIGS if r[kind][k] is None]


def over_reference(rows, budget):
    return [r for r in rows if r["width"] == 32 and r["code"]["full"] is not None
            and r["code"]["full"] > budget]


def add_baseline(rows, path):
    """Record the FULL code change against an earlier sizes.json."""
    old = json.loads(Path(path).read_text(encoding="utf-8"))
    prev = {(t["cpu"], t["compiler"]): t for t in old["targets"]}
    for r in rows:
        o = prev.get((r["cpu"], r["compiler"]))
        a, b = r["code"]["full"], o["code"]["full"] if o else None
        r["full_change"] = None if a is None or b is None else a - b
    return old.get("version", "?")


def vtuple(v):
    try:
        return tuple(int(x) for x in v.split("."))
    except ValueError:
        return None


def default_baseline(current):
    """The newest dev/sizes/xelp-X.Y.Z-sizes.json older than `current`."""
    cur = vtuple(current)
    best = None
    for f in (ROOT / "dev" / "sizes").glob("xelp-*-sizes.json"):
        v = vtuple(f.name[len("xelp-"):-len("-sizes.json")])
        if v and cur and v < cur and (best is None or v > best[0]):
            best = (v, f)
    return str(best[1]) if best else None


def signed(v):
    return "n/a" if v is None else f"{v:+d}"


def markdown(rows, base_version=None):
    extra = f" | FULL vs {base_version}" if base_version else ""
    lines = [
        "| CPU | Width | Compiler | KEY code | CLI code | FULL code" + extra + " | KEY RAM | CLI RAM | FULL RAM |",
        "|-----|------:|----------|---------:|---------:|----------:" + ("|---------:" if base_version else "")
        + "|--------:|--------:|---------:|",
    ]
    for r in rows:
        c, m = r["code"], r["ram"]
        d = f" | {signed(r.get('full_change'))}" if base_version else ""
        lines.append(
            f"| {r['cpu']} | {r['width']} | {r['compiler']} | {cell(c['key'])} | {cell(c['cli'])} | "
            f"{cell(c['full'])}{d} | {cell(m['key'])} | {cell(m['cli'])} | {cell(m['full'])} |")
    return "\n".join(lines)


def html(rows):
    right = ' style="text-align:right"'
    head = "".join(f"<th{right if i not in (0, 2) else ''}>{h}</th>" for i, h in enumerate(
        ["CPU", "Width", "Compiler", "KEY code", "CLI code", "FULL code", "KEY RAM", "CLI RAM", "FULL RAM"]))
    out = ["<table>", f"<thead><tr>{head}</tr></thead>", "<tbody>"]
    for r in rows:
        c, m = r["code"], r["ram"]
        vals = [r["width"], None, c["key"], c["cli"], c["full"], m["key"], m["cli"], m["full"]]
        tds = [f"<td>{r['cpu']}</td>", f"<td{right}>{r['width']}</td>", f"<td>{r['compiler']}</td>"]
        tds += [f"<td{right}>{cell(v)}</td>" for v in vals[2:]]
        out.append("<tr>" + "".join(tds) + "</tr>")
    out += ["</tbody>", "</table>"]
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", nargs="?", default=str(ROOT / "build" / "sizes.csv"))
    ap.add_argument("--md", action="store_true", help="print the Markdown table only")
    ap.add_argument("--html", action="store_true", help="print the HTML table only")
    ap.add_argument("--reference", type=int, default=5120,
                    help="32-bit FULL code reference in bytes (information only)")
    ap.add_argument("--require-complete", action="store_true",
                    help="fail if any code or RAM figure is missing")
    ap.add_argument("--version-only", action="store_true", help="print the measured version and stop")
    ap.add_argument("--baseline", help="sizes.json of an earlier release to compare FULL code with")
    ap.add_argument("--no-baseline", action="store_true", help="do not compare with an earlier release")
    ap.add_argument("--version", help="version to record (default: the measured source)")
    args = ap.parse_args()

    if not Path(args.csv).is_file():
        sys.exit(f"size_tables: {args.csv} not found; run 'bash tools/crossbuild.sh' first")
    if not args.version:
        args.version = measured_version(args.csv)
        if not args.version:
            args.version = checkout_version()
            print(f"size_tables: {Path(args.csv).with_name('sizes-config.txt')} has no xelp_version; "
                  f"assuming this checkout's {args.version}", file=sys.stderr)
    if args.version_only:
        print(args.version)
        return
    if not args.baseline and not args.no_baseline:
        args.baseline = default_baseline(args.version)
    rows = load(args.csv)
    gaps = missing(rows)
    if args.require_complete and gaps:
        sys.exit("size_tables: missing measurements: " + ", ".join(gaps))
    base_version = add_baseline(rows, args.baseline) if args.baseline else None
    if args.md:
        print(markdown(rows, base_version))
        return
    if args.html:
        print(html(rows))
        return

    over = over_reference(rows, args.reference)
    data = {
        "version": args.version,
        "baseline": base_version,
        "units": "bytes",
        "code": ".text of xelp.o (GCC targets -Os); includes read-only tables",
        "ram": "sizeof(XELP): RAM for one console instance",
        "configs": CONFIGS,
        "settings": settings(args.csv),
        "reference": {"width": 32, "config": "full", "code_bytes": args.reference,
                      "enforced": False,
                      "over": [f"{r['cpu']} ({r['compiler']})" for r in over]},
        "missing": gaps,
        "targets": rows,
    }
    out_dir = Path(args.csv).parent
    (out_dir / "sizes.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    s = data["settings"]
    note = ""
    if s:
        note = (f"RAM uses XELP_CMDBUFSZ={s.get('cmdbufsz')}, XELP_HIST_DEPTH={s.get('hist_depth')}, "
                f"XELP_ARGVBUFSZ={s.get('argvbufsz')} and {s.get('regs')} registers.\n\n")
    budget_line = (f"32-bit FULL code reference (information only): {args.reference} bytes. "
                   + ("All 32-bit targets are within it." if not over else
                      "Above it: " + ", ".join(data["reference"]["over"]) + "."))
    (out_dir / "sizes.md").write_text(
        f"# xelp {data['version']} compiled sizes\n\n"
        "Code is .text bytes of xelp.o (-Os). RAM is sizeof(XELP), one console instance; "
        "stack and application buffers are not included. xelp's source has no mutable globals, and "
        "static RAM (.data + .bss of xelp.o) is recorded per target where the toolchain reports it.\n\n" + note + markdown(rows, base_version) + "\n\n" + budget_line + "\n",
        encoding="utf-8")
    print(f"size_tables: wrote {out_dir / 'sizes.json'} and {out_dir / 'sizes.md'}")
    print(budget_line)
    if gaps:
        print("Missing measurements (shown as n/a): " + ", ".join(gaps))


if __name__ == "__main__":
    main()
