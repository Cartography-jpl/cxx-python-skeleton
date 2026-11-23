// Python bindings for array_typemap_sample.h (converted from array_typemap_sample.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "array_typemap_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyArrayTypemapSample : public ArrayTypemapSample {
public:
  NB_TRAMPOLINE(ArrayTypemapSample);
  blitz::Array<double, 1> transform(const blitz::Array<double, 1> & A) const override { NB_OVERRIDE_NAME("transform", transform, A); }
};
}

void init_array_typemap_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ArrayTypemapSample");
    nb::class_<ArrayTypemapSample, PyArrayTypemapSample> c(m, "ArrayTypemapSample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("echo_double_1", &ArrayTypemapSample::echo_double_1, "A"_a, doc("echo_double_1"));
    c.def("echo_double_2", &ArrayTypemapSample::echo_double_2, "A"_a, doc("echo_double_2"));
    c.def("echo_double_3", &ArrayTypemapSample::echo_double_3, "A"_a, doc("echo_double_3"));
    c.def("echo_float_2", &ArrayTypemapSample::echo_float_2, "A"_a, doc("echo_float_2"));
    c.def("echo_int_1", &ArrayTypemapSample::echo_int_1, "A"_a, doc("echo_int_1"));
    c.def("echo_int_2", &ArrayTypemapSample::echo_int_2, "A"_a, doc("echo_int_2"));
    c.def("echo_int_3", &ArrayTypemapSample::echo_int_3, "A"_a, doc("echo_int_3"));
    c.def("echo_uint_2", &ArrayTypemapSample::echo_uint_2, "A"_a, doc("echo_uint_2"));
    c.def("echo_bool_1", &ArrayTypemapSample::echo_bool_1, "A"_a, doc("echo_bool_1"));
    c.def("echo_bool_2", &ArrayTypemapSample::echo_bool_2, "A"_a, doc("echo_bool_2"));
    c.def("echo_short_2", &ArrayTypemapSample::echo_short_2, "A"_a, doc("echo_short_2"));
    c.def("echo_ushort_2", &ArrayTypemapSample::echo_ushort_2, "A"_a, doc("echo_ushort_2"));
    c.def("echo_char_2", &ArrayTypemapSample::echo_char_2, "A"_a, doc("echo_char_2"));
    c.def("echo_uchar_2", &ArrayTypemapSample::echo_uchar_2, "A"_a, doc("echo_uchar_2"));
    c.def("sum_by_value", &ArrayTypemapSample::sum_by_value, "A"_a, doc("sum_by_value"));
    c.def("sum_double_2", &ArrayTypemapSample::sum_double_2, "A"_a, doc("sum_double_2"));
    c.def("element", nb::overload_cast<const blitz::Array<double, 2> &, int, int>(&ArrayTypemapSample::element, nb::const_), "A"_a, "I"_a, "J"_a, doc("element"));
    c.def("set_value", &ArrayTypemapSample::set_value, "A"_a, "V"_a, doc("set_value"));
    c.def("set_value_copy", [](const ArrayTypemapSample& self, const blitz::Array<double, 2> & arg0, double V) -> decltype(auto) {  return self.set_value_copy(arg0.copy(), V); }, "arg0"_a, "V"_a, doc("set_value_copy"));
    c.def("split", [](const ArrayTypemapSample& self, const blitz::Array<double, 2> & A) { blitz::Array<double, 1> out0{}; blitz::Array<double, 1> out1{}; self.split(A, out0, out1); return nb::make_tuple(out0, out1); }, "A"_a, doc("split"));
    c.def("scaled", [](const ArrayTypemapSample& self, const blitz::Array<double, 2> & A, double S) { blitz::Array<double, 2> out0{}; double out1{}; self.scaled(A, S, out0, out1); return nb::make_tuple(out0, out1); }, "A"_a, "S"_a, doc("scaled"));
    c.def("echo_vector", &ArrayTypemapSample::echo_vector, "V"_a, doc("echo_vector"));
    c.def("vector_size", &ArrayTypemapSample::vector_size, "V"_a, doc("vector_size"));
    c.def("stored_ref", &ArrayTypemapSample::stored_ref, doc("stored_ref"));
    c.def("stored_value", &ArrayTypemapSample::stored_value, "I"_a, "J"_a, doc("stored_value"));
    c.def("transform", [](const ArrayTypemapSample& self, const blitz::Array<double, 1> & A) -> decltype(auto) {  if(dynamic_cast<const PyArrayTypemapSample*>(&self)) return self.ArrayTypemapSample::transform(A); return self.transform(A); }, "A"_a, doc("transform"));
    c.def("apply_transform", &ArrayTypemapSample::apply_transform, "A"_a, doc("apply_transform"));
    c.def_prop_ro("stored", nb::overload_cast<>(&ArrayTypemapSample::stored, nb::const_), doc("stored"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ArrayTypemapSample>();
    cxx_python_rules_nb::register_alias<PyArrayTypemapSample, ArrayTypemapSample>();
  }
}
