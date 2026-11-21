#! /usr/bin/env python
"""List the places where a test's expectation changed since a commit.

Usage: expected_changes.py [BASE] > report.txt
BASE defaults to 277b657, the skeleton's last commit with the SWIG bindings
(from geocal's Phase 10 kit, where it was the tag swig-final).

Reads `git diff BASE..HEAD` of the C++ and python tests and keeps the hunks
where a checking line (BOOST_CHECK..., BOOST_REQUIRE..., assert, approx,
assert_almost_equal, pytest.raises, xfail, skip, expected_failures) was
removed or changed in a way that is not just syntax:

  NUMBER     a hunk with a checking line whose removed lines don't hold the
             same numbers as its added lines (an expected value or a
             tolerance changed)
  REMOVED    checking lines were removed and fewer were added
  MARK       an xfail, skip or expected_failures line was added or removed

A hunk whose removed and added checking lines hold the same numbers in the
same order is taken as a change of syntax (pointer types, the binding
generator, formatting) and left out. Each hunk listed is to be read: is
there a recorded reason for the change?
"""

from __future__ import annotations

import collections
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BASE = sys.argv[1] if len(sys.argv) > 1 else "277b657"
CHECK = re.compile(
    r"BOOST_(CHECK|REQUIRE|TEST|FAIL)|\bassert\b|approx\(|assert_almost|assert_allclose|pytest\.raises|npt\."
)
MARK = re.compile(
    r"xfail|pytest\.mark\.skip|pytest\.skip|expected_failures|disabled\(\)"
)
STR = re.compile(r'"(?:[^"\\]|\\.)*"')
NUM = re.compile(r"(?<![\w.])-?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?(?![\w.])")


def numbers(lines: list[str]) -> list[float]:
    res = []
    for ln in lines:
        res += [float(x) for x in NUM.findall(ln)]
    return res


def main() -> None:
    diff = subprocess.run(
        [
            "git",
            "-C",
            REPO,
            "diff",
            "-U0",
            "-M",
            f"{BASE}..HEAD",
            "--",
            "lib",
            "python/tests",
            "cxx_python_rules",
        ],
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    fname = ""
    hunks: list[tuple[str, str, list[str], list[str]]] = []
    cur: tuple[str, str, list[str], list[str]] | None = None
    for ln in diff.splitlines():
        if ln.startswith("+++ "):
            fname = ln[6:]
            continue
        if ln.startswith(("--- ", "diff ", "index ", "similarity", "rename")):
            continue
        if ln.startswith("@@"):
            cur = (fname, ln.split("@@")[1].strip(), [], [])
            hunks.append(cur)
        elif cur is not None and ln.startswith("-"):
            cur[2].append(ln[1:])
        elif cur is not None and ln.startswith("+"):
            cur[3].append(ln[1:])
    counts: collections.Counter = collections.Counter()
    out: dict[str, list[str]] = collections.defaultdict(list)
    for f, where, minus, plus in hunks:
        if not re.search(r"_test\.(cc|py)$|/tests/", f):
            continue
        mc = [x for x in minus if CHECK.search(x)]
        pc = [x for x in plus if CHECK.search(x)]
        mm = [x for x in minus if MARK.search(x)]
        pm = [x for x in plus if MARK.search(x)]
        kinds = []
        if mm or (pm and minus):
            kinds.append("MARK")
        if mc and len(pc) < len(mc):
            kinds.append("REMOVED")
        # All the lines of the hunk, since a check often runs over several.
        if (
            (mc or pc)
            and minus
            and plus
            and sorted(numbers(minus)) != sorted(numbers(plus))
        ):
            kinds.append("NUMBER")
        # The text a check looks for (an error message, a printed form).
        ms = sorted(q for x in mc for q in STR.findall(x))
        ps = sorted(q for x in pc for q in STR.findall(x))
        if mc and pc and ms != ps:
            kinds.append("STRING")
        if not kinds:
            continue
        for k in kinds:
            counts[k] += 1
        text = [f"@@ {where}  [{' '.join(kinds)}]"]
        text += ["  - " + x.strip()[:170] for x in minus[:10]]
        text += ["  + " + x.strip()[:170] for x in plus[:10]]
        out[f].append("\n".join(text))
    print(
        f"Test expectations changed since {BASE}: {sum(len(v) for v in out.values())} hunks in {len(out)} files;",
        dict(counts),
    )
    for f in sorted(out):
        print(f"\n=== {f} ({len(out[f])})")
        print("\n".join(out[f]))


if __name__ == "__main__":
    main()
