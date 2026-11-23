#pragma once
#include "auto_derivative_like.h"
#include "printable.h"
#include <blitz/array.h>

namespace Skeleton {
/****************************************************************/ /**
  A class template over the rank, like framework's ArrayAd<T, D>
  (framework_prototype_plan.md P7 item 1): a value array and its
  jacobian (one more rank, the derivatives). Bound from one function
  template as ArrayAdLike_double_1 ... ArrayAdLike_double_4, framework's
  python names; pickled; returned from a method of another class.

  Thread safety: as for a standard library type.
*******************************************************************/

template<class T, int D>
class ArrayAdLike : public Printable<ArrayAdLike<T, D>> {
public:
  ArrayAdLike() = default;

  //-----------------------------------------------------------------------
  /// Value Val, with Nvar derivatives, all 0.
  //-----------------------------------------------------------------------

  ArrayAdLike(const blitz::Array<T, D>& Val, int Nvar)
    : value_(Val.copy()), jacobian_(jac_shape(Val.shape(), Nvar))
  {
    jacobian_ = 0;
  }

  const blitz::Array<T, D>& value() const { return value_; }
  const blitz::Array<T, D + 1>& jacobian() const { return jacobian_; }
  int number_variable() const { return jacobian_.extent(D); }
  int rows() const { return value_.extent(0); }

  //-----------------------------------------------------------------------
  /// Element I of a rank 1 array as a value and gradient.
  //-----------------------------------------------------------------------

  AutoDerivativeLike element(int I) const
    requires(D == 1)
  {
    return {value_(I), jacobian_(I, blitz::Range::all())};
  }

  //-----------------------------------------------------------------------
  /// Set the derivative of element I (rank 1) with respect to variable
  /// J.
  //-----------------------------------------------------------------------

  void set_derivative(int I, int J, T V)
    requires(D == 1)
  {
    jacobian_(I, J) = V;
  }
  virtual void print(std::ostream& Os) const
  {
    Os << "ArrayAdLike<" << D << ">";
  }
private:
  static blitz::TinyVector<int, D + 1>
  jac_shape(const blitz::TinyVector<int, D>& S, int Nvar)
  {
    blitz::TinyVector<int, D + 1> r;
    for(unsigned i = 0; i < static_cast<unsigned>(D); ++i)
      r(i) = S(i);
    r(static_cast<unsigned>(D)) = Nvar;
    return r;
  }
  blitz::Array<T, D> value_;
  blitz::Array<T, D + 1> jacobian_;
  SKELETON_SERIALIZABLE();
};

//-----------------------------------------------------------------------
/// A class that returns the template's instances (framework's classes
/// returning ArrayAd<double, 1> from methods), and takes arrays of the
/// value and gradient type (blitz::Array<AutoDerivativeLike, 1>, P7
/// item 2).
//-----------------------------------------------------------------------

class ArrayAdUser : public Printable<ArrayAdUser> {
public:
  //-----------------------------------------------------------------------
  /// N values 0, 1, ..., with Nvar derivatives: d value(i) / d x(i % Nvar)
  /// is 1.
  //-----------------------------------------------------------------------

  static ArrayAdLike<double, 1> ramp(int N, int Nvar);
  static ArrayAdLike<double, 2> grid(int Rows, int Cols, int Nvar);

  //-----------------------------------------------------------------------
  /// The sum of the values and of the gradients.
  //-----------------------------------------------------------------------

  static AutoDerivativeLike sum(const blitz::Array<AutoDerivativeLike, 1>& A);

  //-----------------------------------------------------------------------
  /// N elements, value i, gradient (i, -i).
  //-----------------------------------------------------------------------

  static blitz::Array<AutoDerivativeLike, 1> make(int N);
  virtual void print(std::ostream& Os) const { Os << "ArrayAdUser"; }
};
}

// The instances, by alias (a macro argument can't have the comma).
namespace Skeleton {
using ArrayAdLike_double_1 = ArrayAdLike<double, 1>;
using ArrayAdLike_double_2 = ArrayAdLike<double, 2>;
using ArrayAdLike_double_3 = ArrayAdLike<double, 3>;
using ArrayAdLike_double_4 = ArrayAdLike<double, 4>;
}
SKELETON_EXPORT_KEY(ArrayAdLike_double_1);
SKELETON_EXPORT_KEY(ArrayAdLike_double_2);
SKELETON_EXPORT_KEY(ArrayAdLike_double_3);
SKELETON_EXPORT_KEY(ArrayAdLike_double_4);
