// Python bindings for iostream_swig.h (converted from iostream_swig.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "iostream_swig.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_iostream_swig(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::IostreamSwig");
    nb::class_<IostreamSwig> c(m, "IostreamSwig", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string & To_write, int Word_to_read) { return std::make_shared<IostreamSwig>(To_write, Word_to_read); }), "to_write"_a = "hi there", "word_to_read"_a = 2);
    c.def("write", [](const IostreamSwig& self, nb::object Os) -> decltype(auto) { cxx_python_rules_nb::py_ostream Os_os(Os); self.write(Os_os); Os_os.flush(); return; }, "os"_a, doc("write"));
    c.def("read", [](IostreamSwig& self, nb::object In) -> decltype(auto) { cxx_python_rules_nb::py_istream In_is(In); return self.read(In_is); }, "in_"_a, doc("read"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<IostreamSwig>();
  }
}
