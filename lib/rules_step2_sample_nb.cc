// Python bindings for rules_step2_sample.h: the rules library behaviors of
// geocal's code quality follow-up step 2 (python/tests/unit/rules_step2_test.py):
// a value hierarchy (CR7, W3), None in a list (BA6) and a member array
// returned by value (BA8).
#include "skeleton_nb_opaque.h"
#include "rules_step2_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyValueBase : public ValueBase {
public:
  NB_TRAMPOLINE(ValueBase, 1);
  double value() const override { NB_OVERRIDE_PURE_NAME("value", value); }
};

class PyValueUser : public ValueUser {
public:
  NB_TRAMPOLINE(ValueUser, 1);
  double use(const ValueBase& V) const override
  {
    CXX_PYTHON_RULES_NB_OVERRIDE_REFS("use", use, V);
  }
};
}

void init_rules_step2_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ValueBase");
    nb::class_<ValueBase, PyValueBase> c(
        m, "ValueBase", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    cxx_python_rules_nb::abstract_init<>(c);
    c.def("value", &ValueBase::value, doc("value"));
    cxx_python_rules_nb::register_type<ValueBase>();
    cxx_python_rules_nb::register_alias<PyValueBase, ValueBase>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ValueA");
    nb::class_<ValueA, ValueBase> c(m, "ValueA", doc());
    c.def(nb::init<double>(), "v"_a = 0);
    c.def("set_value", &ValueA::set_value, "v"_a, doc("set_value"));
    cxx_python_rules_nb::register_type<ValueA>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ValueUser");
    nb::class_<ValueUser, PyValueUser> c(
        m, "ValueUser", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("use", &ValueUser::use, "v"_a, doc("use"));
    c.def("call_three", &ValueUser::call_three, doc("call_three"));
    c.def("call_with", &ValueUser::call_with, "v"_a, doc("call_with"));
    c.def_static("count_non_null", &ValueUser::count_non_null, "v"_a,
                 doc("count_non_null"));
    // The same, taking None in the list: the argument is declared .none().
    c.def_static("count_non_null_allow_none", &ValueUser::count_non_null,
                 "v"_a.none(), doc("count_non_null"));
    cxx_python_rules_nb::register_type<ValueUser>();
    cxx_python_rules_nb::register_alias<PyValueUser, ValueUser>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::MemberArraySample");
    nb::class_<MemberArraySample> c(m, "MemberArraySample", doc(),
                                    nb::dynamic_attr(),
                                    nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("values", &MemberArraySample::values, doc("values"));
    c.def("scale", &MemberArraySample::scale, "s"_a, doc("scale"));
    c.def("doubled", &MemberArraySample::doubled, doc("doubled"));
    cxx_python_rules_nb::register_type<MemberArraySample>();
  }
}
