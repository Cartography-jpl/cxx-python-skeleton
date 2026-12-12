// Python bindings for observer_example.h (converted from observer_example.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "observer_example.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyObserverObservableExample : public Observer<ObservableExample> {
public:
  NB_TRAMPOLINE(Observer<ObservableExample>);
  void notify_update(const ObservableExample & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_update", notify_update, Observed_object); }
  void notify_add(ObservableExample & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_add", notify_add, Observed_object); }
  void notify_remove(ObservableExample & Observed_object) override { CXX_PYTHON_RULES_NB_OVERRIDE_REF("notify_remove", notify_remove, Observed_object); }
};
}

void init_observer_example(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Observable<Skeleton::ObservableExample>");
    nb::class_<Observable<ObservableExample>> c(m, "ObservableObservableExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def("add_observer_and_keep_reference", &Observable<ObservableExample>::add_observer_and_keep_reference, "obs"_a, doc("add_observer_and_keep_reference"));
    c.def("add_cache_invalidated_observer", &Observable<ObservableExample>::add_cache_invalidated_observer, "obs"_a, doc("add_cache_invalidated_observer"));
    c.def("remove_cache_invalidated_observer", nb::overload_cast<CacheInvalidatedObserver &>(&Observable<ObservableExample>::remove_cache_invalidated_observer), "obs"_a, doc("remove_cache_invalidated_observer"));
    c.def("add_observer", nb::overload_cast<Observer<ObservableExample> &>(&Observable<ObservableExample>::add_observer), "obs"_a, doc("add_observer"));
    c.def("remove_observer", nb::overload_cast<Observer<ObservableExample> &>(&Observable<ObservableExample>::remove_observer), "obs"_a, doc("remove_observer"));
    c.def("clear_observers", &Observable<ObservableExample>::clear_observers, doc("clear_observers"));
    c.def_prop_ro("number_observer", nb::overload_cast<>(&Observable<ObservableExample>::number_observer, nb::const_), doc("number_observer"));
    c.def_prop_ro("number_cache_observer", nb::overload_cast<>(&Observable<ObservableExample>::number_cache_observer, nb::const_), doc("number_cache_observer"));
    cxx_python_rules_nb::register_type<Observable<ObservableExample>>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::Observer<Skeleton::ObservableExample>");
    nb::class_<Observer<ObservableExample>, PyObserverObservableExample> c(m, "ObserverObservableExample", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("notify_update", [](Observer<ObservableExample>& self, const ObservableExample & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverObservableExample*>(&self)) return self.Observer<ObservableExample>::notify_update(Observed_object); return self.notify_update(Observed_object); }, "observed_object"_a, doc("notify_update"));
    c.def("notify_add", [](Observer<ObservableExample>& self, ObservableExample & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverObservableExample*>(&self)) return self.Observer<ObservableExample>::notify_add(Observed_object); return self.notify_add(Observed_object); }, "observed_object"_a, doc("notify_add"));
    c.def("notify_remove", [](Observer<ObservableExample>& self, ObservableExample & Observed_object) -> decltype(auto) {  if(dynamic_cast<PyObserverObservableExample*>(&self)) return self.Observer<ObservableExample>::notify_remove(Observed_object); return self.notify_remove(Observed_object); }, "observed_object"_a, doc("notify_remove"));
    cxx_python_rules_nb::register_type<Observer<ObservableExample>>();
    cxx_python_rules_nb::register_alias<PyObserverObservableExample, Observer<ObservableExample>>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ObservableExample");
    nb::class_<ObservableExample, Observable<ObservableExample>> c(m, "ObservableExample", doc());
    c.def(nb::new_([](double V) { return std::make_shared<ObservableExample>(V); }), "v"_a = 0);
    c.def("add_observer", &ObservableExample::add_observer, "obs"_a, doc("add_observer"));
    c.def("remove_observer", &ObservableExample::remove_observer, "obs"_a, doc("remove_observer"));
    c.def_prop_rw("value", nb::overload_cast<>(&ObservableExample::value, nb::const_), [](ObservableExample& self, const double& v) { self.value(v); }, doc("value"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<ObservableExample>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::ObserverExample");
    nb::class_<ObserverExample, Observer<ObservableExample>> c(m, "ObserverExample", doc());
    c.def(nb::new_([](const std::string & Name) { return std::make_shared<ObserverExample>(Name); }), "name"_a = "");
    c.def(nb::new_([](const std::string & Name, const std::shared_ptr<ObservableExample> & Obj) { return std::make_shared<ObserverExample>(Name, Obj); }), "name"_a, "obj"_a);
    c.def("notify_update", &ObserverExample::notify_update, "obj"_a, doc("notify_update"));
    c.def_prop_ro("name", nb::overload_cast<>(&ObserverExample::name, nb::const_), doc("name"));
    c.def_prop_ro("notify_count", nb::overload_cast<>(&ObserverExample::notify_count, nb::const_), doc("notify_count"));
    c.def_prop_ro("last_value", nb::overload_cast<>(&ObserverExample::last_value, nb::const_), doc("last_value"));
    c.def_prop_ro("add_count", nb::overload_cast<>(&ObserverExample::add_count, nb::const_), doc("add_count"));
    c.def_prop_ro("remove_count", nb::overload_cast<>(&ObserverExample::remove_count, nb::const_), doc("remove_count"));
    c.def_prop_ro("observed", nb::overload_cast<>(&ObserverExample::observed, nb::const_), doc("observed"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<ObserverExample>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::CacheExample");
    nb::class_<CacheExample, CacheInvalidatedObserver> c(m, "CacheExample", doc());
    c.def(nb::new_([](const std::shared_ptr<ObservableExample> & Obj) { return std::make_shared<CacheExample>(Obj); }), "obj"_a);
    c.def_prop_ro("value", nb::overload_cast<>(&CacheExample::value, nb::const_), doc("value"));
    c.def_prop_ro("recompute_count", nb::overload_cast<>(&CacheExample::recompute_count, nb::const_), doc("recompute_count"));
    c.def_prop_ro("observed", nb::overload_cast<>(&CacheExample::observed, nb::const_), doc("observed"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<CacheExample>();
  }
}
