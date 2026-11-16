#pragma once
#include "printable.h"
#include <cstdint>
#include <memory>
#include <string>

namespace Skeleton {
/****************************************************************/ /**
  Patterns a project's SWIG .i files have that the other samples
  don't, bound as hand-written nanobind code would bind them (and as
  cxx_python_rules/nanobind/i_to_nanobind.py writes them): enums in a
  class (a named one and an anonymous one), a method that has another
  name in python (SWIG's %rename), and operators.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/

class OperatorEnumSample : public Printable<OperatorEnumSample> {
public:
  /// A named enum: in python a nanobind enum, whose values are also
  /// attributes of the class (OperatorEnumSample.READ), as SWIG had them.
  enum access_type : std::uint8_t { READ, WRITE, UPDATE };
  /// An anonymous enum: in python int constants of the class.
  enum : std::uint8_t { CLEAR = 0, SHADOW = 1, CLOUDY = 2 };

  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------

  explicit OperatorEnumSample(double V = 0, access_type Access = READ)
    : v_(V), access_(Access)
  {
  }
  ~OperatorEnumSample() override = default;
  OperatorEnumSample(const OperatorEnumSample&) = default;
  OperatorEnumSample(OperatorEnumSample&&) = default;
  OperatorEnumSample& operator=(const OperatorEnumSample&) = default;
  OperatorEnumSample& operator=(OperatorEnumSample&&) = default;

  /// The value.
  double value() const { return v_; }
  /// The access type given to the constructor.
  access_type access() const { return access_; }

  //-----------------------------------------------------------------------
  /// Add V to the value. Called append in python (as with SWIG's
  /// %rename(append) push_back).
  //-----------------------------------------------------------------------

  void push_back(double V) { v_ += V; }

  /// Equal values (python ==).
  bool operator==(const OperatorEnumSample& V) const { return v_ == V.v_; }
  /// Smaller value (python <).
  bool operator<(const OperatorEnumSample& V) const { return v_ < V.v_; }
  /// Add (python +=, which keeps the object).
  OperatorEnumSample& operator+=(const OperatorEnumSample& V)
  {
    v_ += V.v_;
    return *this;
  }
  /// Add (python +=, which keeps the object).
  OperatorEnumSample& operator+=(double V)
  {
    v_ += V;
    return *this;
  }
  /// The negative (python unary -).
  OperatorEnumSample operator-() const
  {
    return OperatorEnumSample(-v_, access_);
  }
  /// The value times X (python call).
  double operator()(double X) const { return v_ * X; }

  virtual void print(std::ostream& Os) const
  {
    Os << "OperatorEnumSample(" << v_ << ")";
  }
private:
  double v_;
  access_type access_;
};

/****************************************************************/ /**
  A class template with two parameters, bound for two pairs of types
  (SWIG's %template(PairSample_double_int) PairSample<double, int>).

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/

template<class A, class B>
class PairSample : public Printable<PairSample<A, B>> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------

  PairSample(A X, B Y) : x_(std::move(X)), y_(std::move(Y)) {}
  /// The first value.
  const A& first() const { return x_; }
  /// The second value.
  const B& second() const { return y_; }
  virtual void print(std::ostream& Os) const
  {
    Os << "PairSample(" << x_ << ", " << y_ << ")";
  }
private:
  A x_;
  B y_;
};
}
