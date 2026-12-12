// Python bindings for the virtual diamond (virtual_diamond_example.h):
// NestedLike, RootLike, Diamond and VirtualDiamondExample. Virtual bases
// are never nanobind bases (cxx_python_rules/nanobind/README.md); their
// methods are bound on each class, and the type registry converts a
// Diamond for a parameter typed as any of its bases.
#include "skeleton_nb_opaque.h"
#include "virtual_diamond_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
// Trampoline for DiamondDirector: functions of the virtual bases and its
// own. trampoline_tag: the bound methods call the C++ implementation for
// a python subclass that calls super().
class PyDiamondDirector : public DiamondDirector,
                          public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(DiamondDirector);
  PyDiamondDirector() = default;
  double weight() const override { NB_OVERRIDE_PURE_NAME("weight", weight); }
  std::string root_name() const override
  {
    NB_OVERRIDE_NAME("root_name", root_name);
  }
  std::string nested_name() const override
  {
    NB_OVERRIDE_NAME("nested_name", nested_name);
  }
  blitz::Array<double, 1> parameter() const override
  {
    NB_OVERRIDE_NAME("_v_parameter", parameter);
  }
  void parameter(const blitz::Array<double, 1>& Parm) override
  {
    NB_OVERRIDE_NAME("_v_parameter", parameter, Parm);
  }
};

// The parameter property through the _v_parameter methods (which a python
// subclass can override), for a class C derived from WithParameterLike.
template<class C> void bind_parameter(nb::class_<C>& c, const char* Doc)
{
  c.def("_v_parameter", nb::overload_cast<>(&C::parameter, nb::const_));
  c.def("_v_parameter",
        nb::overload_cast<const blitz::Array<double, 1>&>(&C::parameter),
        "parm"_a);
  c.def_prop_rw(
      "parameter", [](nb::handle self) { return self.attr("_v_parameter")(); },
      [](nb::handle self, nb::handle v) { self.attr("_v_parameter")(v); }, Doc);
}
}

CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyDiamondDirector, DiamondDirector,
                                           DiamondDirector)

void init_virtual_diamond_example(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::NestedLike");
    nb::class_<NestedLike> c(m, "NestedLike", doc(), nb::dynamic_attr(),
                             nb::is_weak_referenceable());
    c.def("nested_name", &NestedLike::nested_name, doc("nested_name"));
    c.def("parameter_sum", &NestedLike::parameter_sum, doc("parameter_sum"));
    bind_parameter(c, doc("parameter"));
    // The C++ bases that aren't the nanobind base, for the stub
    // (stub_postprocess.py) and for python code adding methods to them.
    cxx_python_rules_nb::cxx_bases(c, {"WithParameterLike"});
    cxx_python_rules_nb::register_type<NestedLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::RootLike");
    nb::class_<RootLike> c(m, "RootLike", doc(), nb::dynamic_attr(),
                           nb::is_weak_referenceable());
    c.def("root_name", &RootLike::root_name, doc("root_name"));
    cxx_python_rules_nb::register_type<RootLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Diamond");
    nb::class_<Diamond> c(m, "Diamond", doc(), nb::dynamic_attr(),
                          nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string& Name, double P0, double P1) {
            return std::make_shared<Diamond>(Name, P0, P1);
          }),
          "name"_a, "p0"_a, "p1"_a);
    c.def("root_name", &Diamond::root_name, doc("root_name"));
    c.def("nested_name", &Diamond::nested_name, doc("nested_name"));
    c.def("parameter_sum", &Diamond::parameter_sum, doc("parameter_sum"));
    c.def_prop_ro("name", &Diamond::name, doc("name"));
    bind_parameter(c, doc("parameter"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    // The C++ bases that aren't the nanobind base, for the stub
    // (stub_postprocess.py) and for python code adding methods to them.
    cxx_python_rules_nb::cxx_bases(c, {"RootLike", "NestedLike"});
    cxx_python_rules_nb::register_type<Diamond>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::DiamondDirector");
    nb::class_<DiamondDirector, Diamond, PyDiamondDirector> c(
        m, "DiamondDirector", doc());
    cxx_python_rules_nb::abstract_init<std::string, double, double>(
        c, "name"_a, "p0"_a, "p1"_a);
    using cxx_python_rules_nb::trampoline_tag;
    // Diamond's bindings call the virtual functions directly; a python
    // subclass's super() needs these (else the override runs again).
    c.def(
        "root_name",
        [](const DiamondDirector& self) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            return self.Diamond::root_name();
          return self.root_name();
        },
        cxx_python_rules_nb::doc("Skeleton::Diamond::root_name"));
    c.def(
        "nested_name",
        [](const DiamondDirector& self) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            return self.Diamond::nested_name();
          return self.nested_name();
        },
        cxx_python_rules_nb::doc("Skeleton::Diamond::nested_name"));
    c.def("_v_parameter", [](const DiamondDirector& self) {
      if(dynamic_cast<const trampoline_tag*>(&self))
        return self.Diamond::parameter();
      return self.parameter();
    });
    c.def(
        "_v_parameter",
        [](DiamondDirector& self, const blitz::Array<double, 1>& Parm) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            return self.Diamond::parameter(Parm);
          return self.parameter(Parm);
        },
        "parm"_a);
    c.def("weight", &DiamondDirector::weight, doc("weight"));
    c.def("weighted_sum", &DiamondDirector::weighted_sum, doc("weighted_sum"));
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<DiamondDirector>();
    cxx_python_rules_nb::register_alias<PyDiamondDirector, DiamondDirector>();
  }
  {
    const auto doc =
        cxx_python_rules_nb::docs("Skeleton::VirtualDiamondExample");
    nb::class_<VirtualDiamondExample> c(m, "VirtualDiamondExample", doc(),
                                        nb::dynamic_attr(),
                                        nb::is_weak_referenceable());
    c.def(nb::new_([](const std::shared_ptr<Diamond>& D) {
            return std::make_shared<VirtualDiamondExample>(D);
          }),
          "d"_a.none());
    c.def("as_root", &VirtualDiamondExample::as_root, doc("as_root"));
    c.def("as_nested", &VirtualDiamondExample::as_nested, doc("as_nested"));
    c.def("as_with_parameter", &VirtualDiamondExample::as_with_parameter,
          doc("as_with_parameter"));
    c.def("as_generic", &VirtualDiamondExample::as_generic, doc("as_generic"));
    c.def_static("root_name", &VirtualDiamondExample::root_name, "r"_a,
                 doc("root_name"));
    c.def_static("nested_name", &VirtualDiamondExample::nested_name, "n"_a,
                 doc("nested_name"));
    c.def_static("parameter_sum", &VirtualDiamondExample::parameter_sum, "p"_a,
                 doc("parameter_sum"));
    c.def_prop_ro("diamond", &VirtualDiamondExample::diamond, doc("diamond"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<VirtualDiamondExample>();
  }
}
