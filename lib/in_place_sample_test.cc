#include "unit_test_support.h"
#include "in_place_sample.h"
#include "serialize_function.h"

using namespace Skeleton;

namespace {
// A C++ subclass that changes each argument in place, as a python
// override does through the trampoline.
class Doubler : public EffectLike {
public:
  void apply_effect(SpectrumValue& Spec, const GridLike& G) const override
  {
    Spec.value(Spec.value() * G.n());
  }
  void fill(blitz::Array<double, 1>& A) const override
  {
    A.resize(A.rows() + 1);
    A = 2;
  }
  void add_names(std::vector<std::string>& Names) const override
  {
    EffectLike::add_names(Names);
    Names.emplace_back("doubler");
  }
};

// Only the pure function: the others are EffectLike's.
class Plain : public EffectLike {
public:
  void apply_effect(SpectrumValue& Spec, const GridLike&) const override
  {
    Spec.value(-Spec.value());
  }
};
}

BOOST_FIXTURE_TEST_SUITE(in_place_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(base_implementations)
{
  const Plain p;
  BOOST_CHECK_EQUAL(p.applied(3, 5), -3);
  BOOST_CHECK_EQUAL(p.extended(4, 2.5), 10);
  const blitz::Array<double, 1> a = p.filled(3);
  BOOST_CHECK_EQUAL(a.rows(), 3);
  BOOST_CHECK(blitz::all(a == 1));
  const std::vector<std::string> expect{"first", "cpp"};
  BOOST_CHECK(p.names() == expect);
  const blitz::Array<std::string, 1> n = p.state_names(2);
  BOOST_CHECK_EQUAL(EffectLike::joined(n), "cpp0,cpp1");
  BOOST_CHECK_EQUAL(p.print_to_string(), "EffectLike");
}

BOOST_AUTO_TEST_CASE(overrides_change_the_argument)
{
  const Doubler d;
  BOOST_CHECK_EQUAL(d.applied(3, 5), 15);
  // The override resized the caller's array.
  const blitz::Array<double, 1> a = d.filled(3);
  BOOST_CHECK_EQUAL(a.rows(), 4);
  BOOST_CHECK(blitz::all(a == 2));
  const std::vector<std::string> expect{"first", "cpp", "doubler"};
  BOOST_CHECK(d.names() == expect);
}

BOOST_AUTO_TEST_CASE(string_arrays)
{
  const blitz::Array<std::string, 2> g = EffectLike::name_grid(2, 3);
  BOOST_CHECK_EQUAL(g.rows(), 2);
  BOOST_CHECK_EQUAL(g.cols(), 3);
  BOOST_CHECK_EQUAL(g(1, 2), "12");
  BOOST_CHECK_EQUAL(EffectLike::joined(blitz::Array<std::string, 1>()), "");
}

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
BOOST_AUTO_TEST_CASE(access_holder_serialize)
{
  const auto h = std::make_shared<AccessHolder>(OperatorEnumSample::WRITE);
  BOOST_CHECK(h->is_write());
  const auto r = serialize_read_string<AccessHolder>(serialize_write_string(h));
  BOOST_REQUIRE(r);
  BOOST_CHECK(r->access() == OperatorEnumSample::WRITE);
  BOOST_CHECK(r->is_write());
}
#endif

BOOST_AUTO_TEST_SUITE_END()
