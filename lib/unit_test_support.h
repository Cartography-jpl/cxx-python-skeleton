#pragma once
#include "global_fixture.h"
#include "serialize_function.h"
#include <boost/test/unit_test.hpp>
#include <boost/test/tools/floating_point_comparison.hpp>
#include <cstdlib>
#include <memory>

// True in an AddressSanitizer build (gcc defines __SANITIZE_ADDRESS__,
// clang has __has_feature), for the few checks that can't run under it:
// it stops the process at an allocation too large to make, rather than
// throwing std::bad_alloc.
#if defined(__SANITIZE_ADDRESS__)
#define SKELETON_TEST_HAS_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SKELETON_TEST_HAS_ASAN 1
#endif
#endif
#ifndef SKELETON_TEST_HAS_ASAN
#define SKELETON_TEST_HAS_ASAN 0
#endif

//-----------------------------------------------------------------------
/// False where a test can't provoke std::bad_alloc: AddressSanitizer stops
/// the process at the allocation, and valgrind can't throw from a failed
/// new (lib/test_all.sh's valgrind mode and script/bug_hunt/cxx_suites.sh
/// set SKELETON_TEST_NO_BAD_ALLOC).
//-----------------------------------------------------------------------

inline bool test_can_provoke_bad_alloc()
{
  return !SKELETON_TEST_HAS_ASAN &&
         std::getenv("SKELETON_TEST_NO_BAD_ALLOC") == nullptr;
}

//-----------------------------------------------------------------------
/// Check that two Blitz arrays are equal to within a tolerance. (geocal
/// has the same macros with a BOOST_ prefix, which is Boost's own.)
//-----------------------------------------------------------------------

#define SKELETON_CHECK_MATRIX_CLOSE_TOL(A, B, tol)                             \
  BOOST_CHECK_LT(max(abs((A) - (B))), (tol))
#define SKELETON_CHECK_MATRIX_CLOSE(A, B)                                      \
  SKELETON_CHECK_MATRIX_CLOSE_TOL(A, B, 1e-8)
