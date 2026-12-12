// Python bindings for virtual_diamond_example.h (converted from virtual_diamond_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "virtual_diamond_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_virtual_diamond_example(nb::module_& m)
{
  {
    // Not nanobind bases (nanobind allows one, at offset 0, never a virtual one): WithParameterLike; their methods are bound here.
    const auto doc = cxx_python_rules_nb::docs("Skeleton::NestedLike");
    nb::class_<NestedLike> c(m, "NestedLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("nested_name", &NestedLike::nested_name, doc("nested_name"));
    c.def("parameter_sum", &NestedLike::parameter_sum, doc("parameter_sum"));
    c.def("_v_parameter", nb::overload_cast<>(&NestedLike::parameter, nb::const_));
    c.def("_v_parameter", [](NestedLike& self, const blitz::Array<double, 1>& v) { self.parameter(v); }, "v"_a);
    c.def_prop_rw("parameter", [](nb::handle self) { return self.attr("_v_parameter")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_parameter")(v); }, doc("parameter"));
    cxx_python_rules_nb::register_type<NestedLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::RootLike");
    nb::class_<RootLike> c(m, "RootLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("root_name", &RootLike::root_name, doc("root_name"));
    cxx_python_rules_nb::register_type<RootLike>();
  }
  {
    // Not nanobind bases (nanobind allows one, at offset 0, never a virtual one): RootLike, NestedLike; their methods are bound here.
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Diamond");
    nb::class_<Diamond> c(m, "Diamond", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string & Name, double P0, double P1) { return std::make_shared<Diamond>(Name, P0, P1); }), "name"_a, "p0"_a, "p1"_a);
    c.def("root_name", &Diamond::root_name, doc("root_name"));
    c.def("nested_name", &Diamond::nested_name, doc("nested_name"));
    c.def("parameter_sum", &Diamond::parameter_sum, doc("parameter_sum"));
    c.def_prop_ro("name", nb::overload_cast<>(&Diamond::name, nb::const_), doc("name"));
    c.def("_v_parameter", nb::overload_cast<>(&Diamond::parameter, nb::const_));
    c.def("_v_parameter", [](Diamond& self, const blitz::Array<double, 1>& v) { self.parameter(v); }, "v"_a);
    c.def_prop_rw("parameter", [](nb::handle self) { return self.attr("_v_parameter")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_parameter")(v); }, doc("parameter"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<Diamond>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::VirtualDiamondExample");
    nb::class_<VirtualDiamondExample> c(m, "VirtualDiamondExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::shared_ptr<Diamond> & D) { return std::make_shared<VirtualDiamondExample>(D); }), "d"_a);
    c.def("as_root", &VirtualDiamondExample::as_root, doc("as_root"));
    c.def("as_nested", &VirtualDiamondExample::as_nested, doc("as_nested"));
    c.def("as_with_parameter", &VirtualDiamondExample::as_with_parameter, doc("as_with_parameter"));
    c.def("as_generic", &VirtualDiamondExample::as_generic, doc("as_generic"));
    c.def_static("root_name", &VirtualDiamondExample::root_name, "r"_a, doc("root_name"));
    c.def_static("nested_name", &VirtualDiamondExample::nested_name, "n"_a, doc("nested_name"));
    c.def_static("parameter_sum", &VirtualDiamondExample::parameter_sum, "p"_a, doc("parameter_sum"));
    c.def_prop_ro("diamond", nb::overload_cast<>(&VirtualDiamondExample::diamond, nb::const_), doc("diamond"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<VirtualDiamondExample>();
  }
}
