#pragma once
// This contains various support routines for *implementing* the boost
// serialization (as opposed to *using*  the serialization
#include "skeleton_config.h"
#include "weak_ptr_serialize_support.h"
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
#include <boost/serialization/access.hpp>
#include <boost/serialization/base_object.hpp>
#include <boost/serialization/nvp.hpp>
#include "serialize_shared_ptr.h"
#include <boost/serialization/optional.hpp>
#include <boost/serialization/string.hpp>
#include <boost/serialization/vector.hpp>
#include <boost/serialization/map.hpp>
#include <boost/serialization/list.hpp>
// The std::array serializer (archives written with boost::array load
// through it).
#include <boost/serialization/array.hpp>
#include <boost/archive/polymorphic_iarchive.hpp>
#include <boost/archive/polymorphic_oarchive.hpp>

// Do this a lot, so give a shortcut for this
#define SKELETON_NVP(x) BOOST_SERIALIZATION_NVP(x)
#define SKELETON_NVP_(x)                                                       \
  boost::serialization::make_nvp(BOOST_PP_STRINGIZE(x), x##_)
#define SKELETON_NVP2(x, y) boost::serialization::make_nvp(x, y)
// Write or read the base class BASE (by name, as the XML element).
#define SKELETON_BASE_OBJECT_NVP(BASE) BOOST_SERIALIZATION_BASE_OBJECT_NVP(BASE)
// The base class BASE without a name of its own, to write with a name
// chosen here: ar & SKELETON_NVP2("Name", SKELETON_BASE_OBJECT(Base)). For a
// base whose name isn't a usable XML element name (a template instance;
// variadic, so the type may have commas) or whose archives used another
// name.
#define SKELETON_BASE_OBJECT(...)                                              \
  boost::serialization::base_object<__VA_ARGS__>(*this)
// In serialize(): go on to save() and load() (class declared with
// SKELETON_SERIALIZABLE_WITH_SPLIT).
#define SKELETON_SPLIT_SAVE_LOAD(ar, version)                                  \
  boost::serialization::split_member(ar, *this, version)
#define SKELETON_IMPLEMENT(NAME)                                               \
  BOOST_CLASS_EXPORT_IMPLEMENT(Skeleton::NAME);                                \
  template void NAME::serialize(boost::archive::polymorphic_oarchive& ar,      \
                                const unsigned int version);                   \
  template void NAME::serialize(boost::archive::polymorphic_iarchive& ar,      \
                                const unsigned int version);
// Instantiate serialize() of a class, which may be a template (variadic,
// because a template's name can contain commas); SKELETON_IMPLEMENT
// without the export, for a class template's instances.
#define SKELETON_SERIALIZE_INSTANTIATE(...)                                    \
  template void __VA_ARGS__::serialize(                                        \
      boost::archive::polymorphic_oarchive& ar, const unsigned int version);   \
  template void __VA_ARGS__::serialize(                                        \
      boost::archive::polymorphic_iarchive& ar, const unsigned int version);
// The export part of SKELETON_IMPLEMENT alone, for a class that
// instantiates its serialize (or save and load) itself, e.g. a class
// template with SKELETON_SPLIT_INSTANTIATE.
#define SKELETON_EXPORT_IMPLEMENT(NAME)                                        \
  BOOST_CLASS_EXPORT_IMPLEMENT(Skeleton::NAME)
// Instantiate save() and load() of a class, which may be a template
// (variadic, because a template's name can contain commas).
#define SKELETON_SPLIT_INSTANTIATE(...)                                        \
  template void __VA_ARGS__::save(boost::archive::polymorphic_oarchive& ar,    \
                                  const unsigned int version) const;           \
  template void __VA_ARGS__::load(boost::archive::polymorphic_iarchive& ar,    \
                                  const unsigned int version);
#define SKELETON_SPLIT_IMPLEMENT(NAME)                                         \
  BOOST_CLASS_EXPORT_IMPLEMENT(Skeleton::NAME);                                \
  SKELETON_SPLIT_INSTANTIATE(NAME)

#define SKELETON_BASE(NAME, BASE)                                              \
  boost::serialization::void_cast_register<Skeleton::NAME, Skeleton::BASE>();
#define SKELETON_GENERIC_BASE(NAME) SKELETON_BASE(NAME, GenericObject);

namespace Skeleton {
//-----------------------------------------------------------------------
/// In serialize() (or save() and load()): register the cast from Derived
/// to Base, what SKELETON_BASE(NAME, BASE) does, for types the macro can't
/// take: a class template's own type or any type with a comma, e.g.
/// register_serialized_base<ArrayAd<T, D>, GenericObject>().
//-----------------------------------------------------------------------

template<class Derived, class Base> void register_serialized_base()
{
  boost::serialization::void_cast_register<Derived, Base>();
}
}

#endif

#include "blitz_array_serialize_support.h"
