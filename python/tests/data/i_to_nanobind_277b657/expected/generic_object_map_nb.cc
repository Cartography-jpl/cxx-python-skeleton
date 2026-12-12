// Python bindings for generic_object_map.h (converted from generic_object_map.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "generic_object_map.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_generic_object_map(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::GenericObjectMap");
    nb::class_<GenericObjectMap> c(m, "GenericObjectMap", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<GenericObjectMap>(); }));
    c.def("keys", &GenericObjectMap::keys, doc("keys"));
    c.def("set_generic", &GenericObjectMap::set_generic, "key"_a, "v"_a, doc("set_generic"));
    c.def("get_generic", nb::overload_cast<const std::string &>(&GenericObjectMap::get_generic, nb::const_), "key"_a, doc("get_generic"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    // HAND CONVERT: %pythoncode 
    //   def __contains__(self, key):
    //     return key in self.keys()
    //   
    //   def __getitem__(self, key):
    //     return self.get_generic(key)
    //   
    //   def __setitem__(self, key, v):
    //     return self.set_generic(key, v)
    //   
    //   def __getattr__(self, key):
    //     v = self.get_generic(key)
    //     if(v is None):
    //       raise AttributeError()
    //     return v
    //         
    cxx_python_rules_nb::register_type<GenericObjectMap>();
  }
}
