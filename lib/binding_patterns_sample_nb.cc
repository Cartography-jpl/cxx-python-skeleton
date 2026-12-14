// Python bindings for OperatorEnumSample and PairSample
// (binding_patterns_sample.h): enums in a class, a method with another
// name in python, operators, and a class template with two parameters.
#include "skeleton_nb_opaque.h"
#include "binding_patterns_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
// One instance of PairSample, as SWIG's %template(Name).
template<class A, class B> void bind_pair(nb::module_& m, const char* Name)
{
  using P = PairSample<A, B>;
  const auto doc = cxx_python_rules_nb::docs("Skeleton::PairSample");
  nb::class_<P> c(m, Name, doc(), nb::dynamic_attr(),
                  nb::is_weak_referenceable());
  c.def(nb::new_(
            [](const A& X, const B& Y) { return std::make_shared<P>(X, Y); }),
        "x"_a, "y"_a);
  c.def("first", &P::first, doc("first"));
  c.def("second", &P::second, doc("second"));
  cxx_python_rules_nb::printable(c);
  cxx_python_rules_nb::register_type<P>();
}
}

void init_binding_patterns_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::OperatorEnumSample");
    nb::class_<OperatorEnumSample> c(m, "OperatorEnumSample", doc(),
                                     nb::dynamic_attr(),
                                     nb::is_weak_referenceable());
    // The enums come before the constructor, whose default argument is
    // one (nanobind converts a default when the function is bound).
    nb::enum_<OperatorEnumSample::access_type>(c, "access_type",
                                               nb::is_arithmetic())
        .value("READ", OperatorEnumSample::READ)
        .value("WRITE", OperatorEnumSample::WRITE)
        .value("UPDATE", OperatorEnumSample::UPDATE)
        .export_values();
    c.attr("CLEAR") = static_cast<int>(OperatorEnumSample::CLEAR);
    c.attr("SHADOW") = static_cast<int>(OperatorEnumSample::SHADOW);
    c.attr("CLOUDY") = static_cast<int>(OperatorEnumSample::CLOUDY);
    c.def(nb::new_([](double V, OperatorEnumSample::access_type Access) {
            return std::make_shared<OperatorEnumSample>(V, Access);
          }),
          "v"_a = 0.0, "access"_a = OperatorEnumSample::READ);
    c.def("value", &OperatorEnumSample::value, doc("value"));
    c.def("access", &OperatorEnumSample::access, doc("access"));
    // The python name differs from the C++ one.
    c.def("append", &OperatorEnumSample::push_back, "v"_a, doc("push_back"));
    // nb::is_operator(): another type gives NotImplemented (so python
    // tries the other operand, or == is False), not a TypeError.
    c.def("__eq__", &OperatorEnumSample::operator==, "v"_a, nb::is_operator(),
          doc("operator=="));
    // == compares values and the object can change (append, +=), so
    // python's rule applies: no hash.
    cxx_python_rules_nb::unhashable(c);
    c.def("__lt__", &OperatorEnumSample::operator<, "v"_a, nb::is_operator(),
          doc("operator<"));
    // An in-place operator returns the object itself, not a copy.
    c.def("__iadd__",
          nb::overload_cast<const OperatorEnumSample&>(
              &OperatorEnumSample::operator+=),
          "v"_a, nb::is_operator(), nb::rv_policy::reference_internal,
          doc("operator+="));
    c.def("__iadd__",
          nb::overload_cast<double>(&OperatorEnumSample::operator+=), "v"_a,
          nb::is_operator(), nb::rv_policy::reference_internal,
          doc("operator+="));
    c.def("__neg__", &OperatorEnumSample::operator-, doc("operator-"));
    c.def("__call__", &OperatorEnumSample::operator(), "x"_a,
          doc("operator()"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<OperatorEnumSample>();
  }
  bind_pair<double, int>(m, "PairSample_double_int");
  bind_pair<std::string, double>(m, "PairSample_string_double");
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ArrayOfObjectSample");
    nb::class_<ArrayOfObjectSample> c(m, "ArrayOfObjectSample", doc(),
                                      nb::dynamic_attr(),
                                      nb::is_weak_referenceable());
    c.def_static("make3", &ArrayOfObjectSample::make3, "v"_a, doc("make3"));
    c.def_static("sum3", &ArrayOfObjectSample::sum3, "a"_a, doc("sum3"));
    c.def_static("make2d", &ArrayOfObjectSample::make2d, "nrow"_a, "ncol"_a,
                 doc("make2d"));
    c.def_static("sum2d", &ArrayOfObjectSample::sum2d, "a"_a, doc("sum2d"));
    c.def_static("complex_array", &ArrayOfObjectSample::complex_array,
                 doc("complex_array"));
    c.def_static(
        "complex_sum", &ArrayOfObjectSample::complex_sum, "a"_a,
        doc("complex_sum")); // Static functions only: a namespace, not a value (check_value_types.py).
    cxx_python_rules_nb::register_not_value_type<ArrayOfObjectSample>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::TwoPrintableSample");
    // The nanobind base is the first C++ base (OperatorEnumSample).
    nb::class_<TwoPrintableSample, OperatorEnumSample> c(
        m, "TwoPrintableSample", doc());
    c.def(nb::new_(
              [](double V) { return std::make_shared<TwoPrintableSample>(V); }),
          "v"_a);
    cxx_python_rules_nb::printable_via<OperatorEnumSample>(c);
    // The C++ bases that aren't the nanobind base, for the stub
    // (stub_postprocess.py) and for python code adding methods to them.
    cxx_python_rules_nb::cxx_bases(c, {"PairSample_double_int"});
    cxx_python_rules_nb::register_type<TwoPrintableSample>();
  }
}
