#include "value_type_sample.h"
#include "skeleton_serialize_support.h"

using namespace Skeleton;

ToyHolder::ToyHolder()
  : value_(1, 2), values_{ToyValue(3, 4), ToyValue(5, 6)},
    value_ptr_(std::make_shared<ToyValue>(7, 8)), named_(9, "nine"),
    array_(3, 1.0)
{
}

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
// The value types: no SKELETON_GENERIC_BASE (no GenericObject base), and
// no export of their own (the stand-ins have the names).
template<class Archive>
void ToyValue::serialize(Archive& ar, const unsigned int)
{
  // A type that was a GenericObject class: refuse the mixed map written
  // before it moved (value_type.h, ValueStandIn).
  CXX_PYTHON_RULES_VALUE_LOAD_CHECK(ar, ToyValue);
  ar& SKELETON_NVP(line) & SKELETON_NVP(sample);
}

template<class Archive>
void ToyPinned::serialize(Archive& ar, const unsigned int)
{
  ar& SKELETON_NVP(line) & SKELETON_NVP(sample);
}

template<class Archive>
void ToyValueBox::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(ToyValueBox);
  ar& SKELETON_NVP(value);
}

template<class Archive>
void ToyQuantity::serialize(Archive& ar, const unsigned int)
{
  ar& SKELETON_NVP(value);
}

template<class Archive>
void ToyNamedQuantity::serialize(Archive& ar, const unsigned int)
{
  ar& SKELETON_BASE_OBJECT_NVP(ToyQuantity) & SKELETON_NVP(name);
}

template<class T>
template<class Archive>
void ToyArray<T>::serialize(Archive& ar, const unsigned int)
{
  ar& SKELETON_NVP(data);
}

template<class Archive>
void ToyHolder::serialize(Archive& ar, const unsigned int)
{
  SKELETON_GENERIC_BASE(ToyHolder);
  ar& SKELETON_NVP_(value) & SKELETON_NVP_(values) & SKELETON_NVP_(value_ptr) &
      SKELETON_NVP_(named) & SKELETON_NVP_(array);
}

SKELETON_SERIALIZE_INSTANTIATE(ToyValue);
SKELETON_SERIALIZE_INSTANTIATE(ToyPinned);
SKELETON_IMPLEMENT(ToyValueBox);
SKELETON_SERIALIZE_INSTANTIATE(ToyQuantity);
SKELETON_SERIALIZE_INSTANTIATE(ToyNamedQuantity);
SKELETON_SERIALIZE_INSTANTIATE(ToyArray<double>);
SKELETON_IMPLEMENT(ToyHolder);
CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(Skeleton::ToyValue);
CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(Skeleton::ToyQuantity);
CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(Skeleton::ToyNamedQuantity);
CXX_PYTHON_RULES_VALUE_STAND_IN_IMPLEMENT(Skeleton::ToyArrayDouble);
#endif
