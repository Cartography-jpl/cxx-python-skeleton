#include "unit_test_support.h"
#include "spectrum_observer_sample.h"

using namespace Skeleton;

namespace {
class Counter : public Observer<SpectrumLikePtr> {
public:
  void notify_update(const SpectrumLikePtr& S) override { last = S; }
  SpectrumLikePtr last;
};
}

BOOST_FIXTURE_TEST_SUITE(spectrum_observer_sample, GlobalFixture)

// A class other than T derives from a value Observable
// (observable_value_type) and notifies with the shared_ptr it keeps.
BOOST_AUTO_TEST_CASE(value_observable)
{
  static_assert(observable_value_type<SpectrumLikePtr>);
  static_assert(observable_value_type<SpectrumLikeVector>);
  static_assert(!observable_value_type<SpectrumSource>);
  SpectrumSource src;
  auto c = std::make_shared<Counter>();
  src.add_observer(*c);
  auto s = src.produce("a");
  BOOST_CHECK(c->last == s);
  BOOST_CHECK_EQUAL(c->last->name(), "a");
}

BOOST_AUTO_TEST_SUITE_END()
