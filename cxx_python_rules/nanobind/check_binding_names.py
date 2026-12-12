#!/usr/bin/env python3
"""Find a name bound twice in one class of hand-written nanobind code.

Usage: check_binding_names.py [--min-classes N] FILE...

nanobind binds by setting an attribute on the python class, so a later
binding of a name replaces an earlier one without an error: a
.def("x", ...) followed by a .def_prop_ro("x", ...) leaves only the
property, and the method can't be called from python (geocal Phase 10
finding 21, MaterialDetect.material_raster_image). The stub can't show
it (it is made from the module, which has only the property). Overloads
(several .def of one name, or several .def_static) are fine; what is
reported is a name bound as a property (or data member) and as anything
else, as a property twice, or as both a method and a static method.

Each nb::class_ (or nb::bind_vector) statement starts a class; the
bindings after it, up to the next one, are its own, by receiver variable
(c.def...); a binding chained on another (c.def(...).def(...), or on the
nb::class_ expression itself) has the receiver of its chain. Prints one
line per name and exits 1 if there is any. It also exits 1 if the files
have fewer than N classes (--min-classes, default 1): no files, or files
the class pattern no longer matches, are nothing checked, not a pass.

Not seen: names bound in a helper function (bind_observable_methods(c,
...)), and a name in a derived class hiding a base class name of another
kind. A test over the module finds the second (rules_behavior_test.py,
test_no_attribute_hides_a_base_attribute_of_another_kind).
"""

from __future__ import annotations

import re
import sys
from collections import defaultdict
from itertools import pairwise
from pathlib import Path

_CLASS = re.compile(r"\bnb::(?:class_|bind_vector|bind_map)\s*<")
_BIND = re.compile(r"\.\s*(def\w*)\s*\(\s*\"(\w+)\"")
_RECEIVER = re.compile(r"\b(\w+)\s*$")


def _kind(method: str) -> str:
    if method.startswith("def_prop") or method in (
        "def_ro",
        "def_rw",
        "def_ro_static",
        "def_rw_static",
    ):
        return "property"
    if method == "def_static":
        return "static method"
    return "method"


def duplicate_names(text: str) -> list[str]:
    """Each name bound as two kinds in one class, as "name: kind, kind"."""
    text = re.sub(r"//[^\n]*", "", text)
    starts = [m.start() for m in _CLASS.finditer(text)] + [len(text)]
    res = []
    for b, e in pairwise(starts):
        kinds: dict[tuple[str, str], list[str]] = defaultdict(list)
        recv = "(class)"  # a chain on the nb::class_ expression
        for m in _BIND.finditer(text, b, e):
            method, name = m.groups()
            # c.def(...) names its receiver; ).def(...) continues a chain
            r = _RECEIVER.search(text, max(b, m.start() - 80), m.start())
            if r:
                recv = r.group(1)
            if recv == "m":  # module functions
                continue
            kinds[(recv, name)].append(_kind(method))
        for (_, name), k in kinds.items():
            if len(set(k)) > 1 or k.count("property") > 1:
                res.append(f"{name}: {', '.join(k)}")
    return res


def main() -> int:
    args = sys.argv[1:]
    min_classes = 1
    if args[:1] == ["--min-classes"] and len(args) >= 2:
        min_classes = int(args[1])
        args = args[2:]
    found = False
    nclass = 0
    for f in args:
        text = Path(f).read_text()
        nclass += len(_CLASS.findall(re.sub(r"//[^\n]*", "", text)))
        for d in duplicate_names(text):
            print(
                f"{f}: name bound twice in one class (the later one replaces the earlier): {d}"
            )
            found = True
    if nclass < min_classes:
        print(
            f"check_binding_names: only {nclass} classes in {len(args)} files "
            f"(expected at least {min_classes}): nothing to check?"
        )
        return 1
    print(f"check_binding_names: {nclass} classes in {len(args)} files")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
