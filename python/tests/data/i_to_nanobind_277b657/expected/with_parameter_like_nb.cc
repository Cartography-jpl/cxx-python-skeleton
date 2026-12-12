// Python bindings for with_parameter_like.h (converted from with_parameter_like.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "with_parameter_like.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_with_parameter_like(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::WithParameterLike");
    nb::class_<WithParameterLike> c(m, "WithParameterLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("parameter_sum", &WithParameterLike::parameter_sum, doc("parameter_sum"));
    c.def("_v_parameter", nb::overload_cast<>(&WithParameterLike::parameter, nb::const_));
    c.def("_v_parameter", [](WithParameterLike& self, const blitz::Array<double, 1>& v) { self.parameter(v); }, "v"_a);
    c.def_prop_rw("parameter", [](nb::handle self) { return self.attr("_v_parameter")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_parameter")(v); }, doc("parameter"));
    cxx_python_rules_nb::register_type<WithParameterLike>();
  }
}
