// Python bindings for thread_example.h (converted from thread_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "thread_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_thread_example(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ThreadExample");
    nb::class_<ThreadExample> c(m, "ThreadExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<ThreadExample>(); }));
    c.def_static("run", &ThreadExample::run, "obj"_a, "v"_a, "number_thread"_a, doc("run"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<ThreadExample>();
  }
}
