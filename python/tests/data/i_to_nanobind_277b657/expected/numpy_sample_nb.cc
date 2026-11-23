// Python bindings for numpy_sample.h (converted from numpy_sample.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "numpy_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_numpy_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::NumpySample");
    nb::class_<NumpySample> c(m, "NumpySample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<NumpySample>(); }));
    c.def(nb::new_([](const blitz::Array<double, 2> & Din) { return std::make_shared<NumpySample>(Din); }), "Din"_a);
    c.def("maybe_range", &NumpySample::maybe_range, "Return_empty"_a, doc("maybe_range"));
    c.def_prop_ro("data", nb::overload_cast<>(&NumpySample::data, nb::const_), doc("data"));
    cxx_python_rules_nb::register_type<NumpySample>();
  }
}
