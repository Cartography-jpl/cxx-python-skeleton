// Python bindings for skeleton_exception.h (converted from skeleton_exception.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "skeleton_exception.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

// HAND CONVERT: %extend Exception {
//     std::string source_file() const { return $self->source_location().file_name(); }
//     int source_line() const { return static_cast<int>($self->source_location().line()); }
//     std::string source_function() const { return $self->source_location().function_name(); }
//   }
void init_skeleton_exception(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Exception");
    nb::class_<Exception> c(m, "Exception", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string & W) { return std::make_shared<Exception>(W); }), "W"_a);
    c.def("what", nb::overload_cast<>(&Exception::what), doc("what"));
    c.def("stacktrace", &Exception::stacktrace, doc("stacktrace"));
    c.def_static("capture_stacktrace", nb::overload_cast<bool>(&Exception::capture_stacktrace), "V"_a, doc("capture_stacktrace"));
    c.def_static("capture_stacktrace", nb::overload_cast<>(&Exception::capture_stacktrace), doc("capture_stacktrace"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<Exception>();
  }
}
