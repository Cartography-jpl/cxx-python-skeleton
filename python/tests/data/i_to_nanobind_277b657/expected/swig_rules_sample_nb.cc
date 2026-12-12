// Python bindings for swig_rules_sample.h (converted from swig_rules_sample.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "swig_rules_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PySwigRulesSample : public SwigRulesSample {
public:
  NB_TRAMPOLINE(SwigRulesSample);
  double weight() const override { NB_OVERRIDE_NAME("_v_weight", weight); }
  void weight(const double & V) override { NB_OVERRIDE_NAME("_v_weight", weight, V); }
};
}

// HAND CONVERT: %extend std::vector<ValueSample> {
//     %pickle_vector();
//   }
void init_swig_rules_sample(nb::module_& m)
{
  {
    auto c = nb::bind_vector<std::vector<ValueSample>>(m, "Vector_ValueSample");
    cxx_python_rules_nb::pickle_vector(c);
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ValueSample");
    nb::class_<ValueSample> c(m, "ValueSample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](double V) { return std::make_shared<ValueSample>(V); }), "v"_a = 0);
    c.def_prop_ro("v", nb::overload_cast<>(&ValueSample::v, nb::const_), doc("v"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_init(c, 1, {"v"});
    cxx_python_rules_nb::register_type<ValueSample>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SwigRulesSample");
    nb::class_<SwigRulesSample, PySwigRulesSample> c(m, "SwigRulesSample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<int, const std::string &>(), "count"_a = 0, "name"_a = "");
    c.def("optional_double", nb::overload_cast<>(&SwigRulesSample::optional_double, nb::const_), doc("optional_double"));
    c.def("optional_double", nb::overload_cast<std::optional<double>>(&SwigRulesSample::optional_double), "v"_a, doc("optional_double"));
    c.def("optional_double_ref", &SwigRulesSample::optional_double_ref, doc("optional_double_ref"));
    c.def("optional_range_ref", &SwigRulesSample::optional_range_ref, doc("optional_range_ref"));
    c.def("optional_range", &SwigRulesSample::optional_range, "r"_a, doc("optional_range"));
    c.def("optional_range_size", &SwigRulesSample::optional_range_size, "r"_a, doc("optional_range_size"));
    c.def("rational_value", &SwigRulesSample::rational_value, "r"_a, doc("rational_value"));
    c.def("half", &SwigRulesSample::half, doc("half"));
    c.def("sum_array", &SwigRulesSample::sum_array, "a"_a, doc("sum_array"));
    c.def("first_element", &SwigRulesSample::first_element, "a"_a, doc("first_element"));
    c.def("data_value", &SwigRulesSample::data_value, "i"_a, "j"_a, doc("data_value"));
    c.def("weight_set", &SwigRulesSample::weight_set, doc("weight_set"));
    c.def("weight_from_cpp", &SwigRulesSample::weight_from_cpp, doc("weight_from_cpp"));
    c.def("values", &SwigRulesSample::values, doc("values"));
    c.def("sum_values", &SwigRulesSample::sum_values, "v"_a, doc("sum_values"));
    c.def("int_vector", &SwigRulesSample::int_vector, doc("int_vector"));
    c.def("sum_int_vector", &SwigRulesSample::sum_int_vector, "v"_a, doc("sum_int_vector"));
    c.def_prop_ro("count", nb::overload_cast<>(&SwigRulesSample::count, nb::const_), doc("count"));
    c.def_prop_ro("name", nb::overload_cast<>(&SwigRulesSample::name, nb::const_), doc("name"));
    c.def_prop_rw("optional_int", nb::overload_cast<>(&SwigRulesSample::optional_int, nb::const_), [](SwigRulesSample& self, const std::optional<int>& v) { self.optional_int(v); }, doc("optional_int"));
    c.def_prop_rw("position_", [](const SwigRulesSample& self) { return self.position_; }, [](SwigRulesSample& self, nb::handle v) { self.position_ = cxx_python_rules_nb::to_std_array<double, 3>(v); }, doc("position_"));
    c.def_prop_ro("count_squared", nb::overload_cast<>(&SwigRulesSample::get_count_squared, nb::const_), doc("get_count_squared"));
    c.def_prop_rw("scale", nb::overload_cast<>(&SwigRulesSample::get_scale, nb::const_), [](SwigRulesSample& self, const double& v) { self.get_scale(v); }, doc("get_scale"));
    c.def_prop_ro("counter", nb::overload_cast<>(&SwigRulesSample::counter), doc("counter"));
    c.def_prop_ro("data", nb::overload_cast<>(&SwigRulesSample::data_ptr), doc("data_ptr"));
    c.def("_v_weight", [](const SwigRulesSample& self) -> decltype(auto) { if(dynamic_cast<const PySwigRulesSample*>(&self)) return self.SwigRulesSample::weight(); return self.weight(); });
    c.def("_v_weight", [](SwigRulesSample& self, const double& v) { if(dynamic_cast<PySwigRulesSample*>(&self)) self.SwigRulesSample::weight(v); else self.weight(v); }, "v"_a);
    c.def_prop_rw("weight", [](nb::handle self) { return self.attr("_v_weight")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_weight")(v); }, doc("weight"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_init(c, 1, {"count", "name"});
    cxx_python_rules_nb::register_type<SwigRulesSample>();
    cxx_python_rules_nb::register_alias<PySwigRulesSample, SwigRulesSample>();
  }
}
