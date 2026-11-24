#include "unit_test_support.h"
#include "array_ad_sample.h"
#include "serialize_function.h"

using namespace Skeleton;

BOOST_FIXTURE_TEST_SUITE(array_ad_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(ramp_and_grid)
{
  const ArrayAdLike<double, 1> a = ArrayAdUser::ramp(4, 2);
  BOOST_CHECK_EQUAL(a.rows(), 4);
  BOOST_CHECK_EQUAL(a.number_variable(), 2);
  BOOST_CHECK_EQUAL(a.value()(3), 3);
  BOOST_CHECK_EQUAL(a.jacobian()(2, 0), 1);
  BOOST_CHECK_EQUAL(a.jacobian()(2, 1), 0);
  const AutoDerivativeLike e = a.element(1);
  BOOST_CHECK_EQUAL(e.value(), 1);
  BOOST_CHECK_EQUAL(e.number_variable(), 2);
  BOOST_CHECK_EQUAL(e.gradient()(0), 0);
  BOOST_CHECK_EQUAL(e.gradient()(1), 1);
  const ArrayAdLike<double, 2> g = ArrayAdUser::grid(2, 3, 1);
  BOOST_CHECK_EQUAL(g.value()(1, 2), 12);
  BOOST_CHECK_EQUAL(g.jacobian().extent(2), 1);
  BOOST_CHECK(blitz::all(g.jacobian() == 0));
  BOOST_CHECK_EQUAL(g.print_to_string(), "ArrayAdLike<2>");
}

// The constructor copies the value array: the object doesn't share the
// caller's data.
BOOST_AUTO_TEST_CASE(value_is_copied)
{
  blitz::Array<double, 1> v(2);
  v = 1, 2;
  const ArrayAdLike<double, 1> a(v, 1);
  v(0) = 10;
  BOOST_CHECK_EQUAL(a.value()(0), 1);
}

BOOST_AUTO_TEST_CASE(array_of_auto_derivative)
{
  const blitz::Array<AutoDerivativeLike, 1> a = ArrayAdUser::make(3);
  BOOST_CHECK_EQUAL(a.rows(), 3);
  BOOST_CHECK_EQUAL(a(2).value(), 2);
  BOOST_CHECK_EQUAL(a(2).gradient()(1), -2);
  const AutoDerivativeLike s = ArrayAdUser::sum(a);
  BOOST_CHECK_EQUAL(s.value(), 3);
  BOOST_CHECK_EQUAL(s.gradient()(0), 3);
  BOOST_CHECK_EQUAL(s.gradient()(1), -3);
  const AutoDerivativeLike none =
      ArrayAdUser::sum(blitz::Array<AutoDerivativeLike, 1>());
  BOOST_CHECK_EQUAL(none.value(), 0);
  BOOST_CHECK_EQUAL(none.number_variable(), 0);
}

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
BOOST_AUTO_TEST_CASE(serialize)
{
  const auto a =
      std::make_shared<ArrayAdLike<double, 1>>(ArrayAdUser::ramp(4, 2));
  const auto r =
      serialize_read_string<ArrayAdLike<double, 1>>(serialize_write_string(a));
  BOOST_REQUIRE(r);
  BOOST_CHECK(blitz::all(r->value() == a->value()));
  BOOST_CHECK(blitz::all(r->jacobian() == a->jacobian()));
  const auto g =
      std::make_shared<ArrayAdLike<double, 2>>(ArrayAdUser::grid(2, 3, 2));
  const auto rg =
      serialize_read_string<ArrayAdLike<double, 2>>(serialize_write_string(g));
  BOOST_REQUIRE(rg);
  BOOST_CHECK(blitz::all(rg->value() == g->value()));
  BOOST_CHECK_EQUAL(rg->number_variable(), 2);
}
#endif

BOOST_AUTO_TEST_SUITE_END()
