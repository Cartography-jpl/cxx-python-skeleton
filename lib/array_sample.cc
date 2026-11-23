#include "array_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
template<class Archive>
void ArraySample::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(ArraySample);
  ar& SKELETON_NVP_(position) & SKELETON_NVP_(matrix) & SKELETON_NVP_(count) &
      SKELETON_NVP_(scale);
}

SKELETON_IMPLEMENT(ArraySample);

template<class Archive>
void ColumnMajorSample::save(Archive& ar, const unsigned int) const
{
  SKELETON_GENERIC_BASE(ColumnMajorSample);
  ar& SKELETON_NVP_(data);
}

// The archive has the values in row-major order, and the loaded array is
// row-major: copy it into column-major order, as the constructor makes it.
template<class Archive>
void ColumnMajorSample::load(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(ColumnMajorSample);
  ar& SKELETON_NVP_(data);
  data(data_);
}

SKELETON_SPLIT_IMPLEMENT(ColumnMajorSample);
#endif
