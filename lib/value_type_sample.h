#pragma once
#include "printable.h"
#include "value_type.h"
#include <blitz/array.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Skeleton {
/****************************************************************/ /**
  A value type that isn't a GenericObject (value_type.h): the pattern of
  geocal's Time and ImageCoordinate as plain classes. 16 bytes, no
  vtable. Python gets a copy whenever one crosses from C++
  (python/tests/unit/value_type_sample_test.py). It stands for a type
  that was a GenericObject class: its tracking is pinned
  (CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS, at the end of this header) and
  its serialize starts with CXX_PYTHON_RULES_VALUE_LOAD_CHECK.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyValue : public PrintableValue<ToyValue> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyValue(double Line = 0, double Sample = 0)
    : line(Line), sample(Sample)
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
  virtual void print(std::ostream& Os) const { Os << "ToyQuantity: " << value; }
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
  A GenericObject holding a ToyValue by value: with a bare ToyValue in a
  GenericObjectMap, the "mixed map" that a reader can't take from before
  the type moved off GenericObject (value_type.h, ValueStandIn).

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyValueBox : public Printable<ToyValueBox> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyValueBox(const ToyValue& V = ToyValue()) : value(V) {}
  void print(std::ostream& Os) const { Os << "ToyValueBox: " << value; }
  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------
  ToyValue value;
private:
  SKELETON_SERIALIZABLE();
};

/****************************************************************/ /**
  A value type that was a GenericObject class and is held only by value
  (no pointer to it is serialized anywhere): its tracking must be pinned
  (CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS below), or its by value records
  lose the tracking a GenericObject class had (geocal's FrameCoordinate).
  C++ only (value_type_sample_test.cc).

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyPinned {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyPinned(double Line = 0, double Sample = 0)
    : line(Line), sample(Sample)
  {
  }
  bool operator==(const ToyPinned&) const = default;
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

template<> struct is_value_type<ToyPinned> : std::true_type {};

/****************************************************************/ /**
  A GenericObject value hierarchy whose copy constructors share a Blitz
  member (framework's ArrayAdWithUnit, were it given a deep rule): an
  abstract base (CXX_PYTHON_RULES_VALUE_HIERARCHY in
  skeleton_nb_opaque.h), and two concrete classes, each with its own deep
  copy rule. A derived object given to python as a base is copied by the
  rule of its dynamic type (the type registry's copy function), not
  sliced by the base's rule. See ToyRuleHolder.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyArrayBase : public Printable<ToyArrayBase> {
public:
  ~ToyArrayBase() override = default;
  //-----------------------------------------------------------------------
  /// The sum of the values.
  //-----------------------------------------------------------------------
  virtual double sum() const = 0;
  virtual void print(std::ostream& Os) const = 0;
};

/****************************************************************/ /**
  A ToyArrayBase holding an array (copied shallow by the copy
  constructor; deep by its copy rule).
*******************************************************************/

class ToyGenericArray : public ToyArrayBase {
public:
  ToyGenericArray() = default;
  //-----------------------------------------------------------------------
  /// N values, each V.
  //-----------------------------------------------------------------------
  ToyGenericArray(int N, double V) : data(N) { data = V; }
  double sum() const override { return blitz::sum(data); }
  //-----------------------------------------------------------------------
  /// Multiply the values by S, in place.
  //-----------------------------------------------------------------------
  void scale(double S) { data *= S; }
  void print(std::ostream& Os) const override
  {
    Os << "ToyGenericArray: sum " << sum();
  }
  //-----------------------------------------------------------------------
  /// The values.
  //-----------------------------------------------------------------------
  blitz::Array<double, 1> data;
};

/****************************************************************/ /**
  A ToyGenericArray with a name.
*******************************************************************/

class ToyNamedGenericArray : public ToyGenericArray {
public:
  ToyNamedGenericArray() = default;
  //-----------------------------------------------------------------------
  /// N values, each V, and a name.
  //-----------------------------------------------------------------------
  ToyNamedGenericArray(int N, double V, std::string Name)
    : ToyGenericArray(N, V), name(std::move(Name))
  {
  }
  void print(std::ostream& Os) const override
  {
    Os << "ToyNamedGenericArray: " << name << " sum " << sum();
  }
  //-----------------------------------------------------------------------
  /// The name.
  //-----------------------------------------------------------------------
  std::string name;
};

// Each class of the hierarchy has its own rule (rules aren't inherited).
template<> struct value_copy<ToyGenericArray> {
  static ToyGenericArray copy(const ToyGenericArray& V)
  {
    ToyGenericArray res(V);
    res.data.reference(V.data.copy());
    return res;
  }
};

template<> struct value_copy<ToyNamedGenericArray> {
  static ToyNamedGenericArray copy(const ToyNamedGenericArray& V)
  {
    ToyNamedGenericArray res(V);
    res.data.reference(V.data.copy());
    return res;
  }
};

/****************************************************************/ /**
  A value type whose copy rule can fail (a deep copy that runs out of
  memory, say): python sees the rule's own error, not nanobind's
  "Unable to convert function return value".

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyFragile : public PrintableValue<ToyFragile> {
public:
  //-----------------------------------------------------------------------
  /// Constructor.
  //-----------------------------------------------------------------------
  explicit ToyFragile(int N = 0) : n(N) {}
  void print(std::ostream& Os) const { Os << "ToyFragile: " << n; }
  //-----------------------------------------------------------------------
  /// A number.
  //-----------------------------------------------------------------------
  int n;
  //-----------------------------------------------------------------------
  /// If true, the copy rule throws.
  //-----------------------------------------------------------------------
  bool refuse_copy = false;
};

template<> struct is_value_type<ToyFragile> : std::true_type {};

template<> struct value_copy<ToyFragile> {
  static ToyFragile copy(const ToyFragile& V)
  {
    if(V.refuse_copy)
      throw std::runtime_error("ToyFragile: the copy rule refused to copy " +
                               std::to_string(V.n));
    return V;
  }
};

/****************************************************************/ /**
  Holds the copy rule samples: a ToyNamedGenericArray returned as a
  const ToyGenericArray& (python gets a deep copy, as a
  ToyNamedGenericArray), virtual functions python can override taking a
  ToyArrayBase or a ToyGenericArray (python gets the same), and a
  ToyFragile.

  Thread safety: as for a standard library type.
*******************************************************************/

class ToyRuleHolder : public Printable<ToyRuleHolder> {
public:
  ToyRuleHolder() : array_(3, 1.0, "three"), fragile_(5) {}
  ~ToyRuleHolder() override = default;
  void print(std::ostream& Os) const { Os << "ToyRuleHolder"; }
  //-----------------------------------------------------------------------
  /// The array, a ToyNamedGenericArray, as its base class.
  //-----------------------------------------------------------------------
  const ToyGenericArray& generic_array() const { return array_; }
  //-----------------------------------------------------------------------
  /// Scale the array member in place.
  //-----------------------------------------------------------------------
  void scale_generic_array(double S) { array_.scale(S); }
  //-----------------------------------------------------------------------
  /// The ToyFragile.
  //-----------------------------------------------------------------------
  const ToyFragile& fragile() const { return fragile_; }
  //-----------------------------------------------------------------------
  /// Make the ToyFragile's copy rule throw, or not.
  //-----------------------------------------------------------------------
  void refuse_copy(bool V) { fragile_.refuse_copy = V; }
  //-----------------------------------------------------------------------
  /// Use an array, as the abstract base; the C++ version returns its sum.
  //-----------------------------------------------------------------------
  virtual double use_array_base(const ToyArrayBase& A) const { return A.sum(); }
  //-----------------------------------------------------------------------
  /// Use an array; the C++ version returns its sum.
  //-----------------------------------------------------------------------
  virtual double use_generic_array(const ToyGenericArray& A) const
  {
    return A.sum();
  }
  //-----------------------------------------------------------------------
  /// Call use_array_base and use_generic_array with one temporary
  /// ToyNamedGenericArray (3 values of 1), then scale it by 2 and call
  /// both again.
  //-----------------------------------------------------------------------
  double call_use_arrays() const
  {
    ToyNamedGenericArray a(3, 1.0, "temporary");
    double res = use_array_base(a) + use_generic_array(a);
    a.scale(2);
    res += use_array_base(a) + use_generic_array(a);
    return res;
  }
private:
  ToyNamedGenericArray array_;
  ToyFragile fragile_;
};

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

// ToyValue and ToyPinned stand for types that were GenericObject classes:
// tracked always, as they were.
CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(Skeleton::ToyValue)
CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(Skeleton::ToyPinned)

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
SKELETON_EXPORT_KEY(ToyValueBox);
