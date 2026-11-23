"""Python methods added to a bound C++ class (framework_prototype_plan.md P6
item 7): the convention for what %pythoncode inside a SWIG class did.

Write them as plain functions in a module of the package and attach them
to the class after import, as geocal's *_extension.py modules do. The
stub (_bindings.pyi) shows them: stub_postprocess.py imports the package
(NB_STUB_PYTHON_MODULES) and adds the members python put on the bound
classes. The alternative, writing them in C++ in the binding, is for
code that needs C++; anything else is easier to keep in python.
"""

from __future__ import annotations

from skeleton_cxx import SpectrumLike, SpectrumListSource


def _upper_name(self: SpectrumLike) -> str:
    """The name in capitals."""
    return self.name.upper()


def _names(self: SpectrumListSource) -> list[str]:
    """The names of the last spectra made."""
    return [s.name for s in self.last]


SpectrumLike.upper_name = _upper_name  # type: ignore[attr-defined]
SpectrumListSource.names = property(_names)  # type: ignore[attr-defined]


def spectrum_names(src: SpectrumListSource) -> list[str]:
    """The names of the last spectra src made (a plain function too)."""
    return _names(src)
