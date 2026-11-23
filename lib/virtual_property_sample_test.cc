#include "unit_test_support.h"
#include "virtual_property_sample.h"

using namespace Skeleton;

BOOST_FIXTURE_TEST_SUITE(virtual_property_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(cpp)
{
  FixedShape f;
  BOOST_CHECK_EQUAL(f.twice_channels(), 6);
  SizedLike s;
  BOOST_CHECK_EQUAL(s.twice_size(), 3);
}

BOOST_AUTO_TEST_SUITE_END()
