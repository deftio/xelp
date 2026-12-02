#!/usr/bin/env python3
"""Prepare and validate the release date and extract the matching notes."""

import argparse
from datetime import date, datetime, timezone
from pathlib import Path
import re
import sys


UNRELEASED = "unreleased"


def read_heading(path, prefix, date_pattern):
    contents = path.read_bytes().decode("utf-8")
    headings = list(re.finditer(rf"^{prefix}[^\r\n]*", contents, re.MULTILINE))
    if len(headings) != 1:
        raise ValueError(f"{path}: expected exactly one heading for this version")
    heading = headings[0]
    match = re.fullmatch(rf"{prefix}{date_pattern}", heading[0])
    if match is None:
        raise ValueError(f"{path}: malformed release heading: {heading[0]}")
    value = match["date"]
    if value != UNRELEASED:
        check_date(value)
    start, end = match.span("date")
    return contents, heading.end(), value, slice(heading.start() + start, heading.start() + end)


def check_date(value):
    try:
        valid = date.fromisoformat(value).isoformat() == value
    except ValueError:
        valid = False  # not a date at all; reported below like a non-canonical one
    if not valid:
        raise ValueError(f"expected a YYYY-MM-DD release date, got {value!r}")


def release_metadata(args):
    if re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", args.version) is None:
        raise ValueError(f"invalid release version: {args.version!r}")
    version = re.escape(args.version)
    changelog = args.root / "CHANGELOG.md"
    page = args.root / "pages/releases.html"
    cl_text, cl_end, cl_date, cl_span = read_heading(
        changelog, rf"## \[{version}\]", r" - (?P<date>.*)"
    )
    page_text, _, page_date, page_span = read_heading(
        page, rf"<h2>v{version}(?![\w.])", r" \((?P<date>[^)]*)\)</h2>"
    )
    notes = re.split(r"^## ", cl_text[cl_end:], maxsplit=1, flags=re.MULTILINE)[0]
    if not notes.strip():
        raise ValueError(f"{changelog}: empty release notes for {args.version}")

    dates = {cl_date, page_date}
    pending = UNRELEASED in dates
    dates.discard(UNRELEASED)
    if len(dates) > 1:
        raise ValueError(f"release dates differ: {changelog} uses {cl_date}, {page} uses {page_date}")
    existing = next(iter(dates), None)

    if args.command == "plan":
        if pending:
            print(existing or datetime.now(timezone.utc).date().isoformat())
    elif args.command == "stamp":
        check_date(args.date)
        if existing is not None and existing != args.date:
            raise ValueError(f"release already dated {existing}; refusing to change it to {args.date}")
        for path, contents, value, span in (
            (changelog, cl_text, cl_date, cl_span),
            (page, page_text, page_date, page_span),
        ):
            if value == UNRELEASED:
                updated = contents[:span.start] + args.date + contents[span.stop:]
                path.write_bytes(updated.encode("utf-8"))
    elif pending:
        raise ValueError(f"both release headings for {args.version} must be dated")
    elif args.command == "notes":
        print(notes.strip("\r\n"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("plan", "stamp", "check", "notes"))
    parser.add_argument("root", type=Path)
    parser.add_argument("version")
    parser.add_argument("--date", help="confirmed date for stamp")
    args = parser.parse_args()
    if args.command == "stamp" and args.date is None:
        parser.error("stamp requires --date")
    try:
        release_metadata(args)
    except (OSError, ValueError) as error:
        print(f"release metadata: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
