#include "virtual_property_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void ShapeLike::serialize(Archive& /* ar */,
                          [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(ShapeLike);
}

template<class Archive>
void FixedShape::serialize(Archive& ar,
                           [[maybe_unused]] const unsigned int version)
{
  ar& SKELETON_BASE_OBJECT_NVP(ShapeLike);
}

template<class Archive>
void SizedLike::serialize(Archive& /* ar */,
                          [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(SizedLike);
}

SKELETON_IMPLEMENT(ShapeLike);
SKELETON_IMPLEMENT(FixedShape);
SKELETON_IMPLEMENT(SizedLike);
#endif
