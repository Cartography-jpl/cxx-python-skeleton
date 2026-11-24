#include "unit_test_support.h"
#include "virtual_diamond_example.h"

using namespace Skeleton;

namespace {
// A C++ subclass of the director class, overriding what a python subclass
// overrides: functions of the virtual bases and its own pure one.
class Weighted : public DiamondDirector {
public:
  Weighted(std::string Name, double P0, double P1)
    : DiamondDirector(std::move(Name), P0, P1)
  {
  }
  double weight() const override { return 2; }
  std::string root_name() const override
  {
    return "cpp " + DiamondDirector::root_name();
  }
  std::string nested_name() const override { return "cpp nested"; }
  blitz::Array<double, 1> parameter() const override
  {
    blitz::Array<double, 1> res(DiamondDirector::parameter());
    res *= 10;
    return res;
  }
  using DiamondDirector::parameter;
};

// Only the pure function.
class Plain : public DiamondDirector {
public:
  Plain(std::string Name, double P0, double P1)
    : DiamondDirector(std::move(Name), P0, P1)
  {
  }
  double weight() const override { return 1; }
};
}

BOOST_FIXTURE_TEST_SUITE(virtual_diamond_example, GlobalFixture)

BOOST_AUTO_TEST_CASE(director_through_the_virtual_bases)
{
  const auto d = std::make_shared<Weighted>("d", 1.0, 2.0);
  // As each virtual base.
  BOOST_CHECK_EQUAL(VirtualDiamondExample::root_name(d), "cpp Diamond d");
  BOOST_CHECK_EQUAL(VirtualDiamondExample::nested_name(d), "cpp nested");
  BOOST_CHECK_EQUAL(VirtualDiamondExample::parameter_sum(d), 30);
  BOOST_CHECK_EQUAL(d->weighted_sum(), 60);
  blitz::Array<double, 1> p(2);
  p = 3, 4;
  d->parameter(p);
  BOOST_CHECK_EQUAL(VirtualDiamondExample::parameter_sum(d), 70);
  BOOST_CHECK_EQUAL(d->print_to_string(), "DiamondDirector");
}

BOOST_AUTO_TEST_CASE(director_not_overridden)
{
  const auto d = std::make_shared<Plain>("p", 1.0, 1.0);
  BOOST_CHECK_EQUAL(VirtualDiamondExample::root_name(d), "Diamond p");
  BOOST_CHECK_EQUAL(VirtualDiamondExample::nested_name(d), "Diamond nested p");
  BOOST_CHECK_EQUAL(d->weighted_sum(), 2);
  const VirtualDiamondExample e(d);
  BOOST_CHECK(e.as_root() == std::shared_ptr<RootLike>(d));
  BOOST_CHECK(e.as_generic() == std::shared_ptr<GenericObject>(d));
}

BOOST_AUTO_TEST_SUITE_END()
