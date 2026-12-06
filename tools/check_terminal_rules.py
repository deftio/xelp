#!/usr/bin/env python3
"""Check that each terminal contract rule is indexed and referenced by a fixture."""

import re
from collections import Counter
from pathlib import Path


root = Path(__file__).resolve().parents[1]
contract = (root / "docs/terminal.md").read_text(encoding="utf-8")
rules = Counter(re.findall(r"^\*\*(TIO-\d{2})\b", contract, re.M))
index = Counter(re.findall(r"^\| (TIO-\d{2}) \|", contract, re.M))
if not rules or rules != index or max(rules.values()) != 1:
    raise SystemExit("terminal contract rule IDs must be unique and match the index")

tests = root / "tests"
fixtures = [tests / name for name in (
    "xelp_unit_tests.c", "xelp_cpp_tests.cpp", "xelp_terminal_profiles.c"
)]
covered = set().union(*(set(re.findall(r"\bTIO-\d{2}\b", fixture.read_text(encoding="utf-8")))
                       for fixture in fixtures))
missing = sorted(rules.keys() - covered)
unknown = sorted(covered - rules.keys())
if missing or unknown:
    raise SystemExit(f"terminal fixtures missing {missing}, unknown {unknown}")
print(f"Terminal contract has fixtures for all {len(rules)} rules")
