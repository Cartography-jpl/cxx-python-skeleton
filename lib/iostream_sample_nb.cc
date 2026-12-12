// Python bindings for IostreamSample (iostream_sample.h): C++ functions that
// take a std::ostream / std::istream get a python file object.
#include "skeleton_nb_opaque.h"
#include "iostream_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_iostream_sample(nb::module_& m)
{
  const auto doc = cxx_python_rules_nb::docs("Skeleton::IostreamSample");
  nb::class_<IostreamSample> c(m, "IostreamSample", doc(), nb::dynamic_attr(),
                               nb::is_weak_referenceable());
  c.def(nb::new_([](const std::string& To_write, int Word_to_read) {
          return std::make_shared<IostreamSample>(To_write, Word_to_read);
        }),
        "to_write"_a = "hi there", "word_to_read"_a = 2);
  c.def(
      "write",
      [](const IostreamSample& self, nb::object Os) {
        cxx_python_rules_nb::py_ostream os(std::move(Os));
        self.write(os);
        os.flush(); // so an error in the last write comes out here
      },
      "os"_a, doc("write"));
  c.def(
      "read",
      [](IostreamSample& self, nb::object In) {
        cxx_python_rules_nb::py_istream is(std::move(In));
        return self.read(is);
      },
      "in_"_a, doc("read"));
  cxx_python_rules_nb::printable(c);
  cxx_python_rules_nb::register_type<IostreamSample>();
}
