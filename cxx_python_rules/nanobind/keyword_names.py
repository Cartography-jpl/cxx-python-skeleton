"""The python keyword name of a C++ parameter: the one rule.

Used by the converter (i_to_nanobind.py, the "name"_a it writes), the
docstring generator (doxy2nanobind.py, the parameter names in a docstring),
the check of hand-written bindings (check_keyword_names.py) and the rename
script (rename_keywords.py), so all four agree.

The rule:
1. The C++ parameter name in lower snake case: Fname -> fname,
   NAIF_CODE -> naif_code, inner capitals split: LsmMatcher -> lsm_matcher,
   Ic_actual -> ic_actual. A name already in lower snake case is unchanged.
2. Then a project's table of exceptions (a file of "old = new" lines, see
   read_table), for a binding whose keyword isn't its C++ parameter name
   lowercased (a better name, or a fix of a wrong one). An entry is either
   "Old" (everywhere) or "context:Old", where context is the bound name:
   the method or function name ("metadata:D"), or "Class.__init__" for a
   constructor of the python class Class.
3. A trailing "_" for a python keyword (def_, from_, in_, lambda_). Soft
   keywords (match, type, case, _) stay as they are: they are valid
   parameter names.
"""

from __future__ import annotations

import keyword
import re
from pathlib import Path

_CAMEL1 = re.compile(r"([A-Z]+)([A-Z][a-z])")
_CAMEL2 = re.compile(r"([a-z0-9])([A-Z])")


def snake(name: str) -> str:
    """Step 1 of the rule: lower snake case."""
    s = _CAMEL1.sub(r"\1_\2", name)
    s = _CAMEL2.sub(r"\1_\2", s)
    return s.lower()


def keyword_name(
    name: str, table: dict[str, str] | None = None, context: str | None = None
) -> str:
    """The python keyword for the C++ parameter (or old keyword) name, in the
    binding of context (see the module docstring)."""
    table = table or {}
    if context is not None and f"{context}:{name}" in table:
        res = table[f"{context}:{name}"]
    elif name in table:
        res = table[name]
    else:
        res = snake(name)
    if keyword.iskeyword(res):
        res += "_"
    return res


def read_table(fname: str | Path | None) -> dict[str, str]:
    """Read a table of exceptions: one "old = new" per line, "#" starts a
    comment. old is "Name" or "context:Name"."""
    res: dict[str, str] = {}
    if fname is None:
        return res
    for ln in Path(fname).read_text().splitlines():
        ln = ln.split("#", 1)[0].strip()
        if not ln:
            continue
        old, sep, new = ln.partition("=")
        if not sep:
            raise ValueError(f"{fname}: line without '=': {ln}")
        res[old.strip()] = new.strip()
    return res
