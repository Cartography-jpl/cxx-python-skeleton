#include "in_place_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void AccessHolder::serialize(Archive& ar,
                             [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(AccessHolder);
  ar& SKELETON_NVP_(access);
}

SKELETON_IMPLEMENT(AccessHolder);
#endif
