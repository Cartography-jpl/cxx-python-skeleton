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
#include <boost/serialization/extended_type_info.hpp>
#include <boost/serialization/singleton.hpp>
#include <boost/serialization/type_info_implementation.hpp>
#include <boost/serialization/nvp.hpp>
#include <boost/serialization/serialization.hpp>
#include <boost/serialization/tracking.hpp>
#include <boost/serialization/version.hpp>
#include <boost/serialization/void_cast.hpp>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <typeinfo>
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
///
/// A rule returns a T, so for a derived object it would slice. Rules,
/// like the marks, aren't inherited: in a hierarchy each class whose copy
/// constructor shares data has its own. Then:
///  * a GenericObject hierarchy works: the python bindings copy an object
///    through the rule of its dynamic type (the type registry's copy
///    function, which uses value_copy, cxx_python_rules_nb.h);
///  * a plain polymorphic class (a value hierarchy that isn't a
///    GenericObject) can't have a specialized rule unless it is final:
///    value_type_copy static_asserts value_copy_rule_allowed_v. Its
///    default rule is fine (nanobind copies the dynamic type).
//-----------------------------------------------------------------------

template<class T> struct value_copy {
  static constexpr bool is_default = true;
  static T copy(const T& V) { return V; }
};

template<class T>
inline constexpr bool has_value_copy_rule =
    !requires { value_copy<T>::is_default; };

//-----------------------------------------------------------------------
/// True if T may have a specialized copy rule: a rule can't slice it
/// (T isn't polymorphic, or is final), or T is a GenericObject, whose
/// derived objects the bindings copy through their own rule (see
/// value_copy).
//-----------------------------------------------------------------------

template<class T>
inline constexpr bool value_copy_rule_allowed_v =
    !std::is_polymorphic_v<T> || std::is_final_v<T> ||
    std::is_base_of_v<GenericObject, T>;

//-----------------------------------------------------------------------
/// The copy python gets: value_copy<T>::copy, checked. Use this rather
/// than value_copy directly.
//-----------------------------------------------------------------------

template<class T> T value_type_copy(const T& V)
{
  if constexpr(has_value_copy_rule<T>)
    static_assert(value_copy_rule_allowed_v<T>,
                  "A copy rule (value_copy) of a polymorphic class that "
                  "isn't a GenericObject slices a derived object: make "
                  "the class final, or drop the rule (value_type.h)");
  return value_copy<T>::copy(V);
}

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

  Pin T's tracking (CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(T)) when T was a
  GenericObject class: its export made Boost track it (a by value record
  has tracking_level 1); after the move the export is the stand-in's,
  and T stays tracked only while something else serializes a pointer to
  T. Pinned, T's records keep their bytes whatever the rest of the
  library does.

  One limit: an archive written before T moved that holds T both ways (a
  bare T as a GenericObjectMap entry, and a T by value, or through a
  shared_ptr<T>, inside another entry) can't load, since the file has one
  class entry for both and the reader now has two classes. In binary it
  would read wrong values without an error, so it is refused: the map
  marks an archive written before the move (value_type_mark_pre_move,
  from its class version), the stand-in records that a bare T was read,
  and the input archives of serialize_function.cc refuse any later object
  of T (or pointer to one) before Boost reads its class preamble
  (value_type_detail::check_object). (A check in T's serialize would not
  do: a misread preamble can make Boost take the object for one already
  read and not call serialize. An archive made directly with a Boost
  archive class has no check.) The other order
  (T held first, the bare T after) fails in Boost (unregistered class),
  as does a bare T followed by a shared_ptr<T> (the file's class entry
  has no pointer serializer for T). The same map written after the move has two
  class entries, and loads. A reader from before the move can't read
  such a map written after it (one class entry where the file has two).

  The stand-in is declared in every build (a function taking one compiles
  without Boost serialization, and throws when it is used, as the other
  serialization functions do); only its serialize, the load state below and
  Boost's traits for it need CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION.
*******************************************************************/

template<class T> class ValueStandIn;

#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
namespace value_type_detail {
//-----------------------------------------------------------------------
// What a load of one archive has seen (a Boost archive helper, so it
// lives as long as the archive).
//-----------------------------------------------------------------------

struct LoadState {
  // The value types whose stand-in was read (Boost's type information of
  // T, and the stand-in's export name). Fixed arrays, not std::set, and on the heap so the
  // helper itself is small: gcc 16 -O2 gave false -Warray-bounds warnings
  // for the helper's destructor inlined into Boost's code for its other
  // helpers. An archive with more value types than this is refused.
  struct Data {
    static constexpr std::size_t max_types = 64;
    std::array<const boost::serialization::extended_type_info*, max_types>
        stand_in_seen{};
    std::array<const char*, max_types> stand_in_name{};
    std::size_t number_seen = 0;
  };
  bool pre_move = false;
  LoadState() = default;
  LoadState(const LoadState&) = delete;
  LoadState& operator=(const LoadState&) = delete;
  LoadState(LoadState&&) = delete;
  LoadState& operator=(LoadState&&) = delete;
  ~LoadState() { delete d_; }
  // The name of the value type whose stand-in was read, if Eti is one;
  // else null.
  const char* seen(const boost::serialization::extended_type_info& Eti) const
  {
    if(!d_)
      return nullptr;
    for(std::size_t i = 0; i < d_->number_seen; ++i)
      if(*d_->stand_in_seen[i] == Eti)
        return d_->stand_in_name[i];
    return nullptr;
  }
  void add_seen(const boost::serialization::extended_type_info& Eti,
                const char* Name)
  {
    if(seen(Eti))
      return;
    Data& d = data();
    if(d.number_seen == Data::max_types)
      throw std::length_error("More value types in one archive than "
                              "value_type.h's LoadState records");
    d.stand_in_seen[d.number_seen] = &Eti;
    d.stand_in_name[d.number_seen++] = Name;
  }
private:
  Data* d_ = nullptr;
  Data& data()
  {
    if(!d_)
      d_ = new Data;
    return *d_;
  }
};

// Boost's type information of T (what its iserializer has).
template<class T>
const boost::serialization::extended_type_info& value_type_eti()
{
  return boost::serialization::singleton<
      typename boost::serialization::type_info_implementation<T>::type>::
      get_const_instance();
}

// The id of the helper: one address in the project's library
// (serialize_function.cc), so every module of the project finds the same
// helper.
void* load_state_id();

template<class Archive> LoadState& load_state(Archive& Ar)
{
  return Ar.template get_helper<LoadState>(load_state_id());
}

[[noreturn]] void throw_pre_move_mixed(const char* Name);

//-----------------------------------------------------------------------
// The check (serialize_function.cc's input archives call it
// before Boost reads any object or pointer, so before a misread class
// preamble can skip the object's serialize): an object of a value type
// whose bare stand-in was already read, in an archive written before the
// move, is refused.
//-----------------------------------------------------------------------

inline void check_object(const LoadState& St,
                         const boost::serialization::extended_type_info& Eti)
{
  if(!St.pre_move)
    return;
  if(const char* name = St.seen(Eti))
    throw_pre_move_mixed(name);
}
}

//-----------------------------------------------------------------------
/// Record that the archive being read was written before the value types
/// moved off GenericObject (a GenericObjectMap of version 0): from here
/// on, a value type read after a bare one of it was read is an error
/// (see ValueStandIn). For the whole archive: a file is
/// written by one version.
///
/// Two limits, written down for the next batch of moves:
///  * The mark is one shot: it says "the map's version is below 1", for
///    every type. A second batch of types moving off GenericObject needs
///    a mark per type (the load state keeps the map's version, each
///    stand-in says from which map version its type is a value, and a
///    bare T is recorded only when the map is older), and the map's
///    version goes up with every batch. Without that, a map written
///    between the batches, with a bare value of a second batch type next
///    to an object holding one, is not marked and is read wrong in binary
///    without an error; and a version 1 map with a bare value of the
///    first batch would be refused.
///  * Only the map marks. A class of a project that has
///    shared_ptr<GenericObject> members itself (not a GenericObjectMap)
///    gets no mark: a bare value in it is a stand-in record in an
///    unmarked archive, so a pre-move mixed archive of that class isn't
///    refused. Such a class calls this function from its serialize, as
///    the map does, from its own class version.
//-----------------------------------------------------------------------

template<class Archive> void value_type_mark_pre_move(Archive& Ar)
{
  if constexpr(Archive::is_loading::value)
    value_type_detail::load_state(Ar).pre_move = true;
}

#endif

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
#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
  friend class boost::serialization::access;
  template<class Archive>
  void serialize(Archive& Ar, const unsigned int Version)
  {
    boost::serialization::void_cast_register<ValueStandIn<T>, GenericObject>();
    // T's own serialize, with the version in the archive, without a
    // class record of its own: the record is the stand-in's, with T's
    // old name.
    boost::serialization::serialize_adl(Ar, value_, Version);
    if constexpr(Archive::is_loading::value) {
      // Only an archive marked as written before the move needs to know
      // (value_type_mark_pre_move: the map marks it before it reads an
      // entry, and a bare value at the top has nothing after it), so
      // other archives allocate nothing.
      auto& st = value_type_detail::load_state(Ar);
      if(st.pre_move) {
        const char* name = boost::serialization::guid<ValueStandIn<T>>();
        st.add_seen(value_type_detail::value_type_eti<T>(),
                    name ? name : typeid(T).name());
      }
    }
  }
#endif
};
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

//-----------------------------------------------------------------------
/// In the header of a value type that was a GenericObject class, at
/// global scope: T is always tracked, as it was (see ValueStandIn).
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(T)                                 \
  BOOST_CLASS_TRACKING(T, boost::serialization::track_always)

#else
#define CXX_PYTHON_RULES_VALUE_STAND_IN_KEY(T, KEY)  /* Noop */
#define CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(T) /* Noop */
#define CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(T)       /* Noop */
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
