#!/usr/bin/env python
"""Make the docstring table for the nanobind bindings from doxygen XML.

    doxy2nanobind.py <doxygen xml directory> <output .cc>

Writes cxx_python_rules_nb::docstring_table() (declared in cxx_python_rules_nb.h), a map
from the qualified C++ name ("Ns::Class" or "Ns::Class::member") to its
documentation as plain text; overloads of a member are put together, each
under its signature. The binding code looks names up with
cxx_python_rules_nb::doc(name).

Symbols in anonymous namespaces are left out. If the directory doesn't exist (no doxygen),
the table is empty.
"""

import re
import sys
import textwrap
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from keyword_names import keyword_name, read_table

# The project's keyword table (main sets it from the third argument).
KEYWORD_TABLE: dict[str, str] = {}


def text_of(node) -> str:
    """Plain text of a doxygen description node, with paragraphs and lists."""
    if node is None:
        return ""
    out: list[str] = []

    def walk(n, prefix=""):
        tag = n.tag
        if tag == "para":
            buf = [n.text or ""]
            for c in n:
                if c.tag in ("itemizedlist", "orderedlist"):
                    out.append("".join(buf).strip())
                    buf = []
                    for i, li in enumerate(c.findall("listitem")):
                        mark = "* " if c.tag == "itemizedlist" else f"{i + 1}. "
                        t = " ".join(text_of(p) for p in li)
                        out.append(mark + t.strip())
                elif c.tag == "parameterlist":
                    out.append("".join(buf).strip())
                    buf = []
                    for item in c.findall("parameteritem"):
                        # The python keyword names (keyword_names.py), so
                        # help() matches the signature; the descriptions
                        # keep the C++ names.
                        names = ", ".join(
                            keyword_name("".join(x.itertext()), KEYWORD_TABLE)
                            for x in item.iter("parametername")
                        )
                        desc = text_of(item.find("parameterdescription"))
                        out.append(f"{names}: {desc}")
                elif c.tag == "simplesect":
                    out.append("".join(buf).strip())
                    buf = []
                    kind = c.get("kind", "")
                    t = " ".join(text_of(p) for p in c)
                    out.append(
                        f"{kind.capitalize()}: {t}"
                        if kind not in ("see",)
                        else f"See: {t}"
                    )
                elif c.tag in ("programlisting", "verbatim"):
                    out.append("".join(buf).strip())
                    buf = []
                    out.append(
                        "\n".join(
                            "    " + "".join(l.itertext()) for l in c.iter("codeline")
                        )
                        or "".join(c.itertext())
                    )
                else:
                    buf.append("".join(c.itertext()))
                buf.append(c.tail or "")
            t = re.sub(r"[ \t\n]+", " ", "".join(buf)).strip()
            if t:
                out.append(t)
        else:
            for c in n:
                walk(c)

    walk(node)
    paras = [p for p in out if p.strip()]
    return "\n\n".join(paras)


def describe(node) -> str:
    parts = [
        text_of(node.find("briefdescription")),
        text_of(node.find("detaileddescription")),
    ]
    return "\n\n".join(p for p in parts if p)


def python_argsstring(md, context: str) -> str:
    """The member's argsstring with the parameter names as python keyword
    names (keyword_names.py)."""
    args = md.findtext("argsstring") or ""
    for p in md.findall("param"):
        dn = p.findtext("declname")
        if dn:
            args = re.sub(
                rf"\b{re.escape(dn)}\b", keyword_name(dn, KEYWORD_TABLE, context), args
            )
    return args


def main() -> int:
    xmldir, outfile = Path(sys.argv[1]), Path(sys.argv[2])
    # Optional: the project's table of keyword name exceptions
    if len(sys.argv) > 3 and sys.argv[3]:
        KEYWORD_TABLE.update(read_table(sys.argv[3]))
    table: dict[str, list[str]] = {}
    # Names doxygen knows that have no documentation: not in the table,
    # but known to exist (doc() reports a name in neither as missing).
    known: set[str] = set()
    # A free function in a \ingroup group is written in the group's
    # compound, not its namespace's (taken once if in more than one group).
    seen: set[str] = set()
    if xmldir.is_dir():
        for f in sorted(xmldir.glob("*.xml")):
            if f.name == "index.xml":
                continue
            root = ET.parse(f).getroot()
            for cd in root.iter("compounddef"):
                kind = cd.get("kind")
                if kind not in ("class", "struct", "namespace", "group"):
                    continue
                cname = cd.findtext("compoundname") or ""
                if "anonymous_namespace" in cname or "@" in cname:
                    continue
                if kind in ("class", "struct"):
                    d = describe(cd)
                    if d:
                        table.setdefault(cname, []).append(d)
                    else:
                        known.add(cname)
                for md in cd.iter("memberdef"):
                    if md.get("kind") not in (
                        "function",
                        "variable",
                        "typedef",
                        "enum",
                    ):
                        continue
                    name = md.findtext("name") or ""
                    if kind == "group":
                        # The C++ name (Ns::f), not the group's.
                        qname = md.findtext("qualifiedname") or name
                        if qname in seen:
                            continue
                        seen.add(qname)
                    else:
                        qname = f"{cname}::{name}"
                    d = describe(md)
                    if not d:
                        known.add(qname)
                        continue
                    if md.get("kind") in ("typedef", "enum"):
                        table.setdefault(qname, []).append(d)
                        continue
                    short = cname.split("::")[-1]
                    context = f"{name}.__init__" if name == short else name
                    sig = name + python_argsstring(md, context)
                    table.setdefault(qname, []).append(f"{sig}\n{d}")
    # The table is plain constant data (an array of pointer pairs) that is
    # put into the map at run time. A std::map initializer list this long
    # takes the optimizer minutes to compile (geocal's 7000 entries: over
    # 3 minutes at -O2); constant data compiles quickly at any level.
    lines = [
        "// Generated by cxx_python_rules/nanobind/doxy2nanobind.py, do not edit.",
        "#include <functional>",
        "#include <map>",
        "#include <set>",
        "#include <string>",
        "namespace cxx_python_rules_nb {",
        "namespace {",
        "struct DocEntry {",
        "  const char* name;",
        "  const char* doc;",
        "};",
        "// Ends with a null entry (so it is never empty).",
        "constexpr DocEntry doc_entries[] = {",
    ]
    for k in sorted(table):
        v = table[k]
        if len(v) == 1 and "::" in k and k.count("::") > 1:
            # One function: drop the signature line nanobind shows anyway.
            body = v[0].split("\n", 1)[1] if "\n" in v[0] else v[0]
        else:
            body = "\n\n".join(v)
        body = textwrap.dedent(body).replace(')doc"', ') doc"')
        lines.append(f'    {{"{k}", R"doc({body})doc"}},')
    lines += [
        "    {nullptr, nullptr}};",
        "// Ends with a null entry.",
        "constexpr const char* undocumented[] = {",
    ]
    lines += [f'    "{k}",' for k in sorted(known - set(table))]
    lines += [
        "    nullptr};",
        "}",
        "std::map<std::string, const char*, std::less<>>& docstring_table()",
        "{",
        "  static std::map<std::string, const char*, std::less<>> t = [] {",
        "    std::map<std::string, const char*, std::less<>> m;",
        "    for(const DocEntry* e = doc_entries; e->name; ++e)",
        "      m.emplace(e->name, e->doc);",
        "    return m;",
        "  }();",
        "  return t;",
        "}",
        "std::set<std::string, std::less<>>& docstring_undocumented()",
        "{",
        "  static std::set<std::string, std::less<>> t = [] {",
        "    std::set<std::string, std::less<>> s;",
        "    for(const char* const* e = undocumented; *e; ++e)",
        "      s.emplace(*e);",
        "    return s;",
        "  }();",
        "  return t;",
        "}",
        "}",
    ]
    outfile.write_text("\n".join(lines) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
