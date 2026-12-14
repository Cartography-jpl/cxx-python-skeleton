#!/usr/bin/env python3
"""Check that every bound class of a module says what kind of class it is.

Usage: check_value_types.py [--allow NAME]... [--allow-file FILE] MODULE...

Imports each MODULE (e.g. skeleton_cxx._bindings; run where it imports)
and looks at every nanobind class in it. A class must be one of:

- a GenericObject class (register_type: _cxx_generic_object). A copyable
  one is a value type unless marked is_not_value_type;
- a value type that isn't a GenericObject (register_value_type:
  _cxx_value_type);
- a class that is deliberately not a value (register_not_value_type:
  _cxx_not_value_type);
- a tuple struct (cxx_python_rules_nb::tuple_struct: _fields), a by value
  struct of results;
- a bound container (nb::bind_vector, nb::bind_map: named Vector_X or
  Map_X), which python holds by reference on purpose (opaque);
- named with --allow (or in the --allow-file, one name per line, "#"
  starts a comment; give the reason there), e.g. the bound vectors.

Anything else is reported, and the exit status is 1: a plain C++ class
(no GenericObject base) bound with nothing more is converted by
nanobind's defaults, so a const reference to one returned by a property is
a view of the C++ member, and an argument given to a python override is a
reference to what may be a temporary (geocal Phase 10 finding 112, code
quality review NB2). Mark it a value type (is_value_type in value_type.h,
then register_value_type) or record that it isn't one
(register_not_value_type).

The check also reports a class marked both ways, and a name given with
--allow that isn't a class of the modules (so the list can't go stale).
Exits 1 too if the modules have no nanobind class at all (nothing
checked is not a pass).
"""

from __future__ import annotations

import argparse
import importlib
import sys
import types


def _is_nanobind_class(c: object) -> bool:
    # nanobind's metaclass is nb_type_<ABI> (enums are python enums).
    return isinstance(c, type) and type(c).__name__.startswith("nb_type")


def classify(c: type) -> str | None:
    """The kind of the bound class c, from its own attributes (not
    inherited: a derived class is registered by itself), or None."""
    d = c.__dict__
    kinds = []
    if d.get("_cxx_value_type"):
        kinds.append("value")
    if d.get("_cxx_not_value_type"):
        kinds.append("not value")
    if d.get("_cxx_generic_object") and not d.get("_cxx_value_type"):
        kinds.append("GenericObject")
    if "_fields" in d:
        kinds.append("tuple struct")
    if not kinds and c.__name__.startswith(("Vector_", "Map_")):
        kinds.append("bound container")
    if "value" in kinds and "not value" in kinds:
        return "both"
    return kinds[0] if kinds else None


def check(
    modules: list[types.ModuleType], allow: set[str]
) -> tuple[list[str], dict[str, int]]:
    """The problems found, and the count of classes of each kind."""
    problems = []
    counts: dict[str, int] = {}
    seen = set()
    for mod in modules:
        for name, c in sorted(vars(mod).items()):
            if not _is_nanobind_class(c) or c.__module__ != mod.__name__:
                continue
            seen.add(name)
            kind = classify(c)
            if kind == "both":
                problems.append(
                    f"{mod.__name__}.{name}: registered both as a value type "
                    "and as not a value"
                )
                continue
            if kind is None:
                if name in allow:
                    kind = "allowed"
                else:
                    problems.append(
                        f"{mod.__name__}.{name}: a bound class that is neither "
                        "a GenericObject (register_type), a value type "
                        "(is_value_type and register_value_type), nor marked "
                        "not a value (register_not_value_type)"
                    )
                    continue
            counts[kind] = counts.get(kind, 0) + 1
    for name in sorted(allow - seen):
        problems.append(f"--allow {name}: not a bound class of the modules")
    if not seen:
        problems.append("no nanobind classes found: nothing was checked")
    return problems, counts


def read_allow_file(fname: str) -> set[str]:
    res = set()
    with open(fname) as fh:
        for ln in fh:
            ln = ln.split("#", 1)[0].strip()
            if ln:
                res.add(ln)
    return res


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("module", nargs="+")
    p.add_argument("--allow", action="append", default=[])
    p.add_argument("--allow-file")
    args = p.parse_args(argv)
    allow = set(args.allow)
    if args.allow_file:
        allow |= read_allow_file(args.allow_file)
    modules = [importlib.import_module(m) for m in args.module]
    problems, counts = check(modules, allow)
    for pr in problems:
        print(pr)
    summary = ", ".join(f"{k}: {v}" for k, v in sorted(counts.items()))
    print(f"check_value_types: {summary}; {len(problems)} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
