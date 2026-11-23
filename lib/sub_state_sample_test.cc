#include "unit_test_support.h"
#include "sub_state_sample.h"
#include "serialize_function.h"

using namespace Skeleton;

namespace {
class ConstantPressure : public PressureImpBaseLike {
public:
  explicit ConstantPressure(std::vector<double> Coeff)
    : PressureImpBaseLike(std::move(Coeff))
  {
  }
  double calc_surface_pressure() const override { return coefficient()[0]; }
  std::string state_name(int I) const override
  {
    return "c" + std::to_string(I);
  }
};
}

BOOST_FIXTURE_TEST_SUITE(sub_state_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(virtuals_through_bases)
{
  ConstantPressure p({2.5, 1});
  BOOST_CHECK_EQUAL(surface_pressure_of(p), 250);
  BOOST_CHECK_EQUAL(pressure_state_names(p), "c0, c1");
  BOOST_CHECK_EQUAL(p.sub_state_size(), 2);
  p.update_sub_state({3});
  BOOST_CHECK_EQUAL(surface_pressure_of(p), 300);
  BOOST_CHECK_EQUAL(p.print_to_string(), "PressureImpBaseLike");
}

BOOST_AUTO_TEST_SUITE_END()
