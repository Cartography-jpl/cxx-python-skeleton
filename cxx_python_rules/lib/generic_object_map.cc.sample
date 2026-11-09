#include "generic_object_map.h"
#include "geocal_serialize_support.h"

using namespace GeoCal;

#ifdef GEOCAL_HAVE_BOOST_SERIALIZATION
template<class Archive>
void GenericObjectMap::serialize(Archive& ar, const unsigned int)
{
  GEOCAL_GENERIC_BASE(GenericObjectMap);
  // Written under the element name the class used when it derived from
  // the map (GEOCAL_BASE_OBJECT_NVP(MapGenericObject)), so
  // archives are unchanged.
  ar& GEOCAL_NVP2("MapGenericObject", map_);
}

GEOCAL_IMPLEMENT(GenericObjectMap);
#endif
