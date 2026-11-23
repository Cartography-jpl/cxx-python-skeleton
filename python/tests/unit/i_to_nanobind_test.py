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


def test_nanobind_base_is_first_header_base(tmp_path):
    # nanobind takes a bound base to be at offset 0 in the C++ object. The
    # .i gives B one base, but the header has Printable<B> (a vtable
    # pointer) first: X isn't B's nanobind base, its methods are bound in B
    # (geocal's Orbit, Camera, TimeTable, MspiGimbal). C's header has X
    # first: X is C's nanobind base.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class X : public GenericObject {
public:
  X();
  int x() const;
};
class B : public X {
public:
  B();
};
class C : public X {
public:
  C();
};
}
"""
        },
        headers={
            "a.h": """
namespace Ns {
class X : public virtual GenericObject {
public:
  X();
  int x() const;
};
class B : public Printable<B>, public X {
public:
  B();
};
class C : public X, public Printable<C> {
public:
  C();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert (
        'nb::class_<B> c(m, "B", doc(), nb::dynamic_attr(), '
        "nb::is_weak_referenceable());" in a
    )
    assert (
        "Not nanobind bases (nanobind allows one, at offset 0, never a virtual one): X;"
        in a
    )
    assert 'c.def("x", &B::x' in a
    assert 'nb::class_<C, X> c(m, "C", doc());' in a


def test_qualified_base(tmp_path):
    # A base written with the namespace is the same class.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
};
class B : public Ns::A {
public:
  B();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'nb::class_<B, A> c(m, "B", doc());' in a
    assert "Not nanobind bases" not in a


def test_dynamic_attr(tmp_path):
    # Python code may set attributes on an object and take weak references
    # to it, as with SWIG: the classes without a nanobind base allow both
    # (derived classes inherit).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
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
        'nb::class_<A> c(m, "A", doc(), nb::dynamic_attr(), '
        "nb::is_weak_referenceable());" in a
    )
    assert 'nb::class_<B, A> c(m, "B", doc());' in a


def test_rename_at_file_level_is_for_that_file(tmp_path):
    # SWIG applies a %rename at the top of a .i file (no class) to that
    # module's declarations only: b.i's C::copy keeps its name (geocal's
    # %rename(copy_raster) copy had renamed ArrayAd::copy).
    out = convert(
        tmp_path,
        {
            "a.i": """
%rename(copy_raster) copy;
namespace Ns {
int copy(int x);
}
""",
            "b.i": """
namespace Ns {
class C : public GenericObject {
public:
  C();
  C copy() const;
};
}
""",
        },
    )
    a = squash(out["a_nb.cc"])
    b = squash(out["b_nb.cc"])
    assert 'm.def("copy_raster"' in a
    assert 'c.def("copy"' in b
    assert "copy_raster" not in b


def test_pickle_init_expression(tmp_path):
    # pickle_init reads attributes by name: an argument that is an
    # expression is left for a hand written __reduce__ (geocal's
    # GdalMultiBand).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A(const std::string& F, int N);
  %pickle_init(1, self.band(0).file_name, self.number);
};
class B : public GenericObject {
public:
  B(const std::string& F, int N);
  %pickle_init(1, self.file_name, self.number);
};
}
"""
        },
    )
    a = out["a_nb.cc"]
    assert [h for h in hand(a) if "pickle_init" in h]
    assert 'pickle_init(c, 1, {"file_name", "number"});' in a
    assert "band(0)" not in a.split("HAND CONVERT")[0]


def test_static_reference_return(tmp_path):
    # A static function returning a non-const reference (a singleton):
    # python neither copies it nor takes it over.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class Pool : public GenericObject {
public:
  static Pool& instance();
  static const Pool& const_instance();
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert re.search(r'"instance".*?nb::rv_policy::reference, doc', a)
    assert not re.search(r'"const_instance"[^;]*rv_policy', a)


def test_override_names_bound(tmp_path):
    # nanobind's override lookup fails if the python class has no binding
    # of the name. The trampoline overrides number_line as _v_number_line
    # (%python_attribute(..., virtual int)), which only the property used.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%feature("director") A;
class A : public GenericObject {
public:
  A();
  %python_attribute(number_line, virtual int)
  virtual int f() const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert 'NB_OVERRIDE_NAME("_v_number_line", number_line)' in a
    assert 'c.def("_v_number_line"' in a
    assert a.count('c.def("f"') == 1


def test_constructor_reference_to_secondary_base(tmp_path):
    # A constructor taking a reference to a class that is only a secondary
    # base (not a nanobind base) takes a shared_ptr (the type registry
    # converts a derived object to it), as methods do.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class P : public GenericObject {
public:
  P();
};
class S : public GenericObject {
public:
  S();
};
class D : public P, public S {
public:
  D();
};
class E : public GenericObject {
public:
  E(const S& Sv, int N);
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert (
        "[](const std::shared_ptr<S>& Sv, int N) { return std::make_shared<E>(*Sv, N); }"
        in a
    )


def test_base_overload_hidden_by_declaration(tmp_path):
    # B declares f(int), which hides A's f(double) in C++ and, as a
    # nanobind class attribute, in python. SWIG's python had both: B binds
    # A's overload too, through A.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
  int f(double x) const;
};
class B : public A {
public:
  B();
  int f(int x) const;
};
}
"""
        },
    )
    b = squash(out["a_nb.cc"]).split('"B"')[1]
    assert "(&A::f" in b and "(&B::f" in b


def test_rename_applies_to_derived_class(tmp_path):
    # A %rename of a class's member applies to its derived classes too.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%rename(_v_g) A::g;
class A : public GenericObject {
public:
  A();
  int g() const;
};
class B : public A {
public:
  B();
  int g() const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    b = a.split('"B"')[1]
    assert 'c.def("_v_g"' in b
    assert 'c.def("g"' not in b


def test_director_implicit_default_constructor(tmp_path):
    # The implicit default constructor rule includes directors (as an
    # nb::init, which a python subclass's __init__ calls).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%feature("director") A;
class A : public GenericObject {
public:
  virtual int f() const;
};
}
"""
        },
        headers={
            "a.h": """
namespace Ns {
class A : public GenericObject {
public:
  virtual int f() const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "c.def(nb::init<>());" in a


def test_pointer_output_argument(tmp_path):
    # T* OUTPUT: the binding passes the address of a T it returns (a null
    # pointer would leave nothing to return).
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
  void f(int X, double* OUTPUT) const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    assert "double out0{};" in a
    assert "self.f(X, &out0)" in a


def test_name_bound_twice(tmp_path):
    # geocal Phase 10 finding 21: a %python_attribute and a method of the
    # same name. nanobind keeps only the later one, so it is reported.
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class MaterialDetect : public GenericObject {
public:
  MaterialDetect();
  %python_attribute(material_raster_image, std::shared_ptr<RasterImage>)
  std::shared_ptr<RasterImage> material_raster_image(int Class_id) const;
  int band(int i) const;
  int band(int i, int j) const;
};
}
"""
        },
    )
    a = squash(out["a_nb.cc"])
    h = hand(out["a_nb.cc"])
    assert len(h) == 1, h
    assert '"material_raster_image" is bound as method and property' in h[0]
    # Overloads are fine
    assert "band" not in h[0]
    assert len(re.findall(r'c\.def\(\s*"band"', a)) == 2


def test_names_bound_twice_rule():
    lines = [
        '    c.def("f", &C::f);',
        '    c.def("f", &C::g);',
        '    c.def_prop_ro("p", &C::p);',
        '    c.def_prop_rw("p", &C::p, &C::set_p);',
        '    c.def("s", &C::s);',
        '    c.def_static("s", &C::t);',
        '    c.def_rw("x", &C::x);',
        "    c.def(",
        '        "x", &C::x2);',
    ]
    assert dict(i2nb.names_bound_twice(lines)) == {
        "p": "a property twice",
        "s": "method and static method",
        "x": "property and method",
    }


# --- Running over a whole tree (framework_prototype_plan.md P5 step 1) ---


def run_main(tmp_path: Path, files: dict[str, str], *args: str) -> tuple[int, Path]:
    """Run main() on the .i files (name -> text); returns the exit status
    and the output directory."""
    src = tmp_path / "src"
    src.mkdir()
    paths = []
    for name, text in files.items():
        (src / name).write_text(text)
        paths.append(str(src / name))
    out = tmp_path / "out"
    rc = i2nb.main(
        ["--namespace", "Ns", "--header-dir", str(src), "--out-dir", str(out)]
        + list(args)
        + paths
    )
    return rc, out


def test_code_blocks_with_directives(tmp_path):
    """%{ %} blocks are taken out before the preprocessing and the
    statement scan: a bare %init after its block was removed used to stop
    the run (framework's fp_logger.i). Code in them (not only #include) is
    HAND CONVERT, as is %init's."""
    out = convert(
        tmp_path,
        {
            "a.i": """
%{
#include "a.h"
#if PY_MAJOR_VERSION > 2
#define TEXT(s) PyUnicode_FromString(s)
#endif
namespace Ns {
class Helper { public: void f(); };
}
%}
namespace Ns {
class A : public GenericObject {
public:
  A();
  int value() const;
};
}
%init %{
  Ns::setup();
%}
"""
        },
    )
    t = out["a_nb.cc"]
    assert '#include "a.h"' in t
    assert 'nb::class_<A> c(m, "A"' in t
    h = hand(t)
    assert any(x.startswith("%init %{") for x in h)
    assert "(not only #include lines)" in t
    # The #if inside the block isn't reported as undecided.
    assert not any(x.startswith("#if") for x in h)


def test_feature_with_code_block(tmp_path):
    """%feature("pythonprepend") X::f %{ python %} has no ';': it took in
    the class after it (framework's state_mapping_at_indexes.i)."""
    out = convert(
        tmp_path,
        {
            "a.i": """
%{
#include "a.h"
%}
namespace Ns {
%feature("pythonprepend") A::A %{
  if not isinstance(args[0], int):
    raise ValueError("an int")
%}
class A : public GenericObject {
public:
  A(int X);
};
}
"""
        },
    )
    t = out["a_nb.cc"]
    assert 'nb::class_<A> c(m, "A"' in t
    assert any(x.startswith('%feature("pythonprepend")') for x in hand(t))


def test_typemap_code_block(tmp_path):
    """%typemap(...) decl %{ code %} keeps its code in its HAND CONVERT."""
    out = convert(
        tmp_path,
        {
            "a.i": """
%typemap(in) Ns::Thing %{ $1 = convert($input); %}
namespace Ns {
class A : public GenericObject {
public:
  A();
};
}
"""
        },
    )
    h = hand(out["a_nb.cc"])
    assert len(h) == 1 and "convert($input)" in h[0]


def test_template_with_space_and_warnfilter(tmp_path):
    """%template (name) with a space is a %template; %warnfilter(n) X; is
    dropped."""
    out = convert(
        tmp_path,
        {
            "a.i": """
%warnfilter(509) Ns::A;
namespace Ns {
class A : public GenericObject {
public:
  A();
};
}
%template (vector_a) std::vector<boost::shared_ptr<Ns::A> >;
"""
        },
    )
    t = out["a_nb.cc"]
    assert "nb::bind_vector<std::vector<std::shared_ptr<A>>>" in t
    assert hand(t) == []


def test_class_not_read_is_marked(tmp_path):
    """A class the statement scanner takes into the statement before it is
    reported, not dropped without a word."""
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
%feature("something") A::f
class A : public GenericObject {
public:
  A();
};
}
"""
        },
    )
    assert any("didn't read it" in x for x in hand(out["a_nb.cc"]))


def test_class_in_two_files(tmp_path):
    """The same class in two .i files: marked, and both files still written
    (it stopped the run while writing: no nb_base)."""
    cls = """
namespace Ns {
class A : public GenericObject {
public:
  A();
};
}
"""
    out = convert(tmp_path, {"a.i": cls, "b.i": cls})
    assert "a_nb.cc" in out and "b_nb.cc" in out
    assert any("declared in a.i too" in x for x in hand(out["b_nb.cc"]))


def test_failure_in_one_file_goes_on(tmp_path, capsys):
    """A file the converter can't read is reported, the others are written,
    and the exit status is 1."""
    rc, out = run_main(
        tmp_path,
        {
            # An %extend without its block
            "bad.i": "%extend Ns::B\n",
            "good.i": """
namespace Ns {
class A : public GenericObject {
public:
  A();
};
}
""",
        },
        "--summary",
        "-",
    )
    assert rc == 1
    assert (out / "good_nb.cc").exists() and not (out / "bad_nb.cc").exists()
    assert "init_good(m);" in (out / "nb_init.cc").read_text()
    o = capsys.readouterr()
    assert "bad.i: FAILED" in o.out and "good.i: converted, 1 classes" in o.out
    assert "bad.i: reading: ValueError" in o.err


def test_summary_and_dry_run(tmp_path):
    """--dry-run writes nothing; --summary FILE counts the HAND CONVERT
    items by kind and the known problems written without a mark."""
    summ = tmp_path / "summary.txt"
    rc, out = run_main(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class Base : public GenericObject {
public:
  %python_attribute_abstract(size, int);
  virtual void fill(blitz::Array<double, 1>& V) = 0;
  virtual void write(std::ostream& Os) const;
};
class D : public Base {
public:
  D();
  %python_attribute_derived(size, int);
  %extend { int twice() { return 2 * $self->size(); } }
};
}
%feature("director") Ns::Base;
"""
        },
        "--dry-run",
        "--summary",
        str(summ),
    )
    assert rc == 0 and not out.exists()
    s = summ.read_text()
    assert "a.i: converted, 2 classes" in s
    assert "HAND CONVERT %extend: 1" in s
    assert "%python_attribute_derived" not in s
    assert "not marked: director virtual with a std::ostream & argument" in s
    assert "Total: 1 files, 1 converted, 0 with failures, 1 HAND CONVERT" in s


def test_derived_attribute_below_abstract(tmp_path):
    """%python_attribute_derived: a _v_NAME method and a property calling
    it; in a trampoline the override isn't pure when a nearer class
    implements it (framework P5 step 3, as virtual_property_sample_nb.cc)."""
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class Shape : public GenericObject {
public:
  %python_attribute_abstract(num_channels, int);
};
class Fixed : public Shape {
public:
  Fixed();
  %python_attribute_derived(num_channels, int);
};
}
%feature("director") Ns::Shape;
%feature("director") Ns::Fixed;
"""
        },
    )
    t = squash(out["a_nb.cc"])
    assert (
        'int num_channels() const override { NB_OVERRIDE_PURE_NAME("_v_num_channels"'
        in t
    )
    assert 'int num_channels() const override { NB_OVERRIDE_NAME("_v_num_channels"' in t
    assert 'c.def("_v_num_channels", [](const Fixed& self)' in t
    assert (
        "if(dynamic_cast<const PyFixed*>(&self)) return self.Fixed::num_channels()" in t
    )
    assert (
        'c.def_prop_ro("num_channels", [](nb::handle self) { return self.attr("_v_num_channels")(); }'
        in t
    )


def test_inout_override(tmp_path):
    """A director virtual with a non-const reference to an unbound type
    gets the _INOUT override (the python change is converted back)."""
    out = convert(
        tmp_path,
        {
            "a.i": """
namespace Ns {
class S : public GenericObject {
public:
  S();
  virtual void names(int I, blitz::Array<std::string, 1>& Names) const;
  virtual void pure_names(std::vector<double>& V) const = 0;
};
}
%feature("director") Ns::S;
"""
        },
    )
    t = squash(out["a_nb.cc"])
    assert 'CXX_PYTHON_RULES_NB_OVERRIDE_INOUT("names", names, I, Names)' in t
    assert 'CXX_PYTHON_RULES_NB_OVERRIDE_PURE_INOUT("pure_names", pure_names, V)' in t


def test_frozen_output_277b657(tmp_path):
    """The converter's output on the skeleton's SWIG files of 277b657 is
    unchanged (tests/data/i_to_nanobind_277b657/README.md)."""
    d = Path(__file__).resolve().parents[1] / "data" / "i_to_nanobind_277b657"
    out = tmp_path / "out"
    files = sorted((d / "src").glob("*.i"))
    rc = i2nb.main(
        [
            "--namespace",
            "Skeleton",
            "--header-dir",
            str(d / "src"),
            "--out-dir",
            str(out),
        ]
        + [str(f) for f in files]
    )
    assert rc == 0
    expected = {p.name: p.read_text() for p in (d / "expected").iterdir()}
    got = {p.name: p.read_text() for p in out.iterdir()}
    assert sorted(got) == sorted(expected)
    for name in expected:
        assert got[name] == expected[name], name
