#include "auto_derivative_like.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void AutoDerivativeLike::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(AutoDerivativeLike);
  // framework's AutoDerivative names
  ar& SKELETON_NVP2("val", value_) & SKELETON_NVP2("grad", gradient_);
}

SKELETON_IMPLEMENT(AutoDerivativeLike);
#endif

void AutoDerivativeLike::print(std::ostream& Os) const
{
  Os << value_ << " (gradient";
  for(int i = 0; i < gradient_.rows(); ++i)
    Os << " " << gradient_(i);
  Os << ")";
}
