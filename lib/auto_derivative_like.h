#pragma once
#include "printable.h"
#include <blitz/array.h>

namespace Skeleton {
/****************************************************************/ /**
  A value and its gradient, the shape of framework's and geocal's
  AutoDerivative<double>: a double and a blitz::Array<double, 1>. It is
  an element type of a serialized blitz::Array (a class one, listed in
  skeleton_blitz_serialize_types.h), written element by element with
  the same element names as framework's ("val", "grad").

  Copies are deep: a copy has its own gradient. Blitz arrays share
  their data when copy constructed and copy elements when assigned, so
  the memberwise copies of a class with a blitz member make a swap or a
  sort duplicate values. This class writes its copy constructor and
  assignment, and has no move operations (a move copies), so
  std::swap and std::sort are correct.

  Thread safety: as for a standard library type: const member functions
  can be called from several threads at once; anything else needs
  exclusive access.
*******************************************************************/
// Copy without move on purpose (a move copies; see the comment above).
// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class AutoDerivativeLike : public Printable<AutoDerivativeLike> {
public:
  AutoDerivativeLike() = default;

  //-----------------------------------------------------------------------
  /// Value and gradient (the gradient is copied).
  //-----------------------------------------------------------------------

  AutoDerivativeLike(double Value, const blitz::Array<double, 1>& Gradient)
    : value_(Value), gradient_(Gradient.copy())
  {
  }

  AutoDerivativeLike(const AutoDerivativeLike& V)
    : GenericObject(V), Printable<AutoDerivativeLike>(V), value_(V.value_),
      gradient_(V.gradient_.copy())
  {
  }

  AutoDerivativeLike& operator=(const AutoDerivativeLike& V)
  {
    if(this != &V) {
      value_ = V.value_;
      gradient_.reference(V.gradient_.copy());
    }
    return *this;
  }

  ~AutoDerivativeLike() override = default;

  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------

  double value() const { return value_; }

  //-----------------------------------------------------------------------
  /// The gradient (shares this object's data).
  //-----------------------------------------------------------------------

  const blitz::Array<double, 1>& gradient() const { return gradient_; }

  //-----------------------------------------------------------------------
  /// The size of the gradient.
  //-----------------------------------------------------------------------

  int number_variable() const { return gradient_.rows(); }

  //-----------------------------------------------------------------------
  /// Equal value and gradient.
  //-----------------------------------------------------------------------

  bool operator==(const AutoDerivativeLike& V) const
  {
    return value_ == V.value_ && gradient_.rows() == V.gradient_.rows() &&
           blitz::all(gradient_ == V.gradient_);
  }

  virtual void print(std::ostream& Os) const;
private:
  double value_ = 0;
  blitz::Array<double, 1> gradient_;
  SKELETON_SERIALIZABLE();
};
}

SKELETON_EXPORT_KEY(AutoDerivativeLike);
