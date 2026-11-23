#include "unit_test_support.h"
#include "auto_derivative_like.h"
#include <blitz/array.h>
#include <algorithm>
#include <utility>
#include <vector>

// The Blitz copy rule (framework_prototype_plan.md P1, cxx_python_rules/
// README.md "Blitz arrays as members"): a blitz::Array shares its data when
// copy constructed and copies elements when assigned. So a class with a
// Blitz member can be swapped, sorted or erased by value only if it has a
// deep copy. Four shapes of a class with a value and a Blitz member; each
// is swapped and sorted.

using namespace Skeleton;

namespace {
// Rule of zero: memberwise copy and move.
struct RuleOfZero {
  double v = 0;
  blitz::Array<double, 1> a;
};

// Defaulted copy, no moves (a move copies).
// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
struct DefaultCopyNoMove {
  DefaultCopyNoMove() = default;
  DefaultCopyNoMove(const DefaultCopyNoMove&) = default;
  DefaultCopyNoMove& operator=(const DefaultCopyNoMove&) = default;
  double v = 0;
  blitz::Array<double, 1> a;
};

// framework's ArrayAd (lib/Support/array_ad.h): the copy constructor
// shares the arrays (as Blitz does), the assignment copies the elements
// into the target's array (a deep copy only into an empty target).
// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
struct ArrayAdLike {
  ArrayAdLike() = default;
  // Memberwise: shares the array, as Blitz's copy does.
  ArrayAdLike(const ArrayAdLike&) = default;
  ArrayAdLike& operator=(const ArrayAdLike& V)
  {
    v = V.v;
    if(a.rows() == 0)
      a.reference(V.a.copy());
    else
      a = V.a;
    return *this;
  }
  double v = 0;
  blitz::Array<double, 1> a;
};

template<class T> T make(double V)
{
  T r;
  r.v = V;
  r.a.resize(2);
  r.a = V, -V;
  return r;
}

template<class T> bool holds(const T& X, double V)
{
  return X.v == V && X.a.rows() == 2 && X.a(0) == V && X.a(1) == -V;
}

// std::swap of two objects, then std::sort of three (out of order): true
// if every object ends with its own value and array.
template<class T> bool swap_and_sort_correct()
{
  T x = make<T>(1);
  T y = make<T>(2);
  std::swap(x, y);
  bool ok = holds(x, 2) && holds(y, 1);
  std::vector<T> s;
  s.push_back(make<T>(3));
  s.push_back(make<T>(1));
  s.push_back(make<T>(2));
  std::ranges::sort(s, [](const T& A, const T& B) { return A.v < B.v; });
  return ok && holds(s[0], 1) && holds(s[1], 2) && holds(s[2], 3);
}

AutoDerivativeLike make_ad(double V)
{
  blitz::Array<double, 1> g(2);
  g = V, -V;
  return {V, g};
}

bool holds_ad(const AutoDerivativeLike& X, double V)
{
  return X.value() == V && X.number_variable() == 2 && X.gradient()(0) == V &&
         X.gradient()(1) == -V;
}
}

BOOST_FIXTURE_TEST_SUITE(blitz_copy_rule, GlobalFixture)

// The first three end with duplicated values: the swap's temporary shares
// the first object's array, and the assignment into the first object
// writes through it.
BOOST_AUTO_TEST_CASE(memberwise_copies_break_swap_and_sort)
{
  BOOST_CHECK(!swap_and_sort_correct<RuleOfZero>());
  BOOST_CHECK(!swap_and_sort_correct<DefaultCopyNoMove>());
  BOOST_CHECK(!swap_and_sort_correct<ArrayAdLike>());
}

// A user-written deep copy (AutoDerivativeLike, as framework's
// AutoDerivative) is correct.
BOOST_AUTO_TEST_CASE(deep_copy_is_correct)
{
  AutoDerivativeLike x = make_ad(1);
  AutoDerivativeLike y = make_ad(2);
  std::swap(x, y);
  BOOST_CHECK(holds_ad(x, 2));
  BOOST_CHECK(holds_ad(y, 1));
  std::vector<AutoDerivativeLike> s{make_ad(3), make_ad(1), make_ad(2)};
  std::ranges::sort(
      s, [](const AutoDerivativeLike& A, const AutoDerivativeLike& B) {
        return A.value() < B.value();
      });
  BOOST_CHECK(holds_ad(s[0], 1));
  BOOST_CHECK(holds_ad(s[1], 2));
  BOOST_CHECK(holds_ad(s[2], 3));
  // Erasing by value shifts the elements down by assignment.
  s.erase(s.begin());
  BOOST_CHECK(holds_ad(s[0], 2));
  BOOST_CHECK(holds_ad(s[1], 3));
}

BOOST_AUTO_TEST_SUITE_END()
