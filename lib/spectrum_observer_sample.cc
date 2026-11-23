#include "spectrum_observer_sample.h"
#include "observer_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
SKELETON_OBSERVER_SERIALIZE(SpectrumLikePtr);
SKELETON_OBSERVER_SERIALIZE(SpectrumLikeVector);

template<class Archive>
void SpectrumLike::serialize(Archive& ar,
                             [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(SpectrumLike);
  ar& SKELETON_NVP_(name);
}

template<class Archive>
void SpectrumSource::serialize(Archive& ar,
                               [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(SpectrumSource);
  ar& SKELETON_NVP2("Observable",
                    SKELETON_BASE_OBJECT(ObservableSpectrumLikePtr));
  ar& SKELETON_NVP_(last);
}

template<class Archive>
void SpectrumListSource::serialize(Archive& ar,
                                   [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(SpectrumListSource);
  ar& SKELETON_NVP2("Observable",
                    SKELETON_BASE_OBJECT(ObservableSpectrumLikeVector));
  ar& SKELETON_NVP_(last);
}

SKELETON_IMPLEMENT(SpectrumLike);
SKELETON_IMPLEMENT(SpectrumSource);
SKELETON_IMPLEMENT(SpectrumListSource);
#endif
