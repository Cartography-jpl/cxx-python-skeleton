// Python bindings for generic_object.h (converted from generic_object.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "generic_object.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

// Not converted, not needed: an out typemap for GenericObject (the type registry's caster returns the most derived python type) (3x)
void init_generic_object(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::GenericObject");
    nb::class_<GenericObject> c(m, "GenericObject", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<GenericObject>(); }));
    cxx_python_rules_nb::register_type<GenericObject>();
  }
}
