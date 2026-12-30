// Writes the "golden" archives in unit_test_data/golden. They are
// committed, so the tests check that the code still reads archives
// written by earlier versions (some were written with boost::shared_ptr,
// boost::array and boost::optional, see unit_test_data/golden/README.md)
// and writes the same bytes ("make golden-check").
//
// Regenerate deliberately (see unit_test_data/golden/README.md):
//   make golden-archives
//
// "golden_archive_generator --compare NEW GOLDEN" compares the files of two
// directories instead, for "make golden-check": all the files in NEW must be
// in GOLDEN with the same bytes, other than Boost's own archive version
// number (archive_test_support.h).
//
// The objects created here need to stay in sync with
// golden_archive_test.cc and python/tests/unit/golden_archive_test.py.

#include "skeleton_serialize_support.h"
#ifndef SKELETON_HAVE_BOOST_SERIALIZATION
#include <iostream>
int main()
{
  std::cerr << "Built without boost serialization support\n";
  return 1;
}
#else
#include "archive_test_support.h"
#include "generic_object_sample.h"
#include "generic_object_map.h"
#include "director_example.h"
#include "array_sample.h"
#include "auto_derivative_like.h"
#include "observer_example.h"
#include "multi_base_example.h"
#include "virtual_diamond_example.h"
#include "serialize_function.h"
#include <memory>
#include <boost/archive/polymorphic_xml_oarchive.hpp>
#include <boost/archive/polymorphic_binary_oarchive.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <locale>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace Skeleton;

namespace {
std::string outdir;

void write_object(const std::string& Name,
                  const std::shared_ptr<GenericObject>& Obj)
{
  serialize_write(outdir + "/" + Name + ".xml", Obj);
  serialize_write_binary(outdir + "/" + Name + ".bin", Obj);
}

template<class T, int D> void write_array(const std::string& Name)
{
  blitz::TinyVector<int, D> shp;
  shp = 2;
  shp(0) = 3;
  auto sz = static_cast<int>(blitz::product(shp));
  blitz::Array<T, D> a(shp);
  for(int i = 0; i < sz; ++i)
    a.data()[i] = static_cast<T>(i % 2 == 0 ? i : -i);
  {
    std::ofstream os(outdir + "/" + Name + ".xml");
    os.imbue(std::locale::classic()); // as serialize_function.cc does
    boost::archive::polymorphic_xml_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
  {
    std::ofstream os(outdir + "/" + Name + ".bin", std::ios::binary);
    boost::archive::polymorphic_binary_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
}

template<int D> void write_array_string(const std::string& Name)
{
  blitz::TinyVector<int, D> shp;
  shp = 2;
  shp(0) = 3;
  blitz::Array<std::string, D> a(shp);
  for(std::size_t i = 0; i < a.size(); ++i)
    a.data()[i] = "s" + std::to_string(i);
  {
    std::ofstream os(outdir + "/" + Name + ".xml");
    os.imbue(std::locale::classic()); // as serialize_function.cc does
    boost::archive::polymorphic_xml_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
  {
    std::ofstream os(outdir + "/" + Name + ".bin", std::ios::binary);
    boost::archive::polymorphic_binary_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
}

// AutoDerivativeLike arrays: element i has value i and gradient (i, -i),
// every third one an empty gradient.
template<int D> void write_array_ad(const std::string& Name)
{
  blitz::TinyVector<int, D> shp;
  shp = 2;
  shp(0) = 3;
  blitz::Array<AutoDerivativeLike, D> a(shp);
  for(std::size_t i = 0; i < a.size(); ++i) {
    blitz::Array<double, 1> g(i % 3 == 2 ? 0 : 2);
    if(g.size() > 0)
      g = static_cast<double>(i), -static_cast<double>(i);
    a.data()[i] = AutoDerivativeLike(static_cast<double>(i), g);
  }
  {
    std::ofstream os(outdir + "/" + Name + ".xml");
    os.imbue(std::locale::classic()); // as serialize_function.cc does
    boost::archive::polymorphic_xml_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
  {
    std::ofstream os(outdir + "/" + Name + ".bin", std::ios::binary);
    boost::archive::polymorphic_binary_oarchive oa(os);
    oa << SKELETON_NVP2("array", a);
  }
}

template<class T> void write_arrays(const std::string& Type)
{
  write_array<T, 1>("blitz_" + Type + "_array_1d");
  write_array<T, 2>("blitz_" + Type + "_array_2d");
  write_array<T, 3>("blitz_" + Type + "_array_3d");
  write_array<T, 4>("blitz_" + Type + "_array_4d");
  write_array<T, 5>("blitz_" + Type + "_array_5d");
}

std::string read_file(const std::filesystem::path& Fname)
{
  std::ifstream in(Fname, std::ios::binary);
  if(!in.good())
    throw std::runtime_error("Trouble reading " + Fname.string());
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

int compare(const std::filesystem::path& New_dir,
            const std::filesystem::path& Golden_dir)
{
  int n = 0;
  int bad = 0;
  for(const auto& e : std::filesystem::directory_iterator(New_dir)) {
    const std::filesystem::path name = e.path().filename();
    const std::filesystem::path golden = Golden_dir / name;
    ++n;
    if(std::filesystem::exists(golden) &&
       same_archive(read_file(e.path()), read_file(golden)))
      continue;
    std::cout << "golden-check: " << name.string() << " differs\n";
    ++bad;
  }
  std::cout << "golden-check: " << n << " files, " << bad << " differ\n";
  return n > 0 && bad == 0 ? 0 : 1;
}

int run(int argc, char** argv)
{
  if(argc == 4 && std::string(argv[1]) == "--compare")
    return compare(argv[2], argv[3]);
  if(argc != 2) {
    std::cerr << "Usage: " << argv[0] << " <output directory>\n"
              << "       " << argv[0]
              << " --compare <new directory> <golden directory>\n";
    return 1;
  }
  if(!have_serialize_supported()) {
    std::cerr << "Built without boost serialization support\n";
    return 1;
  }
  outdir = argv[1];
  auto a = std::make_shared<GenericObjectA>(7);
  write_object("generic_object_a", a);
  write_object("generic_object_b", std::make_shared<GenericObjectB>(a));
  write_object("generic_object_b2",
               std::make_shared<GenericObjectB2>(GenericObjectA(8)));
  // Weak pointer to something not otherwise serialized: comes back null
  write_object("generic_object_c", std::make_shared<GenericObjectC>(a));

  // Shared and weak entries in a map, a and b share one A, c is
  // weak pointer to it.
  auto m = std::make_shared<GenericObjectMap>();
  (*m)["a"] = std::make_shared<GenericObjectA>(1);
  (*m)["b"] = std::make_shared<GenericObjectB>(m->get<GenericObjectA>("a"));
  (*m)["c"] = std::make_shared<GenericObjectC>(m->get<GenericObjectA>("a"));
  (*m)["b2"] = std::make_shared<GenericObjectB2>(GenericObjectA(2));
  write_object("generic_object_map", m);

  // The C++ only DirectorExample objects
  auto e1 = std::make_shared<DirectorExample>(5, "e1");
  write_object("director_example", e1);
  auto e2 = std::make_shared<DirectorExampleNested>(6, "e2", e1);
  write_object("director_example_nested", e2);
  auto dm = std::make_shared<GenericObjectMap>();
  (*dm)["e1"] = e1;
  (*dm)["e2"] = e2;
  (*dm)["weak"] = std::make_shared<DirectorExampleWeakPtr>(e1);
  write_object("director_example_map", dm);
  auto u = std::make_shared<DirectorExampleUser>();
  u->set_value(e1);
  u->set_vec({e1, e2});
  u->set_vec_vec({{e1}, {e2, e1}});
  u->set_vec_int({1, 2, 3});
  u->set_vec_vec_int({{4}, {5, 6}});
  write_object("director_example_user", u);

  write_arrays<double>("double");
  write_arrays<int>("int");
  write_arrays<bool>("bool");
  // Added 2026-10-30 (ST), once these types could be serialized. The
  // files above were not changed.
  write_arrays<float>("float");
  write_arrays<unsigned int>("uint");
  write_arrays<unsigned short int>("ushort");
  write_arrays<short int>("short");
  write_array_string<1>("blitz_string_array_1d");
  write_array_string<2>("blitz_string_array_2d");
  // First written with boost::array and boost::optional members; the std
  // types write the same files. Values differ from the ArraySample defaults, so a load that reads
  // nothing would be caught.
  auto as = std::make_shared<ArraySample>();
  as->position_ = {{0.5, -1.25, 3e8}};
  blitz::Array<double, 2> mat(2, 3);
  mat = 1.5, -2, 3, 4, 5, -6.5;
  as->matrix(mat);
  as->count(42);
  as->scale(2.5);
  write_object("array_sample", as);
  auto ase = std::make_shared<ArraySample>();
  ase->count(std::nullopt);
  ase->scale(std::nullopt);
  write_object("array_sample_empty", ase);
  // The consumer pattern samples (observers, multiple and virtual bases).
  // First written with boost::shared_ptr.
  auto ob = std::make_shared<ObservableExample>(1.5);
  auto obs_ctor = std::make_shared<ObserverExample>("ctor", ob);
  auto obs_plain = std::make_shared<ObserverExample>("plain");
  ob->add_observer(*obs_plain);
  auto obs_dropped = std::make_shared<ObserverExample>("dropped");
  ob->add_observer(*obs_dropped);
  std::shared_ptr<Observer<ObservableExample>> obs_kept =
      std::make_shared<ObserverExample>("kept");
  ob->add_observer_and_keep_reference(obs_kept);
  ob->value(2.5);
  auto cache = std::make_shared<CacheExample>(ob);
  cache->value();
  auto om = std::make_shared<GenericObjectMap>();
  (*om)["observable"] = ob;
  (*om)["ctor"] = obs_ctor;
  (*om)["plain"] = obs_plain;
  (*om)["cache"] = cache;
  write_object("observer_map", om);
  write_object("observer_ctor", obs_ctor);
  auto cam = std::make_shared<SimpleCameraLike>(10, 3);
  write_object("simple_camera_like", cam);
  write_object("diamond", std::make_shared<Diamond>("d", 1, 2));
  // Added 2026-11-23 (framework_prototype_plan.md P2): the element types
  // framework serializes, and a class with a column-major member.
  write_arrays<char>("char");
  write_array_ad<1>("blitz_auto_derivative_like_array_1d");
  write_array_ad<2>("blitz_auto_derivative_like_array_2d");
  write_array_ad<3>("blitz_auto_derivative_like_array_3d");
  write_array_ad<4>("blitz_auto_derivative_like_array_4d");
  write_array_ad<5>("blitz_auto_derivative_like_array_5d");
  write_object("column_major_sample",
               std::make_shared<ColumnMajorSample>(3, 4));
  // A class template written with SKELETON_BASE_OBJECT (P1).
  write_object("template_sample", std::make_shared<TemplateSampleDouble2>(
                                      9, std::array<double, 2>{0.5, -2}));
  return 0;
}
}

int main(int argc, char** argv)
{
  try {
    return run(argc, argv);
  } catch(const std::exception& e) {
    std::cerr << "golden_archive_generator: " << e.what() << "\n";
    return 1;
  }
}
#endif
