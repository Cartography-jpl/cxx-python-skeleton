#include "generic_object_map.h"
#include "skeleton_serialize_support.h"
#include "value_type.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void GenericObjectMap::serialize(Archive& ar, const unsigned int version)
{
  SKELETON_GENERIC_BASE(GenericObjectMap);
  // Written before the value types moved off GenericObject (value_type.h)
  if(version < 1)
    value_type_mark_pre_move(ar);
  // Written under the element name the class used when it derived from
  // the map (SKELETON_BASE_OBJECT_NVP(MapGenericObject)), so
  // archives are unchanged.
  ar& SKELETON_NVP2("MapGenericObject", map_);
}

SKELETON_IMPLEMENT(GenericObjectMap);
#endif
