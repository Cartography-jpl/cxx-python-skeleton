#!/usr/bin/env python3
"""Check that the keyword names of hand-written nanobind bindings follow the
rule (keyword_names.py): lower snake case, a python keyword with a trailing _.

Usage: check_keyword_names.py [--min-names N] FILE...

Reads each binding file given (the *_nb.cc files and the binding headers)
and prints each "Name"_a or nb::arg("Name") whose name isn't the rule's
output for itself (Fname, LsmMatcher, in). Exits 1 if there is any, or if
the files have fewer than N keyword names (--min-names, default 1: no files,
or files the pattern no longer matches, are nothing checked, not a pass).
rename_keywords.py fixes them.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from keyword_names import keyword_name
from rename_keywords import scan


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="*", type=Path)
    ap.add_argument("--min-names", type=int, default=1)
    args = ap.parse_args(argv)
    count, bad = 0, 0
    for f in args.files:
        text = f.read_text()
        for u in scan(text):
            count += 1
            want = keyword_name(u.name)
            if want != u.name:
                line = text.count("\n", 0, u.start) + 1
                print(f"{f}:{line}: keyword {u.name} isn't the rule's {want}")
                bad += 1
    if count < args.min_names:
        print(
            f"Only {count} keyword names in the files given (--min-names "
            f"{args.min_names}): nothing checked"
        )
        return 1
    print(f"{count} keyword names, {bad} not following the rule")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
