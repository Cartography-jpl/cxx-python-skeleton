// The test module _bh_planted: the planted bugs of planted.h, for the
// probes to find (README.md, "Testing the kit"). Built by build.sh only.
#include "cxx_python_rules_nb.h"
#include "planted.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace BugHunt;

NB_MODULE(_bh_planted, m)
{
  nb::class_<RefHolder>(m, "RefHolder", nb::dynamic_attr(),
                        nb::is_weak_referenceable())
      .def("value", &RefHolder::value);
  cxx_python_rules_nb::register_type<RefHolder>();
  nb::class_<Owner>(m, "Owner", nb::dynamic_attr(),
                    nb::is_weak_referenceable())
      .def(nb::new_([]() { return std::make_shared<Owner>(); }))
      .def("holder", &Owner::holder)
      .def("first", &Owner::first);
  cxx_python_rules_nb::register_type<Owner>();
  nb::class_<Unchecked>(m, "Unchecked", nb::dynamic_attr(),
                        nb::is_weak_referenceable())
      .def(nb::new_([]() { return std::make_shared<Unchecked>(); }))
      .def("at", &Unchecked::at, "I"_a);
  cxx_python_rules_nb::register_type<Unchecked>();
  nb::class_<Formatted>(m, "Formatted", nb::dynamic_attr(),
                        nb::is_weak_referenceable())
      .def_static("text", &Formatted::text, "X"_a);
  cxx_python_rules_nb::register_type<Formatted>();
}
