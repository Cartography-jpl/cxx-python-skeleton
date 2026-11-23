#include "generic_object_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void GenericObjectA::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(GenericObjectA);
  ar& SKELETON_NVP_(v);
  add_ptr_serialized_reference(this);
}

template<class Archive>
void GenericObjectB::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(GenericObjectB);
  ar& SKELETON_NVP_(a);
}

template<class Archive>
void GenericObjectB2::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(GenericObjectB2);
  ar& SKELETON_NVP_(a);
}

template<class Archive>
void GenericObjectC::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(GenericObjectC);
  ar& SKELETON_NVP_(a);
}

SKELETON_IMPLEMENT(GenericObjectA);
SKELETON_IMPLEMENT(GenericObjectB);
SKELETON_IMPLEMENT(GenericObjectB2);
SKELETON_IMPLEMENT(GenericObjectC);

template<class T, std::size_t N>
template<class Archive>
void TemplateSample<T, N>::save(
    Archive& ar, [[maybe_unused]] const unsigned int version) const
{
  // What SKELETON_BASE does, for the class template's own type (framework's
  // class templates register GenericObject this way; base_object below
  // registers the cast to GenericObjectA too).
  register_serialized_base<TemplateSample<T, N>, GenericObject>();
  ar& SKELETON_NVP2("A", SKELETON_BASE_OBJECT(GenericObjectA));
  ar& SKELETON_NVP_(values);
}

template<class T, std::size_t N>
template<class Archive>
void TemplateSample<T, N>::load(Archive& ar,
                                [[maybe_unused]] const unsigned int version)
{
  register_serialized_base<TemplateSample<T, N>, GenericObject>();
  ar& SKELETON_NVP2("A", SKELETON_BASE_OBJECT(GenericObjectA));
  ar& SKELETON_NVP_(values);
}

SKELETON_EXPORT_IMPLEMENT(TemplateSampleDouble2);
SKELETON_SPLIT_INSTANTIATE(TemplateSample<double, 2>);
#endif
