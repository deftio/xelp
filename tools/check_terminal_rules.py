#!/usr/bin/env python3
"""check_terminal_rules.py -- is every terminal rule tested, and did it pass?

`make io-contract`, the last step of `make validate`.  It checks:

1. docs/terminal.md: every rule ID (**TIO-xx ...**) is unique and appears in
   the rule index, and the index lists nothing else.
2. REQUIRED below names, for every rule, the builds that must exercise it.
   A rule added to the page without an entry here fails, and so does an
   entry for a rule the page does not have.
3. The results of the test runs that `make validate` just made: for each
   rule and each required build, at least one assertion whose message
   starts with the rule ID ran and passed.  Any failed assertion fails.
   Only PASS counts: FAIL fails, and so does PASSWARN (a warning), in case a
   build ever runs without JumpBug's warnings-as-errors setting.
4. The results are from this tree: a log older than the sources and tests
   its build was made from is stale, and fails.

Results come from the JumpBug logs and the terminal-profile logs (BUILD is
--build-dir, default build; `make io-contract` passes $(BUILD_DIR)):

  default        xelp-test-log.yaml (make tests, the default build)
  <profile>      BUILD/profiles/<profile>/xelp-test-log.yaml (make tests-profiles)
  cpp            BUILD/cpp/*-test-log.yaml, one per compiler and C++ standard
                 (make tests-cpp); a rule must pass in every one
  term:<name>    BUILD/terminal-profiles/<name>.log (make tests-terminal-profiles)

A comment naming a rule is not evidence; only an assertion that ran is.
"""

import argparse
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Builds that must run and pass each rule.  The C editor builds cover both
# CLI editors; the term: builds cover every mode combination, including the
# ones without CLI that the unit suite cannot run in.
EDITORS = ["default", "append-only", "cli-only"]
REQUIRED = {
    "TIO-01": EDITORS + ["term:full"],
    "TIO-02": EDITORS + ["term:key-only"],
    "TIO-03": ["default", "cr-only", "lf-only", "term:cr-only", "term:lf-only", "term:key-only"],
    "TIO-04": ["default", "term:key-only", "term:no-cli", "term:no-key", "term:no-thr"],
    "TIO-05": ["default", "term:key-only", "term:no-cli"],
    "TIO-06": EDITORS + ["term:key-only", "term:thr-only"],
    "TIO-07": EDITORS + ["edit-no-history"],
    "TIO-08": EDITORS,
    "TIO-09": EDITORS,
    "TIO-10": ["default", "cli-only", "hist-depth3"],
    "TIO-11": EDITORS,
    "TIO-12": EDITORS,
    "TIO-13": ["default", "err-fallback", "cpp"],
    "TIO-14": ["default", "cpp"],
    "TIO-15": ["default", "append-only", "cpp"],
    "TIO-16": EDITORS + ["edit-no-history"],
    "TIO-17": ["term:key-only", "term:thr-only", "term:no-cli", "term:cli-only", "term:full"],
    "TIO-18": ["default", "term:thr-only", "term:no-cli"],
    "TIO-19": EDITORS,
    "TIO-20": ["default", "cli-only", "help-tab", "help-maxstr", "no-help-cmd", "cpp", "term:key-only"],
    "TIO-21": EDITORS + ["no-prompt", "cpp"],
}

RULE_RE = re.compile(r"\b(TIO-\d{2})\b")


def contract_rules():
    text = (ROOT / "docs/terminal.md").read_text(encoding="utf-8")
    rules = Counter(re.findall(r"^\*\*(TIO-\d{2})\b", text, re.M))
    index = Counter(re.findall(r"^\| (TIO-\d{2}) \|", text, re.M))
    if not rules or rules != index or max(rules.values()) != 1:
        sys.exit("io-contract: rule IDs in docs/terminal.md must be unique and match the rule index")
    return set(rules)


def jumpbug_results(path):
    """(rule, passed) for every assertion whose message starts with a rule ID."""
    out, name = [], None
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r'\s*testName:\s*"(.*)"', line)
        if m:
            name = m.group(1)
            continue
        m = re.match(r'\s*result:\s*"(.*)"', line)
        if m and name is not None:
            rm = re.match(r"(TIO-\d{2})\b", name)
            if rm:
                out.append((rm.group(1), m.group(1) == "PASS"))
            name = None
    return out


def terminal_results(path):
    out = []
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"(PASS|FAIL) (TIO-\d{2})\b", line)
        if m:
            out.append((m.group(2), m.group(1) == "PASS"))
    return out


CORE = ["src/xelp.c", "src/xelp.h", "src/xelpcfg.h"]


def source_paths(src, build):
    """The log files for a required build, and the files they were made from."""
    if src == "default":
        return [ROOT / "xelp-test-log.yaml"], CORE + ["tests/xelp_unit_tests.c"]
    if src == "cpp":
        return (sorted((build / "cpp").glob("*-test-log.yaml")),
                CORE + ["src/XelpCLI.h", "src/XelpArduino.h", "tests/xelp_cpp_tests.cpp"])
    if src.startswith("term:"):
        return [build / "terminal-profiles" / (src[5:] + ".log")], CORE + ["tests/xelp_terminal_profiles.c"]
    return ([build / "profiles" / src / "xelp-test-log.yaml"],
            CORE + ["tests/xelp_unit_tests.c", f"tests/profiles/{src}/xelp_ovr.h"])


def rel(path):
    try:
        return path.relative_to(ROOT)
    except ValueError:
        return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--build-dir", default="build", help="the build directory the tests wrote to")
    args = ap.parse_args()
    build = (ROOT / args.build_dir).resolve()
    rules = contract_rules()
    problems = []
    missing_entries = sorted(rules - REQUIRED.keys())
    unknown_entries = sorted(REQUIRED.keys() - rules)
    if missing_entries:
        problems.append(f"no REQUIRED entry for {missing_entries} (add the builds that must test them)")
    if unknown_entries:
        problems.append(f"REQUIRED names rules the contract does not have: {unknown_entries}")

    sources = sorted({s for builds in REQUIRED.values() for s in builds})
    results = {}       # src -> one list of (rule, passed) per log
    for src in sources:
        paths, inputs = source_paths(src, build)
        paths = [p for p in paths if p.is_file()]
        if not paths:
            problems.append(f"{src}: no results in {rel(build)} (run make validate)")
            continue
        newest = max((ROOT / f).stat().st_mtime for f in inputs if (ROOT / f).is_file())
        results[src] = []
        for path in paths:
            if path.stat().st_mtime < newest:
                problems.append(f"{src}: {rel(path)} is older than its sources (stale; run make validate)")
            got = terminal_results(path) if src.startswith("term:") else jumpbug_results(path)
            results[src].append(got)
            for rule, ok in got:
                if rule not in rules:
                    problems.append(f"{src}: assertion names unknown rule {rule}")
                elif not ok:
                    problems.append(f"{src}: a {rule} assertion failed ({rel(path)})")

    width = max(len(s) for s in sources)
    print("io-contract: passing rule assertions per required build")
    for rule in sorted(REQUIRED):
        cells = []
        for src in REQUIRED[rule]:
            per_log = [sum(1 for r, ok in got if r == rule and ok) for got in results.get(src, [])]
            n = min(per_log) if per_log else 0
            cells.append(f"{src}={n}")
            if src in results and n == 0:
                problems.append(f"{rule}: no passing assertion in {src}")
        print(f"  {rule}  " + "  ".join(c.ljust(width) for c in cells))

    if problems:
        print("io-contract: FAILED")
        for p in problems:
            print("  - " + p)
        sys.exit(1)
    print(f"io-contract: all {len(rules)} rules pass in every required build")


if __name__ == "__main__":
    main()
