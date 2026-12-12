// Python bindings for sub_state_sample.h: a class template with virtual
// functions bound from one function template for two instances, python
// subclasses of an instance and of a director class derived from one
// (framework_prototype_plan.md P6 item 2; framework's SubStateVectorArray<T>
// and its *ImpBase directors).
//
// The pattern:
// * PySubStateLikeOverrides<B> is the trampoline part for SubStateLike's
//   virtual functions, a class template on the bound class B. For an
//   instance, B is the instance (PySubStateLikeOverrides<SubStateLike<X>>
//   is the whole trampoline); for a derived director, B is that class, and
//   its trampoline derives from PySubStateLikeOverrides<B> and adds the
//   overrides of its own virtual functions (NB_TRAMPOLINE is in the
//   template, so NBBase and nb_trampoline are inherited).
// * It also derives from cxx_python_rules_nb::trampoline_tag, so the
//   template's bound methods can tell any trampoline that has it (the
//   instance's or a derived class's) when a python override calls
//   super(): the C++ implementation is called directly, not the virtual
//   function, which would call the override again.
#include "skeleton_nb_opaque.h"
#include "sub_state_sample.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

namespace {
template<class B>
class PySubStateLikeOverrides : public B,
                                public cxx_python_rules_nb::trampoline_tag {
public:
  NB_TRAMPOLINE(B);
  int sub_state_size() const override
  {
    NB_OVERRIDE_NAME("sub_state_size", sub_state_size);
  }
  std::string state_name(int I) const override
  {
    NB_OVERRIDE_NAME("state_name", state_name, I);
  }
  void update_sub_state(const std::vector<double>& Coeff) override
  {
    NB_OVERRIDE_NAME("update_sub_state", update_sub_state, Coeff);
  }
};

// The instance python subclasses directly (CorrectionLike's pure virtual
// function is the subclass's to define).
class PySubStateLikeCorrection
  : public PySubStateLikeOverrides<SubStateLike<CorrectionLike>> {
public:
  using PySubStateLikeOverrides::PySubStateLikeOverrides;
  PySubStateLikeCorrection() = default;
  double apply_correction(double V) const override
  {
    NB_OVERRIDE_PURE_NAME("apply_correction", apply_correction, V);
  }
};

// The other instance, which python subclasses directly too.
class PySubStateLikePressure
  : public PySubStateLikeOverrides<SubStateLike<PressureLike>> {
public:
  using PySubStateLikeOverrides::PySubStateLikeOverrides;
  PySubStateLikePressure() = default;
  double surface_pressure() const override
  {
    NB_OVERRIDE_PURE_NAME("surface_pressure", surface_pressure);
  }
};

// The derived director: the template's overrides, and its own.
class PyPressureImpBaseLike
  : public PySubStateLikeOverrides<PressureImpBaseLike> {
public:
  using PySubStateLikeOverrides::PySubStateLikeOverrides;
  PyPressureImpBaseLike() = default;
  double calc_surface_pressure() const override
  {
    NB_OVERRIDE_PURE_NAME("calc_surface_pressure", calc_surface_pressure);
  }
  double surface_pressure() const override
  {
    NB_OVERRIDE_NAME("surface_pressure", surface_pressure);
  }
};

//-----------------------------------------------------------------------
// Bind SubStateLike<Base> as Name; Base is bound already (its nanobind
// base). One function template for every instance.
//-----------------------------------------------------------------------

template<class Base, class Py>
void bind_sub_state_like(nb::module_& m, const char* Name, const char* Doc_name)
{
  using S = SubStateLike<Base>;
  const auto doc = cxx_python_rules_nb::docs(Doc_name);
  nb::class_<S, Base, Py> c(m, Name, doc());
  // Abstract (Base's pure virtual function): only a python subclass can
  // be constructed.
  cxx_python_rules_nb::abstract_init<>(c);
  cxx_python_rules_nb::abstract_init<std::vector<double>>(c, "coeff"_a);
  using cxx_python_rules_nb::trampoline_tag;
  c.def(
      "sub_state_size",
      [](const S& self) {
        if(dynamic_cast<const trampoline_tag*>(&self))
          return self.S::sub_state_size();
        return self.sub_state_size();
      },
      doc("sub_state_size"));
  c.def(
      "state_name",
      [](const S& self, int I) {
        if(dynamic_cast<const trampoline_tag*>(&self))
          return self.S::state_name(I);
        return self.state_name(I);
      },
      "i"_a, doc("state_name"));
  c.def(
      "update_sub_state",
      [](S& self, const std::vector<double>& Coeff) {
        if(dynamic_cast<const trampoline_tag*>(&self))
          return self.S::update_sub_state(Coeff);
        return self.update_sub_state(Coeff);
      },
      "coeff"_a, doc("update_sub_state"));
  c.def_prop_ro("coefficient", &S::coefficient, doc("coefficient"));
  c.def("state_names", &S::state_names, doc("state_names"));
  cxx_python_rules_nb::pickle_serialization(c);
  cxx_python_rules_nb::register_type<S>();
  cxx_python_rules_nb::register_alias<Py, S>();
}
}

CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PySubStateLikeCorrection,
                                           SubStateLike<CorrectionLike>,
                                           SubStateLike_CorrectionLike)
CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PySubStateLikePressure,
                                           SubStateLike<PressureLike>,
                                           SubStateLike_PressureLike)
CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(PyPressureImpBaseLike,
                                           PressureImpBaseLike,
                                           PressureImpBaseLike)

void init_sub_state_sample(nb::module_& m)
{
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::PressureLike");
    nb::class_<PressureLike> c(m, "PressureLike", doc(), nb::dynamic_attr(),
                               nb::is_weak_referenceable());
    c.def("surface_pressure", &PressureLike::surface_pressure,
          doc("surface_pressure"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<PressureLike>();
  }
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::CorrectionLike");
    nb::class_<CorrectionLike> c(m, "CorrectionLike", doc(), nb::dynamic_attr(),
                                 nb::is_weak_referenceable());
    c.def("apply_correction", &CorrectionLike::apply_correction, "v"_a,
          doc("apply_correction"));
    cxx_python_rules_nb::printable(c);
    cxx_python_rules_nb::register_type<CorrectionLike>();
  }
  // Each instance with its own trampoline; SubStateLike<PressureLike> is
  // also the nanobind base of PressureImpBaseLike.
  bind_sub_state_like<PressureLike, PySubStateLikePressure>(
      m, "SubStateLike_PressureLike", "Skeleton::SubStateLike");
  bind_sub_state_like<CorrectionLike, PySubStateLikeCorrection>(
      m, "SubStateLike_CorrectionLike", "Skeleton::SubStateLike");
  {
    const auto doc = cxx_python_rules_nb::docs("Skeleton::PressureImpBaseLike");
    nb::class_<PressureImpBaseLike, SubStateLike<PressureLike>,
               PyPressureImpBaseLike>
        c(m, "PressureImpBaseLike", doc());
    cxx_python_rules_nb::abstract_init<>(c);
    cxx_python_rules_nb::abstract_init<std::vector<double>>(c, "coeff"_a);
    using cxx_python_rules_nb::trampoline_tag;
    c.def(
        "surface_pressure",
        [](const PressureImpBaseLike& self) {
          if(dynamic_cast<const trampoline_tag*>(&self))
            return self.PressureImpBaseLike::surface_pressure();
          return self.surface_pressure();
        },
        doc("surface_pressure"));
    c.def("calc_surface_pressure", &PressureImpBaseLike::calc_surface_pressure,
          doc("calc_surface_pressure"));
    cxx_python_rules_nb::pickle_serialization(c);
    cxx_python_rules_nb::register_type<PressureImpBaseLike>();
    cxx_python_rules_nb::register_alias<PyPressureImpBaseLike,
                                        PressureImpBaseLike>();
  }
  m.def("pressure_state_names", &pressure_state_names, "s"_a,
        cxx_python_rules_nb::doc("Skeleton::pressure_state_names"));
  m.def("correction_state_names", &correction_state_names, "s"_a,
        cxx_python_rules_nb::doc("Skeleton::correction_state_names"));
  m.def("surface_pressure_of", &surface_pressure_of, "p"_a,
        cxx_python_rules_nb::doc("Skeleton::surface_pressure_of"));
  m.def("corrected", &corrected, "c"_a, "v"_a,
        cxx_python_rules_nb::doc("Skeleton::corrected"));
}
