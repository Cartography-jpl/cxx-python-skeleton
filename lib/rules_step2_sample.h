#pragma once
#include "generic_object.h"
#include <blitz/array.h>
#include <memory>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  An abstract value class: an argument of this type goes to a python
  override as a copy of its dynamic type (CXX_PYTHON_RULES_VALUE_HIERARCHY
  in skeleton_nb_opaque.h; geocal's GroundCoordinate, code quality review
  CR7). See ValueUser.

  Thread safety: as for a standard library type.
*******************************************************************/

class ValueBase : public GenericObject {
public:
  ~ValueBase() override = default;
  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------
  virtual double value() const = 0;
};

/****************************************************************/ /**
  A copyable ValueBase.
*******************************************************************/

class ValueA : public ValueBase {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ValueA(double V = 0) : v_(V) {}
  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------
  double value() const override { return v_; }
  //-----------------------------------------------------------------------
  /// Set the value.
  //-----------------------------------------------------------------------
  void set_value(double V) { v_ = V; }
private:
  double v_;
};

/****************************************************************/ /**
  A class with a virtual function python can override, taking a
  ValueBase, and C++ callers of it. call_three changes one ValueA between
  its three calls, as geocal's image_coordinate_jac_cf_fd moves one
  point: a python override that keeps its argument must get a copy.
  Also the list argument of the None rule (geocal review BA6).
*******************************************************************/

class ValueUser : public GenericObject {
public:
  ~ValueUser() override = default;
  //-----------------------------------------------------------------------
  /// Use a value; the C++ version returns it.
  //-----------------------------------------------------------------------
  virtual double use(const ValueBase& V) const { return V.value(); }
  //-----------------------------------------------------------------------
  /// Call use() three times with one ValueA, 1, 2 then 3.
  //-----------------------------------------------------------------------
  double call_three() const
  {
    ValueA a(1);
    double res = use(a);
    a.set_value(2);
    res += use(a);
    a.set_value(3);
    res += use(a);
    return res;
  }
  //-----------------------------------------------------------------------
  /// Call use() with V.
  //-----------------------------------------------------------------------
  double call_with(const ValueBase& V) const { return use(V); }
  //-----------------------------------------------------------------------
  /// The number of non-null pointers in V (bound twice: refusing None in
  /// the list, and with the argument declared .none(), taking it).
  //-----------------------------------------------------------------------
  static int count_non_null(const std::vector<std::shared_ptr<ValueA>>& V)
  {
    int res = 0;
    for(const auto& v : V)
      if(v)
        ++res;
    return res;
  }
};

/****************************************************************/ /**
  A member array returned by value (geocal review BA8): python gets a
  copy, not a view of the member that changes with the object.
*******************************************************************/

class MemberArraySample : public GenericObject {
public:
  //-----------------------------------------------------------------------
  /// Constructor, the values 1, 2, 3.
  //-----------------------------------------------------------------------
  MemberArraySample() : a_(3) { a_ = 1, 2, 3; }
  //-----------------------------------------------------------------------
  /// The member, by value (blitz shares its memory with the member).
  //-----------------------------------------------------------------------
  blitz::Array<double, 1> values() const { return a_; }
  //-----------------------------------------------------------------------
  /// Scale the member in place.
  //-----------------------------------------------------------------------
  void scale(double S) { a_ *= S; }
  //-----------------------------------------------------------------------
  /// A new array, twice the member (one reference: not copied again).
  //-----------------------------------------------------------------------
  blitz::Array<double, 1> doubled() const
  {
    blitz::Array<double, 1> res(a_.shape());
    res = a_ * 2;
    return res;
  }
private:
  blitz::Array<double, 1> a_;
};
}
