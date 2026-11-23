#pragma once
// The project's own element types for blitz::Array serialization (see
// SKELETON_BLITZ_SERIALIZE_TYPES in blitz_array_serialize_support.h, which
// includes this file if it exists). Not a sample: each project writes its
// own, or has none.
//
// X(T, R) for each class T, R the highest rank (2 or 5). Declaring the
// classes is enough here; blitz_array_serialize_support.cc includes
// SKELETON_BLITZ_SERIALIZE_PROJECT_INCLUDE, which defines them.

namespace Skeleton {
class AutoDerivativeLike;
}

#define SKELETON_BLITZ_SERIALIZE_PROJECT_TYPES(X)                              \
  X(Skeleton::AutoDerivativeLike, 5)
#define SKELETON_BLITZ_SERIALIZE_PROJECT_INCLUDE "auto_derivative_like.h"
