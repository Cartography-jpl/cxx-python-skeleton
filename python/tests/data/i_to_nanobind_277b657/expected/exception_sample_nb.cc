// Python bindings for exception_sample.h (converted from exception_sample.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "exception_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyExceptionSample : public ExceptionSample {
public:
  NB_TRAMPOLINE(ExceptionSample);
  int value() const override { NB_OVERRIDE_NAME("value", value); }
};
}

void init_exception_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ExceptionSample");
    nb::class_<ExceptionSample, PyExceptionSample> c(m, "ExceptionSample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("throw_skeleton_exception", &ExceptionSample::throw_skeleton_exception, "msg"_a, doc("throw_skeleton_exception"));
    c.def("throw_std_exception", &ExceptionSample::throw_std_exception, "msg"_a, doc("throw_std_exception"));
    c.def("throw_unknown", &ExceptionSample::throw_unknown, doc("throw_unknown"));
    c.def("checked_value", &ExceptionSample::checked_value, "v"_a, doc("checked_value"));
    c.def("value", [](const ExceptionSample& self) -> decltype(auto) {  if(dynamic_cast<const PyExceptionSample*>(&self)) return self.ExceptionSample::value(); return self.value(); }, doc("value"));
    c.def("value_error_message", &ExceptionSample::value_error_message, doc("value_error_message"));
    c.def("value_rethrow_copy", &ExceptionSample::value_rethrow_copy, doc("value_rethrow_copy"));
    c.def_static("caught_exception", &ExceptionSample::caught_exception, "msg"_a, doc("caught_exception"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ExceptionSample>();
    cxx_python_rules_nb::register_alias<PyExceptionSample, ExceptionSample>();
  }
}
