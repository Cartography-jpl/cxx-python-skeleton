#!/usr/bin/env python
"""Convert SWIG .i files (written with the old swig_rules macros) to nanobind
binding code.

    i_to_nanobind.py --namespace Skeleton --header-dir lib --out-dir OUT a.i b.i ...
    i_to_nanobind.py --namespace Skeleton --header-dir lib --dry-run --summary - *.i

A file the converter can't read or write is reported (on standard error,
and in the summary) and left out; the others are still converted, and the
exit status is 1. --summary FILE (- for standard output) lists per file
whether it was converted, its HAND CONVERT items by kind, and the
constructs written without a mark that are known to be wrong or incomplete
(a "not marked" line; e.g. a %python_attribute_derived). --dry-run writes
no files.

All the .i files of a module are read together, so class hierarchies and
%template instances can span files. For each a.i this writes OUT/a_nb.cc
with a function ``void init_a(nb::module_& m)``, and it writes
OUT/<prefix>_init.cc (``<prefix>_init_all(m)``, calling the init functions in
%import order; call it from NB_MODULE) and OUT/<prefix>_opaque.h
(NB_MAKE_OPAQUE for each %template vector, which every binding file must
include).

The output is meant to be maintained by hand afterwards, so it is written
as ordinary nanobind code (cxx_python_rules/nanobind/README.md, "Rules for
binding code"): member pointers, nb::overload_cast for overloads, "name"_a
arguments, a cxx_python_rules_nb::docs helper per class, "using namespace"
for the library's namespace, and lambdas only where they do something.
Check the result: keyword names come from the .i parameter names (lower
snake case, through the rule in keyword_names.py and --keyword-table), and
.none() is only added with --allow-none.

The .i files are the specification of the python API, so the output
follows them:

* class + bases -> nb::class_. nanobind allows one bound base, and never a
  virtual base (claude_notes/implementation_plan.md §2.1), and it takes the
  base to be at offset 0 in the C++ object. The .i's first base is used if
  it isn't GenericObject and is the first non-virtual base in the C++
  header (a .i may leave out a Printable<T> the header lists first); the
  methods of the other bases are bound on the class directly. A class
  without a nanobind base gets nb::dynamic_attr() and
  nb::is_weak_referenceable() (python may set its own attributes and take
  weak references, as with SWIG).
* constructors -> nb::new_ returning std::make_shared (so a python
  constructed object has a C++ control block, decision 6), or nb::init
  for a director class (nanobind constructs the trampoline for python
  subclasses).
* methods -> .def / .def_static with a member pointer (nb::overload_cast
  if the name is overloaded). A lambda only where needed: parameters typed
  as a reference to a class that is a secondary or virtual base somewhere
  are taken as a shared_ptr (which the cxx_python_rules caster converts
  through the type registry), OUTPUT/FORCE_COPY/stream arguments, and the
  director dispatch for virtual functions of a director class.
* the %python_attribute variants -> .def_prop_ro / _rw (the _virtual
  variant keeps SWIG's _v_<name> method, which python overrides).
* %python_attribute_std_array -> property using to_std_array.
* %pickle_serialization(_dir), %pickle_init, %pickle_vector -> the
  cxx_python_rules_nb helpers (a %pickle_init argument that isn't an
  attribute name is HAND CONVERT).
* %feature("director") -> a trampoline class with NB_OVERRIDE for every
  virtual function declared in the .i (for the class and its bases);
  CXX_PYTHON_RULES_NB_OVERRIDE_REF for one whose only argument is a
  reference to a bound class (NB_OVERRIDE would pass python a copy).
  A name the trampoline overrides that nothing else binds (the _v_<name>
  of %python_attribute(name, virtual T)) is bound too: nanobind's lookup
  fails without it.
* %skeleton_director_serialization -> CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION.
* %template(Name) std::vector<...> -> nb::bind_vector; %template of a
  class template -> that class with the template argument filled in.
* OUTPUT/OUTPUT1/OUTPUT2 arguments -> returned in a tuple; FORCE_COPY ->
  a copy; std::istream&/std::ostream& -> a python file object.
* print_to_string -> also __str__.
* free functions -> m.def.
* public data members -> def_rw / def_ro (_static for static ones), as SWIG
  made them attributes.
* enums -> nb::enum_ (is_arithmetic) with the values also in the class or
  module, as SWIG had them; an anonymous enum -> int constants.
* operators -> python's methods (__eq__, __lt__, __call__, __iadd__, ...;
  in-place ones return the object itself). %rename -> the python name
  (Class::name, name, name(signature), an operator); a Class::name rename
  applies to derived classes too, and a plain one at the top of a .i file
  only to that file's declarations, as in SWIG.
* a static function returning a non-const reference (a singleton) ->
  nb::rv_policy::reference.
* class templates with any number of parameters, also non-type ones, and
  explicit specializations (template<> class X<A, B>) for %template.
* %define macros (other than the ones above) are expanded where used;
  #if/#ifdef/#ifndef are decided as SWIG's preprocessor would for python.
* virtual functions with arguments that are references to a bound class
  -> CXX_PYTHON_RULES_NB_OVERRIDE_REF(S) (NB_OVERRIDE would pass a copy).
* a parameter whose default is a null pointer -> .none().
* not needed, left out with a note at the end of the file: OUTPUT
  typemaps, out typemaps for GenericObject, %feature("autodoc"), #define
  lines for SWIG.

%{ ... %} blocks give the #include lines of the output; code in them other
than preprocessor lines (a helper class, %init's code, %inline), python code
blocks (%pythonbegin, %feature("pythonprepend") ... %{ %}) and a class
declared in the file but lost by the statement scan are HAND CONVERT.

Anything else (%extend, %pythoncode other than the attribute macros, other
%typemaps, %template of a type that isn't a class template of the .i files,
an operator python has no method for, ...) is copied into the output as a
"HAND CONVERT" comment. Tested by python/tests/unit/i_to_nanobind_test.py;
on geocal's 227 .i files (2026-11-16) the HAND CONVERT list is 77 items
(%pythoncode, %extend, bytes and index array typemaps, three library
templates).
"""

from __future__ import annotations

import argparse
import collections
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from keyword_names import keyword_name, read_table

# ---------------------------------------------------------------------------
# Parsing helpers
# ---------------------------------------------------------------------------


def match_brace(s: str, i: int, open_c: str = "{", close_c: str = "}") -> int:
    """s[i] is open_c; return index just past the matching close_c."""
    depth = 0
    j = i
    while j < len(s):
        c = s[j]
        if c == open_c:
            depth += 1
        elif c == close_c:
            depth -= 1
            if depth == 0:
                return j + 1
        elif c == '"':
            j = s.index('"', j + 1)
        j += 1
    raise ValueError("unbalanced " + open_c)


def split_top(s: str, sep: str = ",") -> list[str]:
    """Split on sep at bracket depth 0 (<>, (), {}, [])."""
    res, depth, cur = [], 0, ""
    for c in s:
        if c in "<({[":
            depth += 1
        elif c in ">)}]":
            depth -= 1
        if c == sep and depth == 0:
            res.append(cur)
            cur = ""
        else:
            cur += c
    if cur.strip():
        res.append(cur)
    return [r.strip() for r in res]


def strip_comments(s: str) -> str:
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", s)


# Preprocessor symbols as SWIG sees them when it makes python bindings.
# An #if on anything else is taken as true, and reported (HAND CONVERT).
PP_DEFINED = {"SWIG": True, "SWIGPYTHON": True, "__cplusplus": True}
PP_VALUES = {"SWIG_VERSION": 0x040300}


def pp_eval(cond: str, defs: set[str] | None = None) -> bool | None:
    """Value of the condition of an #if, or None if it names something
    unknown. defs: names #defined so far in the file."""
    unknown = False
    defs = defs or set()

    def defined(m):
        n = m.group(1)
        # Anything else is defined only by a compiler or a configure test,
        # which SWIG doesn't see.
        ok = n in PP_DEFINED or n in PP_VALUES or n in defs
        return "True" if ok else "False"

    e = re.sub(r"\bdefined\s*\(?\s*(\w+)\s*\)?", defined, cond)

    def value(m):
        nonlocal unknown
        n = m.group(0)
        if n in ("True", "False", "and", "or", "not"):
            return n
        if n in PP_VALUES:
            return str(PP_VALUES[n])
        unknown = True
        return "0"

    e = e.replace("&&", " and ").replace("||", " or ")
    e = re.sub(r"!(?!=)", " not ", e)
    e = re.sub(r"\b[A-Za-z_]\w*\b", value, e)
    try:
        res = bool(eval(e, {"__builtins__": {}}))
    except (SyntaxError, NameError, TypeError, ZeroDivisionError):
        return None
    return None if unknown else res


def preprocess(text: str) -> tuple[str, list[str]]:
    """Apply the #if/#ifdef/#ifndef/#else/#elif/#endif lines (SWIG's
    preprocessor runs before it reads the declarations). Returns the text
    and the conditions it couldn't decide (their code is kept)."""
    out, unknown = [], []
    defs: set[str] = set()
    stack: list[tuple[bool, bool]] = []  # (active, a branch was taken)

    def active() -> bool:
        return all(a for a, _ in stack)

    for line in text.split("\n"):
        m = re.match(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b\s*(.*?)\s*$", line)
        if not m:
            # (#include and #define lines stay: they are in %{ %} blocks.)
            dm = re.match(r"^\s*#\s*define\s+(\w+)", line)
            if dm and active():
                defs.add(dm.group(1))
            out.append(line if active() else "")
            continue
        d, rest = m.group(1), m.group(2)
        if d in ("if", "ifdef", "ifndef", "elif"):
            if d == "ifdef":
                v = pp_eval(f"defined({rest})", defs)
            elif d == "ifndef":
                v = pp_eval(f"!defined({rest})", defs)
            else:
                v = pp_eval(rest, defs)
            if v is None:
                unknown.append(f"#{d} {rest}")
                v = True
            if d == "elif":
                _, taken = stack.pop()
                stack.append((v and not taken, taken or v))
            else:
                stack.append((v, v))
        elif d == "else" and stack:
            _, taken = stack.pop()
            stack.append((not taken, True))
        elif d == "endif" and stack:
            stack.pop()
        out.append("")
    return "\n".join(out), unknown


def parse_class_head(head: str):
    """Parse 'template<...> class Name<spec> : bases'. Returns (template
    parameter names or None, name, specialization arguments or None, base
    list), or None if head isn't a class head."""
    m = re.match(
        r"^(?:template\s*<(?P<tp>[^<>]*)>\s*)?(?:class|struct)\s+(\w+)\s*", head
    )
    if not m:
        return None
    tparams = None
    if m.group("tp") is not None:
        tparams = [p.split()[-1] for p in split_top(m.group("tp")) if p.split()]
    name, rest = m.group(2), head[m.end() :]
    spec = None
    if rest.startswith("<"):
        e = match_brace(rest, 0, "<", ">")
        spec, rest = rest[1 : e - 1].strip(), rest[e:].strip()
    bases = []
    if rest.startswith(":"):
        bases = [
            re.sub(r"^(public|protected|private|virtual|\s)+", "", b)
            for b in split_top(rest[1:])
        ]
    return tparams, name, spec, bases


# C++ operators and the python methods SWIG made of them. A unary minus
# (no parameter) is __neg__.
OPERATORS = {
    "operator==": "__eq__",
    "operator!=": "__ne__",
    "operator<": "__lt__",
    "operator<=": "__le__",
    "operator>": "__gt__",
    "operator>=": "__ge__",
    "operator+": "__add__",
    "operator-": "__sub__",
    "operator*": "__mul__",
    "operator/": "__truediv__",
    "operator+=": "__iadd__",
    "operator-=": "__isub__",
    "operator*=": "__imul__",
    "operator/=": "__itruediv__",
    "operator()": "__call__",
    "operator[]": "__getitem__",
}
INPLACE = {"__iadd__", "__isub__", "__imul__", "__itruediv__"}
# Binary operators: nb::is_operator() makes an argument of another type give
# NotImplemented (python then tries the other operand), not a TypeError.
BINARY = INPLACE | {
    "__eq__",
    "__ne__",
    "__lt__",
    "__le__",
    "__gt__",
    "__ge__",
    "__add__",
    "__sub__",
    "__mul__",
    "__truediv__",
}


def norm_type(t: str) -> str:
    t = t.replace("boost::shared_ptr", "std::shared_ptr")
    t = t.replace("boost::optional", "std::optional")
    t = re.sub(r"\s+", " ", t).strip()
    t = re.sub(r"\s*([<>,&*])\s*", r"\1", t)
    t = t.replace(",", ", ")
    t = re.sub(r"(\w)([&*])", r"\1 \2", t)
    t = re.sub(r">([&*])", r"> \1", t)
    return t


# ---------------------------------------------------------------------------
# Model
# ---------------------------------------------------------------------------


@dataclass
class Param:
    type: str
    name: str
    default: str | None = None


@dataclass
class Func:
    name: str
    ret: str
    params: list[Param]
    const: bool = False
    static: bool = False
    virtual: bool = False
    pure: bool = False
    pyname: str | None = None
    # The class that declares it, and the module (.i file) it is in (set in
    # finish).
    owner: str | None = None
    module: str | None = None


@dataclass
class Attr:
    kind: str  # macro name
    pyname: str
    cppname: str
    type: str


@dataclass
class Member:
    """A public data member (SWIG made it an attribute)."""

    name: str
    type: str
    static: bool = False
    const: bool = False


@dataclass
class Enum:
    name: str  # "" for an anonymous enum
    values: list[str]


@dataclass
class ClassInfo:
    name: str
    module: str
    bases: list[str]
    body: str
    template: list[str] | None = None  # template parameter names
    enums: list[Enum] = field(default_factory=list)
    members: list[Member] = field(default_factory=list)
    ctors: list[Func] = field(default_factory=list)
    protected_default_ctor: bool = False
    methods: list[Func] = field(default_factory=list)
    attrs: list[Attr] = field(default_factory=list)
    pickle: list[str] = field(default_factory=list)  # helper calls
    hand: list[str] = field(default_factory=list)
    director: bool = False
    director_serialization: bool = False
    nodefaultctor: bool = False
    pyname: str = ""
    cpp: str = ""
    # Set in finish.
    nb_base: str | None = None
    extra_bases: list[str] = field(default_factory=list)


@dataclass
class Module:
    name: str
    path: Path
    includes: list[str] = field(default_factory=list)
    imports: list[str] = field(default_factory=list)
    items: list[tuple[str, object]] = field(default_factory=list)  # order
    hand: list[str] = field(default_factory=list)
    functions: list[Func] = field(default_factory=list)
    # Notes on what was left out on purpose (not HAND CONVERT).
    notes: list[str] = field(default_factory=list)


# Types a setter takes by value (swig_python_attribute.i declares
# "void NAME(const TYPE& V)", but the C++ usually has "void NAME(TYPE V)" for these).
SCALARS = {
    "bool",
    "int",
    "unsigned int",
    "long",
    "float",
    "double",
    "short",
    "char",
    "std::size_t",
    "size_t",
}

FUNC_RE = re.compile(
    r"^(?P<pre>(?:(?:static|virtual|inline|explicit)\s+)*)"
    r"(?P<ret>.*?)(?P<name>\boperator\s*(?:\(\s*\)|\[\s*\]|[^\w\s(]+)|\b~?\w+)"
    r"\s*\((?P<params>.*)\)\s*"
    r"(?P<const>const)?\s*(?:override)?\s*(?P<pure>=\s*0)?\s*$",
    re.DOTALL,
)


def parse_params(s: str) -> list[Param]:
    res = []
    if s.strip() in ("", "void"):
        return res
    for i, p in enumerate(split_top(s)):
        default = None
        if "=" in p:
            p, default = p.split("=", 1)
            default = default.strip()
        # A declaration can break the line anywhere (before the name, too).
        p = re.sub(r"\s+", " ", p).strip()
        # UNUSED(name), geocal's macro for an unused parameter
        p = re.sub(r"\bUNUSED\(\s*(\w+)\s*\)", r"\1", p)
        m = re.match(r"^(.*?)(\w+)$", p)
        if m and m.group(1).strip() and not m.group(1).strip().endswith("::"):
            typ, name = m.group(1), m.group(2)
        else:
            typ, name = p, f"arg{i}"
        res.append(Param(norm_type(typ), name, default))
    return res


def parse_members(stmt: str) -> list[Member]:
    """The data members a declaration like "static const int a = 1, b"
    declares, or [] if it isn't one."""
    parts = split_top(stmt)
    m = re.match(
        r"^(?P<static>static\s+)?(?P<const>const\s+)?(?:mutable\s+)?"
        r"(?P<type>[\w:<>, *&]+?)\s*\b(?P<name>\w+)\s*(?:\[[^]]*\])?\s*(?:=.*)?$",
        parts[0] if parts else "",
        re.DOTALL,
    )
    if not m or not m.group("type").strip() or "(" in stmt.split("=")[0]:
        return []
    typ = norm_type(m.group("type"))
    res = [
        Member(m.group("name"), typ, bool(m.group("static")), bool(m.group("const")))
    ]
    for p in parts[1:]:
        n = re.match(r"^\s*[*&]?\s*(\w+)", p)
        if n:
            res.append(Member(n.group(1), typ, res[0].static, res[0].const))
    return res


def parse_func(stmt: str) -> Func | None:
    m = FUNC_RE.match(stmt.strip())
    if not m:
        return None
    pre = m.group("pre")
    name = m.group("name")
    if name.startswith("operator"):
        name = re.sub(r"\s+", "", name)
    return Func(
        name=name,
        ret=norm_type(m.group("ret")),
        params=parse_params(m.group("params")),
        const=bool(m.group("const")),
        static="static" in pre,
        virtual="virtual" in pre,
        pure=bool(m.group("pure")),
    )


def statements(body: str):
    """Yield the statements of a class or namespace body: 'stmt;', a
    '%macro(...)', 'label:', or a declaration with an inline body '{...}'
    (the body is dropped)."""
    i, n = 0, len(body)
    cur = ""
    while i < n:
        c = body[i]
        if c == "%" and not cur.strip():
            m = re.match(r"%(\w+)\s*", body[i:])
            name = m.group(1)
            j = i + m.end()
            if name == "extend":
                k = body.index("{", j)
                e = match_brace(body, k)
                yield ("extend", body[j:k].strip(), body[k + 1 : e - 1])
                i = e
                if i < n and body[i] == ";":
                    i += 1
                cur = ""
                continue
            if name in (
                "template",
                "feature",
                "rename",
                "ignore",
                "nodefaultctor",
                "include",
                "import",
                "module",
                "copyctor",
                "warnfilter",
            ):
                k = body.index(";", i) if ";" in body[i:] else n
                nl = body.find("\n", i)
                if name in ("include", "import", "module") and nl != -1 and nl < k:
                    k = nl
                yield ("directive", body[i:k])
                i = k + 1
                cur = ""
                continue
            if name in ("typemap", "typecheck") and j < n and body[j] == "(":
                # %typemap(...) decl { code } or %typemap(...) decl "code";
                k = match_brace(body, j, "(", ")")
                m2 = re.compile(r'[{";]').search(body, k)
                e = m2.start() if m2 else n
                if m2 and m2.group(0) == "{":
                    e = match_brace(body, e)
                elif m2 and m2.group(0) == '"':
                    e = body.index('"', e + 1) + 1
                while e < n and body[e] in " \t\n;":
                    e += 1
                yield ("typemap", body[i:e].strip())
                i = e
                cur = ""
                continue
            if j < n and body[j] == "(":
                k = match_brace(body, j, "(", ")")
                arg = body[j + 1 : k - 1]
                j = k
                rest = re.match(r"\s*", body[j:])
                j += rest.end()
                if j < n and body[j] == "{":
                    k = match_brace(body, j)
                    yield ("macro_block", name, arg, body[j + 1 : k - 1])
                    j = k
                else:
                    yield ("macro", name, arg)
                if j < n and body[j] == ";":
                    j += 1
            elif j < n and body[j] == "{":
                k = match_brace(body, j)
                yield ("macro_block", name, "", body[j + 1 : k - 1])
                j = k
            else:
                # e.g. %feature("director") X; handled as a statement
                k = body.index(";", i)
                yield ("directive", body[i:k])
                j = k + 1
            i = j
            cur = ""
            continue
        if c == ";":
            if cur.strip():
                yield ("stmt", cur.strip())
            cur = ""
        elif c == "{":
            k = match_brace(body, i)
            s = cur.strip()
            em = re.match(r"^(?:typedef\s+)?enum\s*(?:class\s+)?(\w*)", s)
            if em:
                # enum Name { A, B = 2 }; (a typedef'd name after the brace
                # is dropped with the ';')
                yield ("enum", em.group(1), body[i + 1 : k - 1])
                e = body.find(";", k)
                i = n if e == -1 else e + 1
                cur = ""
                continue
            if re.match(
                r"^(template\s*<[^>]*>\s*)?(class|struct)\b", s
            ) or s.startswith("namespace"):
                yield ("block", s, body[i + 1 : k - 1])
            elif s:
                # Inline function body; drop the body and any initializer list
                s = re.sub(r"\)\s*:\s*[^()]*(\([^()]*\)\s*,?\s*)*$", ")", s)
                yield ("stmt", s)
            cur = ""
            i = k
            if i < n and body[i] == ";":
                i += 1
            continue
        elif c == ":" and re.match(r"^\s*(public|protected|private)\s*$", cur):
            yield ("label", cur.strip())
            cur = ""
        else:
            cur += c
        i += 1
    if cur.strip():
        yield ("stmt", cur.strip())


# ---------------------------------------------------------------------------
# Converter
# ---------------------------------------------------------------------------


def failure_text(e: BaseException) -> str:
    """An exception as one line, with where in this script it was raised."""
    tb = e.__traceback__
    line = None
    while tb is not None:
        if tb.tb_frame.f_code.co_filename == __file__:
            line = (tb.tb_lineno, tb.tb_frame.f_code.co_name)
        tb = tb.tb_next
    where = f" (i_to_nanobind.py line {line[0]}, {line[1]})" if line else ""
    return f"{type(e).__name__}: {e}{where}"


def hand_kind(text: str) -> str:
    """The kind of a HAND CONVERT item, for --summary."""
    t = text.strip()
    m = re.match(r"%(\w+)", t)
    if m:
        return "%" + m.group(1)
    if t.startswith("%{"):
        return "%{ %} code"
    if t.startswith("#"):
        return "#if not decided"
    if " is bound as " in t:
        return "name bound twice"
    if "the converter didn't read it" in t:
        return "class not read"
    if "is declared in" in t:
        return "class in two files"
    if "no python method for this operator" in t:
        return "operator"
    if "not a class template of these .i files" in t:
        return "%template of an unknown template"
    if re.match(r"(template\s*<|class|struct)\b", t):
        return "class head not parsed"
    return "other declaration"


def names_bound_twice(lines: list[str]) -> list[tuple[str, str]]:
    """The names the binding lines of one class (c.def..., the class
    variable is c) bind as two kinds: as a property (or data member) and
    anything else, as a property twice, or as a method and a static method.
    Several .def of one name are overloads, which is fine. The same rule as
    check_binding_names.py, for hand-written bindings."""
    kinds: dict[str, list[str]] = {}
    for m in re.finditer(r'\bc\.(def\w*)\(\s*"(\w+)"', "\n".join(lines)):
        method, name = m.groups()
        if method.startswith(("def_prop", "def_ro", "def_rw")):
            k = "property"
        elif method == "def_static":
            k = "static method"
        else:
            k = "method"
        kinds.setdefault(name, []).append(k)
    return [
        (n, " and ".join(dict.fromkeys(k)) if len(set(k)) > 1 else "a property twice")
        for n, k in kinds.items()
        if len(set(k)) > 1 or k.count("property") > 1
    ]


class Converter:
    def __init__(
        self,
        ns: str,
        header_dirs: list[Path],
        director_macro: str,
        prefix: str = "nb",
        allow_none: bool = False,
        keyword_table: dict[str, str] | None = None,
    ):
        self.prefix = prefix
        # Keyword names: the C++ parameter names through the rule of
        # keyword_names.py, with this table of exceptions.
        self.keyword_table = keyword_table or {}
        # Add .none() to every shared_ptr argument (what SWIG accepted). Off by
        # default: with .none() on a parameter C++ dereferences, python
        # crashes; add it by hand where C++ accepts a null pointer.
        self.allow_none = allow_none
        self.ns = ns
        self.header_dirs = header_dirs
        self.director_macro = director_macro
        self.modules: dict[str, Module] = {}
        self.classes: dict[str, ClassInfo] = {}  # by C++ name (short)
        self.templates: dict[str, ClassInfo] = {}
        self.instances: dict[str, str] = {}  # C++ type -> python name
        self.vectors: list[tuple[str, str, Module]] = []  # (type, pyname, module)
        self.directors: set[str] = set()
        self.header_text: dict[str, str] = {}
        # typedef Type Name; at namespace or file level in the .i files (names
        # SWIG knows but the C++ headers may not): Name -> Type.
        self.typedefs: dict[str, str] = {}
        self.extend_pickle_vector: set[str] = set()
        # %define macros other than the ones handled here: name ->
        # (parameters, body). Expanded where they are used.
        self.defines: dict[str, tuple[list[str], str]] = {}
        # Explicit specializations (template<> class X<A, B>), by "X<A, B>".
        self.specializations: dict[str, ClassInfo] = {}
        # %rename: (class it applies to or None for any, C++ name,
        # parameter types or None for any overload, python name).
        # (class, name, signature, python name, module): module is set for
        # a %rename at the top of a .i file with no class, which SWIG
        # applies to that module's declarations only.
        self.renames: list[
            tuple[str | None, str, list[str] | None, str, str | None]
        ] = []
        # The text of each %pythoncode block (kept out of the parsing).
        self.pycode: list[str] = []
        self.nodefault: set[str] = set()
        self.notabstract: set[str] = set()  # %feature("notabstract")
        self.copyctor: set[str] = set()  # %copyctor
        self.pending_director_serialization: list[str] = []
        # Per module (.i file): why it couldn't be read or written, and the
        # constructs written without a HAND CONVERT mark that are known to be
        # wrong or incomplete (for --summary).
        self.failures: dict[str, list[str]] = collections.defaultdict(list)
        self.unmarked: dict[str, collections.Counter] = collections.defaultdict(
            collections.Counter
        )
        # The text of each module's binding file, by write().
        self.texts: dict[str, str] = {}

    # -- reading -----------------------------------------------------------

    def handled_macro(self, name: str) -> bool:
        """Is %name one this converter handles itself (never expanded
        from its %define)?"""
        return (
            name.startswith(("python_attribute", "pickle_"))
            or name.endswith("shared_ptr")
            or name
            in (
                "shared_ptr_value_traits",
                "shared_ptr_type_mapper",
                "python_export",
                "base_import",
                "pythoncode",
                "template",
                self.director_macro,
            )
        )

    def collect_defines(self, path: Path) -> None:
        """Read the %define macros of a file. Call for every file before
        read(), since a macro can be used in another file."""
        for m in re.finditer(
            r"%define\s+%?(\w+)\s*(?:\(([^)]*)\))?(.*?)%enddef",
            path.read_text(),
            re.DOTALL,
        ):
            if self.handled_macro(m.group(1)):
                continue
            params = [
                p.strip().rstrip(".").strip()
                for p in (m.group(2) or "").split(",")
                if p.strip()
            ]
            self.defines[m.group(1)] = (params, m.group(3))

    def expand(self, text: str, depth: int = 0) -> str:
        """Expand the uses of the %define macros in text."""
        if not self.defines or depth > 10:
            return text
        pat = re.compile(r"%(" + "|".join(map(re.escape, self.defines)) + r")\b")
        out, i = [], 0
        while m := pat.search(text, i):
            params, body = self.defines[m.group(1)]
            j = m.end()
            ws = re.match(r"\s*", text[j:]).end()
            args: list[str] = []
            if text[j + ws : j + ws + 1] == "(":
                k = match_brace(text, j + ws, "(", ")")
                args = split_top(text[j + ws + 1 : k - 1])
                j = k
            elif params:
                out.append(text[i:j])
                i = j
                continue
            if params:
                # The last parameter of "NAME(A, B...)" takes the rest.
                if len(args) > len(params):
                    args = args[: len(params) - 1] + [
                        ", ".join(args[len(params) - 1 :])
                    ]
                mp = dict(zip(params, args))
                body = re.sub(
                    r"\b(" + "|".join(map(re.escape, mp)) + r")\b",
                    lambda x, mp=mp: mp[x.group(1)],
                    body,
                )
                body = re.sub(r"\s*##\s*", "", body)
            out += [text[i : m.start()], self.expand(body, depth + 1)]
            i = j
        out.append(text[i:])
        return "".join(out)

    def protect_pythoncode(self, text: str) -> str:
        """Replace each %pythoncode %{...%} and %pythoncode {...} by
        %pythoncode(@PYCODEn@), so its python text isn't parsed (or read by
        the preprocessing as # lines)."""

        def keep(code: str) -> str:
            self.pycode.append(code)
            return f"%pythoncode(@PYCODE{len(self.pycode) - 1}@)"

        text = re.sub(
            r"%pythoncode\s*%\{(.*?)%\}",
            lambda m: keep(m.group(1)),
            text,
            flags=re.DOTALL,
        )
        out, i = [], 0
        pat = re.compile(r"%pythoncode\s*\{")
        while m := pat.search(text, i):
            k = match_brace(text, m.end() - 1)
            out += [text[i : m.start()], keep(text[m.end() : k - 1])]
            i = k
        out.append(text[i:])
        return "".join(out)

    def restore(self, s: str) -> str:
        """Put the %pythoncode text back (for HAND CONVERT comments)."""
        return re.sub(r"@PYCODE(\d+)@", lambda m: self.pycode[int(m.group(1))], s)

    def code_blocks(self, text: str, mod: Module) -> str:
        """Take out the %{ ... %} blocks (with their directive: %init,
        %inline, %header, ...), before the preprocessing: SWIG copies them
        into the wrapper as they are. Their #include "..." lines are the
        headers the bindings include. Code other than preprocessor lines
        and using declarations (a class or function defined there, the
        code %init runs) is HAND CONVERT: the bindings need it too."""

        def take(m: re.Match) -> str:
            d, code = m.group(1), m.group(2)
            mod.includes += re.findall(r'#include\s*"([^"]+)"', code)
            rest = [
                ln
                for ln in strip_comments(code).split("\n")
                if ln.strip()
                and not ln.strip().startswith("#")
                and not re.match(r"\s*(using\b|namespace\s+\w+\s*=)", ln)
                # an empty namespace block
                and not re.fullmatch(r"\s*(namespace\s+\w+\s*\{|\{|\}\s*;?)\s*", ln)
            ]
            if d in ("pythonbegin", "pythonprepend", "pythonappend"):
                mod.hand.append(
                    f"%{d} %{{" + code + "%}: python code SWIG put in the "
                    "python module; put it in the package's python"
                )
            elif d == "init":
                mod.hand.append(
                    "%init %{" + code + "%}: code run when the module is "
                    "imported; put it in the init function"
                )
            elif d == "inline":
                mod.hand.append(
                    "%inline %{" + code + "%}: code SWIG compiled and bound; "
                    "move it to a header and bind it"
                )
            elif rest:
                mod.hand.append(
                    f"%{d or ''}{{" + code + "%}: code the SWIG wrapper "
                    "compiled (not only #include lines); the bindings need it "
                    "(move it to a header)"
                )
            # Keep the line count, for error messages.
            return "\n" * m.group(0).count("\n")

        # The code of a %typemap(...) decl %{ ... %} is the typemap's (kept
        # with it, as { ... }, for its HAND CONVERT comment).
        def typemap_code(m: re.Match) -> str:
            return m.group(1) + "{" + m.group(2) + "}"

        text = re.sub(
            r"(%(?:typemap|typecheck)\s*\([^)]*\)[^;%{]*)%\{(.*?)%\}",
            typemap_code,
            text,
            flags=re.DOTALL,
        )

        # %feature("pythonprepend") Class::method %{ ... %} and the like.
        def feature_code(m: re.Match) -> str:
            mod.hand.append(
                m.group(0).strip() + ": a %feature with code (python code "
                "SWIG ran around the call); write it in the package's python "
                "or in the binding"
            )
            return "\n" * m.group(0).count("\n")

        text = re.sub(
            r'%feature\s*\("[^"]*"\)\s*[^;%{"]*%\{.*?%\}',
            feature_code,
            text,
            flags=re.DOTALL,
        )
        return re.sub(r"(?:%(\w+)\s*)?%\{(.*?)%\}", take, text, flags=re.DOTALL)

    def read(self, path: Path) -> None:
        mod = Module(path.stem, path)
        self.modules[mod.name] = mod
        text = re.sub(r"%define\b.*?%enddef", "", path.read_text(), flags=re.DOTALL)
        text = self.protect_pythoncode(self.expand(text))
        text = self.code_blocks(text, mod)
        text, unknown = preprocess(text)
        for u in unknown:
            mod.hand.append(f"{u}: not decided by this converter, its code was kept")
        # A #define outside %{ %} is for SWIG's preprocessor (SWIG made no
        # python constant of these: their values aren't literals).
        for m in re.finditer(
            r"^\s*#\s*(define|undef|include)\b.*$", text, re.MULTILINE
        ):
            mod.notes.append(f"a #{m.group(1)} for SWIG")
        text = re.sub(
            r"^\s*#\s*(define|undef|include)\b.*$", "", text, flags=re.MULTILINE
        )
        text = strip_comments(text)
        for m in re.finditer(
            r'%base_import\((\w+)\)|%import\s*(?:\([^)]*\))?\s*"(\w+)\.i"', text
        ):
            mod.imports.append(m.group(1) or m.group(2))
        self.parse_body(text, mod, None)
        # A class the statement scanner lost (taken into a statement before
        # it) would be missing from the output without a word.
        read = {
            ci.name
            for ci in [*self.classes.values(), *self.templates.values()]
            + list(self.specializations.values())
            if ci.module == mod.name
        }
        for name in dict.fromkeys(
            re.findall(
                r"^\s*(?:template\s*<[^>]*>\s*)?(?:class|struct)\s+(\w+)[^;{]*\{",
                text,
                re.MULTILINE,
            )
        ):
            if name not in read:
                mod.hand.append(
                    f"class {name}: declared in this file, but the converter "
                    "didn't read it (the statement before it took it in)"
                )

    def qualify_enums(self, ci: ClassInfo) -> None:
        """In ci's declarations, name its enum types and values with the
        class (Cls::E), as code outside the class has to."""
        names = [e.name for e in ci.enums if e.name]
        values = {v for e in ci.enums for v in e.values}
        if not names and not values:
            return
        own = ci.name

        def q(t: str) -> str:
            if not names:
                return t
            return re.sub(
                r"(?<![:\w])(" + "|".join(names) + r")(?!\w)", rf"{own}::\1", t
            )

        for f in ci.ctors + ci.methods:
            f.ret = q(f.ret)
            for p in f.params:
                p.type = q(p.type)
                if p.default in values:
                    p.default = f"{own}::{p.default}"
        for a in ci.attrs:
            a.type = q(a.type)

    def parse_body(self, body: str, mod: Module, cls: ClassInfo | None) -> None:
        public = True
        hand = cls.hand if cls else mod.hand
        for st in statements(body):
            kind = st[0]
            if kind == "label":
                public = st[1] == "public"
                continue
            if kind == "enum":
                if public:
                    e = Enum(
                        st[1],
                        [
                            v.split("=")[0].strip()
                            for v in split_top(st[2])
                            if v.strip()
                        ],
                    )
                    if cls:
                        cls.enums.append(e)
                    else:
                        mod.items.append(("enum", e))
                continue
            if kind == "typemap":
                decl = re.split(r'[{"]', st[1], maxsplit=1)[0]
                if re.search(r"&\s*OUTPUT\d*\b", decl):
                    # The converter returns OUTPUT arguments itself.
                    mod.notes.append(
                        "an OUTPUT typemap (the converter returns OUTPUT arguments)"
                    )
                elif re.match(r"%typemap\(out\)", decl) and "GenericObject" in decl:
                    mod.notes.append(
                        "an out typemap for GenericObject (the type registry's "
                        "caster returns the most derived python type)"
                    )
                else:
                    hand.append(st[1])
                continue
            if kind == "block":
                head, inner = st[1], st[2]
                if head.startswith("namespace"):
                    self.parse_body(inner, mod, cls)
                    continue
                ph = parse_class_head(head)
                if ph is None:
                    hand.append(head + " {" + inner + "}")
                    continue
                tparams, name, spec, bases = ph
                if spec is not None:
                    # Constructors of a specialization are written X<A, B>(...).
                    inner = re.sub(rf"\b{name}\s*<[^();]*?>\s*\(", f"{name}(", inner)
                ci = ClassInfo(
                    name,
                    mod.name,
                    # A base may be written with the namespace (Ns::Base).
                    [norm_type(b).replace(f"{self.ns}::", "") for b in bases],
                    inner,
                    template=tparams or None,
                )
                self.parse_body(inner, mod, ci)
                self.qualify_enums(ci)
                if spec is not None:
                    full = norm_type(f"{name}<{spec}>").replace(f"{self.ns}::", "")
                    self.specializations[full] = ci
                elif tparams:
                    self.templates[name] = ci
                else:
                    old = self.classes.get(name)
                    if old is not None and old.module != mod.name:
                        mod.hand.append(
                            f"class {name} is declared in {old.module}.i too; "
                            "it is bound in both files (a duplicate class "
                            "name fails at import): keep one"
                        )
                    self.classes[name] = ci
                    mod.items.append(("class", ci))
                continue
            if kind in ("macro", "macro_block"):
                self.macro(st, mod, cls)
                continue
            if kind == "directive":
                self.directive(st[1], mod, cls)
                continue
            if kind == "extend":
                hand.append(f"%extend {st[1]} {{{st[2]}}}")
                continue
            stmt = st[1]
            if re.match(
                r"^(template\b|class |struct |using\b|typedef\b|friend\b)", stmt
            ):
                # Forward declarations, typedefs: nothing to bind. Remember a
                # typedef outside a class: the .i file may use the name in
                # declarations where the header has the type.
                td = re.match(r"^typedef\s+([^(){};]+?)\s+(\w+)\s*;?$", stmt, re.DOTALL)
                if td and cls is None and "enum" not in td.group(1):
                    self.typedefs[td.group(2)] = norm_type(td.group(1))
                continue
            if cls is None:
                if stmt.startswith(("namespace", "%")):
                    continue
                f = parse_func(stmt)
                if f:
                    mod.functions.append(f)
                    mod.items.append(("func", f))
                else:
                    mod.hand.append(stmt)
                continue
            if "~" in stmt:
                continue
            f = parse_func(stmt)
            if f is None:
                mem = parse_members(stmt)
                if mem and public:
                    cls.members += mem
                elif not mem:
                    cls.hand.append(stmt)
                continue
            if f.name.startswith("~"):
                continue
            if f.name == cls.name and not f.ret:
                if public:
                    cls.ctors.append(f)
                elif not f.params:
                    cls.protected_default_ctor = True
                continue
            if not public:
                continue
            cls.methods.append(f)

    def macro(self, st, mod: Module, cls: ClassInfo | None) -> None:
        name, arg = st[1], st[2]
        args = split_top(arg)
        if name.endswith("shared_ptr") or name in (
            "shared_ptr_value_traits",
            "shared_ptr_type_mapper",
            "python_export",
            "base_import",
            "include",
            "import",
            "module",
            "template",
        ):
            return
        if cls is not None:
            if name.startswith("python_attribute"):
                if name == "python_attribute_std_array":
                    cls.attrs.append(
                        Attr(
                            name,
                            args[0],
                            args[0],
                            norm_type(f"std::array<{args[1]}, {args[2]}>"),
                        )
                    )
                elif name.startswith("python_attribute2"):
                    cls.attrs.append(
                        Attr(name, args[0], args[1], norm_type(", ".join(args[2:])))
                    )
                else:
                    cls.attrs.append(
                        Attr(name, args[0], args[0], norm_type(", ".join(args[1:])))
                    )
                return
            if name == "pickle_serialization":
                cls.pickle.append("cxx_python_rules_nb::pickle_serialization(c);")
                return
            if name == "pickle_serialization_dir":
                cls.pickle.append("cxx_python_rules_nb::pickle_serialization_dir(c);")
                return
            if name == "pickle_init":
                names = [re.sub(r"^self\.", "", a.strip()) for a in args[1:]]
                # pickle_init reads attributes by name; an expression
                # (self.band(0).file_name) needs a __reduce__ by hand.
                if not all(re.fullmatch(r"\w+", n) for n in names):
                    cls.hand.append(
                        f"%pickle_init({arg}): an argument isn't an attribute "
                        "name; write __reduce__ by hand"
                    )
                    return
                attrs = ", ".join(f'"{n}"' for n in names)
                cls.pickle.append(
                    f"cxx_python_rules_nb::pickle_init(c, {args[0]}, {{{attrs}}});"
                )
                return
            if name == "pythoncode":
                cls.hand.append("%pythoncode " + st[-1].strip())
                return
        if name == self.director_macro:
            self.pending_director_serialization.append(args[1])
            return
        text = f"%{name}({arg})" + (
            " {" + st[3] + "}" if st[0] == "macro_block" else ""
        )
        (cls.hand if cls else mod.hand).append(text)

    def directive(self, d: str, mod: Module, cls: ClassInfo | None) -> None:
        d = d.strip()
        m = re.match(r'%feature\("director"\)\s*(.+)$', d)
        if m:
            self.directors.add(norm_type(m.group(1)).replace(f"{self.ns}::", ""))
            return
        if re.match(r'%feature\("autodoc"', d):
            mod.notes.append('%feature("autodoc") (docstrings come from doxygen)')
            return
        m = re.match(r'%feature\("notabstract"\)\s*(.+)$', d)
        if m:
            self.notabstract.add(norm_type(m.group(1)).replace(f"{self.ns}::", ""))
            return
        m = re.match(r"%copyctor\s+(.+)$", d)
        if m:
            self.copyctor.add(norm_type(m.group(1)).replace(f"{self.ns}::", ""))
            return
        m = re.match(r"%template\s*\(\s*(\w+)\s*\)\s*(.+)$", d, re.DOTALL)
        if m:
            pyname, typ = m.group(1), norm_type(m.group(2))
            typ = typ.replace(f"{self.ns}::", "")
            if typ.startswith("std::vector"):
                self.vectors.append((typ, pyname, mod))
                mod.items.append(("vector", (typ, pyname)))
            else:
                self.instances[typ] = pyname
                mod.items.append(("instance", (typ, pyname)))
            return
        m = re.match(r'%rename\s*\(\s*"?(\w+)"?\s*\)\s*(.+)$', d, re.DOTALL)
        if m:
            pyname, target = m.group(1), re.sub(r"\s+", " ", m.group(2)).strip()
            sig = None
            if "(" in target and not re.search(r"operator\s*\(\s*\)$", target):
                k = target.index("(")
                sig = [p.type for p in parse_params(target[k + 1 : target.rindex(")")])]
                target = target[:k].strip()
            parts = target.replace(f"{self.ns}::", "").split("::")
            owner = parts[-2] if len(parts) > 1 else (cls.name if cls else None)
            rmod = mod.name if owner is None else None
            self.renames.append(
                (owner, re.sub(r"\s+", "", parts[-1]), sig, pyname, rmod)
            )
            return
        m = re.match(r"%nodefaultctor\s+(\S+)", d)
        if m:
            self.nodefault.add(m.group(1).replace(f"{self.ns}::", ""))
            return
        if re.match(
            r"%(include|import|base_import|module|naturalvar|ignore|warnfilter)\b", d
        ):
            return
        (cls.hand if cls else mod.hand).append(d)

    # -- analysis ----------------------------------------------------------

    def header_for(self, cls: str) -> str:
        if cls in self.header_text:
            return self.header_text[cls]
        txt = ""
        for d in self.header_dirs:
            for h in d.glob("*.h"):
                t = re.sub(r"\bUNUSED\(\s*(\w+)\s*\)", r"\1", h.read_text())
                if re.search(rf"\bclass\s+{cls}\b[^;]*\{{", t):
                    txt = t
                    break
            if txt:
                break
        self.header_text[cls] = txt
        return txt

    def class_body(self, cls: str) -> str | None:
        """The text between the braces of class cls in its header, or None
        if the header isn't found."""
        t = self.header_for(cls)
        m = re.search(rf"\bclass\s+{cls}\b[^;{{]*\{{", t)
        if not m:
            return None
        depth, i = 1, m.end()
        while i < len(t) and depth:
            depth += {"{": 1, "}": -1}.get(t[i], 0)
            i += 1
        return t[m.end() : i - 1]

    def header_overloaded(self, cls: str | None, name: str) -> bool:
        """True if &Scope::name could be ambiguous in C++ although the .i
        file lists one signature: the class in its header declares name
        more than once, or doesn't declare it and the base class that does
        declares it more than once. For a free function (cls None): declared
        more than once in the header directories. When unsure (no header),
        False."""
        decl = re.compile(rf"(?<![\w.~>:]){re.escape(name)}\s*\(")
        if cls is not None:
            return self.class_overloads(cls.split("<")[0], decl, set()) is True
        n = 0
        for d in self.header_dirs:
            for h in d.glob("*.h"):
                n += len(
                    re.findall(
                        rf"^[^/#\n]*\b[\w:<>,*& ]+\s{re.escape(name)}\s*\(",
                        h.read_text(),
                        re.MULTILINE,
                    )
                )
        return n > 1

    def class_overloads(
        self, cls: str, decl: re.Pattern, seen: set[str]
    ) -> bool | None:
        """Whether the first class declaring the name (cls, else its bases,
        depth first) declares it more than once; None if no header found
        declares it (then we can't tell, and assume not)."""
        if cls in seen:
            return None
        seen.add(cls)
        body = self.class_body(cls)
        if body is None:
            return None
        n = len(decl.findall(body))
        if n:
            return n > 1
        t = self.header_for(cls)
        m = re.search(rf"\bclass\s+{cls}\s*:\s*([^{{]*)\{{", t)
        if not m:
            return None
        for b in split_top(m.group(1)):
            base = re.sub(r"^(public|protected|private|virtual|\s)+", "", b).strip()
            base = base.split("<")[0].split("::")[-1]
            r = self.class_overloads(base, decl, seen)
            if r is not None:
                return r
        return None

    def header_bases(self, cls: str) -> list[tuple[str, bool]]:
        """The bases of cls in its C++ header, in order: (name without the
        namespace, virtual or not). Empty if the header isn't found."""
        t = self.header_for(cls)
        m = re.search(rf"\bclass\s+{cls}\s*(?:final\s*)?:\s*([^{{;]*)\{{", t)
        res = []
        if m:
            for b in split_top(m.group(1)):
                n = re.sub(r"^(public|protected|private|virtual|\s)+", "", b)
                n = norm_type(n).replace(f"{self.ns}::", "")
                res.append((n, "virtual" in b.split()))
        return res

    def virtual_bases(self, cls: str) -> set[str]:
        return {n for n, v in self.header_bases(cls) if v}

    def instantiate(self, typ: str, pyname: str) -> ClassInfo | None:
        """The class for %template(pyname) typ: an explicit specialization,
        or a class template with its parameters filled in. None if typ
        isn't one of those (a library's template, e.g. blitz::Array)."""
        if typ in self.specializations:
            t = self.specializations[typ]
            ci = ClassInfo(
                typ,
                t.module,
                list(t.bases),
                t.body,
                ctors=list(t.ctors),
                methods=list(t.methods),
                attrs=list(t.attrs),
                pickle=list(t.pickle),
                hand=list(t.hand),
                enums=list(t.enums),
                members=list(t.members),
            )
            ci.ctors = [Func(typ, "", f.params) for f in ci.ctors]
            return ci
        m = re.match(r"([\w:]+)<(.+)>$", typ)
        if not m or m.group(1) not in self.templates:
            return None
        t = self.templates[m.group(1)]
        mp = dict(zip(t.template, split_top(m.group(2))))
        pat = re.compile(r"\b(" + "|".join(map(re.escape, mp)) + r")\b")

        def sub(s: str) -> str:
            return norm_type(pat.sub(lambda x: mp[x.group(1)], s)) if s else s

        ci = ClassInfo(
            typ,
            t.module,
            [sub(b) for b in t.bases],
            t.body,
            ctors=[self.sub_func(f, sub) for f in t.ctors],
            methods=[self.sub_func(f, sub) for f in t.methods],
            attrs=[Attr(a.kind, a.pyname, a.cppname, sub(a.type)) for a in t.attrs],
            pickle=list(t.pickle),
            hand=[pat.sub(lambda x: mp[x.group(1)], h) for h in t.hand],
            enums=list(t.enums),
            members=[Member(x.name, sub(x.type), x.static, x.const) for x in t.members],
        )
        ci.ctors = [Func(typ, "", f.params) for f in ci.ctors]
        return ci

    @staticmethod
    def sub_func(f: Func, sub) -> Func:
        return Func(
            f.name,
            sub(f.ret),
            [Param(sub(p.type), p.name, p.default) for p in f.params],
            f.const,
            f.static,
            f.virtual,
            f.pure,
        )

    def finish(self) -> None:
        # Template instances become classes, named by the python name.
        for mod in self.modules.values():
            items = []
            for kind, it in mod.items:
                if kind == "instance":
                    typ, pyname = it
                    try:
                        ci = self.instantiate(typ, pyname)
                    except Exception as e:  # noqa: BLE001 (any failure is reported, the run goes on)
                        self.failures[mod.name].append(
                            f"%template({pyname}) {typ}: {failure_text(e)}"
                        )
                        continue
                    if ci is None:
                        mod.hand.append(
                            f"%template({pyname}) {typ}: not a class template of "
                            "these .i files; bind it, or use a caster"
                        )
                        continue
                    ci.module = mod.name
                    ci.pyname = pyname
                    self.classes[typ] = ci
                    items.append(("class", ci))
                else:
                    items.append((kind, it))
            mod.items = items
        nodefault = self.nodefault
        for name, ci in self.classes.items():
            ci.pyname = ci.pyname or name
            ci.cpp = f"{self.ns}::{name}" if "<" not in name else self.qualify(name)
            ci.director = name in self.directors
            ci.nodefaultctor = name in nodefault
        for ci in self.classes.values():
            for f in ci.methods:
                f.owner = ci.cpp
                f.module = ci.module
        for mod in self.modules.values():
            for f in mod.functions:
                f.module = mod.name
        for n in self.pending_director_serialization:
            n = norm_type(n).replace(f"{self.ns}::", "")
            if n in self.classes:
                self.classes[n].director_serialization = True
        # Which base becomes the nanobind base, and which classes are reached
        # only as secondary or virtual bases.
        self.secondary: set[str] = {"GenericObject"}
        # (A class declared in two files is in self.classes once, and in
        # both modules' items.)
        every = {id(ci): ci for ci in self.classes.values()}
        for mod in self.modules.values():
            every.update({id(it): it for k, it in mod.items if k == "class"})
        for ci in every.values():
            name = ci.name
            ci.pyname = ci.pyname or name
            if not ci.cpp:
                ci.cpp = f"{self.ns}::{name}" if "<" not in name else self.qualify(name)
            ci.nb_base = None
            hb = self.header_bases(name) if "<" not in name else []
            vb = {n for n, v in hb if v}
            # nanobind takes the base to be at offset 0 in the C++ object:
            # the header's first base (the .i may leave out one before it,
            # e.g. Printable<T>, which has a vtable pointer).
            hfirst = next((n for n, v in hb if not v), None)
            for i, b in enumerate(ci.bases):
                usable = (
                    b != "GenericObject"
                    and b in self.classes
                    and b not in vb
                    and (not hb or b == hfirst)
                )
                if i == 0 and usable:
                    ci.nb_base = b
                elif b != "GenericObject":
                    self.secondary.add(b)
            ci.extra_bases = [
                b for b in ci.bases if b != ci.nb_base and b in self.classes
            ]

    def qualify(self, t: str) -> str:
        """Add the namespace to the class names known to us in type t."""

        def repl(m):
            w = m.group(0)
            if w in self.classes or w in self.templates or w == "GenericObject":
                return f"{self.ns}::{w}"
            return w

        for name, typ in self.typedefs.items():
            t = re.sub(rf"(?<![:\w]){name}(?!\w)", typ, t)
        return re.sub(r"(?<![:\w])[A-Z]\w*", repl, t)

    # -- output ------------------------------------------------------------

    def all_methods(self, ci: ClassInfo, seen: set[str] | None = None):
        """Methods and attributes of ci and its bases (for bases not bound
        as the nanobind base, and for director overrides)."""
        res_m, res_a = list(ci.methods), list(ci.attrs)
        for b in ci.bases:
            if b in self.classes:
                m, a = self.all_methods(self.classes[b])
                res_m += m
                res_a += a
        return res_m, res_a

    def header_default_constructible(self, cls: str) -> bool:
        """True if the class in its header declares no constructor (so C++
        gives it the implicit default one) or declares a default one. False
        if the header isn't found."""
        name = cls.split("<")[0]
        body = self.class_body(name)
        if body is None:
            return False
        ctor = rf"(?<![\w~:]){re.escape(name)}\s*\("
        if not re.search(ctor, body):
            return True
        m = re.search(ctor + r"\s*\)", body)
        if not m:
            return False
        # Public? The last access specifier before it (a class starts
        # private).
        acc = re.findall(r"\b(public|protected|private)\s*:", body[: m.start()])
        return bool(acc) and acc[-1] == "public"

    def inherits_pure(self, ci: ClassInfo) -> bool:
        """True if a pure virtual of ci or its bases (the .i files' classes)
        isn't overridden by a non-pure declaration nearer ci."""
        pure: set[str] = set()
        done: set[str] = set()

        def walk(c: ClassInfo) -> None:
            for f in c.methods:
                if f.name in done:
                    continue
                done.add(f.name)
                if f.pure:
                    pure.add(f.name)
            for b in c.bases:
                if b in self.classes:
                    walk(self.classes[b])

        walk(ci)
        return bool(pure)

    def inherited_unbound(self, ci: ClassInfo):
        """Methods/attributes of the bases that python won't inherit."""
        res_m, res_a = [], []
        if ci.nb_base:
            bound_m, bound_a = self.all_methods(self.classes[ci.nb_base])
        else:
            bound_m, bound_a = [], []
        bound_names = {f.name for f in bound_m} | {a.pyname for a in bound_a}
        own = {f.name for f in ci.methods} | {a.pyname for a in ci.attrs}

        def sig(f: Func) -> tuple:
            return (f.name, tuple(self.qualify(p.type) for p in f.params))

        own_sigs = {sig(f) for f in ci.methods}
        # A method the class declares hides every overload of that name in
        # python (a nanobind class attribute), as it does in C++: bind the
        # base's other overloads here too (SWIG's python kept them).
        for f in bound_m:
            if f.name in own and sig(f) not in own_sigs and not f.static:
                res_m.append(f)
                own_sigs.add(sig(f))
        for b in ci.extra_bases:
            m, a = self.all_methods(self.classes[b])
            for f in m:
                if (
                    f.name not in bound_names
                    and sig(f) not in own_sigs
                    and not f.static
                    and not any(x.pyname == f.name for x in ci.attrs)
                ):
                    res_m.append(f)
                    own_sigs.add(sig(f))
                    own.add(self.pyname_of(ci.name, f))
            for at in a:
                if at.pyname not in bound_names and at.pyname not in own:
                    res_a.append(at)
                    own.add(at.pyname)
        return res_m, res_a

    def ptype(self, t: str) -> str:
        """Lambda parameter type for a .i parameter type."""
        q = self.qualify(t)
        m = re.match(r"^(const )?(\w[\w:<>, ]*?) &$", t)
        if (
            m
            and m.group(2) in self.secondary
            and m.group(2) in self.classes | {"GenericObject": None}
        ):
            return f"const std::shared_ptr<{self.qualify(m.group(2))}>&"
        return q

    def call_args(
        self, f: Func, pre: list[str], post: list[str]
    ) -> tuple[list[str], list[str], list[str]]:
        """(lambda params, call arguments, output names). Statements to run
        before the call are added to pre, and after it to post (the flush of
        an output stream, so an error in its last write is raised)."""
        lp, ca, outs = [], [], []
        for p in f.params:
            t = self.qualify(p.type)
            if p.name.startswith("OUTPUT"):
                # T& OUTPUT or T* OUTPUT: a T, passed by reference or by
                # its address (a null pointer would leave it unset).
                is_ptr = t.endswith("*")
                base = re.sub(r"\s*[&*]$", "", t)
                o = f"out{len(outs)}"
                pre.append(f"{base} {o}{{}};")
                ca.append(f"&{o}" if is_ptr else o)
                outs.append(o)
                continue
            if re.match(r"^std::ostream &$", t):
                lp.append(f"nb::object {p.name}")
                pre.append(f"cxx_python_rules_nb::py_ostream {p.name}_os({p.name});")
                post.append(f"{p.name}_os.flush();")
                ca.append(f"{p.name}_os")
                continue
            if re.match(r"^std::istream &$", t):
                lp.append(f"nb::object {p.name}")
                pre.append(f"cxx_python_rules_nb::py_istream {p.name}_is({p.name});")
                ca.append(f"{p.name}_is")
                continue
            pt = self.ptype(p.type)
            name = (
                p.name
                if not p.name.startswith(("SHARED_PTR_NO_OWN", "FORCE_COPY"))
                else f"arg{len(lp)}"
            )
            lp.append(f"{pt} {name}")
            if p.name == "FORCE_COPY":
                ca.append(f"{name}.copy()")
            elif pt.startswith("const std::shared_ptr<") and not t.startswith(
                "const std::shared_ptr"
            ):
                ca.append(f"*{name}")
            else:
                ca.append(name)
        return lp, ca, outs

    def is_simple(self, f: Func) -> bool:
        """True if f can be bound with a member/function pointer: no output,
        stream, FORCE_COPY or SHARED_PTR_NO_OWN arguments, and no argument
        that has to be taken as a shared_ptr (a reference to a secondary or
        virtual base)."""
        for p in f.params:
            t = self.qualify(p.type)
            if p.name.startswith(("OUTPUT", "SHARED_PTR_NO_OWN", "FORCE_COPY")):
                return False
            if re.match(r"^std::(o|i)stream &$", t):
                return False
            if self.ptype(p.type) != t:
                return False
        return True

    def fptr(self, scope: str, f: Func, overloaded: bool, member: bool = True) -> str:
        """&Scope::f, or nb::overload_cast<...>(&Scope::f[, nb::const_]) if
        f is overloaded."""
        ptr = f"&{scope}::{f.name}" if scope else f"&{f.name}"
        if not overloaded:
            return ptr
        types = ", ".join(self.qualify(p.type) for p in f.params)
        c = ", nb::const_" if member and f.const and not f.static else ""
        return f"nb::overload_cast<{types}>({ptr}{c})"

    def unqualify(self, text: str) -> str:
        """Drop "Ns::" outside string literals (the files have "using
        namespace Ns;"); docstring keys keep the full name."""
        parts = text.split('"')
        for i in range(0, len(parts), 2):
            parts[i] = re.sub(rf"\b{self.ns}::", "", parts[i])
        return '"'.join(parts)

    def is_bound_ref(self, t: str) -> bool:
        """Is t a reference to a class bound in this module set?"""
        m = re.match(r"^(const )?(.+?) &$", self.qualify(t))
        if not m:
            return False
        name = m.group(2).replace(f"{self.ns}::", "")
        return name in self.classes or self.qualify(m.group(2)) in self.instances

    @staticmethod
    def keyword_context(f: Func) -> str:
        """The context of a keyword table entry for f (keyword_names.py):
        Class.__init__ for a constructor, else the python name."""
        if f.owner and f.name == f.owner.split("::")[-1]:
            return f"{f.name}.__init__"
        return f.pyname or f.name

    def arg_names(self, f: Func) -> str:
        res = []
        for i, p in enumerate(f.params):
            if p.name.startswith("OUTPUT"):
                continue
            n = (
                keyword_name(p.name, self.keyword_table, self.keyword_context(f))
                if not p.name.startswith(("SHARED_PTR_NO_OWN", "FORCE_COPY"))
                else f"arg{i}"
            )
            a = f'"{n}"_a'
            default = p.default
            if default is not None:
                default = default.replace("boost::shared_ptr", "std::shared_ptr")
                # SWIG .i files sometimes give a python default
                default = {"False": "false", "True": "true"}.get(default, default)
                # A scalar parameter whose default is a name (an enum value
                # of a type python doesn't know, e.g. GDAL's GDT_Byte for an
                # int): nanobind converts the default to python at import,
                # so give it the parameter's type.
                if (
                    p.type in SCALARS
                    and re.fullmatch(r"[A-Za-z_][\w:]*", default)
                    and default not in ("true", "false")
                ):
                    default = f"static_cast<{p.type}>({default})"
            # SWIG accepted None (an empty pointer) for a shared_ptr argument;
            # nanobind only does with .none(). See allow_none. A parameter
            # whose default is a null pointer has to accept None too.
            null_default = default is not None and re.fullmatch(
                r"(std::shared_ptr<.*>\(\)|nullptr|NULL|0)", default
            )
            if ("shared_ptr" in p.type or "*" in p.type) and (
                self.allow_none or null_default
            ):
                a += ".none()"
            if default is not None:
                a += f" = {default}"
            res.append(a)
        return "".join(", " + a for a in res)

    def method_def(
        self,
        ci_cpp: str,
        f: Func,
        pyname: str | None = None,
        self_t: str | None = None,
        tramp: str | None = None,
        overloaded: bool = False,
        doc_expr: str | None = None,
    ) -> str:
        pyname = pyname or f.name
        doc = doc_expr or f'doc("{f.name}")'
        d = "def_static" if f.static else "def"
        dispatch = tramp and f.virtual and not f.pure and not f.static
        pol = ", nb::is_operator()" if pyname in BINARY else ""
        # An in-place operator returns the object itself, not a copy.
        if pyname in INPLACE:
            pol += ", nb::rv_policy::reference_internal"
        # A static function returning a non-const reference returns an
        # object C++ owns (a singleton, e.g. geocal's ThreadPool): python
        # must not copy it or take it over (it would delete it).
        rt = norm_type(f.ret)
        if f.static and rt.endswith("&") and not rt.startswith("const "):
            pol += ", nb::rv_policy::reference"
        if self.is_simple(f) and not dispatch:
            return (
                f'    c.{d}("{pyname}", {self.fptr(ci_cpp, f, overloaded)}'
                f"{self.arg_names(f)}{pol}, {doc});"
            )
        pre: list[str] = []
        post: list[str] = []
        lp, ca, outs = self.call_args(f, pre, post)
        after = " ".join(post)

        def ret(c: str) -> str:
            """Statements that call c, run post and return the result.
            decltype(auto) keeps a reference result a reference."""
            if not post:
                return f"return {c};"
            if f.ret == "void":
                return f"{c}; {after} return;"
            return f"decltype(auto) r = {c}; {after} return r;"

        self_t = self_t or ci_cpp
        if f.static:
            params = ", ".join(lp)
            call = f"{ci_cpp}::{f.name}({', '.join(ca)})"
        else:
            st = f"const {self_t}&" if f.const else f"{self_t}&"
            params = ", ".join([f"{st} self"] + lp)
            call = f"self.{f.name}({', '.join(ca)})"
            if tramp and f.virtual and not f.pure and not outs:
                # A python subclass calling the base (super().f()) must get
                # the C++ implementation, not the virtual function, which
                # would call the python override again.
                c = "const " if f.const else ""
                qcall = f"self.{ci_cpp}::{f.name}({', '.join(ca)})"
                first = ret(qcall) if not post else f"{{ {ret(qcall)} }}"
                return (
                    f'    c.def("{pyname}", []({params}) -> decltype(auto) {{ {" ".join(pre)} '
                    f"if(dynamic_cast<{c}{tramp}*>(&self)) {first} {ret(call)} }}"
                    f"{self.arg_names(f)}, {doc});"
                )
        if outs:
            if f.ret == "void":
                body = f"{call}; " + (f"{after} " if post else "")
                res = (
                    outs[0] if len(outs) == 1 else f"nb::make_tuple({', '.join(outs)})"
                )
                body += f"return {res};"
            else:
                body = (
                    f"auto r = {call}; "
                    + (f"{after} " if post else "")
                    + f"return nb::make_tuple(r, {', '.join(outs)});"
                )
            lam = f"[]({params}) {{ {' '.join(pre)} {body} }}"
        else:
            lam = f"[]({params}) -> decltype(auto) {{ {' '.join(pre)} {ret(call)} }}"
        return f'    c.{d}("{pyname}", {lam}{self.arg_names(f)}{pol}, {doc});'

    def attr_def(
        self, ci_cpp: str, a: Attr, self_t: str | None = None, tramp: str | None = None
    ) -> list[str]:
        self_t = self_t or ci_cpp
        t = self.qualify(a.type.replace("virtual ", "").strip())
        doc = f'doc("{a.cppname}")'
        get_self = f"{self_t}&" if "nonconst" in a.kind else f"const {self_t}&"
        if a.kind == "python_attribute_std_array":
            n, tt = a.cppname, re.match(r"std::array<(.+), (\w+)>$", t)
            return [
                (
                    f'    c.def_prop_rw("{a.pyname}", [](const {self_t}& self) {{ return self.{n}; }}, '
                    f"[]({self_t}& self, nb::handle v) {{ self.{n} = cxx_python_rules_nb::to_std_array<{tt.group(1)}, {tt.group(2)}>(v); }}, {doc});"
                )
            ]
        # The getter by member pointer (the overload with no arguments; a
        # setter may have the same name). The setter stays a lambda taking
        # const T&, which works whether the C++ takes T or const T&.
        cq = "" if "nonconst" in a.kind else ", nb::const_"
        # The setter's value type: the attribute type without const and &
        # (the macro may give "const T&").
        t = re.sub(r"\s*&$", "", re.sub(r"^const\s+", "", t.strip()))
        getter = f"nb::overload_cast<>(&{ci_cpp}::{a.cppname}{cq})"
        setter = f"[]({self_t}& self, const {t}& v) {{ self.{a.cppname}(v); }}"
        if a.kind == "python_attribute_with_set_virtual" and tramp:
            getter = (
                f"[]({get_self} self) -> decltype(auto) {{ if(dynamic_cast<const {tramp}*>(&self)) "
                f"return self.{ci_cpp}::{a.cppname}(); return self.{a.cppname}(); }}"
            )
            setter = (
                f"[]({self_t}& self, const {t}& v) {{ if(dynamic_cast<{tramp}*>(&self)) "
                f"self.{ci_cpp}::{a.cppname}(v); else self.{a.cppname}(v); }}"
            )
        if a.kind == "python_attribute_with_set_virtual":
            return [
                f'    c.def("_v_{a.pyname}", {getter});',
                f'    c.def("_v_{a.pyname}", {setter}, "v"_a);',
                (
                    f'    c.def_prop_rw("{a.pyname}", [](nb::handle self) {{ return self.attr("_v_{a.pyname}")(); }}, '
                    f'[](nb::handle self, nb::handle v) {{ self.attr("_v_{a.pyname}")(v); }}, {doc});'
                ),
            ]
        if "with_set" in a.kind:
            return [f'    c.def_prop_rw("{a.pyname}", {getter}, {setter}, {doc});']
        if "derived" in a.kind or a.kind == "python_attribute_abstract":
            # As SWIG had them: the method _v_NAME (which a python subclass
            # overrides) and a property calling it. A class that implements
            # it (_derived) calls its C++ function for a python subclass's
            # super()._v_NAME(), and a subclass that doesn't override gets
            # the C++ function (the trampoline's override isn't pure).
            if "derived" in a.kind and tramp:
                c = "const " if "nonconst" not in a.kind else ""
                getter = (
                    f"[]({get_self} self) -> decltype(auto) {{ if(dynamic_cast<{c}{tramp}*>(&self)) "
                    f"return self.{ci_cpp}::{a.cppname}(); return self.{a.cppname}(); }}"
                )
            return [
                f'    c.def("_v_{a.pyname}", {getter});',
                (
                    f'    c.def_prop_ro("{a.pyname}", [](nb::handle self) '
                    f'{{ return self.attr("_v_{a.pyname}")(); }}, {doc});'
                ),
            ]
        return [f'    c.def_prop_ro("{a.pyname}", {getter}, {doc});']

    def trampoline(self, ci: ClassInfo) -> list[str]:
        name = "Py" + re.sub(r"\W", "", ci.pyname)
        ms, attrs = self.all_methods(ci)
        out = [
            f"class {name} : public {ci.cpp} {{",
            "public:",
            f"  NB_TRAMPOLINE({ci.cpp});",
        ]
        if ci.director_serialization:
            out.append(f"  {name}() : {ci.cpp}() {{}}")
        seen = set()
        # The python names the trampoline overrides, for class_def to bind
        # any that nothing else binds.
        self.overrides: list[tuple[str, Func]] = []
        virt = [f for f in ms if f.virtual and not f.static]
        # The nearest declaration of each attribute (ci's first, then its
        # bases'): a _derived one below an _abstract one is not pure.
        nearest: dict[str, Attr] = {}
        for a in attrs:
            nearest.setdefault(a.pyname, a)
        for a in nearest.values():
            if a.kind in ("python_attribute_with_set_virtual",):
                t = self.qualify(a.type)
                virt.append(
                    Func(
                        a.cppname,
                        t,
                        [],
                        const=True,
                        virtual=True,
                        pyname=f"_v_{a.pyname}",
                    )
                )
                pt = t if t in SCALARS else f"const {t} &"
                # The setter's parameter type as the C++ header has it.
                hm = re.search(
                    rf"virtual\s+void\s+{a.cppname}\s*\(\s*([^)]*?)\s*\w+\s*\)",
                    self.header_for(ci.name.split("<")[0]),
                )
                if hm:
                    pt = self.qualify(norm_type(hm.group(1)))
                virt.append(
                    Func(
                        a.cppname,
                        "void",
                        [Param(pt, "V")],
                        virtual=True,
                        pyname=f"_v_{a.pyname}",
                    )
                )
            elif (
                "virtual" in a.type
                or a.kind == "python_attribute_abstract"
                or "derived" in a.kind
            ):
                t = self.qualify(a.type.replace("virtual ", "").strip())
                virt.append(
                    Func(
                        a.cppname,
                        t,
                        [],
                        const="nonconst" not in a.kind,
                        virtual=True,
                        pyname=f"_v_{a.pyname}",
                        pure=a.kind == "python_attribute_abstract",
                    )
                )
        for f in virt:
            # Printable::print_to_string isn't virtual (print is).
            if f.name == "print_to_string":
                continue
            key = (f.name, tuple(self.qualify(p.type) for p in f.params), f.const)
            if key in seen:
                continue
            seen.add(key)
            ps = ", ".join(f"{self.qualify(p.type)} {p.name}" for p in f.params)
            an = ", ".join(p.name for p in f.params)
            macro = "NB_OVERRIDE_PURE_NAME" if f.pure else "NB_OVERRIDE_NAME"
            pyn = f.pyname or f.name
            self.overrides.append((pyn, f))
            refs = [p for p in f.params if self.is_bound_ref(p.type)]
            # A non-const reference to an unbound type: the python
            # override's change is converted back (_INOUT). Not for a
            # stream, which has no conversion either way.
            inout = []
            for p in f.params:
                pt = norm_type(p.type)
                if (
                    pt.endswith("&")
                    and not pt.startswith("const ")
                    and not self.is_bound_ref(p.type)
                ):
                    if re.search(r"\bstd::[io]?stream\b", pt):
                        self.unmarked[ci.module][
                            f"director virtual with a {pt} argument (no "
                            "conversion; python overrides desc() instead)"
                        ] += 1
                    else:
                        inout.append(p)
            # NB_OVERRIDE_NAME would pass a copy of such an object to python.
            if inout:
                macro = (
                    "CXX_PYTHON_RULES_NB_OVERRIDE_PURE_INOUT"
                    if f.pure
                    else "CXX_PYTHON_RULES_NB_OVERRIDE_INOUT"
                )
            elif refs and len(f.params) == 1 and not f.pure:
                macro = "CXX_PYTHON_RULES_NB_OVERRIDE_REF"
            elif refs:
                macro = (
                    "CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS"
                    if f.pure
                    else "CXX_PYTHON_RULES_NB_OVERRIDE_REFS"
                )
            out.append(
                f"  {self.qualify(f.ret)} {f.name}({ps}){' const' if f.const else ''} override"
                f' {{ {macro}("{pyn}", {f.name}{", " + an if an else ""}); }}'
            )
        out.append("};")
        return out

    def pyname_of(self, owner: str | None, f: Func) -> str:
        """The python name of f (in class owner): from a %rename, an
        operator's python method, or its own name."""
        base = owner.split("<")[0] if owner else None
        types = [norm_type(p.type) for p in f.params]
        # A %rename of a class's member applies to derived classes too (as
        # in SWIG).
        scope: set[str] = set()
        todo = [base] if base else []
        while todo:
            c = todo.pop()
            if c in scope:
                continue
            scope.add(c)
            if c in self.classes:
                todo += [b.split("<")[0] for b in self.classes[c].bases]
        for o, n, sig, py, rmod in self.renames:
            if n != f.name or (o is not None and o not in scope):
                continue
            if rmod is not None and f.module is not None and rmod != f.module:
                continue
            if sig is not None and [norm_type(t) for t in sig] != types:
                continue
            return py
        if f.name == "operator-" and not f.params:
            return "__neg__"
        return OPERATORS.get(f.name, f.pyname or f.name)

    def enum_def(self, var: str, owner: str, e: Enum) -> list[str]:
        """An enum of owner (a class, or the namespace) bound into var. A
        named one is a nanobind enum whose values are also in var (SWIG's
        names), an anonymous one int constants."""
        if e.name:
            vals = "".join(f'\n        .value("{v}", {owner}::{v})' for v in e.values)
            return [
                (
                    f'    nb::enum_<{owner}::{e.name}>({var}, "{e.name}", nb::is_arithmetic())'
                    f"{vals}\n        .export_values();"
                )
            ]
        return [
            f'    {var}.attr("{v}") = static_cast<int>({owner}::{v});' for v in e.values
        ]

    def class_def(self, ci: ClassInfo) -> list[str]:
        out = []
        tramp = None
        if ci.director:
            out += self.trampoline(ci)
            tramp = "Py" + re.sub(r"\W", "", ci.pyname)
        targs = [ci.cpp]
        if ci.nb_base:
            targs.append(self.classes[ci.nb_base].cpp)
        if tramp:
            targs.append(tramp)
        body = [
            "  {",
            f'    const auto doc = cxx_python_rules_nb::docs("{ci.cpp}");',
            # Python code may set attributes of its own on the object, as it
            # could with SWIG: a class without a nanobind base takes them
            # (derived classes inherit it).
            f'    nb::class_<{", ".join(targs)}> c(m, "{ci.pyname}", doc()'
            + (
                ""
                if ci.nb_base
                else ", nb::dynamic_attr(), nb::is_weak_referenceable()"
            )
            + ");",
        ]
        unused = [b for b in ci.bases if b not in (ci.nb_base, "GenericObject")]
        if unused:
            body.insert(
                1,
                f"    // Not nanobind bases (nanobind allows one, at offset 0, "
                f"never a virtual one): {', '.join(unused)}; their methods are "
                "bound here.",
            )
        for e in ci.enums:
            body += self.enum_def("c", ci.cpp, e)
        abstract = ci.nodefaultctor or (
            any(f.pure for f in ci.methods) and not ci.director
        )
        if ci.name in self.notabstract:
            abstract = False
        # SWIG gave a class that declares no constructor, isn't abstract
        # (also through a pure virtual of a base it doesn't override) and
        # isn't %nodefaultctor the implicit default constructor. Only where
        # the C++ class has one (the .i may leave out constructors the
        # header has, and the header may make the class abstract).
        if (
            not ci.ctors
            and not abstract
            and ci.name not in self.nodefault
            and not self.inherits_pure(ci)
            and self.header_default_constructible(ci.name)
        ):
            ci.ctors = [Func(ci.name, "", [])]
        # nanobind wants the zero-argument constructor before the others
        # (else the import fails: "must define its zero-argument __new__
        # before any other overloads").
        # One whose arguments all have defaults counts as zero-argument.
        ctors = sorted(ci.ctors, key=lambda f: any(p.default is None for p in f.params))
        if ci.name in self.copyctor:
            ctors.append(Func(ci.name, "", [Param(f"const {ci.name} &", "V")]))
        if not abstract:
            for f in ctors:
                types = ", ".join(self.qualify(p.type) for p in f.params)
                if ci.director:
                    # nb::init passes the arguments on as they are, so a
                    # FORCE_COPY argument isn't copied here: say so in the
                    # output, for a hand edit.
                    if any(p.name == "FORCE_COPY" for p in f.params):
                        body.append(
                            "    // FORCE_COPY argument not copied (director class): "
                            "copy it by hand"
                        )
                    body.append(f"    c.def(nb::init<{types}>(){self.arg_names(f)});")
                else:
                    nm = [
                        p.name
                        if not p.name.startswith(("SHARED_PTR_NO_OWN", "FORCE_COPY"))
                        else f"arg{i}"
                        for i, p in enumerate(f.params)
                    ]
                    # A reference to a secondary or virtual base comes in as
                    # a shared_ptr (the type registry converts a derived
                    # object to it), as for methods (ptype).
                    pts = [self.ptype(p.type) for p in f.params]
                    lp = ", ".join(f"{t} {n}" for t, n in zip(pts, nm))
                    # FORCE_COPY: the argument (a blitz array) is a view of
                    # the caller's numpy array, so copy it, as for methods
                    # (call_args). This was missing, so constructors kept the
                    # caller's array (geocal NB3).
                    an = ", ".join(
                        f"{n}.copy()"
                        if p.name == "FORCE_COPY"
                        else f"*{n}"
                        if t.startswith("const std::shared_ptr<")
                        and not self.qualify(p.type).startswith("const std::shared_ptr")
                        else n
                        for t, n, p in zip(pts, nm, f.params)
                    )
                    body.append(
                        f"    c.def(nb::new_([]({lp}) {{ return std::make_shared<{ci.cpp}>({an}); }}){self.arg_names(f)});"
                    )
        extra_m, extra_a = self.inherited_unbound(ci)
        has_print = False
        names = [f.name for f in ci.methods + extra_m]
        for f in ci.methods + extra_m:
            if f.name == "print_to_string":
                has_print = True
                continue
            py = self.pyname_of(ci.name, f)
            if py.startswith("operator"):
                ci.hand.append(
                    f"{f.ret} {f.name}(...): no python method for this operator; "
                    "add a %rename, or bind it by hand"
                )
                continue
            # A base's overload of a name the class declares too is hidden
            # in C++: take it from the class that declares it.
            scope = ci.cpp
            if (
                f not in ci.methods
                and f.owner
                and any(x.name == f.name for x in ci.methods)
            ):
                scope = f.owner
            body.append(
                self.method_def(
                    scope,
                    f,
                    pyname=py,
                    tramp=tramp if f in ci.methods else None,
                    overloaded=names.count(f.name) > 1
                    or self.header_overloaded(ci.name, f.name),
                )
            )
        for a in ci.attrs + extra_a:
            body += self.attr_def(ci.cpp, a, tramp=tramp if a in ci.attrs else None)

        for x in ci.members:
            kind = ("def_ro" if x.const else "def_rw") + ("_static" if x.static else "")
            body.append(f'    c.{kind}("{x.name}", &{ci.cpp}::{x.name});')
        if tramp:
            # nanobind looks an overridden name up in the python class; if
            # nothing binds it the lookup fails (instead of calling the C++
            # function). The _v_ names of %python_attribute(name, virtual T)
            # are only in the trampoline.
            bound = set(re.findall(r'c\.def\w*\(\s*"(\w+)"', "\n".join(body)))
            extra = [(n, f) for n, f in self.overrides if n not in bound]
            if extra:
                body.append(
                    "    // The names the trampoline overrides that nothing else "
                    "binds (a python subclass may define them)."
                )
            for n, f in extra:
                if n in bound:
                    continue
                bound.add(n)
                body.append(self.method_def(ci.cpp, f, pyname=n, tramp=tramp))
        # A name bound twice: the later binding replaces the earlier in
        # python (nanobind sets an attribute), without an error. SWIG files
        # have this (a %python_attribute and a method of the same name,
        # geocal Phase 10 finding 21), and SWIG kept only one of them too.
        for n, kinds in names_bound_twice(body):
            ci.hand.append(
                f'"{n}" is bound as {kinds}: the later binding replaces the '
                "earlier in python, so only one can be used. Rename one "
                "(%rename) or drop it"
            )
        if has_print or any(
            f.name == "print_to_string" for f in self.all_methods(ci)[0]
        ):
            body.append("    cxx_python_rules_nb::printable(c);")
        for p in ci.pickle:
            body.append("    " + p)
        if ci.pyname in self.extend_pickle_vector:
            body.append("    cxx_python_rules_nb::pickle_vector(c);")
        for h in ci.hand:
            h = self.restore(h)
            body.append("    // HAND CONVERT: " + h.replace("\n", "\n    //   "))
        body.append(f"    cxx_python_rules_nb::register_type<{ci.cpp}>();")
        if tramp:
            body.append(
                f"    cxx_python_rules_nb::register_alias<{tramp}, {ci.cpp}>();"
            )
        body.append("  }")
        return out, body

    def write(self, out_dir: Path | None, dry_run: bool = False) -> None:
        """Write the binding files to out_dir (with dry_run, only make their
        text, self.texts). A module whose text can't be made is reported in
        self.failures and left out."""
        if not dry_run:
            out_dir.mkdir(parents=True, exist_ok=True)
        opaque = [
            "// The std::vector types bound with nb::bind_vector, declared opaque (a",
            "// python object that refers to the C++ vector, rather than a converted",
            "// list). Every binding file includes this, so all agree.",
            "#pragma once",
            '#include "cxx_python_rules_nb.h"',
        ]
        for typ, _, mod in self.vectors:
            for inc in mod.includes:
                opaque.append(f'#include "{inc}"')
        opaque = list(dict.fromkeys(opaque))
        for typ, _, _ in self.vectors:
            opaque.append(f"NB_MAKE_OPAQUE({self.qualify(typ)})")
        if not dry_run:
            (out_dir / f"{self.prefix}_opaque.h").write_text("\n".join(opaque) + "\n")
        for name, mod in list(self.modules.items()):
            try:
                self.texts[name] = self.module_text(mod)
            except Exception as e:  # noqa: BLE001 (any failure is reported, the run goes on)
                self.failures[name].append(f"writing: {failure_text(e)}")
        if not dry_run:
            for name, text in self.texts.items():
                (out_dir / f"{name}_nb.cc").write_text(text)
        order: list[str] = []
        visiting: set[str] = set()
        # The module that binds each class.
        where = {
            it.name: n
            for n, mod in self.modules.items()
            for k, it in mod.items
            if k == "class"
        }

        def visit(n: str) -> None:
            # The modules binding the nanobind bases of n's classes first (a
            # base must be bound before its derived class), then n's other
            # imports. (An import cycle is broken where it is found; with the
            # bases first, it isn't broken between a base and its derived
            # class.)
            if n in order or n in visiting or n not in self.texts:
                return
            visiting.add(n)
            bases = [
                where[it.nb_base]
                for k, it in self.modules[n].items
                if k == "class" and it.nb_base in where
            ]
            for d in bases + self.modules[n].imports:
                visit(d)
            visiting.discard(n)
            order.append(n)

        for n in self.texts:
            visit(n)
        # A cycle can still put a module before the one binding a base of
        # its classes (the cycle is entered at the base's module): move such
        # a module to just after the base's, until none is left.
        for _ in range(len(order) ** 2 + 1):
            pos = {n: i for i, n in enumerate(order)}
            bad = next(
                (
                    (n, where[it.nb_base])
                    for n in order
                    for k, it in self.modules[n].items
                    if k == "class"
                    and it.nb_base in where
                    and where[it.nb_base] in pos
                    and pos[where[it.nb_base]] > pos[n]
                ),
                None,
            )
            if bad is None:
                break
            order.remove(bad[0])
            order.insert(order.index(bad[1]) + 1, bad[0])
        lines = [
            "// Calls the init function of each binding file. A class has to be",
            "// bound before a class that has it as its nanobind base, so they are",
            f"// called in %import order. Call {self.prefix}_init_all(m) from NB_MODULE.",
            f'#include "{self.prefix}_opaque.h"',
            "",
            "namespace nb = nanobind;",
            "",
        ]
        lines += [f"void init_{n}(nb::module_& m);" for n in order]
        lines += ["", f"void {self.prefix}_init_all(nb::module_& m)", "{"]
        lines += [f"  init_{n}(m);" for n in order]
        lines.append("}")
        if not dry_run:
            (out_dir / f"{self.prefix}_init.cc").write_text("\n".join(lines) + "\n")

    def module_text(self, mod: Module) -> str:
        pre, body = [], []
        for kind, it in mod.items:
            if kind == "class":
                o, b = self.class_def(it)
                pre += o
                body += b
            elif kind == "vector":
                typ, pyname = it
                if pyname in self.extend_pickle_vector:
                    body.append(
                        f'  {{\n    auto c = nb::bind_vector<{self.qualify(typ)}>(m, "{pyname}");'
                        "\n    cxx_python_rules_nb::pickle_vector(c);\n  }"
                    )
                else:
                    body.append(
                        f'  nb::bind_vector<{self.qualify(typ)}>(m, "{pyname}");'
                    )
            elif kind == "enum":
                body += self.enum_def("m", self.ns, it)
            elif kind == "func":
                f = it
                fnames = [g.name for k, g in mod.items if k == "func"]
                body.append(
                    self.method_def(
                        self.ns,
                        Func(f.name, f.ret, f.params, static=True),
                        pyname=self.pyname_of(None, f),
                        overloaded=fnames.count(f.name) > 1
                        or self.header_overloaded(None, f.name),
                        doc_expr=f'cxx_python_rules_nb::doc("{self.ns}::{f.name}")',
                    ).replace("c.def_static", "m.def")
                )
        ds = []
        for kind, it in mod.items:
            if kind == "class" and it.director_serialization:
                t = "Py" + re.sub(r"\W", "", it.pyname)
                ds.append(
                    f"CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION({t}, {it.cpp}, {it.name})"
                )
        hand = "".join(
            "// HAND CONVERT: " + self.restore(h).replace("\n", "\n//   ") + "\n"
            for h in mod.hand
        )
        hand += "".join(
            f"// Not converted, not needed: {n} ({k}x)\n"
            for n, k in collections.Counter(mod.notes).items()
        )
        incs = "".join(f'#include "{i}"\n' for i in mod.includes)
        what = ", ".join(mod.includes) or mod.path.name
        anon = ("namespace {\n" + "\n".join(pre) + "\n}\n\n") if pre else ""
        text = self.unqualify(
            f"// Python bindings for {what} (converted from {mod.path.name} by\n"
            f"// cxx_python_rules/nanobind/i_to_nanobind.py).\n"
            f'#include "{self.prefix}_opaque.h"\n{incs}\n'
            f"namespace nb = nanobind;\n"
            f"using namespace nb::literals;\n"
            f"using namespace {self.ns};\n\n"
            + anon
            + "\n".join(ds)
            + ("\n\n" if ds else "")
            + hand
            + f"void init_{mod.name}(nb::module_& m)\n{{\n"
            + "\n".join(body)
            + "\n}\n"
        )
        return text


def summary(c: Converter, files: list[Path]) -> str:
    """Per file: converted or failed, the HAND CONVERT items by kind, and
    the constructs written without a mark that are known to be wrong."""
    out = []
    tot_hand: collections.Counter = collections.Counter()
    tot_unmarked: collections.Counter = collections.Counter()
    nconv = nfail = 0
    for f in files:
        name = f.stem
        text = c.texts.get(name)
        fails = c.failures.get(name, [])
        hand = collections.Counter(
            hand_kind(m) for m in re.findall(r"// HAND CONVERT: (.*)", text or "")
        )
        unm = c.unmarked.get(name, collections.Counter())
        if text is not None:
            nconv += 1
        if fails:
            nfail += 1
        tot_hand += hand
        tot_unmarked += unm
        status = "converted" if text is not None else "FAILED"
        if text is not None and fails:
            status = "converted, with failures"
        nclass = len(re.findall(r"nb::class_<", text or ""))
        out.append(f"{f}: {status}, {nclass} classes")
        out += [f"  HAND CONVERT {k}: {n}" for k, n in sorted(hand.items())]
        out += [f"  not marked: {k}: {n}" for k, n in sorted(unm.items())]
        out += [f"  failure: {x}" for x in fails]
    out.append("")
    out.append(
        f"Total: {len(files)} files, {nconv} converted, {nfail} with failures, "
        f"{sum(tot_hand.values())} HAND CONVERT, "
        f"{sum(tot_unmarked.values())} known problems not marked"
    )
    out += [f"  HAND CONVERT {k}: {n}" for k, n in tot_hand.most_common()]
    out += [f"  not marked: {k}: {n}" for k, n in tot_unmarked.most_common()]
    return "\n".join(out) + "\n"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+", type=Path)
    ap.add_argument("--namespace", required=True)
    ap.add_argument("--header-dir", action="append", type=Path, default=[])
    ap.add_argument("--out-dir", type=Path)
    ap.add_argument(
        "--director-serialization-macro", default="skeleton_director_serialization"
    )
    ap.add_argument(
        "--prefix",
        default="nb",
        help="name of the <prefix>_opaque.h and <prefix>_init.cc files",
    )
    ap.add_argument(
        "--allow-none",
        action="store_true",
        help="add .none() to every shared_ptr argument (what SWIG accepted); "
        "by default add it by hand where C++ accepts a null pointer",
    )
    ap.add_argument(
        "--keyword-table",
        type=Path,
        help="the project's table of keyword name exceptions (keyword_names.py)",
    )
    ap.add_argument(
        "--dry-run", action="store_true", help="write no files (use with --summary)"
    )
    ap.add_argument(
        "--summary",
        metavar="FILE",
        help="write a summary per file (converted or failed, HAND CONVERT "
        "items by kind, known problems written without a mark) to FILE "
        "(- for standard output)",
    )
    args = ap.parse_args(argv)
    if args.out_dir is None and not args.dry_run:
        ap.error("--out-dir is required unless --dry-run")
    c = Converter(
        args.namespace,
        args.header_dir,
        args.director_serialization_macro,
        args.prefix,
        args.allow_none,
        read_table(args.keyword_table),
    )
    # A file that can't be read is reported and left out; the run goes on.
    for f in args.files:
        try:
            c.collect_defines(f)
        except Exception as e:  # noqa: BLE001 (any failure is reported, the run goes on)
            c.failures[f.stem].append(f"reading its %define macros: {failure_text(e)}")
    for f in args.files:
        try:
            c.read(f)
        except Exception as e:  # noqa: BLE001 (any failure is reported, the run goes on)
            c.modules.pop(f.stem, None)
            c.failures[f.stem].append(f"reading: {failure_text(e)}")
    # %extend std::vector<T> { %pickle_vector(); }
    for f in args.files:
        for m in re.finditer(
            r"%extend\s+(std::vector<[^{]+>)\s*\{([^}]*)\}", f.read_text()
        ):
            if "pickle_vector" in m.group(2):
                typ = norm_type(m.group(1)).replace(f"{args.namespace}::", "")
                for t, pyname, _ in c.vectors:
                    if t == typ:
                        c.extend_pickle_vector.add(pyname)
    c.finish()
    c.write(args.out_dir, args.dry_run)
    if args.summary:
        text = summary(c, args.files)
        if args.summary == "-":
            sys.stdout.write(text)
        else:
            Path(args.summary).write_text(text)
    for name, fails in c.failures.items():
        for x in fails:
            print(f"i_to_nanobind.py: {name}.i: {x}", file=sys.stderr)
    return 1 if c.failures else 0


if __name__ == "__main__":
    sys.exit(main())
