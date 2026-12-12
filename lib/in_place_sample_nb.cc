// Python bindings for in_place_sample.h: python overrides that change an
// argument in place (framework_prototype_plan.md P6 item 5).
// CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS / _REFS pass objects of bound
// classes by reference; CXX_PYTHON_RULES_NB_OVERRIDE_INOUT also converts a
// non-const reference to an unbound type back after the override.
#include "skeleton_nb_opaque.h"
#include "in_place_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyEffectLike : public EffectLike,
                     public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(EffectLike);
  void apply_effect(SpectrumValue& Spec, const GridLike& G) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS("apply_effect", apply_effect, Spec,
                                           G);
  }
  void extend(int N, SpectrumValue& Spec) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_REFS("extend", extend, N, Spec);
  }
  void fill(blitz::Array<double, 1>& A) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_INOUT("fill", fill, A);
  }
  void add_names(std::vector<std::string>& Names) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_INOUT("add_names", add_names, Names);
  }
  void state_vector_name(blitz::Array<std::string, 1>& Names) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_INOUT("state_vector_name", state_vector_name,
                                       Names);
  }
};
}

void init_in_place_sample(nb::module_& m)
{
  using cxx_python_rules_nb::trampoline_tag;
  {
    // OperatorEnumSample::access_type is bound in
    // binding_patterns_sample_nb.cc (before this file); its python type is
    // used here as is.
    const auto doc = cxx_python_rules_nb::docs("Skeleton::AccessHolder");
    nb::class_<AccessHolder> c(m, "AccessHolder", doc(), nb::dynamic_attr(),
                               nb::is_weak_referenceable());
    c.def(nb::new_([](OperatorEnumSample::access_type Access) {
            return std::make_shared<AccessHolder>(Access);
          }),
          "access"_a);
    c.def_prop_ro("access", &AccessHolder::access, doc("access"));
    c.def("is_write", &AccessHolder::is_write, doc("is_write"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<AccessHolder>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SpectrumValue");
    nb::class_<SpectrumValue> c(m, "SpectrumValue", doc(), nb::dynamic_attr(),
                                nb::is_weak_referenceable());
    c.def(nb::new_([](double V) { return std::make_shared<SpectrumValue>(V); }),
          "v"_a);
    c.def_prop_rw("value",
                  nb::overload_cast<>(&SpectrumValue::value, nb::const_),
                  nb::overload_cast<double>(&SpectrumValue::value));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<SpectrumValue>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::GridLike");
    nb::class_<GridLike> c(m, "GridLike", doc(), nb::dynamic_attr(),
                           nb::is_weak_referenceable());
    c.def(nb::new_([](int N) { return std::make_shared<GridLike>(N); }), "n"_a);
    c.def_prop_ro("n", &GridLike::n);
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<GridLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::EffectLike");
    nb::class_<EffectLike, PyEffectLike> c(m, "EffectLike", doc(),
                                           nb::dynamic_attr(),
                                           nb::is_weak_referenceable());
    cxx_python_rules_nb::abstract_init<>(c);
    c.def("apply_effect", &EffectLike::apply_effect, "spec"_a, "g"_a,
          doc("apply_effect"));
    c.def(
        "extend",
        [](const EffectLike& self, int N, SpectrumValue& Spec) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            return self.EffectLike::extend(N, Spec);
          return self.extend(N, Spec);
        },
        "n"_a, "spec"_a, doc("extend"));
    // fill, add_names and state_vector_name change their argument. Python
    // can't rely on seeing that: a list is a converted copy (a float64
    // numpy array given to fill is the exception, it is passed without a
    // copy and is changed). So they return the changed value; they are
    // bound for a subclass's super().
    c.def(
        "fill",
        [](const EffectLike& self, blitz::Array<double, 1> A) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            self.EffectLike::fill(A);
          else
            self.fill(A);
          return A;
        },
        "a"_a, doc("fill"));
    c.def(
        "add_names",
        [](const EffectLike& self, std::vector<std::string> Names) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            self.EffectLike::add_names(Names);
          else
            self.add_names(Names);
          return Names;
        },
        "names"_a, doc("add_names"));
    c.def(
        "state_vector_name",
        [](const EffectLike& self, blitz::Array<std::string, 1> Names) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            self.EffectLike::state_vector_name(Names);
          else
            self.state_vector_name(Names);
          return Names;
        },
        "names"_a, doc("state_vector_name"));
    c.def("state_names", &EffectLike::state_names, "n"_a, doc("state_names"));
    c.def_static("name_grid", &EffectLike::name_grid, "rows"_a, "cols"_a,
                 doc("name_grid"));
    c.def_static("joined", &EffectLike::joined, "names"_a, doc("joined"));
    c.def("applied", &EffectLike::applied, "v"_a, "n"_a, doc("applied"));
    c.def("extended", &EffectLike::extended, "n"_a, "v"_a, doc("extended"));
    c.def("filled", &EffectLike::filled, "n"_a, doc("filled"));
    c.def("names", &EffectLike::names, doc("names"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<EffectLike>();
    cxx_python_rules_nb::register_alias<PyEffectLike, EffectLike>();
  }
}
