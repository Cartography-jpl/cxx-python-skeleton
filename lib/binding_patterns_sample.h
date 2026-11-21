#pragma once
#include "printable.h"
#include "skeleton_exception.h"
#include <blitz/array.h>
#include <array>
#include <complex>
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
/****************************************************************/ /**
  Arrays whose elements numpy can't hold (geocal's
  std::array<AutoDerivative<double>, 3> and
  blitz::Array<AutoDerivative<double>, N>): python tuples (nested for
  rank > 1) of the bound objects, and any sequence in. And a complex
  blitz array (a numpy complex array).

  Thread safety: only static functions, all thread safe.
*******************************************************************/

class ArrayOfObjectSample {
public:
  //-----------------------------------------------------------------------
  /// Three objects with the values V, V + 1, V + 2.
  //-----------------------------------------------------------------------

  static std::array<OperatorEnumSample, 3> make3(double V)
  {
    return {OperatorEnumSample(V), OperatorEnumSample(V + 1),
            OperatorEnumSample(V + 2)};
  }

  //-----------------------------------------------------------------------
  /// The sum of the values.
  //-----------------------------------------------------------------------

  static double sum3(const std::array<OperatorEnumSample, 3>& A)
  {
    return A[0].value() + A[1].value() + A[2].value();
  }

  //-----------------------------------------------------------------------
  /// A Nrow x Ncol array, element (i, j) with the value 10 * i + j.
  //-----------------------------------------------------------------------

  static blitz::Array<OperatorEnumSample, 2> make2d(int Nrow, int Ncol)
  {
    // Blitz would try an allocation of a negative size (found by
    // script/bug_hunt).
    range_min_check(Nrow, 0);
    range_min_check(Ncol, 0);
    blitz::Array<OperatorEnumSample, 2> res(Nrow, Ncol);
    for(int i = 0; i < Nrow; ++i)
      for(int j = 0; j < Ncol; ++j)
        res(i, j) = OperatorEnumSample(10.0 * i + j);
    return res;
  }

  //-----------------------------------------------------------------------
  /// The sum of the values, times 1000 plus the number of rows (so the
  /// shape is checked too).
  //-----------------------------------------------------------------------

  static double sum2d(const blitz::Array<OperatorEnumSample, 2>& A)
  {
    double res = 0;
    for(int i = 0; i < A.rows(); ++i)
      for(int j = 0; j < A.cols(); ++j)
        res += A(i, j).value();
    return res * 1000 + A.rows();
  }

  //-----------------------------------------------------------------------
  /// A complex array (numpy complex128), and the sum of one.
  //-----------------------------------------------------------------------

  static blitz::Array<std::complex<double>, 1> complex_array()
  {
    blitz::Array<std::complex<double>, 1> res(2);
    res(0) = std::complex<double>(1, 2);
    res(1) = std::complex<double>(3, -1);
    return res;
  }
  static std::complex<double>
  complex_sum(const blitz::Array<std::complex<double>, 1>& A)
  {
    return blitz::sum(A);
  }
};

/****************************************************************/ /**
  A class with two Printable bases (geocal's IgcMapProjected): its
  print_to_string is ambiguous in C++, so the binding names one base
  (cxx_python_rules_nb::printable_via).

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/

class TwoPrintableSample : public OperatorEnumSample,
                           public PairSample<double, int> {
public:
  explicit TwoPrintableSample(double V)
    : OperatorEnumSample(V), PairSample<double, int>(V, 1)
  {
  }
  void print(std::ostream& Os) const override
  {
    Os << "TwoPrintableSample(" << value() << ")";
  }
};
}
