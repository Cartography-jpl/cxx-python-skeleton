"""Tests of cxx_python_rules/nanobind/i_to_nanobind.py, the SWIG .i to
nanobind converter, on small .i files. Each test is a construct geocal's
.i files have (geocal plan, Phase 6 "Before starting" 3) that the
converter didn't handle: the generated code is checked as text."""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

import pytest

_CONVERTER = (
    Path(__file__).resolve().parents[3]
    / "cxx_python_rules"
    / "nanobind"
    / "i_to_nanobind.py"
)
if not _CONVERTER.exists():
    pytest.skip("no source tree (i_to_nanobind.py)", allow_module_level=True)
_spec = importlib.util.spec_from_file_location("i_to_nanobind", _CONVERTER)
assert _spec is not None and _spec.loader is not None
i2nb = importlib.util.module_from_spec(_spec)
sys.modules["i_to_nanobind"] = i2nb
_spec.loader.exec_module(i2nb)


def convert(
    tmp_path: Path,
    files: dict[str, str],
    headers: dict[str, str] | None = None,
    **kw,
) -> dict[str, str]:
    """Convert the .i files (name -> text), with the C++ headers (name ->
    text) in the header directory, and return the output files (name ->
    text)."""
    src = tmp_path / "src"
    out = tmp_path / "out"
    src.mkdir()
    for name, text in (headers or {}).items():
        (src / name).write_text(text)
    paths = []
    for name, text in files.items():
        p = src / name
        p.write_text(text)
        paths.append(p)
    c = i2nb.Converter("Ns", [src], "ns_director_serialization", "nb", **kw)
    for p in paths:
        c.collect_defines(p)
    for p in paths:
        c.read(p)
    c.finish()
    c.write(out)
    return {p.name: p.read_text() for p in out.iterdir()}


def squash(s: str) -> str:
    return re.sub(r"\s+", " ", s)


def hand(text: str) -> list[str]:
    return re.findall(r"HAND CONVERT: ([^\n]*)", text)


def test_template_two_parameters(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
%ns_shared_ptr(Ns::Pair<double, int>);
namespace Ns {
template<class A, typename B> class Pair : public GenericObject {
public:
  Pair(const A& X, const B& Y);
  A first() const;
  B second() const;
};
%template(Pair_double_int) Ns::Pair<double, int>;
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'nb::class_<Pair<double, int>> c(m, "Pair_double_int"' in a
    assert "std::make_shared<Pair<double, int>>(X, Y)" in a
    assert "const double & X, const int & Y" in a
    assert hand(a) == []


def test_template_non_type_parameter(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
template<std::size_t D> class Tiles : public GenericObject {
public:
  %python_attribute_std_array(size, int, D);
  int number() const;
};
%template(Tiles_2) Ns::Tiles<2>;
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'nb::class_<Tiles<2>> c(m, "Tiles_2"' in a
    assert "to_std_array<int, 2>" in a


def test_std_array_attribute_of_template_type(tmp_path):
    # The element type is the template argument, itself a template.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
template<class T> class Look : public GenericObject {
public:
  %python_attribute_std_array(look_vector, T, 3);
};
%template(LookAd) Ns::Look<Ns::Ad<double> >;
}
"""
        },
    )
    assert "to_std_array<Ad<double>, 3>" in out["a_nb.cc"]


def test_define_macro_and_specialization(tmp_path):
    # A %define that writes an explicit specialization and its %template,
    # used once per instance (geocal's %array_ad_template).
    out = convert(
        tmp_path,
        {
            "a.i": """
%define %arr_template(NAME, TYPE, DIM)
namespace Ns {
template<> class Arr<TYPE, DIM> : public GenericObject
{
public:
  Arr<TYPE, DIM>(int n1);
  %python_attribute(rows, int)
  Ns::Arr<TYPE, DIM> copy() const;
};
}
%template(NAME) Ns::Arr<TYPE, DIM>;
%enddef
%arr_template(Arr_double_1, double, 1);
%arr_template(Arr_double_2, double, 2);
"""
        },
    )
    a = squash(out["a_nb.cc"])
    for n in (1, 2):
        assert f'nb::class_<Arr<double, {n}>> c(m, "Arr_double_{n}"' in a
        assert f"std::make_shared<Arr<double, {n}>>(n1)" in a
    assert '"copy"' in a
    assert hand(a) == []


def test_forward_template_declaration(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
template<class T> class Observable;
template<class T> class Observer : public Ns::GenericObject {
public:
  Observer();
  virtual void notify_update(const T& Observed_object);
};
}
"""
        },
    )
    assert hand(out["a_nb.cc"]) == []


def test_preprocessor_and_rename_before_class(tmp_path):
    # The class after "#ifdef SWIGPYTHON %rename ... #endif" was lost.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
#ifdef SWIGPYTHON
%rename("__dem") Igc::dem;
#endif
#if SWIG_VERSION < 0x040000
class OldSwig { };
#else
class Igc : public GenericObject {
public:
  Igc();
  int dem() const;
  int other() const;
};
#endif
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'nb::class_<Igc> c(m, "Igc"' in a
    assert 'c.def("__dem", &Igc::dem' in a
    assert 'c.def("other", &Igc::other' in a
    assert "OldSwig" not in a


def test_pythoncode_percent_braces(tmp_path):
    # %pythoncode %{ %} was taken for a %{ %} include block, and its python
    # comments for preprocessor lines.
    out = convert(
        tmp_path,
        {
            "a.i": """
%{
#include "a.h"
%}
namespace Ns {
class A : public GenericObject {
public:
  A();
%pythoncode %{
def __getitem__(self, key):
  # if the key is missing
  return {"a": 1}[key]
%}
};
}
%pythoncode %{
__all__ = []
%}
"""
        },
    )
    a = out["a_nb.cc"]
    assert '#include "a.h"' in a
    assert "# if the key is missing" in a
    assert len(hand(a)) == 2


def test_enums(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
enum Band { BAND1, BAND2 = 4 };
class VicarFile : public GenericObject {
public:
  enum access_type {READ, WRITE, UPDATE};
  enum {LAND=0, OCEAN=1};
  VicarFile(const std::string& Fname, access_type Access = READ);
  access_type access() const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert (
        'nb::enum_<VicarFile::access_type>(c, "access_type", nb::is_arithmetic())' in a
    )
    assert '.value("READ", VicarFile::READ)' in a
    assert ".export_values();" in a
    assert 'c.attr("LAND") = static_cast<int>(VicarFile::LAND);' in a
    assert 'nb::enum_<Band>(m, "Band", nb::is_arithmetic())' in a
    # Types and defaults name the class.
    assert "VicarFile::access_type Access" in a
    assert '"Access"_a = VicarFile::READ' in a
    # The enum is bound before the constructor (its default needs it).
    assert a.index("nb::enum_<VicarFile::access_type>") < a.index("nb::new_")


def test_rename_forms(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%rename("next") TileIt::operator++;
%rename(quat_normalize) normalize(Quat& Q);
%rename(append) push_back;
void normalize(Quat& Q);
void normalize(double& Q);
class TileIt : public GenericObject {
public:
  TileIt& operator++();
  void push_back(int V);
};
class Igc : public GenericObject {
public:
  %rename(_v_number_line) number_line;
  virtual int number_line();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'c.def("next", &TileIt::operator++' in a
    assert 'c.def("append", &TileIt::push_back' in a
    assert 'm.def("quat_normalize", nb::overload_cast<Quat &>(&normalize)' in a
    assert 'm.def("normalize", nb::overload_cast<double &>(&normalize)' in a
    assert 'c.def("_v_number_line", &Igc::number_line' in a


def test_operators(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class Ad : public GenericObject {
public:
  bool operator<(const Ad& V) const;
  bool operator==(const Ad& V) const;
  Ad operator+=(const Ad& V);
  Ad operator+=(double V);
  double operator()(double X) const;
  Ad operator-() const;
  Ad operator++();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'c.def("__lt__", &Ad::operator<, "V"_a, nb::is_operator()' in a
    assert 'c.def("__eq__", &Ad::operator==, "V"_a, nb::is_operator()' in a
    assert 'c.def("__call__", &Ad::operator(), "X"_a, doc(' in a
    assert 'c.def("__neg__", &Ad::operator-, doc(' in a
    assert (
        'c.def("__iadd__", nb::overload_cast<double>(&Ad::operator+=), "V"_a, '
        "nb::is_operator(), nb::rv_policy::reference_internal" in a
    )
    # An operator python has no method for, and no %rename.
    assert any("operator++" in h for h in hand(a))


def test_data_members(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class ImageCoordinate : public GenericObject {
public:
  ImageCoordinate();
  double line, sample;
  static const Time min_valid_time;
  static const int default_number_thread = 10;
  const int fixed;
};
}
"""
        },
    )
    a = out["a_nb.cc"]
    assert 'c.def_rw("line", &ImageCoordinate::line);' in a
    assert 'c.def_rw("sample", &ImageCoordinate::sample);' in a
    assert 'c.def_ro_static("min_valid_time", &ImageCoordinate::min_valid_time);' in a
    assert 'c.def_ro_static("default_number_thread"' in a
    assert 'c.def_ro("fixed", &ImageCoordinate::fixed);' in a
    assert hand(a) == []


def test_typemaps(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
%typemap(in,numinputs=0) Ecr &OUTPUT (Ns::Ecr temp) {
  $1 = &temp;
}
%typemap(argout) Ecr &OUTPUT {
  %append_output(SWIG_NewPointerObj(%as_voidptr(x), $descriptor(X *), 1));
}
%typemap(out) const boost::shared_ptr< Ns::GenericObject >& {
  $result = foo($1);
}
%typemap(directorin) ImageCoordinate &OUTPUT2 ""
%typemap(out) std::string {
  $result = PyBytes_FromStringAndSize($1.data(), $1.size());
}
"""
        },
    )
    a = out["a_nb.cc"]
    # The OUTPUT and GenericObject ones aren't needed; the bytes one is.
    assert [h.split("{")[0].strip() for h in hand(a)] == ["%typemap(out) std::string"]
    assert "OUTPUT typemap" in a and "(3x)" in a


def test_geocal_macro_names(tmp_path):
    # %geocal_shared_ptr and %shared_ptr are SWIG's pointer setup; the
    # director serialization macro name is an option.
    out = convert(
        tmp_path,
        {
            "a.i": """
%geocal_shared_ptr(Ns::A);
%shared_ptr(Ns::B);
%python_export("A");
namespace Ns {
%feature("director") A;
class A : public GenericObject {
public:
  A();
  virtual int f(int v) const;
};
}
%ns_director_serialization(a, A)
"""
        },
    )
    a = out["a_nb.cc"]
    assert hand(a) == []
    assert "CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyA, Ns::A, A)" not in a
    assert "CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyA, A, A)" in a


def test_override_with_reference_arguments(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class ImageCoordinate : public GenericObject {
public:
  ImageCoordinate();
};
%feature("director") Igc;
class Igc : public GenericObject {
public:
  Igc();
  virtual int f(int Image_index, const ImageCoordinate& Ic) const;
  virtual int g(int Image_index, const ImageCoordinate& Ic) const = 0;
  virtual int h(const ImageCoordinate& Ic) const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'CXX_PYTHON_RULES_NB_OVERRIDE_REFS("f", f, Image_index, Ic)' in a
    assert 'CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS("g", g, Image_index, Ic)' in a
    assert 'CXX_PYTHON_RULES_NB_OVERRIDE_REF("h", h, Ic)' in a
    assert hand(a) == []


def test_null_pointer_default(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(const boost::shared_ptr<Refraction>& R = boost::shared_ptr<Refraction>(),
    const boost::shared_ptr<Datum>& D = boost::shared_ptr<Datum>(new Geoid()));
};
}
"""
        },
    )
    a = out["a_nb.cc"]
    assert '"R"_a.none() = std::shared_ptr<Refraction>()' in a
    # Not null: no .none().
    assert '"D"_a = std::shared_ptr<Datum>(new Geoid())' in a
    assert "boost::" not in a


def test_import_cycle(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": '%import "b.i"\nnamespace Ns { class A : public GenericObject {}; }\n',
            "b.i": '%import "a.i"\nnamespace Ns { class B : public GenericObject {}; }\n',
        },
    )
    init = out["nb_init.cc"]
    assert "init_a(m);" in init and "init_b(m);" in init


def test_unknown_template(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
%template(ArrayAd_1) blitz::Array<Ns::Ad<double>, 1>;
"""
        },
    )
    assert any("blitz::Array<Ad<double>, 1>" in h for h in hand(out["a_nb.cc"]))


def test_notabstract_and_copyctor(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%feature("notabstract") V;
%copyctor R;
class V : public GenericObject {
public:
  V();
  virtual int f() const = 0;
};
class R : public GenericObject {
public:
  R(int A);
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "std::make_shared<V>()" in a
    assert "std::make_shared<R>(V)" in a
    assert hand(a) == []


def test_parameter_name_on_next_line_and_unused(tmp_path):
    # geocal's .i files break lines before a parameter name, and its
    # headers write unused parameters as UNUSED(name).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(const std::vector<boost::shared_ptr<B> >&
\t     Bv);
};
%feature("director") D;
class D : public GenericObject {
public:
  D();
  %python_attribute_with_set_virtual(v, double);
};
}
"""
        },
        headers={
            "d.h": """
namespace Ns {
class D : public GenericObject {
public:
  virtual double v() const { return 0; }
  virtual void v(double UNUSED(V)) {}
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "const std::vector<std::shared_ptr<B>> & Bv)" in a
    assert '"Bv"_a' in a
    assert "arg0" not in a
    assert "UNUSED" not in a
    assert "void v(double V) override" in a


def test_python_bool_default(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(bool Skip = False, bool Load = True);
};
}
"""
        },
    )
    a = out["a_nb.cc"]
    assert '"Skip"_a = false' in a
    assert '"Load"_a = true' in a


def test_setter_type_given_as_const_reference(tmp_path):
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
  %python_attribute_with_set(off, const blitz::Array<double, 1>&);
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "const blitz::Array<double, 1>& v) { self.off(v); }" in a
    assert "const const" not in a


def test_print_to_string_not_overridden(tmp_path):
    # Printable::print_to_string isn't virtual, so a trampoline can't
    # override it, even if the .i file says virtual.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%feature("director") A;
class A : public GenericObject {
public:
  A();
  virtual int f(int X) const;
  virtual std::string print_to_string() const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'NB_OVERRIDE_NAME("f", f, X)' in a
    assert "print_to_string() const override" not in a


def test_overload_only_in_header(tmp_path):
    # The .i file lists one undulation, the header two: &A::undulation
    # would be ambiguous. B doesn't declare it (a base class does, and may
    # overload it). c is declared once: a plain member pointer.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
  double undulation(const GroundCoordinate& Gc) const;
  int c() const;
};
class B : public A {
public:
  B();
  double undulation(const GroundCoordinate& Gc) const;
};
}
"""
        },
        headers={
            "a.h": """
namespace Ns {
class A : public GenericObject {
public:
  A();
  double undulation(const GroundCoordinate& Gc) const;
  double undulation(const Geodetic& Gc) const;
  int c() const;
};
class B : public A {
public:
  B();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert (
        "nb::overload_cast<const GroundCoordinate &>(&A::undulation, nb::const_)" in a
    )
    assert (
        "nb::overload_cast<const GroundCoordinate &>(&B::undulation, nb::const_)" in a
    )
    assert "&A::c," in a


def test_typedef_in_i_file(tmp_path):
    # A typedef only the .i file has (for SWIG): the binding uses the type.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
typedef blitz::Array<double, 1> blitz_array_double_1d;
class A : public GenericObject {
public:
  A();
  void f(const blitz_array_double_1d& P) const;
  void f(int I) const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "nb::overload_cast<const blitz::Array<double, 1> &>(&A::f, nb::const_)" in a
    assert "blitz_array_double_1d" not in a


def test_inherited_method_declared_once_in_base(tmp_path):
    # B doesn't declare number_line; its base A does, once: a plain member
    # pointer (an overload_cast would also need the base's constness, which
    # the .i file may leave out).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class B : public A {
public:
  B();
  virtual int number_line();
};
}
"""
        },
        headers={
            "a.h": """
namespace Ns {
class A : public GenericObject {
public:
  virtual int number_line() const = 0;
};
class B : public A {
public:
  B();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "&B::number_line," in a
    assert "overload_cast" not in a


def test_zero_argument_constructor_first(tmp_path):
    # nanobind refuses to import a class whose zero-argument __new__ comes
    # after another overload.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(int X);
  A();
};
class B : public GenericObject {
public:
  B(int X, int Y);
  B(int Z = -1);
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert a.index("nb::new_([]() {") < a.index("nb::new_([](int X)")
    # All arguments defaulted: also callable with none.
    assert a.index("nb::new_([](int Z)") < a.index("nb::new_([](int X, int Y)")


def test_scalar_default_that_is_a_name(tmp_path):
    # nanobind converts defaults to python at import: an int parameter
    # defaulting to an enum value python doesn't know (GDAL's GDT_Byte)
    # must be given as an int.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(int Dt = GDT_Byte, double X = 1.5, bool B = true);
};
}
"""
        },
    )
    a = out["a_nb.cc"]
    assert '"Dt"_a = static_cast<int>(GDT_Byte)' in a
    assert '"X"_a = 1.5' in a
    assert '"B"_a = true' in a


def test_implicit_default_constructor(tmp_path):
    # SWIG gave a class the .i declares no constructor for a default one;
    # only where C++ has one: A (no constructor in its header) and B (a
    # public default one) get it, C (only a protected default one), D
    # (constructors with arguments only) and E (abstract) don't.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  int f() const;
};
class B : public GenericObject {
public:
  int f() const;
};
class C : public GenericObject {
public:
  int f() const;
};
class D : public GenericObject {
public:
  int f() const;
};
class E : public GenericObject {
public:
  virtual int f() const = 0;
};
}
"""
        },
        headers={
            "a.h": """
namespace Ns {
class A : public GenericObject {
public:
  int f() const;
};
class B : public GenericObject {
public:
  B() = default;
  explicit B(int X);
  int f() const;
};
class C : public GenericObject {
public:
  int f() const;
protected:
  C() = default;
};
class D : public GenericObject {
public:
  explicit D(int X);
  int f() const;
};
class E : public GenericObject {
public:
  virtual int f() const = 0;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    for cls, has in (
        ("A", True),
        ("B", True),
        ("C", False),
        ("D", False),
        ("E", False),
    ):
        assert (f"std::make_shared<{cls}>()" in a) == has, cls
