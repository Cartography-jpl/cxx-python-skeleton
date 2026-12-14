#pragma once
#include "printable.h"
#include "value_type.h"
#include <blitz/array.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  A value type that isn't a GenericObject (value_type.h): the pattern of
  geocal's Time and ImageCoordinate as plain classes. 16 bytes, no
  vtable. Python gets a copy whenever one crosses from C++
  (python/tests/unit/value_type_sample_test.py).

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyValue : public PrintableValue<ToyValue> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  ToyValue(double Line = 0, double Sample = 0) : line(Line), sample(Sample)
  {
  }
  bool operator==(const ToyValue&) const = default;
  void print(std::ostream& Os) const
  {
    Os << "ToyValue: (" << line << ", " << sample << ")";
  }
  //-----------------------------------------------------------------------
  /// Line.
  //-----------------------------------------------------------------------
  double line;
  //-----------------------------------------------------------------------
  /// Sample.
  //-----------------------------------------------------------------------
  double sample;
private:
  SKELETON_SERIALIZABLE();
};

template<> struct is_value_type<ToyValue> : std::true_type {};

/****************************************************************/ /**
  A value hierarchy (framework's Spectrum and NamedSpectrum): the root
  has a virtual print and destructor, so a ToyNamedQuantity given to
  python through a reference to a ToyQuantity is copied as a
  ToyNamedQuantity. Not a GenericObject, so 16 bytes (the vtable pointer
  and the value). Both classes are marked.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyQuantity : public PrintableValue<ToyQuantity> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyQuantity(double V = 0) : value(V) {}
  virtual ~ToyQuantity() = default;
  ToyQuantity(const ToyQuantity&) = default;
  ToyQuantity(ToyQuantity&&) = default;
  ToyQuantity& operator=(const ToyQuantity&) = default;
  ToyQuantity& operator=(ToyQuantity&&) = default;
  virtual void print(std::ostream& Os) const
  {
    Os << "ToyQuantity: " << value;
  }
  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------
  double value;
private:
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  A ToyQuantity with a name.
*******************************************************************/

class ToyNamedQuantity : public ToyQuantity {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyNamedQuantity(double V = 0, std::string Name = "")
    : ToyQuantity(V), name(std::move(Name))
  {
  }
  void print(std::ostream& Os) const override
  {
    Os << "ToyNamedQuantity: " << name << " " << value;
  }
  //-----------------------------------------------------------------------
  /// The name.
  //-----------------------------------------------------------------------
  std::string name;
private:
  SKELETON_SERIALIZABLE();
};

template<> struct is_value_type<ToyQuantity> : std::true_type {};
template<> struct is_value_type<ToyNamedQuantity> : std::true_type {};

/****************************************************************/ /**
  A class template value type with a Blitz member (framework's
  AutoDerivative<T> and spectral types, requirement 7). It is marked by
  a partial specialization, and its copy rule copies the array: a
  blitz::Array's copy constructor shares the memory, so the default rule
  (the copy constructor) would give python an object that changes with
  the C++ one.

  Thread safety: as for a standard library type.
*******************************************************************/

template<class T> class ToyArray : public PrintableValue<ToyArray<T>> {
public:
  ToyArray() = default;
  //-----------------------------------------------------------------------
  /// N values, each V.
  //-----------------------------------------------------------------------
  ToyArray(int N, T V) : data(N) { data = V; }
  //-----------------------------------------------------------------------
  /// The sum of the values.
  //-----------------------------------------------------------------------
  T sum() const { return blitz::sum(data); }
  //-----------------------------------------------------------------------
  /// Multiply the values by S, in place.
  //-----------------------------------------------------------------------
  void scale(T S) { data *= S; }
  void print(std::ostream& Os) const
  {
    Os << "ToyArray: " << data.rows() << " values, sum " << sum();
  }
  //-----------------------------------------------------------------------
  /// The values (copied shallow by the copy constructor).
  //-----------------------------------------------------------------------
  blitz::Array<T, 1> data;
private:
  SKELETON_SERIALIZABLE();
};

template<class T> struct is_value_type<ToyArray<T>> : std::true_type {};

template<class T> struct value_copy<ToyArray<T>> {
  static ToyArray<T> copy(const ToyArray<T>& V)
  {
    ToyArray<T> res;
    res.data.reference(V.data.copy());
    return res;
  }
};

using ToyArrayDouble = ToyArray<double>;

/****************************************************************/ /**
  A copyable plain class that is deliberately not a value: copies share
  one counter (a handle). Python gets the object itself, as nanobind
  does by default (register_not_value_type records the decision).

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyHandle {
public:
  ToyHandle() : count_(std::make_shared<int>(0)) {}
  //-----------------------------------------------------------------------
  /// Add one to the shared counter.
  //-----------------------------------------------------------------------
  void increment() { ++*count_; }
  //-----------------------------------------------------------------------
  /// The shared counter.
  //-----------------------------------------------------------------------
  int count() const { return *count_; }
private:
  std::shared_ptr<int> count_;
};

/****************************************************************/ /**
  A copyable GenericObject class marked not a value (framework's ArrayAd,
  whose copies share their arrays by ruling): a reference returned to
  python is the object itself, not a copy.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyShared : public Printable<ToyShared> {
public:
  ToyShared() : data_(3) { data_ = 1; }
  void print(std::ostream& Os) const { Os << "ToyShared"; }
  //-----------------------------------------------------------------------
  /// The sum of the values.
  //-----------------------------------------------------------------------
  double sum() const { return blitz::sum(data_); }
  //-----------------------------------------------------------------------
  /// Multiply the values by S, in place.
  //-----------------------------------------------------------------------
  void scale(double S) { data_ *= S; }
private:
  blitz::Array<double, 1> data_;
};

template<> struct is_not_value_type<ToyShared> : std::true_type {};

/****************************************************************/ /**
  A GenericObject holding the value types in the ways geocal's classes
  hold Time and ImageCoordinate: by value, in a std::vector, through a
  std::shared_ptr; with a virtual function python can override that
  takes a value, called by C++ with a temporary it then changes.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyHolder : public Printable<ToyHolder> {
public:
  ToyHolder();
  ~ToyHolder() override = default;
  void print(std::ostream& Os) const { Os << "ToyHolder"; }
  //-----------------------------------------------------------------------
  /// The value (a property in python: a copy).
  //-----------------------------------------------------------------------
  const ToyValue& value() const { return value_; }
  //-----------------------------------------------------------------------
  /// Set the value.
  //-----------------------------------------------------------------------
  void value(const ToyValue& V) { value_ = V; }
  //-----------------------------------------------------------------------
  /// The values.
  //-----------------------------------------------------------------------
  const std::vector<ToyValue>& values() const { return values_; }
  //-----------------------------------------------------------------------
  /// The value held through a pointer (may be null).
  //-----------------------------------------------------------------------
  const std::shared_ptr<ToyValue>& value_ptr() const { return value_ptr_; }
  //-----------------------------------------------------------------------
  /// The quantity, as its root class (a ToyNamedQuantity).
  //-----------------------------------------------------------------------
  const ToyQuantity& quantity() const { return named_; }
  //-----------------------------------------------------------------------
  /// The array (a property in python: a deep copy).
  //-----------------------------------------------------------------------
  const ToyArrayDouble& array() const { return array_; }
  //-----------------------------------------------------------------------
  /// The array by value (the copy constructor shares the member's
  /// memory; the copy rule still gives python its own).
  //-----------------------------------------------------------------------
  ToyArrayDouble array_by_value() const { return array_; }
  //-----------------------------------------------------------------------
  /// Scale the array member in place.
  //-----------------------------------------------------------------------
  void scale_array(double S) { array_.scale(S); }
  //-----------------------------------------------------------------------
  /// The handle (not a value: python gets the object).
  //-----------------------------------------------------------------------
  const ToyHandle& handle() const { return handle_; }
  //-----------------------------------------------------------------------
  /// The shared object (not a value: python gets the object).
  //-----------------------------------------------------------------------
  const ToyShared& shared() const { return shared_; }
  //-----------------------------------------------------------------------
  /// Scale the shared object in place.
  //-----------------------------------------------------------------------
  void scale_shared(double S) { shared_.scale(S); }
  //-----------------------------------------------------------------------
  /// Use a value; the C++ version returns its line.
  //-----------------------------------------------------------------------
  virtual double use(const ToyValue& V) const { return V.line; }
  //-----------------------------------------------------------------------
  /// Call use() with one temporary ToyValue, line 1, then line 10.
  //-----------------------------------------------------------------------
  double call_use_twice() const
  {
    ToyValue v(1, 2);
    double res = use(v);
    v.line = 10;
    res += use(v);
    return res;
  }
private:
  ToyValue value_;
  std::vector<ToyValue> values_;
  std::shared_ptr<ToyValue> value_ptr_;
  ToyNamedQuantity named_;
  ToyArrayDouble array_;
  ToyHandle handle_;
  ToyShared shared_;
  SKELETON_SERIALIZABLE();
};
}

// The stand-ins: the names the value types write as the top object of an
// archive (a pickle), as a GenericObject class of that name did.
CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(Skeleton::ToyValue, "Skeleton::ToyValue");
CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(Skeleton::ToyQuantity,
                                    "Skeleton::ToyQuantity");
CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(Skeleton::ToyNamedQuantity,
                                    "Skeleton::ToyNamedQuantity");
CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(Skeleton::ToyArrayDouble,
                                    "Skeleton::ToyArrayDouble");
SKELETON_EXPORT_KEY(ToyHolder);
