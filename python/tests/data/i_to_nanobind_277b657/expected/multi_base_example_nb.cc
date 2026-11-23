// Python bindings for multi_base_example.h (converted from multi_base_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "multi_base_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyObserverCameraLike : public Observer<CameraLike> {
public:
  NB_TRAMPOLINE(Observer<CameraLike>);
  void notify_update(const CameraLike & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_update", notify_update, Observed_object); }
  void notify_add(CameraLike & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_add", notify_add, Observed_object); }
  void notify_remove(CameraLike & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_remove", notify_remove, Observed_object); }
};
}

void init_multi_base_example(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Observable<Skeleton::CameraLike>");
    nb::class_<Observable<CameraLike>> c(m, "ObservableCameraLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("add_observer_and_keep_reference", &Observable<CameraLike>::add_observer_and_keep_reference, "Obs"_a, doc("add_observer_and_keep_reference"));
    c.def("add_cache_invalidated_observer", &Observable<CameraLike>::add_cache_invalidated_observer, "Obs"_a, doc("add_cache_invalidated_observer"));
    c.def("remove_cache_invalidated_observer", nb::overload_cast<CacheInvalidatedObserver &>(&Observable<CameraLike>::remove_cache_invalidated_observer), "Obs"_a, doc("remove_cache_invalidated_observer"));
    c.def("add_observer", nb::overload_cast<Observer<CameraLike> &>(&Observable<CameraLike>::add_observer), "Obs"_a, doc("add_observer"));
    c.def("remove_observer", nb::overload_cast<Observer<CameraLike> &>(&Observable<CameraLike>::remove_observer), "Obs"_a, doc("remove_observer"));
    c.def("clear_observers", &Observable<CameraLike>::clear_observers, doc("clear_observers"));
    c.def_prop_ro("number_observer", nb::overload_cast<>(&Observable<CameraLike>::number_observer, nb::const_), doc("number_observer"));
    c.def_prop_ro("number_cache_observer", nb::overload_cast<>(&Observable<CameraLike>::number_cache_observer, nb::const_), doc("number_cache_observer"));
    cxx_python_rules_nb::register_type<Observable<CameraLike>>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Observer<Skeleton::CameraLike>");
    nb::class_<Observer<CameraLike>, PyObserverCameraLike> c(m, "ObserverCameraLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("notify_update", [](Observer<CameraLike>& self, const CameraLike & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverCameraLike*>(&self)) return self.Observer<CameraLike>::notify_update(Observed_object); return self.notify_update(Observed_object); }, "Observed_object"_a, doc("notify_update"));
    c.def("notify_add", [](Observer<CameraLike>& self, CameraLike & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverCameraLike*>(&self)) return self.Observer<CameraLike>::notify_add(Observed_object); return self.notify_add(Observed_object); }, "Observed_object"_a, doc("notify_add"));
    c.def("notify_remove", [](Observer<CameraLike>& self, CameraLike & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverCameraLike*>(&self)) return self.Observer<CameraLike>::notify_remove(Observed_object); return self.notify_remove(Observed_object); }, "Observed_object"_a, doc("notify_remove"));
    cxx_python_rules_nb::register_type<Observer<CameraLike>>();
    cxx_python_rules_nb::register_alias<PyObserverCameraLike, Observer<CameraLike>>();
  }
  {
    // Not nanobind bases (nanobind allows one, at offset 0, never a virtual one): Observable<CameraLike>, WithParameterLike; their methods are bound here.
    const auto doc = cxx_python_rules_nb::docs("Skeleton::CameraLike");
    nb::class_<CameraLike> c(m, "CameraLike", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("add_observer", &CameraLike::add_observer, "Obs"_a, doc("add_observer"));
    c.def("remove_observer", &CameraLike::remove_observer, "Obs"_a, doc("remove_observer"));
    c.def("add_observer_and_keep_reference", &CameraLike::add_observer_and_keep_reference, "Obs"_a, doc("add_observer_and_keep_reference"));
    c.def("add_cache_invalidated_observer", &CameraLike::add_cache_invalidated_observer, "Obs"_a, doc("add_cache_invalidated_observer"));
    c.def("remove_cache_invalidated_observer", nb::overload_cast<CacheInvalidatedObserver &>(&CameraLike::remove_cache_invalidated_observer), "Obs"_a, doc("remove_cache_invalidated_observer"));
    c.def("clear_observers", &CameraLike::clear_observers, doc("clear_observers"));
    c.def("parameter_sum", &CameraLike::parameter_sum, doc("parameter_sum"));
    c.def_prop_ro("number_band", nb::overload_cast<>(&CameraLike::number_band, nb::const_), doc("number_band"));
    c.def_prop_ro("focal_length", nb::overload_cast<>(&CameraLike::focal_length, nb::const_), doc("focal_length"));
    c.def_prop_ro("number_observer", nb::overload_cast<>(&CameraLike::number_observer, nb::const_), doc("number_observer"));
    c.def_prop_ro("number_cache_observer", nb::overload_cast<>(&CameraLike::number_cache_observer, nb::const_), doc("number_cache_observer"));
    c.def("_v_parameter", nb::overload_cast<>(&CameraLike::parameter, nb::const_));
    c.def("_v_parameter", [](CameraLike& self, const blitz::Array<double, 1>& v) { self.parameter(v); }, "V"_a);
    c.def_prop_rw("parameter", [](nb::handle self) { return self.attr("_v_parameter")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_parameter")(v); }, doc("parameter"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<CameraLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SimpleCameraLike");
    nb::class_<SimpleCameraLike, CameraLike> c(m, "SimpleCameraLike", doc());
    c.def(nb::new_([](double Focal_length, int Number_band) { return std::make_shared<SimpleCameraLike>(Focal_length, Number_band); }), "Focal_length"_a, "Number_band"_a);
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<SimpleCameraLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::MultiBaseExample");
    nb::class_<MultiBaseExample> c(m, "MultiBaseExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::new_([](const std::shared_ptr<CameraLike> & Cam) { return std::make_shared<MultiBaseExample>(Cam); }), "Cam"_a);
    c.def("camera_as_with_parameter", &MultiBaseExample::camera_as_with_parameter, doc("camera_as_with_parameter"));
    c.def("camera_as_generic", &MultiBaseExample::camera_as_generic, doc("camera_as_generic"));
    c.def("camera_as_observable", &MultiBaseExample::camera_as_observable, doc("camera_as_observable"));
    c.def_static("number_band", &MultiBaseExample::number_band, "Cam"_a, doc("number_band"));
    c.def_static("parameter_sum", &MultiBaseExample::parameter_sum, "P"_a, doc("parameter_sum"));
    c.def_static("parameter_sum_ref", [](const std::shared_ptr<WithParameterLike>& P) -> decltype(auto) {  return MultiBaseExample::parameter_sum_ref(*P); }, "P"_a, doc("parameter_sum_ref"));
    c.def_static("type_name", &MultiBaseExample::type_name, "G"_a, doc("type_name"));
    c.def_prop_ro("camera", nb::overload_cast<>(&MultiBaseExample::camera, nb::const_), doc("camera"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<MultiBaseExample>();
  }
}
