// A python module of a downstream project, using the skeleton library from
// the skeleton python package's SDK (pyproject.toml).
#include "generic_object_sample.h"
#include "serialize_function.h"
#include <nanobind/nanobind.h>

NB_MODULE(skeleton_consumer, m)
{
  // Writes an object to a string and reads it back, in libskeleton.
  m.def("roundtrip", [](int V) {
    auto a = std::make_shared<Skeleton::GenericObjectA>(V);
    return Skeleton::serialize_read_string<Skeleton::GenericObjectA>(
               Skeleton::serialize_write_string(a))
        ->v();
  });
}
