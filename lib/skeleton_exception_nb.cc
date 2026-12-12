// Python bindings for Exception (skeleton_exception.h). A C++ Exception
// thrown to python raises the python exception class of its most derived
// C++ class: SkeletonException (a RuntimeError) or IndexException (a
// SkeletonException and an IndexError), with a copy of the C++ object, a
// CppException, as its cpp_exception attribute
// (cxx_python_rules_nb::register_exceptions and exception_class). A python
// override that raises one of these is seen by its C++ caller as the C++
// class.
#include "skeleton_nb_opaque.h"
#include "skeleton_exception.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_skeleton_exception(nb::module_& m)
{
  const auto doc = cxx_python_rules_nb::docs("Skeleton::Exception");
  // The C++ object; the python exception classes have the other names.
  nb::class_<Exception> c(m, "CppException", doc(), nb::dynamic_attr(),
                          nb::is_weak_referenceable());
  c.def(nb::new_([](const std::string& W) {
          return std::make_shared<Exception>(W);
        }),
        "w"_a);
  c.def("what", &Exception::what, doc("what"));
  c.def("stacktrace", &Exception::stacktrace, doc("stacktrace"));
  c.def_static("capture_stacktrace",
               nb::overload_cast<bool>(&Exception::capture_stacktrace), "v"_a,
               doc("capture_stacktrace"));
  c.def_static("capture_stacktrace",
               nb::overload_cast<>(&Exception::capture_stacktrace),
               doc("capture_stacktrace"));
  cxx_python_rules_nb::printable(c);
  // So the python exception carrying it as cpp_exception can be pickled
  // (an error raised in a multiprocessing worker reaches the parent).
  cxx_python_rules_nb::exception_pickle(c);
  // std::source_location isn't bound; give its parts.
  c.def("source_file", [](const Exception& self) {
    return std::string(self.source_location().file_name());
  });
  c.def("source_line", [](const Exception& self) {
    return static_cast<int>(self.source_location().line());
  });
  c.def("source_function", [](const Exception& self) {
    return std::string(self.source_location().function_name());
  });
  cxx_python_rules_nb::register_type<Exception>();
  // The python exception classes, a base before its derived classes.
  nb::handle base = cxx_python_rules_nb::exception_class<Exception>(
      m, "SkeletonException", cxx_python_rules_nb::doc("Skeleton::Exception"),
      {PyExc_RuntimeError});
  cxx_python_rules_nb::exception_class<IndexException>(
      m, "IndexException", cxx_python_rules_nb::doc("Skeleton::IndexException"),
      {base, PyExc_IndexError});
}
