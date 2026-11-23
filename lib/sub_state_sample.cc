#include "sub_state_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void PressureLike::serialize(Archive& /* ar */,
                             [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(PressureLike);
}

template<class Archive>
void CorrectionLike::serialize(Archive& /* ar */,
                               [[maybe_unused]] const unsigned int version)
{
  SKELETON_GENERIC_BASE(CorrectionLike);
}

template<class Base>
template<class Archive>
void SubStateLike<Base>::serialize(Archive& ar,
                                   [[maybe_unused]] const unsigned int version)
{
  ar& SKELETON_NVP2("Base", SKELETON_BASE_OBJECT(Base));
  ar& SKELETON_NVP_(coeff);
}

template<class Archive>
void PressureImpBaseLike::serialize(Archive& ar,
                                    [[maybe_unused]] const unsigned int version)
{
  ar& SKELETON_NVP2("SubStateLike",
                    SKELETON_BASE_OBJECT(SubStateLike<PressureLike>));
}

SKELETON_IMPLEMENT(PressureLike);
SKELETON_IMPLEMENT(CorrectionLike);
SKELETON_IMPLEMENT(PressureImpBaseLike);
// The two instances of the class template.
SKELETON_EXPORT_IMPLEMENT(SubStateLike<Skeleton::PressureLike>);
SKELETON_EXPORT_IMPLEMENT(SubStateLike<Skeleton::CorrectionLike>);
SKELETON_SERIALIZE_INSTANTIATE(SubStateLike<PressureLike>);
SKELETON_SERIALIZE_INSTANTIATE(SubStateLike<CorrectionLike>);
#endif
