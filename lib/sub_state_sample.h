#pragma once
#include "printable.h"
#include <string>
#include <utility>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  The shape of framework's SubStateVectorArray<T> and its directors
  (framework_prototype_plan.md P6 item 2): a class template with virtual
  functions, SubStateLike<Base>, that adds a state to an interface Base,
  bound from one function template for two Base; python subclasses an
  instance directly (framework's SubStateVectorArray<InstrumentCorrection>)
  or a class derived from an instance (PressureImpBaseLike, as
  framework's PressureImpBase, TemperatureImpBase and 11 more).

  The bindings are in sub_state_sample_nb.cc: the trampoline of the
  template's virtual functions is a class template on the bound class, so
  a derived director's trampoline reuses it.

  Thread safety: as for a standard library type.
*******************************************************************/

//-----------------------------------------------------------------------
/// An interface, like framework's Pressure.
//-----------------------------------------------------------------------

class PressureLike : public Printable<PressureLike> {
public:
  ~PressureLike() override = default;

  //-----------------------------------------------------------------------
  /// The surface pressure.
  //-----------------------------------------------------------------------

  virtual double surface_pressure() const = 0;
  virtual void print(std::ostream& Os) const { Os << "PressureLike"; }
private:
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// A second interface, like framework's InstrumentCorrection.
//-----------------------------------------------------------------------

class CorrectionLike : public Printable<CorrectionLike> {
public:
  ~CorrectionLike() override = default;

  //-----------------------------------------------------------------------
  /// Apply the correction to a value.
  //-----------------------------------------------------------------------

  virtual double apply_correction(double V) const = 0;
  virtual void print(std::ostream& Os) const { Os << "CorrectionLike"; }
private:
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// Adds a state (coefficients) to the interface Base, with virtual
/// functions a python subclass can override, like framework's
/// SubStateVectorArray<Base>.
//-----------------------------------------------------------------------

template<class Base> class SubStateLike : public Base {
public:
  ~SubStateLike() override = default;

  //-----------------------------------------------------------------------
  /// Number of coefficients.
  //-----------------------------------------------------------------------

  virtual int sub_state_size() const { return static_cast<int>(coeff_.size()); }

  //-----------------------------------------------------------------------
  /// Name of coefficient I.
  //-----------------------------------------------------------------------

  virtual std::string state_name(int I) const
  {
    return "Coefficient " + std::to_string(I);
  }

  //-----------------------------------------------------------------------
  /// Replace the coefficients.
  //-----------------------------------------------------------------------

  virtual void update_sub_state(const std::vector<double>& Coeff)
  {
    coeff_ = Coeff;
  }

  //-----------------------------------------------------------------------
  /// The coefficients.
  //-----------------------------------------------------------------------

  const std::vector<double>& coefficient() const { return coeff_; }

  //-----------------------------------------------------------------------
  /// The names of all the coefficients, from state_name (C++ calling the
  /// virtual function, so a python override is used).
  //-----------------------------------------------------------------------

  std::string state_names() const
  {
    std::string res;
    for(int i = 0; i < sub_state_size(); ++i)
      res += (i ? ", " : "") + state_name(i);
    return res;
  }
  // Public: a trampoline inherits the constructors with their access. The
  // class is abstract anyway (Base's pure virtual function).
  SubStateLike() = default;
  explicit SubStateLike(std::vector<double> Coeff) : coeff_(std::move(Coeff)) {}
private:
  std::vector<double> coeff_;
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// A director class derived from an instance, like framework's
/// PressureImpBase: implements the interface through its own pure
/// virtual function.
//-----------------------------------------------------------------------

class PressureImpBaseLike : public SubStateLike<PressureLike> {
public:
  PressureImpBaseLike() = default;
  explicit PressureImpBaseLike(std::vector<double> Coeff)
    : SubStateLike<PressureLike>(std::move(Coeff))
  {
  }

  //-----------------------------------------------------------------------
  /// calc_surface_pressure() times 100.
  //-----------------------------------------------------------------------

  double surface_pressure() const override
  {
    return 100 * calc_surface_pressure();
  }

  //-----------------------------------------------------------------------
  /// What a subclass computes.
  //-----------------------------------------------------------------------

  virtual double calc_surface_pressure() const = 0;
  void print(std::ostream& Os) const override { Os << "PressureImpBaseLike"; }
private:
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// C++ code using the classes through their bases.
//-----------------------------------------------------------------------

inline std::string pressure_state_names(const SubStateLike<PressureLike>& S)
{
  return S.state_names();
}
inline std::string correction_state_names(const SubStateLike<CorrectionLike>& S)
{
  return S.state_names();
}
inline double surface_pressure_of(const PressureLike& P)
{
  return P.surface_pressure();
}
inline double corrected(const CorrectionLike& C, double V)
{
  return C.apply_correction(V);
}
}

SKELETON_EXPORT_KEY(PressureLike);
SKELETON_EXPORT_KEY(CorrectionLike);
// The instances of the class template, each with a GUID of its own.
SKELETON_EXPORT_KEY2(SubStateLike<Skeleton::PressureLike>,
                     "Skeleton::SubStateLike<PressureLike>");
SKELETON_EXPORT_KEY2(SubStateLike<Skeleton::CorrectionLike>,
                     "Skeleton::SubStateLike<CorrectionLike>");
SKELETON_EXPORT_KEY(PressureImpBaseLike);
