#!/usr/bin/env python3
"""Check the const convention of the trampolines (NB_TRAMPOLINE classes).

Usage: check_trampolines.py FILE...

override_arg (cxx_python_rules_nb.h) passes an argument of a bound class to
a python override as a copy, unless the C++ argument is a non-const
reference: an argument the override may fill in place goes by reference, so
python's changes reach the caller. It can't tell a parameter taken by value
(Time T, a local copy) from such a reference (Time& T): both are non-const
lvalues where the override is called. So a trampoline's parameter of a class
type taken by value must be const (const Time T, the same signature): then
it is copied, as a value should be.

This reads each NB_TRAMPOLINE class in the files given and prints each
override's parameter of a class type that is by value and not const (a
class type: not a number, bool, char, enum spelled in lower case, and not in
the std or blitz namespaces), and each python override called directly
(nb_trampoline.base().attr(...)(...)) instead of through the rules
library's macros or cxx_python_rules_nb::call_python. Exits 1 if there is any, or if no trampoline
was found (nothing checked is not a pass).
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

_SCALARS = {
    "int",
    "unsigned",
    "unsigned int",
    "long",
    "unsigned long",
    "long long",
    "short",
    "char",
    "signed char",
    "unsigned char",
    "bool",
    "float",
    "double",
    "long double",
    "size_t",
    "std::size_t",
    "void",
}

_METHOD = re.compile(
    r"([\w:<>,\s\*&]+?)\b(\w+)\s*\(([^;{}]*?)\)\s*(?:const\s*)?(?:noexcept\s*)?"
    r"override\b",
    re.DOTALL,
)


def _strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def _split_params(params: str) -> list[str]:
    res, depth, cur = [], 0, []
    for c in params:
        if c in "<([":
            depth += 1
        elif c in ">)]":
            depth -= 1
        if c == "," and depth == 0:
            res.append("".join(cur))
            cur = []
        else:
            cur.append(c)
    if "".join(cur).strip():
        res.append("".join(cur))
    return [p.split("=", 1)[0].strip() for p in res]


def bad_parameter(param: str) -> bool:
    """A by-value, non-const parameter of a class type."""
    p = " ".join(param.split())
    if not p or "&" in p or "*" in p:
        return False
    m = re.match(r"(.*?)\s*\b(\w+)$", p)
    if not m or not m.group(1):
        # No name: the whole thing is the type
        ptype = p
    else:
        ptype = m.group(1).strip()
    if ptype.startswith("const ") or ptype.endswith(" const"):
        return False
    if ptype in _SCALARS or ptype.startswith(("std::", "blitz::")):
        return False
    base = ptype.split("::")[-1].split("<")[0]
    return bool(base) and base[0].isupper()


def trampoline_bodies(text: str) -> list[str]:
    """The class bodies that contain NB_TRAMPOLINE."""
    res = []
    for m in re.finditer(r"\bNB_TRAMPOLINE\s*\(", text):
        start = text.rfind("{", 0, m.start())
        depth, i = 0, start
        while i < len(text):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        res.append(text[start:i])
    return res


# A python override called directly, not through the rules library's macros
# or cxx_python_rules_nb::call_python (a registered exception class raised in
# it wouldn't reach C++ as the C++ class).
_DIRECT_CALL = re.compile(r"nb_trampoline\.base\(\)\.attr\((?:[^()]|\([^()]*\))*\)\s*\(")


def check_file(fname: Path) -> tuple[int, list[str]]:
    text = _strip_comments(fname.read_text())
    bodies = trampoline_bodies(text)
    res = [
        f"{fname}: a python override called directly; use "
        "cxx_python_rules_nb::call_python"
        for _ in _DIRECT_CALL.finditer(text)
    ]
    for body in bodies:
        for m in _METHOD.finditer(body):
            for p in _split_params(m.group(3)):
                if bad_parameter(p):
                    res.append(
                        f"{fname}: {m.group(2)}({p}): a by-value parameter of a "
                        "class type must be const in a trampoline"
                    )
    return len(bodies), res


def main(argv: list[str]) -> int:
    if not argv:
        print(__doc__)
        return 1
    ntramp, bad = 0, []
    for f in argv:
        n, b = check_file(Path(f))
        ntramp += n
        bad += b
    for b in bad:
        print(b)
    if ntramp == 0:
        print("No NB_TRAMPOLINE class found in the files given: nothing checked")
        return 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
