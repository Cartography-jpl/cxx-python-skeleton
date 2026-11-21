"""Finish a stub from nanobind.stubgen: C++ bases, and python added members.

Usage: python stub_postprocess.py MODULE STUB_FILE [PYTHON_MODULE ...]
(run where MODULE imports).

1. C++ bases nanobind doesn't have. nanobind has single, non virtual
   inheritance only, so a bound class whose C++ base is virtual, or is a
   second base, has no python base for it (isinstance is False). The
   binding records such bases in the class's own _cxx_bases
   (cxx_python_rules_nb::cxx_bases). They are added to the class lines of
   the stub, so mypy follows the C++ hierarchy. Likewise GenericObject for
   the classes that derive from it in C++ (_cxx_generic_object, set by
   register_type), so a function taking a GenericObject takes them.

2. Members that python code adds to the bound classes (e.g.,
   RasterImage.read_all = _read_all in a project's python package). Each
   PYTHON_MODULE is imported (it adds them), and every function or property
   in a class's own dictionary that wasn't defined in MODULE's package goes
   into the stub, with its signature and annotations, unless the stub
   already has a member of that name. Annotations are copied as written, so
   the stub imports the names python code commonly uses in them (below);
   others are left unresolved, which mypy reads as Any.

3. Bound vectors (nb::bind_vector) as arguments. A python list (or other
   sequence) converts to one implicitly, so a parameter annotated with a
   vector class Vector_X becomes "Vector_X | Sequence[X]".

4. Properties that dispatch through a _v_NAME method (so a python subclass
   can override them) take and return nb::handle, which stubgen shows as
   object. Their getter and setter get the types of _v_NAME's getter and
   setter overloads.

stubgen runs with -P (include private members), so the _v_ methods the
python code calls are in the stub too.
"""

from __future__ import annotations

import importlib
import inspect
import re
import sys
import types
from collections.abc import Callable
from typing import Any

# Imports for the annotations copied from python code.
EXTRA_IMPORTS = """\
import os
from collections.abc import Callable, Iterable, Iterator, Sequence
from typing import Any

import numpy as np
"""


def cxx_bases(mod: types.ModuleType, stub: str) -> dict[str, tuple[str, ...]]:
    """The _cxx_bases of each class in the module (its own, not inherited),
    and GenericObject for a class that derives from it in C++
    (_cxx_generic_object, set by register_type) but has no base in the stub
    (the classes below it get it through their bases)."""
    res = {
        name: tuple(c.__dict__["_cxx_bases"])
        for name, c in vars(mod).items()
        if isinstance(c, type) and "_cxx_bases" in c.__dict__
    }
    if "GenericObject" in vars(mod):
        for name, c in vars(mod).items():
            if (
                isinstance(c, type)
                and name != "GenericObject"
                and c.__dict__.get("_cxx_generic_object")
                and re.search(rf"^class {name}:", stub, re.MULTILINE)
                and name not in res
            ):
                res[name] = ("GenericObject",)
    return res


def add_bases(stub: str, bases: dict[str, tuple[str, ...]]) -> str:
    """Add the bases to the top level "class Name:" or "class Name(...):"
    lines of the stub."""
    pat = re.compile(r"^class (\w+)(?:\(([^)]*)\))?:", re.MULTILINE)

    def repl(m: re.Match[str]) -> str:
        name = m.group(1)
        if name not in bases:
            return m.group(0)
        have = [b.strip() for b in (m.group(2) or "").split(",") if b.strip()]
        new = have + [b for b in bases[name] if b not in have and b != name]
        return f"class {name}({', '.join(new)}):"

    res = pat.sub(repl, stub)
    missing = [n for n in bases if not re.search(rf"^class {n}\(", res, re.MULTILINE)]
    if missing:
        raise RuntimeError(f"Classes with _cxx_bases not found in the stub: {missing}")
    return res


def _annotation(a: Any) -> str | None:
    """An annotation as stub text. A string (a module with "from __future__
    import annotations") as written; a class by its name; anything else
    (list[float], int | None) as python writes it, which keeps the type
    arguments (its __name__ would drop them: "list")."""
    if a is inspect.Parameter.empty:
        return None
    if isinstance(a, str):
        return a
    if isinstance(a, type) and not isinstance(a, types.GenericAlias):
        return a.__name__
    return inspect.formatannotation(a)


def _signature(f: Callable[..., Any], skip_first: bool) -> str:
    """The stub signature "(self, x: int = ...) -> T" of f."""
    try:
        sig = inspect.signature(f)
    except (TypeError, ValueError):
        return "(self, *args: Any, **kwargs: Any) -> Any"
    params = []
    for i, p in enumerate(sig.parameters.values()):
        if i == 0 and skip_first:
            params.append(p.name)
            continue
        prefix = {p.VAR_POSITIONAL: "*", p.VAR_KEYWORD: "**"}.get(p.kind, "")
        a = _annotation(p.annotation)
        s = prefix + p.name + (f": {a}" if a else "")
        if p.default is not inspect.Parameter.empty:
            s += " = ..."
        params.append(s)
    # Keyword only markers
    out = []
    star_done = False
    for p, s in zip(sig.parameters.values(), params):
        if p.kind == p.KEYWORD_ONLY and not star_done:
            out.append("*")
            star_done = True
        if p.kind == p.VAR_POSITIONAL:
            star_done = True
        out.append(s)
    ret = _annotation(sig.return_annotation)
    return f"({', '.join(out)})" + (f" -> {ret}" if ret else "")


def python_members(cls: type, package: str) -> list[tuple[str, list[str]]]:
    """Stub lines for the members python code added to cls, as (name,
    lines) (a property and its setter are one member)."""
    res = []
    for name, v in cls.__dict__.items():
        if isinstance(v, property):
            f = v.fget
            if not isinstance(f, types.FunctionType) or f.__module__.startswith(
                package
            ):
                continue
            lines = ["    @property", f"    def {name}{_signature(f, True)}: ..."]
            if isinstance(v.fset, types.FunctionType):
                lines += [
                    f"    @{name}.setter",
                    f"    def {name}{_signature(v.fset, True)}: ...",
                ]
            res.append((name, lines))
            continue
        deco = []
        f = v
        if isinstance(v, staticmethod):
            f, deco = v.__func__, ["    @staticmethod"]
        elif isinstance(v, classmethod):
            f, deco = v.__func__, ["    @classmethod"]
        if not isinstance(f, types.FunctionType) or f.__module__.startswith(package):
            continue
        skip_first = not isinstance(v, staticmethod)
        res.append((name, [*deco, f"    def {name}{_signature(f, skip_first)}: ..."]))
    return res


def _class_body_end(stub: str, start: int) -> int:
    """Index just after the body of the top level class whose line starts
    at start (the next top level line, or the end)."""
    m = re.compile(r"^\S", re.MULTILINE).search(stub, stub.index("\n", start) + 1)
    return m.start() if m else len(stub)


def _members_in(body: str) -> set[str]:
    """Names defined in a class body of the stub (methods and attributes)."""
    return set(re.findall(r"^    (?:def )?(\w+)\b", body, re.MULTILINE))


def add_python_members(stub: str, mod: types.ModuleType, package: str) -> str:
    """Add the python added members of each class in mod to the stub."""
    for name, cls in vars(mod).items():
        if not isinstance(cls, type):
            continue
        members = python_members(cls, package)
        if not members:
            continue
        m = re.search(rf"^class {name}\b.*:\n", stub, re.MULTILINE)
        if not m:
            continue
        end = _class_body_end(stub, m.start())
        have = _members_in(stub[m.start() : end])
        new = [ln for mname, lines in members if mname not in have for ln in lines]
        if not new:
            continue
        insert = (
            "\n    # Added by python code (stub_postprocess.py)\n"
            + "\n".join(new)
            + "\n\n"
        )
        stub = stub[:end].rstrip("\n") + "\n" + insert + stub[end:]
    return stub


def add_imports(stub: str) -> str:
    """Put EXTRA_IMPORTS after the stub's own imports."""
    lines = stub.splitlines(keepends=True)
    last = 0
    for i, ln in enumerate(lines):
        if re.match(r"(import |from \S+ import )", ln):
            last = i + 1
        elif ln.startswith(("class ", "def ")):
            break
    return "".join(lines[:last]) + EXTRA_IMPORTS + "".join(lines[last:])


def bound_vectors(stub: str) -> dict[str, str]:
    """The bound vector classes of the stub and their element types, found
    from their append methods ("def append(self, arg: X, /) -> None")."""
    res = {}
    for m in re.finditer(r"^class (\w+)\b.*:\n", stub, re.MULTILINE):
        body = stub[m.end() : _class_body_end(stub, m.start())]
        a = re.search(
            r"^    def append\(self, arg: ([\w.\[\], |]+), /\) -> None",
            body,
            re.MULTILINE,
        )
        if a and re.search(r"^    def __len__\(self\)", body, re.MULTILINE):
            res[m.group(1)] = a.group(1)
    return res


def widen_vector_arguments(stub: str) -> str:
    """Let a parameter annotated with a bound vector class also take a
    sequence of its elements (the implicit conversion)."""
    vectors = bound_vectors(stub)
    if not vectors:
        return stub
    pat = re.compile(r": (" + "|".join(map(re.escape, vectors)) + r")(?=[,)= ]|$)")
    out = []
    for ln in stub.split("\n"):
        if re.match(r"\s*def ", ln):
            head, sep, ret = ln.partition(") ->")
            head = pat.sub(
                lambda m: f": {m.group(1)} | Sequence[{vectors[m.group(1)]}]", head
            )
            ln = head + sep + ret
        out.append(ln)
    return "\n".join(out)


def _v_types(body: str) -> dict[str, tuple[str | None, str | None]]:
    """The getter return type and setter argument type of each _v_NAME
    method in a class body (or in the whole stub)."""
    res: dict[str, tuple[str | None, str | None]] = {}
    for m in re.finditer(r"^    def _v_(\w+)\(self\) -> (.+?):", body, re.MULTILINE):
        res.setdefault(m.group(1), (m.group(2), None))
    for m in re.finditer(
        r"^    def _v_(\w+)\(self, \w+: (.+?)\) -> None:", body, re.MULTILINE
    ):
        g, _ = res.get(m.group(1), (None, None))
        res[m.group(1)] = (g, m.group(2))
    return res


def type_handle_properties(stub: str) -> str:
    """Give a property typed object the types of its _v_NAME method (and a
    numpy array property's setter numpy.typing.ArrayLike)."""
    every = _v_types(stub)
    out = []
    pos = 0
    for m in re.finditer(r"^class (\w+)\b.*:\n", stub, re.MULTILINE):
        end = _class_body_end(stub, m.start())
        body = stub[m.end() : end]
        local = _v_types(body)

        # local and array_props are bound as defaults: the functions are
        # used in this iteration only, but that makes it plain.
        def prop_types(
            name: str, local: dict[str, tuple[str | None, str | None]] = local
        ) -> tuple[str | None, str | None]:
            return local.get(name) or every.get(name) or (None, None)

        def getter(mm: re.Match[str]) -> str:
            g, _ = prop_types(mm.group(2))
            return f"{mm.group(1)}{g}:" if g else mm.group(0)

        # A property whose getter returns a numpy array and whose setter
        # takes a handle (to check the length itself) takes an array
        array_props = set(
            re.findall(
                r"^    @property\n    def (\w+)\(self\) -> numpy\.typing\.NDArray",
                body,
                re.MULTILINE,
            )
        )

        def setter(mm: re.Match[str], array_props: set[str] = array_props) -> str:
            _, st = prop_types(mm.group(2))
            if not st and mm.group(2) in array_props:
                st = "numpy.typing.ArrayLike"
            return f"{mm.group(1)}{st}, /) -> None:" if st else mm.group(0)

        body = re.sub(
            r"^(    @property\n    def (\w+)\(self\) -> )object:",
            getter,
            body,
            flags=re.MULTILINE,
        )
        body = re.sub(
            r"^(    @\w+\.setter\n    def (\w+)\(self, arg: )object, /\) -> None:",
            setter,
            body,
            flags=re.MULTILINE,
        )
        out.append(stub[pos : m.end()])
        out.append(body)
        pos = end
    out.append(stub[pos:])
    return "".join(out)


def main() -> None:
    module_name, stub_file, *python_modules = sys.argv[1:]
    mod = importlib.import_module(module_name)
    package = module_name.split(".")[0]
    with open(stub_file) as fh:
        stub = fh.read()
    stub = type_handle_properties(
        widen_vector_arguments(add_bases(stub, cxx_bases(mod, stub)))
    )
    if python_modules:
        for p in python_modules:
            importlib.import_module(p)
        stub = add_python_members(stub, mod, package)
    stub = add_imports(stub)
    with open(stub_file, "w") as fh:
        fh.write(stub)


if __name__ == "__main__":
    main()
