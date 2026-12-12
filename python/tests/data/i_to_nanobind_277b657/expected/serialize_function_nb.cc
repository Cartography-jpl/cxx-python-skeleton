// Python bindings for serialize_function.h (converted from serialize_function.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "serialize_function.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

// HAND CONVERT: %typemap(out) std::string {
//     $result = PyBytes_FromStringAndSize($1.data(), $1.size());
//   }
// HAND CONVERT: %typemap(in) const std::string& {
//    if(PyBytes_Check($input))
//        $1 = new std::string(PyBytes_AS_STRING($input), PyBytes_GET_SIZE($input));
//    else
//      if(PyByteArray_Check($input))
//        $1 = new std::string(PyByteArray_AS_STRING($input), PyByteArray_GET_SIZE($input));
//      else {
//       PyErr_Clear();
//       PyErr_SetString(PyExc_TypeError,"not a bytes or bytearray");
//       return NULL;
//      }
//   }
// HAND CONVERT: %typemap(freearg) const std::string& {
//     delete $1;
//   }
void init_serialize_function(nb::module_& m)
{
    m.def("have_serialize_supported", &have_serialize_supported, cxx_python_rules_nb::doc("Skeleton::have_serialize_supported"));
    m.def("serialize_write", &serialize_write, "fname"_a, "obj"_a, cxx_python_rules_nb::doc("Skeleton::serialize_write"));
    m.def("serialize_write_string", &serialize_write_string, "obj"_a, cxx_python_rules_nb::doc("Skeleton::serialize_write_string"));
    m.def("serialize_read_generic", &serialize_read_generic, "fname"_a, cxx_python_rules_nb::doc("Skeleton::serialize_read_generic"));
    m.def("serialize_read_generic_string", &serialize_read_generic_string, "data"_a, cxx_python_rules_nb::doc("Skeleton::serialize_read_generic_string"));
    m.def("serialize_write_binary", nb::overload_cast<const std::string &, const std::shared_ptr<GenericObject> &>(&serialize_write_binary), "fname"_a, "obj"_a, cxx_python_rules_nb::doc("Skeleton::serialize_write_binary"));
    m.def("serialize_read_binary_generic", &serialize_read_binary_generic, "fname"_a, cxx_python_rules_nb::doc("Skeleton::serialize_read_binary_generic"));
    m.def("serialize_write_binary", nb::overload_cast<const std::shared_ptr<GenericObject> &>(&serialize_write_binary), "obj"_a, cxx_python_rules_nb::doc("Skeleton::serialize_write_binary"));
    m.def("serialize_read_binary", &serialize_read_binary, "data"_a, cxx_python_rules_nb::doc("Skeleton::serialize_read_binary"));
}
