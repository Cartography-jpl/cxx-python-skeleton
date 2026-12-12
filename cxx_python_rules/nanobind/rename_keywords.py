#!/usr/bin/env python3
"""Rename the keyword names of hand-written nanobind bindings to the rule.

Usage: rename_keywords.py [--table FILE] [--dry-run] FILE...

Reads each binding file given (the *_nb.cc files, and the binding headers:
*_nb.h and any other header with bindings) and rewrites the name in each
"Name"_a (with or without .none() or a default) and nb::arg("Name") through
the keyword rule (keyword_names.py) and the project's table of exceptions;
nothing else in the file changes. Prints old -> new with counts.

Exits 1, writing nothing, if two parameters of one binding call end up with
one name, or if a name becomes a python keyword with no table entry
(write the entry, e.g. "In = in_"). Running it twice changes nothing.

The context of a table entry "context:Old" is the bound name: the method or
function name (the first argument of the .def(...) call), or
"Class.__init__" for a constructor (nb::init, nb::new_ or abstract_init),
Class being the python name of the latest nb::class_ before it. In a
binding header's template function (no nb::class_), a constructor has no
context.

What it can't do: python code calling with the old names (look for them with
mypy and a search), names in comments, names built as strings.
"""

from __future__ import annotations

import argparse
import keyword
import re
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from keyword_names import keyword_name, read_table, snake

_IDENT = re.compile(r"[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*$")
_CLASS = re.compile(r'nb::class_<[^;]*?>\s*\w*\s*\(\s*\w+\s*,\s*"(\w+)"', re.DOTALL)
_BIND_CALLEE = re.compile(
    r"(?:^|[.>:\s])(def|def_static|def_prop_rw|def_prop_ro|def_rw|def_ro|"
    r"abstract_init\w*)$"
)


@dataclass
class KwUse:
    name: str
    start: int  # of the name inside its quotes
    end: int
    call: int  # position of the open parenthesis of the binding call, or -1
    context: str | None


def _skip_string(s: str, i: int) -> int:
    """i is at an opening quote; return the index after the literal."""
    if s[i - 1 : i] == "R" and i >= 1:
        m = re.match(r'"([^(\s]*)\(', s[i:])
        if m:
            end = s.index(")" + m.group(1) + '"', i)
            return end + len(m.group(1)) + 2
    q = s[i]
    j = i + 1
    while j < len(s) and s[j] != q:
        j += 2 if s[j] == "\\" else 1
    return j + 1


def scan(text: str) -> list[KwUse]:
    """Every keyword name in text, with its binding call and context."""
    res: list[KwUse] = []
    # (open paren position, callee identifier before it)
    stack: list[tuple[int, str]] = []
    classes = [(m.start(), m.group(1)) for m in _CLASS.finditer(text)]
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            i = text.find("\n", i)
            i = n if i < 0 else i
            continue
        if text.startswith("/*", i):
            i = text.index("*/", i) + 2
            continue
        if c == "'" and not (i > 0 and text[i - 1].isalnum()):
            i = _skip_string(text, i)
            continue
        if c == '"':
            j = _skip_string(text, i)
            name = text[i + 1 : j - 1]
            is_a = text.startswith("_a", j) and not (
                j + 2 < n and (text[j + 2].isalnum() or text[j + 2] == "_")
            )
            is_arg = (
                re.search(r"nb::arg\s*\(\s*$", text[max(0, i - 20) : i]) is not None
            )
            if (is_a or is_arg) and re.fullmatch(r"\w+", name):
                call, ctx = _context(text, stack, classes, i)
                res.append(KwUse(name, i + 1, j - 1, call, ctx))
            i = j
            continue
        if c in "([{":
            before = text[max(0, i - 400) : i].rstrip()
            # A template's arguments: abstract_init<A, B>(...)
            while before.endswith(">"):
                depth, k = 0, len(before) - 1
                while k >= 0:
                    depth += {">": 1, "<": -1}.get(before[k], 0)
                    if depth == 0:
                        break
                    k -= 1
                before = before[:k].rstrip()
            m = _IDENT.search(before)
            stack.append((i, m.group(0) if m and c == "(" else ""))
        elif c in ")]}" and stack:
            stack.pop()
        i += 1
    return res


def _context(
    text: str, stack: list[tuple[int, str]], classes: list[tuple[int, str]], pos: int
) -> tuple[int, str | None]:
    for open_pos, callee in reversed(stack):
        if not _BIND_CALLEE.search(callee):
            continue
        first = text[open_pos + 1 :].lstrip()
        if callee.split("::")[-1].split(".")[-1].startswith(
            "abstract_init"
        ) or re.match(r"(nb::)?(init|new_)\b", first):
            cls = [name for p, name in classes if p < open_pos]
            return open_pos, (f"{cls[-1]}.__init__" if cls else None)
        m = re.match(r'"(\w+)"', first)
        return open_pos, (m.group(1) if m else None)
    return -1, None


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+", type=Path)
    ap.add_argument("--table", type=Path, help="the project's table of exceptions")
    ap.add_argument("--dry-run", action="store_true", help="write nothing")
    args = ap.parse_args(argv)
    table = read_table(args.table)
    errors: list[str] = []
    changes: Counter[tuple[str, str]] = Counter()
    new_text: dict[Path, str] = {}
    for f in args.files:
        text = f.read_text()
        uses = scan(text)
        per_call: dict[int, list[tuple[str, KwUse]]] = {}
        out, last = [], 0
        for u in uses:
            if (
                keyword.iskeyword(snake(u.name))
                and u.name not in table
                and f"{u.context}:{u.name}" not in table
            ):
                errors.append(
                    f"{f}: {u.name} is the python keyword {snake(u.name)}: "
                    "give it a table entry"
                )
            new = keyword_name(u.name, table, u.context)
            if u.call >= 0:
                per_call.setdefault(u.call, []).append((new, u))
            if new != u.name:
                changes[(u.name, new)] += 1
            out.append(text[last : u.start])
            out.append(new)
            last = u.end
        out.append(text[last:])
        for lst in per_call.values():
            seen: dict[str, KwUse] = {}
            for new, u in lst:
                if new in seen:
                    line = text.count("\n", 0, u.start) + 1
                    errors.append(
                        f"{f}:{line}: {seen[new].name} and {u.name} are both {new} "
                        f"in one binding ({u.context})"
                    )
                seen[new] = u
        new_text[f] = "".join(out)
    for (old, new), cnt in sorted(changes.items()):
        print(f"{old} -> {new}: {cnt}")
    print(f"{sum(changes.values())} names changed, {len(changes)} distinct")
    if errors:
        for e in errors:
            print(e, file=sys.stderr)
        print("Nothing written.", file=sys.stderr)
        return 1
    if not args.dry_run:
        for f, t in new_text.items():
            if t != f.read_text():
                f.write_text(t)
    return 0


if __name__ == "__main__":
    sys.exit(main())
