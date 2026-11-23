#pragma once
#include "printable.h"
#include "binding_patterns_sample.h"
#include <blitz/array.h>
#include <string>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  Virtual functions whose python override changes an argument in place
  (framework_prototype_plan.md P6 item 5), the forms framework has:
  pure with a bound reference argument (apply_effect, framework's
  SpectrumEffect::apply_effect(Spectrum&, const ForwardModelSpectralGrid&)),
  several arguments (extend, framework's high_res_extension(int,
  DoubleWithUnit&)), and a non-const reference to a type that isn't bound
  (fill with a blitz::Array, add_names with a std::vector<std::string>;
  framework's state_vector_name(const StateVector&,
  blitz::Array<std::string, 1>&)). C++ sees the change.

  Thread safety: as for a standard library type.
*******************************************************************/

//-----------------------------------------------------------------------
/// A bound value class, like framework's Spectrum.
//-----------------------------------------------------------------------

class SpectrumValue : public Printable<SpectrumValue> {
public:
  explicit SpectrumValue(double V) : value_(V) {}
  double value() const { return value_; }
  void value(double V) { value_ = V; }
  virtual void print(std::ostream& Os) const { Os << "SpectrumValue"; }
private:
  double value_;
};

//-----------------------------------------------------------------------
/// A bound class passed by const reference, like framework's
/// ForwardModelSpectralGrid.
//-----------------------------------------------------------------------

class GridLike : public Printable<GridLike> {
public:
  explicit GridLike(int N) : n_(N) {}
  int n() const { return n_; }
  virtual void print(std::ostream& Os) const { Os << "GridLike"; }
private:
  int n_;
};

class EffectLike : public Printable<EffectLike> {
public:
  EffectLike() = default;

  //-----------------------------------------------------------------------
  /// Change Spec for the grid G.
  //-----------------------------------------------------------------------

  virtual void apply_effect(SpectrumValue& Spec, const GridLike& G) const = 0;

  //-----------------------------------------------------------------------
  /// Multiply Spec by N.
  //-----------------------------------------------------------------------

  virtual void extend(int N, SpectrumValue& Spec) const
  {
    Spec.value(N * Spec.value());
  }

  //-----------------------------------------------------------------------
  /// Fill A with 1.
  //-----------------------------------------------------------------------

  virtual void fill(blitz::Array<double, 1>& A) const { A = 1; }

  //-----------------------------------------------------------------------
  /// Add a name to Names.
  //-----------------------------------------------------------------------

  virtual void add_names(std::vector<std::string>& Names) const
  {
    Names.emplace_back("cpp");
  }

  //-----------------------------------------------------------------------
  /// Fill in the names of a state vector, like framework's
  /// state_vector_name_sub(blitz::Array<std::string, 1>&): this one writes
  /// "cpp<i>" into each.
  //-----------------------------------------------------------------------

  virtual void state_vector_name(blitz::Array<std::string, 1>& Names) const
  {
    for(int i = 0; i < Names.rows(); ++i)
      Names(i) = "cpp" + std::to_string(i);
  }

  //-----------------------------------------------------------------------
  /// N names from state_vector_name (C++ caller).
  //-----------------------------------------------------------------------

  blitz::Array<std::string, 1> state_names(int N) const
  {
    blitz::Array<std::string, 1> res(N);
    state_vector_name(res);
    return res;
  }

  //-----------------------------------------------------------------------
  /// A string array returned by value and taken by const reference.
  //-----------------------------------------------------------------------

  static blitz::Array<std::string, 2> name_grid(int Rows, int Cols)
  {
    blitz::Array<std::string, 2> res(Rows, Cols);
    for(int i = 0; i < Rows; ++i)
      for(int j = 0; j < Cols; ++j)
        res(i, j) = std::to_string(i) + std::to_string(j);
    return res;
  }
  static std::string joined(const blitz::Array<std::string, 1>& Names)
  {
    std::string res;
    for(int i = 0; i < Names.rows(); ++i)
      res += (i ? "," : "") + Names(i);
    return res;
  }

  //-----------------------------------------------------------------------
  /// C++ callers: what the functions did to their argument.
  //-----------------------------------------------------------------------

  double applied(double V, int N) const
  {
    SpectrumValue s(V);
    apply_effect(s, GridLike(N));
    return s.value();
  }
  double extended(int N, double V) const
  {
    SpectrumValue s(V);
    extend(N, s);
    return s.value();
  }
  blitz::Array<double, 1> filled(int N) const
  {
    blitz::Array<double, 1> a(N);
    a = 0;
    fill(a);
    return a;
  }
  std::vector<std::string> names() const
  {
    std::vector<std::string> res{"first"};
    add_names(res);
    return res;
  }
  virtual void print(std::ostream& Os) const { Os << "EffectLike"; }
};

/****************************************************************/ /**
  A serialized class holding a class-scope enum of another class, and
  bound in another file than the enum (framework_prototype_plan.md P6
  item 6; framework's 14 class-scope enums, used as
  rf.AbscoAer.THROW_ERROR_IF_NOT_ON_WN_GRID).

  Thread safety: as for a standard library type.
*******************************************************************/

class AccessHolder : public Printable<AccessHolder> {
public:
  explicit AccessHolder(OperatorEnumSample::access_type Access)
    : access_(Access)
  {
  }
  OperatorEnumSample::access_type access() const { return access_; }
  bool is_write() const { return access_ == OperatorEnumSample::WRITE; }
  virtual void print(std::ostream& Os) const { Os << "AccessHolder"; }
private:
  AccessHolder() = default;
  OperatorEnumSample::access_type access_ = OperatorEnumSample::READ;
  SKELETON_SERIALIZABLE();
};
}

SKELETON_EXPORT_KEY(AccessHolder);
