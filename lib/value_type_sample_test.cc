#include "unit_test_support.h"
#include "value_type_sample.h"
#include "skeleton_serialize_support.h"
#include <boost/archive/polymorphic_binary_iarchive.hpp>
#include <boost/archive/polymorphic_binary_oarchive.hpp>
#include <boost/archive/polymorphic_xml_iarchive.hpp>
#include <boost/archive/polymorphic_xml_oarchive.hpp>
#include <format>
#include <sstream>

using namespace Skeleton;

namespace Skeleton {
//-----------------------------------------------------------------------
// ToyValue as it would have been as a GenericObject class: the same
// fields and serialize, with the GenericObject base, exported. For the
// archive tests: a value type writes the bytes its GenericObject twin
// wrote.
//-----------------------------------------------------------------------

class ToyValueTwin : public Printable<ToyValueTwin> {
public:
  ToyValueTwin(double Line = 0, double Sample = 0) : line(Line), sample(Sample)
  {
  }
  void print(std::ostream& Os) const { Os << "ToyValueTwin"; }
  double line;
  double sample;
private:
  friend class boost::serialization::access;
  template<class Archive> void serialize(Archive& ar, const unsigned int)
  {
    SKELETON_GENERIC_BASE(ToyValueTwin);
    ar& SKELETON_NVP(line) & SKELETON_NVP(sample);
  }
};

// A class holding V in the three ways geocal's classes hold a Time or an
// ImageCoordinate.
template<class V> struct ByValueHolder {
  V v;
  std::vector<V> vs;
  std::shared_ptr<V> p;
  template<class Archive> void serialize(Archive& ar, const unsigned int)
  {
    ar& SKELETON_NVP(v) & SKELETON_NVP(vs) & SKELETON_NVP(p);
  }
};
}

SKELETON_EXPORT_KEY(ToyValueTwin);
BOOST_CLASS_EXPORT_IMPLEMENT(Skeleton::ToyValueTwin);

namespace {
template<class V> ByValueHolder<V> make_holder()
{
  ByValueHolder<V> h;
  h.v = V(1, 2);
  h.vs = {V(3, 4), V(5, 6)};
  h.p = std::make_shared<V>(7, 8);
  return h;
}

template<class OArchive, class T> std::string write(const T& Obj)
{
  std::ostringstream os;
  {
    OArchive oa(os);
    oa << boost::serialization::make_nvp("holder", Obj);
  }
  return os.str();
}

template<class IArchive, class T> T read(const std::string& Data)
{
  std::istringstream is(Data);
  IArchive ia(is);
  T res;
  ia >> boost::serialization::make_nvp("holder", res);
  return res;
}

std::string replace_all(std::string S, const std::string& From,
                        const std::string& To)
{
  for(auto i = S.find(From); i != std::string::npos;
      i = S.find(From, i + To.size()))
    S.replace(i, From.size(), To);
  return S;
}
}

BOOST_FIXTURE_TEST_SUITE(value_type_sample, GlobalFixture)

BOOST_AUTO_TEST_CASE(size)
{
  // What moving off GenericObject gains: the members only.
  BOOST_CHECK_EQUAL(sizeof(ToyValue), 2 * sizeof(double));
  BOOST_CHECK_GT(sizeof(ToyValueTwin), 2 * sizeof(double));
  // A value hierarchy keeps its vtable pointer, not the GenericObject base.
  BOOST_CHECK_EQUAL(sizeof(ToyQuantity), sizeof(void*) + sizeof(double));
}

BOOST_AUTO_TEST_CASE(by_value_same_bytes)
{
  // Held by value, in a vector and through a pointer to its own type, a
  // value type is written as its GenericObject twin was, XML and binary:
  // classes holding one need no version branch.
  auto h = make_holder<ToyValue>();
  auto ht = make_holder<ToyValueTwin>();
  using namespace boost::archive;
  std::string x = write<polymorphic_xml_oarchive>(h);
  BOOST_CHECK_EQUAL(x, write<polymorphic_xml_oarchive>(ht));
  std::string b = write<polymorphic_binary_oarchive>(h);
  BOOST_CHECK(b == write<polymorphic_binary_oarchive>(ht));
  // And the twin's archive (an old file) reads as the value type.
  auto r = read<polymorphic_binary_iarchive, ByValueHolder<ToyValue>>(
      write<polymorphic_binary_oarchive>(ht));
  BOOST_CHECK(r.v == ToyValue(1, 2));
  BOOST_CHECK(r.vs.at(1) == ToyValue(5, 6));
  BOOST_CHECK(*r.p == ToyValue(7, 8));
  auto rx = read<polymorphic_xml_iarchive, ByValueHolder<ToyValue>>(
      write<polymorphic_xml_oarchive>(ht));
  BOOST_CHECK(rx.vs.at(0) == ToyValue(3, 4));
}

BOOST_AUTO_TEST_CASE(stand_in_reads_old_bare_value)
{
  // A bare value written as the top object when it was a GenericObject
  // (an old pickle): a record with the class name. The twin's record,
  // under ToyValue's name, is what it was; it reads as the stand-in.
  std::shared_ptr<GenericObject> twin = std::make_shared<ToyValueTwin>(3, 4);
  std::string old = replace_all(serialize_write_string(twin),
                                "Skeleton::ToyValueTwin", "Skeleton::ToyValue");
  BOOST_CHECK(old.find("class_name=\"Skeleton::ToyValue\"") !=
              std::string::npos);
  auto g = serialize_read_generic_string(old);
  auto s = std::dynamic_pointer_cast<ValueStandIn<ToyValue>>(g);
  BOOST_REQUIRE(s);
  BOOST_CHECK(s->value() == ToyValue(3, 4));
  // Writing a bare value (as the python bindings do, in a stand-in) gives
  // the same bytes again.
  std::shared_ptr<GenericObject> si =
      std::make_shared<ValueStandIn<ToyValue>>(ToyValue(3, 4));
  BOOST_CHECK_EQUAL(serialize_write_string(si), old);
}

BOOST_AUTO_TEST_CASE(holder_round_trip)
{
  auto h = std::make_shared<ToyHolder>();
  auto r = serialize_read_string<ToyHolder>(serialize_write_string(h));
  BOOST_CHECK(r->value() == ToyValue(1, 2));
  BOOST_CHECK(r->values().at(1) == ToyValue(5, 6));
  BOOST_REQUIRE(r->value_ptr());
  BOOST_CHECK(*r->value_ptr() == ToyValue(7, 8));
  const auto& q = dynamic_cast<const ToyNamedQuantity&>(r->quantity());
  BOOST_CHECK_EQUAL(q.name, "nine");
  BOOST_CHECK_EQUAL(r->array().sum(), 3);
  auto rb = serialize_read_binary_string<ToyHolder>(
      serialize_write_binary_string(h));
  BOOST_CHECK(rb->value() == ToyValue(1, 2));
}

BOOST_AUTO_TEST_CASE(print)
{
  BOOST_CHECK_EQUAL(ToyValue(1, 2).print_to_string(), "ToyValue: (1, 2)");
  // Through the root of the hierarchy: the derived class's print.
  ToyNamedQuantity n(3, "three");
  const ToyQuantity& q = n;
  std::ostringstream os;
  os << q;
  BOOST_CHECK_EQUAL(os.str(), "ToyNamedQuantity: three 3");
  BOOST_CHECK_EQUAL(std::format("{}", q), "ToyNamedQuantity: three 3");
  BOOST_CHECK_EQUAL(std::format("{:>12}", ToyValue(1, 2)),
                    "ToyValue: (1, 2)");
  BOOST_CHECK_EQUAL(ToyArrayDouble(2, 1.5).print_to_string(),
                    "ToyArray: 2 values, sum 3");
}

BOOST_AUTO_TEST_CASE(copy_rule)
{
  // The copy constructor shares the Blitz memory; the copy rule doesn't.
  ToyArrayDouble a(3, 1.0);
  ToyArrayDouble shallow(a);
  ToyArrayDouble deep = value_copy<ToyArrayDouble>::copy(a);
  a.scale(2);
  BOOST_CHECK_EQUAL(shallow.sum(), 6);
  BOOST_CHECK_EQUAL(deep.sum(), 3);
  // The default rule is the copy constructor.
  BOOST_CHECK(value_copy<ToyValue>::copy(ToyValue(1, 2)) == ToyValue(1, 2));
  BOOST_CHECK(has_value_copy_rule<ToyArrayDouble>);
  BOOST_CHECK(!has_value_copy_rule<ToyValue>);
}

BOOST_AUTO_TEST_CASE(marks)
{
  BOOST_CHECK(is_value_type_v<ToyValue>);
  BOOST_CHECK(is_value_type_v<ToyQuantity>);
  BOOST_CHECK(is_value_type_v<ToyNamedQuantity>);
  // A class template, by partial specialization
  BOOST_CHECK(is_value_type_v<ToyArray<double>>);
  BOOST_CHECK(is_value_type_v<ToyArray<int>>);
  // Unmarked plain class: not a value
  BOOST_CHECK(!is_value_type_v<ToyHandle>);
  // A copyable GenericObject class is a value unless marked
  BOOST_CHECK(is_value_type_v<ToyValueTwin>);
  BOOST_CHECK(!is_value_type_v<ToyShared>);
  // Abstract or not copyable: never
  BOOST_CHECK(!is_value_type_v<GenericObject>);
}

BOOST_AUTO_TEST_SUITE_END()
