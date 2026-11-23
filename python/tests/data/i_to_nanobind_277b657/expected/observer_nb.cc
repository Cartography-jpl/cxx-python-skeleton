// Python bindings for observer.h (converted from observer.i by
// cxx_python_rules/nanobind/i_to_nanobind.py).
#include "nb_opaque.h"
#include "observer.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
class PyCacheInvalidatedObserver : public CacheInvalidatedObserver {
public:
  NB_TRAMPOLINE(CacheInvalidatedObserver);
  void invalidate_cache() override { NB_OVERRIDE_NAME("invalidate_cache", invalidate_cache); }
  bool cache_valid_flag() const override { NB_OVERRIDE_NAME("_v_cache_valid_flag", cache_valid_flag); }
  void cache_valid_flag(bool V) override { NB_OVERRIDE_NAME("_v_cache_valid_flag", cache_valid_flag, V); }
};
}

void init_observer(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::CacheInvalidatedObserver");
    nb::class_<CacheInvalidatedObserver, PyCacheInvalidatedObserver> c(m, "CacheInvalidatedObserver", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
    c.def(nb::init<>());
    c.def("invalidate_cache", [](CacheInvalidatedObserver& self) -> decltype(auto) {  if(dynamic_cast<PyCacheInvalidatedObserver*>(&self)) return self.CacheInvalidatedObserver::invalidate_cache(); return self.invalidate_cache(); }, doc("invalidate_cache"));
    c.def("_v_cache_valid_flag", [](const CacheInvalidatedObserver& self) -> decltype(auto) { if(dynamic_cast<const PyCacheInvalidatedObserver*>(&self)) return self.CacheInvalidatedObserver::cache_valid_flag(); return self.cache_valid_flag(); });
    c.def("_v_cache_valid_flag", [](CacheInvalidatedObserver& self, const bool& v) { if(dynamic_cast<PyCacheInvalidatedObserver*>(&self)) self.CacheInvalidatedObserver::cache_valid_flag(v); else self.cache_valid_flag(v); }, "V"_a);
    c.def_prop_rw("cache_valid_flag", [](nb::handle self) { return self.attr("_v_cache_valid_flag")(); }, [](nb::handle self, nb::handle v) { self.attr("_v_cache_valid_flag")(v); }, doc("cache_valid_flag"));
    cxx_python_rules_nb::register_type<CacheInvalidatedObserver>();
    cxx_python_rules_nb::register_alias<PyCacheInvalidatedObserver, CacheInvalidatedObserver>();
  }
}
