#include "unit_test_support.h"
#include "archive_test_support.h"
#include "skeleton_serialize_support.h"
#include "generic_object_sample.h"
#include "generic_object_map.h"
#include "director_example.h"
#include "array_sample.h"
#include "auto_derivative_like.h"
#include "observer_example.h"
#include "multi_base_example.h"
#include "virtual_diamond_example.h"
#include "serialize_function.h"
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
#include <boost/archive/polymorphic_xml_iarchive.hpp>
#include <boost/archive/polymorphic_binary_iarchive.hpp>
#endif
#include <fstream>
#include <locale>
#include <iterator>
#include <utility>

// Check that we can read the archives in unit_test_data/golden. These
// were written by golden_archive_generator.cc, see the README.md in that
// directory.
//
// "The same bytes" below is without Boost's own archive version number in
// the header, which a new Boost release may raise (archive_test_support.h).

using namespace Skeleton;

BOOST_FIXTURE_TEST_SUITE(golden_archive, GlobalFixture)

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
namespace {
template<class T>
std::shared_ptr<T> read_golden(const std::string& Dir, const std::string& Name,
                               bool Binary)
{
  std::string f = Dir + "golden/" + Name + (Binary ? ".bin" : ".xml");
  std::shared_ptr<T> r =
      Binary ? serialize_read_binary<T>(f) : serialize_read<T>(f);
  BOOST_REQUIRE(r);
  return r;
}

template<class T, int D>
void check_array(const std::string& Dir, const std::string& Name, bool Binary)
{
  std::string f = Dir + "golden/" + Name + (Binary ? ".bin" : ".xml");
  std::ifstream is(f, Binary ? std::ios::binary : std::ios::in);
  BOOST_REQUIRE(is.good());
  // A Boost archive made directly uses the stream's locale (the global
  // one), so set the classic locale as serialize_function.cc does.
  is.imbue(std::locale::classic());
  blitz::Array<T, D> a;
  if(Binary) {
    boost::archive::polymorphic_binary_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  } else {
    boost::archive::polymorphic_xml_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  }
  int sz = 1;
  for(int i = 0; i < D; ++i) {
    BOOST_CHECK_EQUAL(a.extent(i), (i == 0 ? 3 : 2));
    sz *= a.extent(i);
  }
  BOOST_REQUIRE_EQUAL(a.size(), sz);
  for(int i = 0; i < sz; ++i)
    BOOST_CHECK_EQUAL(a.data()[i], static_cast<T>(i % 2 == 0 ? i : -i));
}

template<int D>
void check_string_array(const std::string& Dir, const std::string& Name,
                        bool Binary)
{
  std::string f = Dir + "golden/" + Name + (Binary ? ".bin" : ".xml");
  std::ifstream is(f, Binary ? std::ios::binary : std::ios::in);
  BOOST_REQUIRE(is.good());
  // A Boost archive made directly uses the stream's locale (the global
  // one), so set the classic locale as serialize_function.cc does.
  is.imbue(std::locale::classic());
  blitz::Array<std::string, D> a;
  if(Binary) {
    boost::archive::polymorphic_binary_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  } else {
    boost::archive::polymorphic_xml_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  }
  BOOST_REQUIRE_EQUAL(a.size(), D == 1 ? 3 : 6);
  for(std::size_t i = 0; i < a.size(); ++i)
    BOOST_CHECK_EQUAL(a.data()[i], "s" + std::to_string(i));
}

template<int D>
void check_ad_array(const std::string& Dir, const std::string& Name,
                    bool Binary)
{
  std::string f = Dir + "golden/" + Name + (Binary ? ".bin" : ".xml");
  std::ifstream is(f, Binary ? std::ios::binary : std::ios::in);
  BOOST_REQUIRE(is.good());
  is.imbue(std::locale::classic());
  blitz::Array<AutoDerivativeLike, D> a;
  if(Binary) {
    boost::archive::polymorphic_binary_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  } else {
    boost::archive::polymorphic_xml_iarchive ia(is);
    ia >> SKELETON_NVP2("array", a);
  }
  BOOST_REQUIRE_EQUAL(a.size(), D == 1 ? 3u : 3u << (D - 1));
  for(std::size_t i = 0; i < a.size(); ++i) {
    const AutoDerivativeLike& v = a.data()[i];
    BOOST_CHECK_EQUAL(v.value(), static_cast<double>(i));
    BOOST_REQUIRE_EQUAL(v.number_variable(), i % 3 == 2 ? 0 : 2);
    if(v.number_variable() > 0) {
      BOOST_CHECK_EQUAL(v.gradient()(0), static_cast<double>(i));
      BOOST_CHECK_EQUAL(v.gradient()(1), -static_cast<double>(i));
    }
  }
}

template<class T>
void check_arrays(const std::string& Dir, const std::string& Type, bool Binary)
{
  std::string b = "blitz_" + Type + "_array_";
  check_array<T, 1>(Dir, b + "1d", Binary);
  check_array<T, 2>(Dir, b + "2d", Binary);
  check_array<T, 3>(Dir, b + "3d", Binary);
  check_array<T, 4>(Dir, b + "4d", Binary);
  check_array<T, 5>(Dir, b + "5d", Binary);
}
}

// The comparison the other cases use ignores Boost's archive version number
// in the header, and nothing else.
BOOST_AUTO_TEST_CASE(archive_version_ignored)
{
  auto xml = [](const std::string& Version, const std::string& Class_version) {
    return "<boost_serialization signature=\"serialization::archive\" "
           "version=\"" +
           Version + "\">\n<skeleton_object class_id=\"0\" version=\"" +
           Class_version + "\">\n";
  };
  BOOST_CHECK(same_archive(xml("20", "1"), xml("21", "1")));
  BOOST_CHECK(same_archive(xml("20", "1"), xml("100", "1")));
  BOOST_CHECK(!same_archive(xml("20", "1"), xml("20", "2")));
  BOOST_CHECK(!same_archive(xml("20", "1"), xml("21", "2")));

  auto binary = [](char Version, char Data) {
    std::string r(8, '\0');
    r[0] = 22;
    r += "serialization::archive";
    r += Version;
    r += '\0';
    r += Data;
    return r;
  };
  BOOST_CHECK(same_archive(binary(20, 'a'), binary(21, 'a')));
  BOOST_CHECK(!same_archive(binary(20, 'a'), binary(20, 'b')));
  BOOST_CHECK(!same_archive("a", "b"));

  // The headers this Boost writes are the ones recognized
  auto a = std::make_shared<GenericObjectA>(7);
  std::string s = serialize_write_string(a);
  BOOST_CHECK(without_archive_version(s) != s);
  s = serialize_write_binary_string(a);
  BOOST_CHECK(without_archive_version(s) != s);
}

BOOST_AUTO_TEST_CASE(generic_objects)
{
  for(bool binary : {false, true}) {
    auto a = read_golden<GenericObjectA>(test_data_dir(), "generic_object_a",
                                         binary);
    BOOST_CHECK_EQUAL(a->v(), 7);
    auto b = read_golden<GenericObjectB>(test_data_dir(), "generic_object_b",
                                         binary);
    BOOST_CHECK_EQUAL(b->a()->v(), 7);
    auto b2 = read_golden<GenericObjectB2>(test_data_dir(), "generic_object_b2",
                                           binary);
    BOOST_CHECK_EQUAL(b2->a().v(), 8);
    auto c = read_golden<GenericObjectC>(test_data_dir(), "generic_object_c",
                                         binary);
    BOOST_CHECK(!c->a());
  }
}

BOOST_AUTO_TEST_CASE(array_sample)
{
  // Written with boost::array and boost::optional; must keep loading
  // with std::array and std::optional.
  for(bool binary : {false, true}) {
    auto a = read_golden<ArraySample>(test_data_dir(), "array_sample", binary);
    BOOST_CHECK_EQUAL(a->position_[0], 0.5);
    BOOST_CHECK_EQUAL(a->position_[1], -1.25);
    BOOST_CHECK_EQUAL(a->position_[2], 3e8);
    blitz::Array<double, 2> m = a->matrix();
    BOOST_CHECK_EQUAL(m(0, 0), 1.5);
    BOOST_CHECK_EQUAL(m(0, 1), -2);
    BOOST_CHECK_EQUAL(m(0, 2), 3);
    BOOST_CHECK_EQUAL(m(1, 0), 4);
    BOOST_CHECK_EQUAL(m(1, 1), 5);
    BOOST_CHECK_EQUAL(m(1, 2), -6.5);
    // optional == value is false for an empty optional.
    BOOST_CHECK(a->count() == 42);
    BOOST_CHECK(a->scale() == 2.5);
    // Both empty; count is set in a default constructed ArraySample, so
    // this also checks that loading clears it.
    auto e =
        read_golden<ArraySample>(test_data_dir(), "array_sample_empty", binary);
    BOOST_CHECK(!e->count());
    BOOST_CHECK(!e->scale());
    BOOST_CHECK_EQUAL(e->position_[2], 3);
    BOOST_CHECK_EQUAL(e->matrix()(1, 2), 6);
    // Writing what we read gives the golden file byte for byte, so the
    // archive layout is unchanged too, not just readable.
    for(const auto& [name, obj] :
        {std::pair{"array_sample", a}, std::pair{"array_sample_empty", e}}) {
      std::string f =
          test_data_dir() + "golden/" + name + (binary ? ".bin" : ".xml");
      std::ifstream in(f, std::ios::binary);
      std::string golden((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
      std::string rewritten = binary ? serialize_write_binary_string(obj)
                                     : serialize_write_string(obj);
      BOOST_CHECK_MESSAGE(same_archive(rewritten, golden),
                          f << " rewritten differs");
    }
  }
}

BOOST_AUTO_TEST_CASE(generic_object_map)
{
  for(bool binary : {false, true}) {
    auto m = read_golden<GenericObjectMap>(test_data_dir(),
                                           "generic_object_map", binary);
    BOOST_CHECK_EQUAL(m->size(), 4u);
    auto a = m->get<GenericObjectA>("a");
    auto b = m->get<GenericObjectB>("b");
    auto c = m->get<GenericObjectC>("c");
    auto b2 = m->get<GenericObjectB2>("b2");
    BOOST_REQUIRE(a && b && c && b2);
    BOOST_CHECK_EQUAL(a->v(), 1);
    BOOST_CHECK(b->a().get() == a.get());
    BOOST_CHECK(c->a().get() == a.get());
    BOOST_CHECK_EQUAL(b2->a().v(), 2);
  }
}

BOOST_AUTO_TEST_CASE(director_example)
{
  for(bool binary : {false, true}) {
    auto e1 = read_golden<DirectorExample>(test_data_dir(), "director_example",
                                           binary);
    BOOST_CHECK_EQUAL(e1->name(), "e1");
    BOOST_CHECK_EQUAL(e1->func(10), 15);
    auto e2 = read_golden<DirectorExampleNested>(
        test_data_dir(), "director_example_nested", binary);
    BOOST_CHECK_EQUAL(e2->name(), "e2");
    BOOST_CHECK_EQUAL(e2->func(10), 16);
    BOOST_CHECK_EQUAL(e2->obj()->name(), "e1");
    auto m = read_golden<GenericObjectMap>(test_data_dir(),
                                           "director_example_map", binary);
    auto m1 = m->get<DirectorExample>("e1");
    auto m2 = m->get<DirectorExampleNested>("e2");
    auto mw = m->get<DirectorExampleWeakPtr>("weak");
    BOOST_REQUIRE(m1 && m2 && mw);
    BOOST_CHECK(m2->obj().get() == m1.get());
    BOOST_CHECK(mw->a().get() == m1.get());
    auto u = read_golden<DirectorExampleUser>(test_data_dir(),
                                              "director_example_user", binary);
    BOOST_CHECK_EQUAL(u->value()->name(), "e1");
    BOOST_REQUIRE_EQUAL(u->value_vec().size(), 2u);
    BOOST_CHECK_EQUAL(u->value_vec()[1]->name(), "e2");
    BOOST_REQUIRE_EQUAL(u->value_vec_vec().size(), 2u);
    BOOST_CHECK_EQUAL(u->value_vec_vec()[1].size(), 2u);
    BOOST_CHECK(u->value_vec_vec()[1][1].get() == u->value().get());
    BOOST_CHECK_EQUAL(u->value_vec_int().size(), 3u);
    BOOST_CHECK_EQUAL(u->value_vec_vec_int()[1][1], 6);
  }
}

BOOST_AUTO_TEST_CASE(observer)
{
  for(bool binary : {false, true}) {
    auto m =
        read_golden<GenericObjectMap>(test_data_dir(), "observer_map", binary);
    auto ob = m->get<ObservableExample>("observable");
    auto ctor = m->get<ObserverExample>("ctor");
    auto plain = m->get<ObserverExample>("plain");
    auto cache = m->get<CacheExample>("cache");
    BOOST_REQUIRE(ob && ctor && plain && cache);
    BOOST_CHECK_EQUAL(ob->value(), 2.5);
    // ctor, plain and kept; dropped wasn't in the archive.
    BOOST_CHECK_EQUAL(ob->number_observer(), 3);
    BOOST_CHECK_EQUAL(ob->number_cache_observer(), 1);
    BOOST_CHECK(ctor->observed().get() == ob.get());
    BOOST_CHECK(cache->observed().get() == ob.get());
    BOOST_CHECK_EQUAL(ctor->notify_count(), 1);
    BOOST_CHECK_EQUAL(plain->last_value(), 2.5);
    ob->value(4);
    BOOST_CHECK_EQUAL(ctor->notify_count(), 2);
    BOOST_CHECK_EQUAL(plain->notify_count(), 2);
    BOOST_CHECK_EQUAL(cache->value(), 8);
    auto c =
        read_golden<ObserverExample>(test_data_dir(), "observer_ctor", binary);
    BOOST_CHECK_EQUAL(c->name(), "ctor");
    BOOST_REQUIRE(c->observed());
    // Re-registered in load()
    BOOST_CHECK_EQUAL(c->observed()->number_observer(), 2);
    c->observed()->value(3);
    BOOST_CHECK_EQUAL(c->last_value(), 3);
  }
}

BOOST_AUTO_TEST_CASE(multi_base)
{
  for(bool binary : {false, true}) {
    auto cam = read_golden<SimpleCameraLike>(test_data_dir(),
                                             "simple_camera_like", binary);
    BOOST_CHECK_EQUAL(cam->focal_length(), 10);
    BOOST_CHECK_EQUAL(cam->number_band(), 3);
    auto d = read_golden<Diamond>(test_data_dir(), "diamond", binary);
    BOOST_CHECK_EQUAL(d->root_name(), "Diamond d");
    BOOST_CHECK_EQUAL(d->parameter_sum(), 3);
  }
}

BOOST_AUTO_TEST_CASE(rewrite_identical)
{
  // Every golden object archive, read and written again, gives the same
  // bytes (e.g. the switch to std::shared_ptr mustn't change the
  // archives).
  for(const char* name :
      {"generic_object_a", "generic_object_b", "generic_object_b2",
       "generic_object_c", "generic_object_map", "director_example",
       "director_example_nested", "director_example_map",
       "director_example_user", "array_sample", "array_sample_empty",
       "observer_map", "observer_ctor", "simple_camera_like", "diamond",
       "column_major_sample", "template_sample"}) {
    for(bool binary : {false, true}) {
      auto obj = read_golden<GenericObject>(test_data_dir(), name, binary);
      std::string f =
          test_data_dir() + "golden/" + name + (binary ? ".bin" : ".xml");
      std::ifstream in(f, std::ios::binary);
      std::string golden((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
      std::string rewritten = binary ? serialize_write_binary_string(obj)
                                     : serialize_write_string(obj);
      BOOST_CHECK_MESSAGE(same_archive(rewritten, golden),
                          f << " rewritten differs");
    }
  }
}

BOOST_AUTO_TEST_CASE(map_version_0)
{
  // The maps as they were written before GenericObjectMap's version 1 (the
  // value types, value_type.h): they read, and written again they are the
  // current golden files, so only the version changed.
  for(const char* name :
      {"generic_object_map", "director_example_map", "observer_map"}) {
    for(bool binary : {false, true}) {
      std::string ext = binary ? ".bin" : ".xml";
      auto obj = read_golden<GenericObject>(
          test_data_dir(), std::string("pre_value_type/") + name, binary);
      std::ifstream in(test_data_dir() + "golden/" + name + ext,
                       std::ios::binary);
      std::string golden((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
      std::string rewritten = binary ? serialize_write_binary_string(obj)
                                     : serialize_write_string(obj);
      BOOST_CHECK_MESSAGE(same_archive(rewritten, golden),
                          name << ext << " version 0 rewritten differs");
    }
  }
}

BOOST_AUTO_TEST_CASE(blitz_arrays)
{
  for(bool binary : {false, true}) {
    check_arrays<double>(test_data_dir(), "double", binary);
    check_arrays<int>(test_data_dir(), "int", binary);
    check_arrays<bool>(test_data_dir(), "bool", binary);
    check_arrays<float>(test_data_dir(), "float", binary);
    check_arrays<unsigned int>(test_data_dir(), "uint", binary);
    check_arrays<unsigned short int>(test_data_dir(), "ushort", binary);
    check_arrays<short int>(test_data_dir(), "short", binary);
    check_string_array<1>(test_data_dir(), "blitz_string_array_1d", binary);
    check_string_array<2>(test_data_dir(), "blitz_string_array_2d", binary);
    check_arrays<char>(test_data_dir(), "char", binary);
    std::string ad = "blitz_auto_derivative_like_array_";
    check_ad_array<1>(test_data_dir(), ad + "1d", binary);
    check_ad_array<2>(test_data_dir(), ad + "2d", binary);
    check_ad_array<3>(test_data_dir(), ad + "3d", binary);
    check_ad_array<4>(test_data_dir(), ad + "4d", binary);
    check_ad_array<5>(test_data_dir(), ad + "5d", binary);
  }
}

// A class template whose base is written with SKELETON_BASE_OBJECT, and
// exported with SKELETON_EXPORT_IMPLEMENT (P1).
BOOST_AUTO_TEST_CASE(template_sample)
{
  for(bool binary : {false, true}) {
    auto t = read_golden<TemplateSampleDouble2>(test_data_dir(),
                                                "template_sample", binary);
    BOOST_CHECK_EQUAL(t->v(), 9);
    BOOST_CHECK_EQUAL(t->values()[0], 0.5);
    BOOST_CHECK_EQUAL(t->values()[1], -2);
    // Read as its base too (the base's GenericObject cast is registered).
    auto a =
        read_golden<GenericObjectA>(test_data_dir(), "template_sample", binary);
    BOOST_CHECK_EQUAL(a->v(), 9);
  }
}

// A class with a column-major member (P2): comes back column-major.
BOOST_AUTO_TEST_CASE(column_major_sample)
{
  for(bool binary : {false, true}) {
    auto s = read_golden<ColumnMajorSample>(test_data_dir(),
                                            "column_major_sample", binary);
    BOOST_CHECK_EQUAL(ColumnMajorSample::layout(s->data()), "column_major");
    BOOST_CHECK_EQUAL(s->data().rows(), 3);
    BOOST_CHECK_EQUAL(s->data().cols(), 4);
    BOOST_CHECK_EQUAL(s->data()(2, 3), 23);
    BOOST_CHECK_EQUAL(s->data().dataFirst()[1], 10);
  }
}
#endif

BOOST_AUTO_TEST_SUITE_END()
