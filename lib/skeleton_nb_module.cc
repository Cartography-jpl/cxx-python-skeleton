// The python extension module skeleton_cxx._bindings. Each lib/*_nb.cc
// file binds one header and has an init_<name> function, called below.
#include "skeleton_nb_opaque.h"
#include "skeleton_exception.h"

namespace nb = nanobind;

void init_generic_object(nb::module_& m);
void init_array_sample(nb::module_& m);
void init_array_typemap_sample(nb::module_& m);
void init_director_example(nb::module_& m);
void init_skeleton_exception(nb::module_& m);
void init_exception_sample(nb::module_& m);
void init_generic_object_sample(nb::module_& m);
void init_file_reference_sample(nb::module_& m);
void init_generic_object_map(nb::module_& m);
void init_iostream_sample(nb::module_& m);
void init_observer(nb::module_& m);
void init_with_parameter_like(nb::module_& m);
void init_multi_base_example(nb::module_& m);
void init_numpy_sample(nb::module_& m);
void init_observer_example(nb::module_& m);
void init_overload_example(nb::module_& m);
void init_binding_patterns_sample(nb::module_& m);
void init_raster_sample(nb::module_& m);
void init_serialize_function(nb::module_& m);
void init_cxx_python_rules_sample(nb::module_& m);
void init_thread_example(nb::module_& m);
void init_virtual_diamond_example(nb::module_& m);
void init_sub_state_sample(nb::module_& m);
void init_spectrum_observer_sample(nb::module_& m);
void init_virtual_property_sample(nb::module_& m);
void init_in_place_sample(nb::module_& m);
void init_rules_step2_sample(nb::module_& m);
void init_array_ad_sample(nb::module_& m);
void init_value_type_sample(nb::module_& m);

NB_MODULE(_bindings, m)
{
  cxx_python_rules_nb::register_exceptions<Skeleton::Exception,
                                           Skeleton::TypeError>();
  cxx_python_rules_nb::init_module(m);
  cxx_python_rules_nb::bind_common_types(m);
  // A class has to be bound before any class that has it as its nanobind
  // base (nb::class_<Derived, Base>), so the order matters: e.g.
  // init_observer (CacheInvalidatedObserver) comes before
  // init_observer_example (CacheExample).
  init_generic_object(m);
  init_array_sample(m);
  init_array_typemap_sample(m);
  init_director_example(m);
  init_skeleton_exception(m);
  init_exception_sample(m);
  init_generic_object_sample(m);
  init_file_reference_sample(m);
  init_generic_object_map(m);
  init_iostream_sample(m);
  init_observer(m);
  init_with_parameter_like(m);
  init_multi_base_example(m);
  init_numpy_sample(m);
  init_observer_example(m);
  init_overload_example(m);
  init_binding_patterns_sample(m);
  init_raster_sample(m);
  init_serialize_function(m);
  init_cxx_python_rules_sample(m);
  init_thread_example(m);
  init_virtual_diamond_example(m);
  init_sub_state_sample(m);
  init_spectrum_observer_sample(m);
  init_virtual_property_sample(m);
  init_in_place_sample(m);
  init_rules_step2_sample(m);
  init_array_ad_sample(m);
  init_value_type_sample(m);
  // __all__, and nanobind's leak report at exit only in a debug build (a
  // release build defines BOOST_DISABLE_ASSERTS, configure.ac).
#ifdef BOOST_DISABLE_ASSERTS
  constexpr bool leak_warnings = false;
#else
  constexpr bool leak_warnings = true;
#endif
  // For tests: the default, before CXX_PYTHON_RULES_LEAK_WARNINGS.
  m.attr("_leak_warnings_default") = leak_warnings;
  cxx_python_rules_nb::finish_module(m, leak_warnings);
}
