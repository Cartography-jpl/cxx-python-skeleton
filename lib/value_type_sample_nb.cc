// Python bindings for value_type_sample.h: value types that aren't
// GenericObject classes (value_type.h), a value hierarchy, a class
// template value type with a deep copy rule, and the two kinds of "not a
// value" (python/tests/unit/value_type_sample_test.py).
#include "skeleton_nb_opaque.h"
#include "value_type_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

static_assert(cxx_python_rules_nb::value_class_v<ToyValue>);
static_assert(cxx_python_rules_nb::value_class_v<ToyNamedQuantity>);
static_assert(cxx_python_rules_nb::value_class_v<ToyArrayDouble>);
static_assert(cxx_python_rules_nb::has_value_copy_rule_v<ToyArrayDouble>);
static_assert(!cxx_python_rules_nb::has_value_copy_rule_v<ToyValue>);
static_assert(!cxx_python_rules_nb::value_class_v<ToyHandle>);
static_assert(!cxx_python_rules_nb::value_class_v<ToyShared>);
// The size the value types were made plain for (no virtual GenericObject
// base, no enable_shared_from_this).
static_assert(sizeof(ToyValue) == 2 * sizeof(double));

static_assert(cxx_python_rules_nb::has_value_copy_rule_v<ToyGenericArray>);
static_assert(cxx_python_rules_nb::value_class_v<ToyGenericArray>);
static_assert(!cxx_python_rules_nb::value_class_v<ToyArrayBase>);

namespace {
class PyToyRuleHolder : public ToyRuleHolder {
public:
  NB_TRAMPOLINE(ToyRuleHolder, 2);
  double use_array_base(const ToyArrayBase& A) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_REFS("use_array_base", use_array_base, A);
  }
  double use_generic_array(const ToyGenericArray& A) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_REFS("use_generic_array", use_generic_array,
                                      A);
  }
};

class PyToyHolder : public ToyHolder {
public:
  NB_TRAMPOLINE(ToyHolder, 1);
  double use(const ToyValue& V) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_REFS("use", use, V);
  }
};
}

void init_value_type_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyValue");
    nb::class_<ToyValue> c(m, "ToyValue", doc(), nb::is_final(),
                           nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<double, double>(), "line"_a = 0, "sample"_a = 0);
    c.def_rw("line", &ToyValue::line, doc("line"));
    c.def_rw("sample", &ToyValue::sample, doc("sample"));
    // ==, != and no hash
    cxx_python_rules_nb::value_equality(c);
    cxx_python_rules_nb::printable(c);
    // After printable: it gives the class len(), iteration (line, sample =
    // v) and a one line __repr__, "<ToyValue: (1.0, 2.0)>".
    cxx_python_rules_nb::unpackable(
        c, [](const ToyValue& V) { return nb::make_tuple(V.line, V.sample); });
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_value_type<ToyValue>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyQuantity");
    nb::class_<ToyQuantity> c(m, "ToyQuantity", doc(), nb::dynamic_attr(),
                              nb::is_weak_referenceable());
    c.def(nb::init<double>(), "v"_a = 0);
    c.def_rw("value", &ToyQuantity::value, doc("value"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_value_type<ToyQuantity>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyNamedQuantity");
    nb::class_<ToyNamedQuantity, ToyQuantity> c(m, "ToyNamedQuantity", doc(),
                                                nb::is_final());
    c.def(nb::init<double, std::string>(), "v"_a = 0, "name"_a = "");
    c.def_rw("name", &ToyNamedQuantity::name, doc("name"));
    cxx_python_rules_nb::printable(c);
    // The three argument unpackable: the components (value,), and text for
    // what the components don't show: "<ToyNamedQuantity: (9.0,), name='nine'>"
    cxx_python_rules_nb::unpackable(
        c, [](const ToyNamedQuantity& V) { return nb::make_tuple(V.value); },
        [](const ToyNamedQuantity& V) { return ", name='" + V.name + "'"; });
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_value_type<ToyNamedQuantity>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyArray");
    nb::class_<ToyArrayDouble> c(m, "ToyArrayDouble", doc(), nb::is_final(),
                                 nb::dynamic_attr(),
                                 nb::is_weak_referenceable());
    c.def(nb::init<int, double>(), "n"_a, "v"_a);
    c.def("sum", &ToyArrayDouble::sum, doc("sum"));
    c.def("scale", &ToyArrayDouble::scale, "s"_a, doc("scale"));
    // The values, a copy (the copy rule's copy is python's own).
    c.def_prop_ro(
        "data", [](const ToyArrayDouble& A) { return A.data.copy(); },
        doc("data"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_value_type<ToyArrayDouble>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyHandle");
    nb::class_<ToyHandle> c(m, "ToyHandle", doc(), nb::dynamic_attr(),
                            nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("increment", &ToyHandle::increment, doc("increment"));
    c.def("count", &ToyHandle::count, doc("count"));
    cxx_python_rules_nb::register_not_value_type<ToyHandle>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyShared");
    nb::class_<ToyShared> c(m, "ToyShared", doc(), nb::dynamic_attr(),
                            nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("sum", &ToyShared::sum, doc("sum"));
    c.def("scale", &ToyShared::scale, "s"_a, doc("scale"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ToyShared>();
    cxx_python_rules_nb::register_not_value_type<ToyShared>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyFragile");
    nb::class_<ToyFragile> c(m, "ToyFragile", doc(), nb::is_final(),
                             nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<int>(), "n"_a = 0);
    c.def_rw("n", &ToyFragile::n, doc("n"));
    // A class with its own __str__ (python's formatting of the number) gets
    // printable's __repr__ from it with printable_repr_def, as printable
    // would have given it: "<ToyFragile: n = 3>".
    c.def("print_to_string",
          [](const ToyFragile& V) { return V.print_to_string(); });
    c.def("__str__",
          [](const ToyFragile& V) { return nb::str("n = {}").format(V.n); });
    cxx_python_rules_nb::printable_repr_def(c);
    cxx_python_rules_nb::register_value_type<ToyFragile>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyArrayBase");
    nb::class_<ToyArrayBase> c(m, "ToyArrayBase", doc(), nb::dynamic_attr(),
                               nb::is_weak_referenceable());
    c.def("sum", &ToyArrayBase::sum, doc("sum"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ToyArrayBase>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyGenericArray");
    nb::class_<ToyGenericArray, ToyArrayBase> c(m, "ToyGenericArray", doc());
    c.def(nb::init<int, double>(), "n"_a, "v"_a);
    c.def("scale", &ToyGenericArray::scale, "s"_a, doc("scale"));
    c.def_prop_ro(
        "data", [](const ToyGenericArray& A) { return A.data.copy(); },
        doc("data"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ToyGenericArray>();
  }
  {
    const auto doc =
        cxx_python_rules_nb::docs("Skeleton::ToyNamedGenericArray");
    nb::class_<ToyNamedGenericArray, ToyGenericArray> c(
        m, "ToyNamedGenericArray", doc(), nb::is_final());
    c.def(nb::init<int, double, std::string>(), "n"_a, "v"_a, "name"_a);
    c.def_rw("name", &ToyNamedGenericArray::name, doc("name"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ToyNamedGenericArray>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyRuleHolder");
    nb::class_<ToyRuleHolder, PyToyRuleHolder> c(m, "ToyRuleHolder", doc(),
                                                 nb::dynamic_attr(),
                                                 nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def_prop_ro("generic_array", &ToyRuleHolder::generic_array,
                  doc("generic_array"));
    c.def("scale_generic_array", &ToyRuleHolder::scale_generic_array, "s"_a,
          doc("scale_generic_array"));
    c.def_prop_ro("fragile", &ToyRuleHolder::fragile, doc("fragile"));
    c.def("refuse_copy", &ToyRuleHolder::refuse_copy, "v"_a,
          doc("refuse_copy"));
    c.def("use_array_base", &ToyRuleHolder::use_array_base, "a"_a,
          doc("use_array_base"));
    c.def("use_generic_array", &ToyRuleHolder::use_generic_array, "a"_a,
          doc("use_generic_array"));
    c.def("call_use_arrays", &ToyRuleHolder::call_use_arrays,
          doc("call_use_arrays"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ToyRuleHolder>();
    cxx_python_rules_nb::register_alias<PyToyRuleHolder, ToyRuleHolder>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ToyHolder");
    nb::class_<ToyHolder, PyToyHolder> c(
        m, "ToyHolder", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def_prop_rw("value", nb::overload_cast<>(&ToyHolder::value, nb::const_),
                  nb::overload_cast<const ToyValue&>(&ToyHolder::value),
                  doc("value"));
    c.def_prop_ro("values", &ToyHolder::values, doc("values"));
    c.def_prop_ro("value_ptr", &ToyHolder::value_ptr, doc("value_ptr"));
    c.def_prop_ro("quantity", &ToyHolder::quantity, doc("quantity"));
    c.def_prop_ro("array", &ToyHolder::array, doc("array"));
    c.def("array_by_value", &ToyHolder::array_by_value, doc("array_by_value"));
    c.def("scale_array", &ToyHolder::scale_array, "s"_a, doc("scale_array"));
    c.def_prop_ro("handle", &ToyHolder::handle, doc("handle"));
    c.def_prop_ro("shared", &ToyHolder::shared, doc("shared"));
    c.def("scale_shared", &ToyHolder::scale_shared, "s"_a, doc("scale_shared"));
    c.def("use", &ToyHolder::use, "v"_a, doc("use"));
    c.def("call_use_twice", &ToyHolder::call_use_twice, doc("call_use_twice"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<ToyHolder>();
    cxx_python_rules_nb::register_alias<PyToyHolder, ToyHolder>();
  }
}
