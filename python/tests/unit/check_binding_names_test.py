"""Tests of cxx_python_rules/nanobind/check_binding_names.py, which finds a
name bound twice in one class of hand-written bindings (geocal Phase 10
finding 21: a method replaced by a property of the same name)."""

from __future__ import annotations

import importlib.util
from pathlib import Path

import pytest

_TOP = Path(__file__).resolve().parents[3]
_CHECKER = _TOP / "cxx_python_rules" / "nanobind" / "check_binding_names.py"
if not _CHECKER.exists():
    pytest.skip("no source tree (check_binding_names.py)", allow_module_level=True)
_spec = importlib.util.spec_from_file_location("check_binding_names", _CHECKER)
assert _spec is not None and _spec.loader is not None
cbn = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cbn)


def test_method_then_property():
    text = """
void init_md(nb::module_& m)
{
  {
    nb::class_<MaterialDetect> c(m, "MaterialDetect", doc());
    c.def("material_raster_image",
          nb::overload_cast<int>(&MaterialDetect::material_raster_image,
                                 nb::const_),
          "Class_id"_a);
    c.def_prop_ro(
        "material_raster_image",
        nb::overload_cast<>(&MaterialDetect::material_raster_image, nb::const_));
  }
}
"""
    assert cbn.duplicate_names(text) == ["material_raster_image: method, property"]


def test_fine():
    """Overloads, the same name in two classes, module functions and
    comments aren't reported."""
    text = """
  {
    nb::class_<A> c(m, "A", doc());
    c.def("f", &A::f);
    c.def("f", &A::g, "x"_a);
    c.def_prop_ro("p", &A::p);
    // c.def("p", &A::p);
  }
  {
    nb::class_<B> c(m, "B", doc());
    c.def("p", &B::p);
  }
  m.def("p", &free_p);
  cxx_python_rules_nb::unhashable(nb::bind_vector<std::vector<int>>(m, "V"));
"""
    assert cbn.duplicate_names(text) == []


def test_property_twice_and_static():
    text = """
    nb::class_<A> c(m, "A", doc());
    c.def_prop_ro("p", &A::p);
    c.def_prop_rw("p", &A::p, &A::set_p);
    c.def("s", &A::s);
    c.def_static("s", &A::t);
"""
    assert cbn.duplicate_names(text) == [
        "p: property, property",
        "s: method, static method",
    ]


def test_skeleton_bindings_clean():
    files = [
        *(_TOP / "lib").glob("*_nb.cc"),
        *(_TOP / "lib").glob("*_nb.h"),
        *(_TOP / "cxx_python_rules" / "nanobind").glob("*.cc"),
    ]
    assert files
    found = [
        f"{f.name}: {d}" for f in files for d in cbn.duplicate_names(f.read_text())
    ]
    assert found == []


def test_chained():
    """A binding chained on another has the receiver of its chain (the
    first version needed a receiver word before each .def, so it missed
    these; found in geocal's batch 2)."""
    text = """
  {
    nb::class_<A> c(m, "A", doc());
    c.def("f", &A::f)
        .def_prop_ro("f", &A::f2);
  }
  nb::class_<B>(m, "B")
      .def("g", &B::g)
      .def_static("g", &B::h);
  m.def("p", &free_p).def("p", &free_q);
"""
    assert cbn.duplicate_names(text) == [
        "f: method, property",
        "g: method, static method",
    ]
