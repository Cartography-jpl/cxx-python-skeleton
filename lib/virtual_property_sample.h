#pragma once
#include "printable.h"

namespace Skeleton {
/****************************************************************/ /**
  Virtual properties a python subclass overrides through _v_NAME
  (framework_prototype_plan.md P6 item 4), the three forms framework's
  .i files have:

  * ShapeLike::num_channels is pure (%python_attribute_abstract,
    framework's _v_num_channels): a python subclass must define
    _v_num_channels, else using it raises.
  * FixedShape::num_channels implements it (%python_attribute_derived
    below an abstract one): a python subclass of FixedShape that doesn't
    override gets the C++ implementation, not a pure virtual error.
  * SizedLike::size is virtual with an implementation, and no base
    declares it (%python_attribute_derived on its own).

  Python reads them as properties (num_channels, size), which call
  self._v_NAME(), so an override in python is used by the property and
  by C++ alike.

  Thread safety: as for a standard library type.
*******************************************************************/

class ShapeLike : public Printable<ShapeLike> {
public:
  //-----------------------------------------------------------------------
  /// Number of channels.
  //-----------------------------------------------------------------------

  virtual int num_channels() const = 0;

  //-----------------------------------------------------------------------
  /// Twice num_channels(), C++ calling the virtual function.
  //-----------------------------------------------------------------------

  int twice_channels() const { return 2 * num_channels(); }
  virtual void print(std::ostream& Os) const { Os << "ShapeLike"; }
private:
  SKELETON_SERIALIZABLE();
};

class FixedShape : public ShapeLike {
public:
  FixedShape() = default;

  //-----------------------------------------------------------------------
  /// Three channels.
  //-----------------------------------------------------------------------

  int num_channels() const override { return 3; }
  void print(std::ostream& Os) const override { Os << "FixedShape"; }
private:
  SKELETON_SERIALIZABLE();
};

class SizedLike : public Printable<SizedLike> {
public:
  SizedLike() = default;

  //-----------------------------------------------------------------------
  /// The size, 1.5 here.
  //-----------------------------------------------------------------------

  virtual double size() const { return 1.5; }

  //-----------------------------------------------------------------------
  /// Twice size(), C++ calling the virtual function.
  //-----------------------------------------------------------------------

  double twice_size() const { return 2 * size(); }
  virtual void print(std::ostream& Os) const { Os << "SizedLike"; }
private:
  SKELETON_SERIALIZABLE();
};
}

SKELETON_EXPORT_KEY(ShapeLike);
SKELETON_EXPORT_KEY(FixedShape);
SKELETON_EXPORT_KEY(SizedLike);
