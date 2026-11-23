// Python bindings for overload_example.h (converted from overload_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "overload_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_overload_example(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::OverloadExample");
    nb::class_<OverloadExample> c(m, "OverloadExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<OverloadExample>(); }));
    c.def_static("which", nb::overload_cast<const blitz::Array<double, 2> &>(&OverloadExample::which), "A"_a, doc("which"));
    c.def_static("which", nb::overload_cast<const std::shared_ptr<NumpySample> &>(&OverloadExample::which), "S"_a, doc("which"));
    c.def_static("which", nb::overload_cast<const std::string &>(&OverloadExample::which), "S"_a, doc("which"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<OverloadExample>();
  }
}
