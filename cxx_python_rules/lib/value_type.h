#pragma once
// Value types: classes whose objects are values (a time, an image
// coordinate, a derivative), so python gets a copy of one whenever it
// crosses from C++, never a view of a C++ member or a reference to a
// temporary. See cxx_python_rules/README.md, "Value types".
//
// A GenericObject class that can be copied (not abstract, a copy
// constructor) is a value type by default, as it has been since geocal's
// Phase 10 finding 112. A class that isn't a GenericObject (a plain
// class: no virtual base, no vtable unless it has its own virtual
// functions, the size of its members) is a value type only when marked:
//
//   namespace Ns {
//   class Time { ... };
//   template<> struct is_value_type<Time> : std::true_type {};
//   template<class T> struct is_value_type<AutoDerivative<T>>
//     : std::true_type {};                     // a class template
//   }
//
// (in the namespace of the project, CXX_PYTHON_RULES_NAMESPACE, in the
// class's header, so every translation unit that converts the class sees
// the mark; CXX_PYTHON_RULES_VALUE_TYPE(T) does the first form from any
// namespace). The opposite mark, is_not_value_type, says a copyable class
// is deliberately not a value: a GenericObject class whose copy shares
// data (framework's ArrayAd, a Blitz array holder copied shallow by
// ruling) then goes to python as the object itself, as any other bound
// class.
//
// The copy rule, value_copy<T>::copy, is how a copy is made: the copy
// constructor by default. A class whose copy constructor shares data (a
// Blitz array member: blitz::Array's copy constructor shares the memory)
// specializes it to copy deeply, or python's "copy" changes with the C++
// object (finding 112 again, by another route).
//
// The rest of the support is elsewhere:
//  * the python side (the copy, register_value_type, the not-value
//    registration): cxx_python_rules/nanobind/cxx_python_rules_nb.h;
//  * printing without Printable's virtual base: PrintableValue
//    (printable.h);
//  * archives and pickles: ValueStandIn below.
#include "generic_object.h"
#include <type_traits>
#include <utility>
#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
#include <boost/serialization/access.hpp>
#include <boost/serialization/export.hpp>
#include <boost/serialization/nvp.hpp>
#include <boost/serialization/serialization.hpp>
#include <boost/serialization/tracking.hpp>
#include <boost/serialization/version.hpp>
#include <boost/serialization/void_cast.hpp>
#endif

namespace CXX_PYTHON_RULES_NAMESPACE {
//-----------------------------------------------------------------------
/// The mark of a value type that isn't a GenericObject (see above).
/// Specialize to std::true_type; a partial specialization marks every
/// instance of a class template. A GenericObject class needs no mark.
//-----------------------------------------------------------------------

template<class T> struct is_value_type : std::false_type {};

//-----------------------------------------------------------------------
/// The mark of a copyable class that is deliberately not a value: it goes
/// to python as the object itself (a view of a member, a reference to an
/// argument). Needed for a copyable GenericObject class (the default
/// would make it a value); for a plain class it records the decision,
/// which the sweep check (check_value_types.py) asks for.
//-----------------------------------------------------------------------

template<class T> struct is_not_value_type : std::false_type {};

//-----------------------------------------------------------------------
/// The copy rule of a value type: copy(V) gives the copy python gets. The
/// copy constructor by default. Specialize (fully, or partially for a
/// class template) for a class whose copy constructor shares data, e.g.
///
///   template<class T> struct value_copy<ToyArray<T>> {
///     static ToyArray<T> copy(const ToyArray<T>& V);   // deep
///   };
///
/// A specialized rule is used for every crossing to python, a result
/// returned by value too (one copy more than needed when the result is a
/// new object, so a getter returning a member by value is safe as well).
/// For a class of a value hierarchy, a specialized rule must return the
/// object's dynamic type (the default, the copy constructor through
/// nanobind, does).
//-----------------------------------------------------------------------

template<class T> struct value_copy {
  static constexpr bool is_default = true;
  static T copy(const T& V) { return V; }
};

template<class T>
inline constexpr bool has_value_copy_rule =
    !requires { value_copy<T>::is_default; };

//-----------------------------------------------------------------------
/// True if T is a value type: copyable, not abstract, not marked
/// is_not_value_type, and either marked is_value_type or a GenericObject.
/// (cxx_python_rules_nb::value_class_v is this.)
//-----------------------------------------------------------------------

template<class T>
inline constexpr bool is_value_type_v =
    std::is_class_v<T> && !std::is_abstract_v<T> &&
    std::is_copy_constructible_v<T> && !is_not_value_type<T>::value &&
    (is_value_type<T>::value || std::is_base_of_v<GenericObject, T>);

#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
/****************************************************************/ /**
  A value type in an archive where a GenericObject goes: the top object
  of an archive (serialize_write, write_shelve, a pickle) and a
  GenericObjectMap entry are a shared_ptr<GenericObject>, which a plain
  class can't be. The stand-in is a GenericObject holding the value. It
  has the value type's old export name (CXX_PYTHON_RULES_VALUE_STAND_IN_KEY),
  its own version and tracking, and its serialize is the value's
  serialize, in place. So:

  - an archive written when T was a GenericObject (a pickle of a bare
    T: a record with T's class name, its version and its fields) loads,
    as a stand-in;
  - writing a bare T again (the python bindings wrap it in a stand-in,
    register_value_type) gives the same bytes, so old and new pickles
    are one format, and older code reads the new ones;
  - the python bindings give python the T, not the stand-in.

  A T held by value or through a shared_ptr<T> in another class is
  written as before without this (the class information of a value
  doesn't depend on a base class or a vtable): keep T's default
  serialization traits (class information written, tracked
  selectively), not an implementation level of "object_serializable",
  which changes the bytes.

  One limit: an archive written before T moved that holds T both ways (a
  bare T as a GenericObjectMap entry, and a T by value inside another
  entry) doesn't load, since the file has one class entry for both and
  the reader now has two classes.
*******************************************************************/

template<class T> class ValueStandIn : public GenericObject {
public:
  ValueStandIn() = default;
  explicit ValueStandIn(T V) : value_(std::move(V)) {}
  //-----------------------------------------------------------------------
  /// The value.
  //-----------------------------------------------------------------------
  const T& value() const { return value_; }
  //-----------------------------------------------------------------------
  /// The value, for the python bindings (which give python a T that
  /// refers to this one, kept alive by the stand-in's owner).
  //-----------------------------------------------------------------------
  T& value() { return value_; }
private:
  T value_{};
  friend class boost::serialization::access;
  template<class Archive>
  void serialize(Archive& Ar, const unsigned int Version)
  {
    boost::serialization::void_cast_register<ValueStandIn<T>, GenericObject>();
    // T's own serialize, with the version in the archive, without a
    // class record of its own: the record is the stand-in's, with T's
    // old name.
    boost::serialization::serialize_adl(Ar, value_, Version);
  }
};
#endif
}

#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
namespace boost::serialization {
// The stand-in's version and tracking are T's, so its records are the
// ones T wrote as a GenericObject.
template<class T>
struct version<CXX_PYTHON_RULES_NAMESPACE::ValueStandIn<T>> : version<T> {};
template<class T>
struct tracking_level<CXX_PYTHON_RULES_NAMESPACE::ValueStandIn<T>>
  : tracking_level<T> {};
}

//-----------------------------------------------------------------------
/// In the value type's header, at global scope: the stand-in of T has the
/// export name KEY, the name T had as a GenericObject (e.g.
/// "GeoCal::Time"). A new value type picks its name.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(T, KEY)                            \
  BOOST_CLASS_EXPORT_KEY2(CXX_PYTHON_RULES_NAMESPACE::ValueStandIn<T>, KEY)

//-----------------------------------------------------------------------
/// In one .cc file of the library, at global scope, after the archive
/// headers (the project's serialize support header): the stand-in of T.
/// T's serialize must be instantiated for the polymorphic archives there
/// too.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(T)                           \
  BOOST_CLASS_EXPORT_IMPLEMENT(CXX_PYTHON_RULES_NAMESPACE::ValueStandIn<T>)
#else
#define CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(T, KEY)  /* Noop */
#define CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(T) /* Noop */
#endif

//-----------------------------------------------------------------------
/// Mark T (a class, not a template) a value type, from any namespace.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_VALUE_TYPE(T)                                         \
  template<>                                                                   \
  struct CXX_PYTHON_RULES_NAMESPACE::is_value_type<T> : std::true_type {};

//-----------------------------------------------------------------------
/// Mark T (a class, not a template) deliberately not a value.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_NOT_VALUE_TYPE(T)                                     \
  template<>                                                                   \
  struct CXX_PYTHON_RULES_NAMESPACE::is_not_value_type<T> : std::true_type {};
