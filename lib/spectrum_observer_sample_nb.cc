// Python bindings for spectrum_observer_sample.h: Observer<T> and
// Observable<T> for a T that is a value, a std::shared_ptr and an opaque
// std::vector of them (framework_prototype_plan.md P6 item 1), with the
// function templates of observer_nb.h.
#include "observer_nb.h"
#include "spectrum_observer_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_spectrum_observer_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SpectrumLike");
    nb::class_<SpectrumLike> c(m, "SpectrumLike", doc(), nb::dynamic_attr(),
                               nb::is_weak_referenceable());
    c.def(nb::new_([](const std::string& Name) {
            return std::make_shared<SpectrumLike>(Name);
          }),
          "Name"_a);
    c.def_prop_ro("name", &SpectrumLike::name, doc("name"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<SpectrumLike>();
  }
  cxx_python_rules_nb::unhashable(nb::bind_vector<SpectrumLikeVector>(
      m, "Vector_SpectrumLike", nb::dynamic_attr(),
      nb::is_weak_referenceable()));
  nb_observer::bind_observable<SpectrumLikePtr>(m, "ObservableSpectrumLikePtr",
                                                "Skeleton::Observable");
  nb_observer::bind_observer<SpectrumLikePtr>(m, "ObserverSpectrumLikePtr",
                                              "Skeleton::Observer");
  nb_observer::bind_observable<SpectrumLikeVector>(
      m, "ObservableSpectrumLikeVector", "Skeleton::Observable");
  nb_observer::bind_observer<SpectrumLikeVector>(
      m, "ObserverSpectrumLikeVector", "Skeleton::Observer");
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SpectrumSource");
    // Observable<SpectrumLikePtr> isn't at offset 0 (Printable is first),
    // so it isn't the nanobind base: its methods are bound here.
    nb::class_<SpectrumSource> c(m, "SpectrumSource", doc(), nb::dynamic_attr(),
                                 nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<SpectrumSource>(); }));
    nb_observer::bind_observable_methods<SpectrumLikePtr>(
        c, "Skeleton::Observable");
    c.def("produce", &SpectrumSource::produce, "Name"_a, doc("produce"));
    c.def_prop_ro("last", &SpectrumSource::last, doc("last"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<SpectrumSource>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::SpectrumListSource");
    nb::class_<SpectrumListSource> c(m, "SpectrumListSource", doc(),
                                     nb::dynamic_attr(),
                                     nb::is_weak_referenceable());
    c.def(nb::new_([]() { return std::make_shared<SpectrumListSource>(); }));
    nb_observer::bind_observable_methods<SpectrumLikeVector>(
        c, "Skeleton::Observable");
    // The vector the observers were given (it is the source's own).
    c.def("produce", &SpectrumListSource::produce, "Names"_a,
          nb::rv_policy::reference_internal, doc("produce"));
    c.def_prop_ro("last", &SpectrumListSource::last,
                  nb::rv_policy::reference_internal, doc("last"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<SpectrumListSource>();
  }
}
