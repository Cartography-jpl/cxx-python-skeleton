// Python bindings for file_reference_sample.h (converted from file_reference_sample.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "file_reference_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_file_reference_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::FileReferenceSample");
    nb::class_<FileReferenceSample> c(m, "FileReferenceSample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string & Fname) { return std::make_shared<FileReferenceSample>(Fname); }), "fname"_a);
    c.def_prop_ro("file_name", nb::overload_cast<>(&FileReferenceSample::file_name, nb::const_), doc("file_name"));
    c.def_prop_ro("contents", nb::overload_cast<>(&FileReferenceSample::contents, nb::const_), doc("contents"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization_dir(c);
    cxx_python_rules_nb::register_type<FileReferenceSample>();
  }
    m.def("generic_object_list", nb::overload_cast<>(&generic_object_list), cxx_python_rules_nb::doc("Skeleton::generic_object_list"));
    m.def("generic_object_index", &generic_object_index, "i"_a, cxx_python_rules_nb::doc("Skeleton::generic_object_index"));
  nb::bind_vector<std::vector<std::shared_ptr<GenericObject>>>(m, "Vector_GenericObject");
}
