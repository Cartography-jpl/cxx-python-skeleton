#include "unit_test_support.h"
// serialize_shared_ptr.h a second time (skeleton_serialize_support.h
// includes it too): checks its include guard.
#include "skeleton_serialize_support.h"
#include "serialize_shared_ptr.h"
#include "generic_object_sample.h"
#include "generic_object_map.h"
#include "file_reference_sample.h"
#include <sys/resource.h>
#include <array>
#include <cerrno>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>
#include <vector>

// Tests for the file based entry points in
// cxx_python_rules/lib/serialize_function.cc (XML, binary, .gz on both, the
// archive base directory while reading).

using namespace Skeleton;

// The helpers are only used by the serialization tests.
#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
namespace {
// Scratch directory, removed at the end of the test.
class TempDir {
public:
  TempDir()
  {
    p = std::filesystem::temp_directory_path() /
        ("skeleton_serialize_test_" + std::to_string(::getpid()));
    std::filesystem::remove_all(p);
    std::filesystem::create_directories(p / "sub");
  }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;
  ~TempDir() { std::filesystem::remove_all(p); }
  std::string file(const std::string& F) const { return (p / F).string(); }
  std::filesystem::path p;
};

std::shared_ptr<GenericObjectMap> sample_map()
{
  auto m = std::make_shared<GenericObjectMap>();
  (*m)["a"] = std::make_shared<GenericObjectA>(3);
  (*m)["b"] = std::make_shared<GenericObjectB>(m->get<GenericObjectA>("a"));
  (*m)["c"] = std::make_shared<GenericObjectC>(m->get<GenericObjectA>("a"));
  return m;
}

void check_map(const std::shared_ptr<GenericObjectMap>& M)
{
  BOOST_REQUIRE(M);
  auto a = M->get<GenericObjectA>("a");
  BOOST_CHECK_EQUAL(a->v(), 3);
  BOOST_CHECK(M->get<GenericObjectB>("b")->a().get() == a.get());
  BOOST_CHECK(M->get<GenericObjectC>("c")->a().get() == a.get());
}

bool is_gz_name(const std::string& F)
{
  return F.ends_with(".gz");
}

// Writing Obj to F (a symlink to /dev/full) throws, naming the file and
// the reason.
void check_full_disk_throws(const TempDir& D, const std::string& F,
                            const std::shared_ptr<GenericObject>& Obj)
{
  const bool xml = F.contains(".xml");
  BOOST_CHECK_EXCEPTION(
      xml ? serialize_write(D.file(F), Obj)
          : serialize_write_binary(D.file(F), Obj),
      std::runtime_error, [&](const std::runtime_error& e) {
        const std::string w = e.what();
        return w.contains("Trouble writing file") && w.contains(F) &&
               // The system's text, in the process
               // locale ("No space left on device")
               w.contains(std::generic_category().message(ENOSPC));
      });
}

bool is_gzip(const std::string& F)
{
  std::ifstream is(F, std::ios::binary);
  std::array<char, 2> b{};
  is.read(b.data(), static_cast<std::streamsize>(b.size()));
  // (char may be signed, so compare as unsigned char.)
  auto u = [&](std::size_t I) { return static_cast<unsigned char>(b[I]); };
  return u(0) == 0x1f && u(1) == 0x8b;
}
}
#endif

BOOST_FIXTURE_TEST_SUITE(serialize_function, GlobalFixture)

#ifdef SKELETON_HAVE_BOOST_SERIALIZATION
BOOST_AUTO_TEST_CASE(xml_file)
{
  TempDir d;
  for(std::string f : {"sub/t.xml", "sub/t.xml.gz"}) {
    serialize_write(d.file(f), sample_map());
    BOOST_CHECK_EQUAL(is_gzip(d.file(f)), is_gz_name(f));
    check_map(serialize_read<GenericObjectMap>(d.file(f)));
  }
  // Plain XML is readable text
  std::ifstream is(d.file("sub/t.xml"));
  std::string line;
  std::getline(is, line);
  BOOST_CHECK(line.find("<?xml") == 0);
}

BOOST_AUTO_TEST_CASE(binary_file)
{
  TempDir d;
  for(std::string f : {"sub/t.bin", "sub/t.bin.gz"}) {
    serialize_write_binary(d.file(f), sample_map());
    BOOST_CHECK_EQUAL(is_gzip(d.file(f)), is_gz_name(f));
    check_map(serialize_read_binary<GenericObjectMap>(d.file(f)));
  }
}

BOOST_AUTO_TEST_CASE(string_round_trip)
{
  check_map(serialize_read_string<GenericObjectMap>(
      serialize_write_string(sample_map())));
  check_map(serialize_read_binary_string<GenericObjectMap>(
      serialize_write_binary_string(sample_map())));
}

BOOST_AUTO_TEST_CASE(missing_file)
{
  TempDir d;
  BOOST_CHECK_THROW(std::ignore =
                        serialize_read_generic(d.file("not_here.xml")),
                    std::exception);
  BOOST_CHECK_THROW(std::ignore =
                        serialize_read_binary_generic(d.file("not_here.bin")),
                    std::exception);
}

BOOST_AUTO_TEST_CASE(directory_restored)
{
  // Reading sets the archive base directory to the archive's directory
  // (so relative paths in the archive are relative to it) without
  // changing the current directory, and restores the base directory,
  // also when the read fails.
  TempDir d;
  auto cwd = std::filesystem::current_path();
  BOOST_CHECK(archive_base_directory().empty());
  serialize_write(d.file("sub/t.xml"), sample_map());
  check_map(serialize_read<GenericObjectMap>(d.file("sub/t.xml")));
  BOOST_CHECK(std::filesystem::current_path() == cwd);
  {
    std::ofstream os(d.file("sub/bad.xml"));
    os << "<?xml version=\"1.0\"?>\n<not_a_boost_archive/>\n";
  }
  BOOST_CHECK_THROW(std::ignore = serialize_read_generic(d.file("sub/bad.xml")),
                    std::exception);
  BOOST_CHECK(std::filesystem::current_path() == cwd);
  {
    // Valid header, truncated body. This fails after the change of
    // directory.
    std::string s = serialize_write_string(sample_map());
    std::ofstream os(d.file("sub/truncated.xml"));
    os << s.substr(0, s.size() / 2);
  }
  BOOST_CHECK_THROW(std::ignore =
                        serialize_read_generic(d.file("sub/truncated.xml")),
                    std::exception);
  BOOST_CHECK(std::filesystem::current_path() == cwd);
  BOOST_CHECK(archive_base_directory().empty());
}

BOOST_AUTO_TEST_CASE(archive_base_directory_scope)
{
  BOOST_CHECK(resolve_archive_path("a.txt") == "a.txt");
  {
    ArchiveBaseDirectory b("/data/x");
    BOOST_CHECK(resolve_archive_path("a.txt") == "/data/x/a.txt");
    BOOST_CHECK(resolve_archive_path("/abs/a.txt") == "/abs/a.txt");
    {
      // Nested scopes restore the outer one.
      ArchiveBaseDirectory b2("/data/y");
      BOOST_CHECK(resolve_archive_path("a.txt") == "/data/y/a.txt");
    }
    BOOST_CHECK(resolve_archive_path("a.txt") == "/data/x/a.txt");
    // Per thread: another thread sees no base directory.
    std::filesystem::path other;
    std::thread([&] { other = archive_base_directory(); }).join();
    BOOST_CHECK(other.empty());
  }
  BOOST_CHECK(archive_base_directory().empty());
}

BOOST_AUTO_TEST_CASE(load_throws)
{
  // An object whose load throws (here the file it reads is gone, geocal
  // Phase 10 finding 19): the error from the class's code is passed on as
  // it is. Boost (1.84 to 1.92) has already given up the object it
  // allocated, so nothing frees it: script/lsan.supp accepts that leak for
  // this test, as for the other two damaged archive tests.
  TempDir d;
  std::ofstream(d.file("f.txt")) << "contents\n";
  auto t = std::make_shared<FileReferenceSample>(d.file("f.txt"));
  serialize_write(d.file("t.xml"), t);
  std::filesystem::remove(d.file("f.txt"));
  BOOST_CHECK_EXCEPTION(
      std::ignore = serialize_read<FileReferenceSample>(d.file("t.xml")),
      Exception, [](const Exception& e) {
        return std::string_view(e.what()).contains("Can't open");
      });
}

BOOST_AUTO_TEST_CASE(relative_file_in_archive)
{
  // An object that reads a file when loaded finds it relative to the
  // archive, even with two threads loading from two directories at once.
  // (When reading changed the current directory, both threads changed the
  // same one.)
  TempDir d;
  std::vector<std::filesystem::path> archives;
  for(std::string dir : {"d1", "d2"}) {
    std::filesystem::create_directories(d.file(dir));
    std::ofstream(d.file(dir + "/f.txt")) << dir << " contents\n";
    auto cwd = std::filesystem::current_path();
    std::filesystem::current_path(d.file(dir));
    auto t = std::make_shared<FileReferenceSample>("f.txt");
    std::filesystem::current_path(cwd);
    archives.emplace_back(d.file(dir + "/t.xml"));
    serialize_write(archives.back(), t);
  }
  for(int rep = 0; rep < 20; ++rep) {
    std::vector<std::string> got(2);
    std::vector<std::jthread> threads;
    threads.reserve(2);
    for(std::size_t i = 0; i < 2; ++i)
      threads.emplace_back([&, i] {
        got[i] = serialize_read<FileReferenceSample>(archives[i])->contents();
      });
    threads.clear();
    BOOST_CHECK_EQUAL(got[0], "d1 contents");
    BOOST_CHECK_EQUAL(got[1], "d2 contents");
  }
}

BOOST_AUTO_TEST_CASE(write_unopenable_file)
{
  // A write to a file that can't be opened throws, naming the file.
  BOOST_CHECK_EXCEPTION(serialize_write("/nonexistent_dir/x.xml", sample_map()),
                        std::runtime_error, [](const std::runtime_error& e) {
                          return std::string(e.what()).contains(
                              "/nonexistent_dir/x.xml");
                        });
}

BOOST_AUTO_TEST_CASE(write_full_disk)
{
  // /dev/full accepts open and fails every write with "No space left on
  // device". Every write must throw, naming the file: a small archive
  // (written only when the file is closed) and a large one (written
  // during the archive), plain and .gz. A gzip write error used to hang.
  if(!std::filesystem::exists("/dev/full")) {
    BOOST_TEST_MESSAGE("no /dev/full, skipped");
    return;
  }
  TempDir d;
  auto small = std::make_shared<GenericObjectA>(1);
  auto large = std::make_shared<GenericObjectMap>();
  for(int i = 0; i < 20000; ++i)
    (*large)["a" + std::to_string(i)] = std::make_shared<GenericObjectA>(i);
  for(std::string f : {"full.xml", "full.xml.gz", "full.bin", "full.bin.gz"}) {
    std::filesystem::create_symlink("/dev/full", d.p / f);
    BOOST_TEST_CONTEXT(f << " small")
    {
      check_full_disk_throws(d, f, small);
    }
    BOOST_TEST_CONTEXT(f << " large")
    {
      check_full_disk_throws(d, f, large);
    }
  }
}

BOOST_AUTO_TEST_CASE(write_replaces_file_at_the_end)
{
  // The archive is written to a temporary file that replaces the file
  // only when the write has finished, so a failed write leaves the old
  // file as it was.
  namespace fs = std::filesystem;
  TempDir d;
  const std::string f = d.file("sub/a.xml");
  auto small = std::make_shared<GenericObjectA>(1);
  serialize_write(f, small);
  fs::permissions(f, fs::perms::owner_read | fs::perms::owner_write);
  const auto size_before = fs::file_size(f);
  auto number_file = [&] {
    return std::distance(fs::directory_iterator(d.p / "sub"),
                         fs::directory_iterator());
  };
  BOOST_CHECK_EQUAL(number_file(), 1);
  // A write that fails part way: no file may grow past 4096 bytes. (The
  // signal that comes with that is ignored.)
  auto large = std::make_shared<GenericObjectMap>();
  for(int i = 0; i < 20000; ++i)
    (*large)["a" + std::to_string(i)] = std::make_shared<GenericObjectA>(i);
  struct rlimit old_limit{};
  getrlimit(RLIMIT_FSIZE, &old_limit);
  struct rlimit small_limit = old_limit;
  small_limit.rlim_cur = 4096;
  auto old_handler = std::signal(SIGXFSZ, SIG_IGN);
  setrlimit(RLIMIT_FSIZE, &small_limit);
  BOOST_CHECK_EXCEPTION(serialize_write(f, large), std::runtime_error,
                        [&](const std::runtime_error& e) {
                          return std::string(e.what()).contains(
                              "Trouble writing file " + f);
                        });
  setrlimit(RLIMIT_FSIZE, &old_limit);
  std::signal(SIGXFSZ, old_handler);
  // The old file is untouched, and the temporary file is gone.
  BOOST_CHECK_EQUAL(fs::file_size(f), size_before);
  BOOST_CHECK(serialize_read<GenericObjectA>(f));
  BOOST_CHECK_EQUAL(number_file(), 1);
  // A write that works replaces the file, keeps its permissions, and
  // leaves no temporary file.
  serialize_write(f, large);
  BOOST_CHECK(fs::file_size(f) > size_before);
  BOOST_CHECK(fs::status(f).permissions() ==
              (fs::perms::owner_read | fs::perms::owner_write));
  BOOST_CHECK_EQUAL(number_file(), 1);
  // A symbolic link stays a link, and the file it points to is written.
  const std::string lnk = d.file("sub/link.xml");
  fs::create_symlink("a.xml", lnk);
  serialize_write(lnk, small);
  BOOST_CHECK(fs::is_symlink(lnk));
  BOOST_CHECK_EQUAL(fs::file_size(f), size_before);
  BOOST_CHECK_EQUAL(number_file(), 2);
}

BOOST_AUTO_TEST_CASE(read_errors_name_the_file)
{
  // A file that is cut short or the wrong kind of archive used to give
  // "input stream error", or std::bad_alloc.
  TempDir d;
  auto names_file = [](const std::string& F, const std::string& Start) {
    return [=](const std::runtime_error& e) {
      const std::string w = e.what();
      return w.starts_with(Start + " " + F);
    };
  };
  const std::string missing = d.file("not_there.xml");
  BOOST_CHECK_EXCEPTION(std::ignore = serialize_read_generic(missing),
                        std::runtime_error,
                        names_file(missing, "Trouble opening file"));
  const std::string good = d.file("good.xml");
  serialize_write(good, sample_map());
  std::string content;
  {
    std::ifstream in(good);
    content.assign(std::istreambuf_iterator<char>(in), {});
  }
  const std::string cut = d.file("cut.xml");
  std::ofstream(cut) << content.substr(0, content.size() / 2);
  BOOST_CHECK_EXCEPTION(std::ignore = serialize_read_generic(cut),
                        std::runtime_error,
                        names_file(cut, "Trouble reading file"));
  const std::string empty = d.file("empty.xml");
  std::ofstream(empty) << "";
  BOOST_CHECK_EXCEPTION(std::ignore = serialize_read_generic(empty),
                        std::runtime_error,
                        names_file(empty, "Trouble reading file"));
  // XML read as binary (this was std::bad_alloc), and not gzip as gzip.
  // AddressSanitizer and valgrind stop the process at the huge allocation
  // boost asks for, rather than throwing std::bad_alloc
  // (allocator_may_return_null only covers malloc and nothrow new), so
  // that case is left out there.
  if(test_can_provoke_bad_alloc()) {
    BOOST_CHECK_EXCEPTION(std::ignore = serialize_read_binary_generic(good),
                          std::runtime_error,
                          names_file(good, "Trouble reading file"));
  }
  const std::string notgz = d.file("notgz.xml.gz");
  std::ofstream(notgz) << content;
  BOOST_CHECK_EXCEPTION(std::ignore = serialize_read_generic(notgz),
                        std::runtime_error,
                        names_file(notgz, "Trouble reading file"));
}

BOOST_AUTO_TEST_CASE(read_newer_version)
{
  // A class version newer than this build knows: the file is fine, the
  // reader is older. The message says so, not that the file may be
  // damaged. (Boost's XML archive doesn't check the archive's own version;
  // the binary one does, unsupported_version, which gets the same text.)
  TempDir d;
  const std::string good = d.file("good.xml");
  serialize_write(good, sample_map());
  std::string content;
  {
    std::ifstream in(good);
    content.assign(std::istreambuf_iterator<char>(in), {});
  }
  // The first class's version attribute (the one after the archive's own,
  // on <boost_serialization>) set to 999.
  const std::string attr = " version=\"";
  std::size_t p = content.find(attr, content.find("<boost_serialization"));
  BOOST_REQUIRE(p != std::string::npos);
  p = content.find(attr, p + attr.size());
  BOOST_REQUIRE(p != std::string::npos);
  p += attr.size();
  content.replace(p, content.find('"', p) - p, "999");
  const std::string f = d.file("newer.xml");
  std::ofstream(f) << content;
  BOOST_CHECK_EXCEPTION(
      std::ignore = serialize_read_generic(f), std::runtime_error,
      [&](const std::runtime_error& e) {
        const std::string w = e.what();
        return w.starts_with("Trouble reading file " + f) &&
               w.contains("written by a newer version of the library") &&
               !w.contains("damaged");
      });
}

BOOST_AUTO_TEST_CASE(read_newer_version_string)
{
  // The same for a string (what a pickle reads): the sentence for a class
  // version newer than this build knows. Anything else keeps Boost's error.
  std::string content = serialize_write_string(sample_map());
  const std::string attr = " version=\"";
  std::size_t p = content.find(attr, content.find("<boost_serialization"));
  BOOST_REQUIRE(p != std::string::npos);
  p = content.find(attr, p + attr.size());
  BOOST_REQUIRE(p != std::string::npos);
  p += attr.size();
  content.replace(p, content.find('"', p) - p, "999");
  BOOST_CHECK_EXCEPTION(
      std::ignore = serialize_read_generic_string(content), std::runtime_error,
      [&](const std::runtime_error& e) {
        const std::string w = e.what();
        return w.starts_with("Trouble reading an archive string") &&
               w.contains("written by a newer version of the library") &&
               !w.contains("damaged");
      });
}

BOOST_AUTO_TEST_CASE(skip_weak_ptr)
{
  // Normally a first pass marks every object in the archive, so a
  // weak_ptr is kept if its target is anywhere in the archive. With
  // skip_weak_ptr_handling(true) there is no first pass. Objects still
  // mark themselves as they are written (GenericObjectA::serialize calls
  // add_ptr_serialized_reference), so a weak_ptr is kept only if its
  // target was written *earlier* in the same archive. GenericObjectMap
  // writes in key order: "a" before "c", but "_c" before "a".
  auto m = std::make_shared<GenericObjectMap>();
  (*m)["a"] = std::make_shared<GenericObjectA>(3);
  (*m)["c"] = std::make_shared<GenericObjectC>(m->get<GenericObjectA>("a"));
  (*m)["_c"] = std::make_shared<GenericObjectC>(m->get<GenericObjectA>("a"));
  BOOST_CHECK(!skip_weak_ptr_handling());
  auto mr = serialize_read_string<GenericObjectMap>(serialize_write_string(m));
  BOOST_CHECK(mr->get<GenericObjectC>("c")->a());
  BOOST_CHECK(mr->get<GenericObjectC>("_c")->a());
  skip_weak_ptr_handling(true);
  BOOST_CHECK(skip_weak_ptr_handling());
  mr = serialize_read_string<GenericObjectMap>(serialize_write_string(m));
  skip_weak_ptr_handling(false);
  BOOST_CHECK(mr->get<GenericObjectC>("c")->a());
  BOOST_CHECK(!mr->get<GenericObjectC>("_c")->a());
}
BOOST_AUTO_TEST_CASE(concurrent_writes_keep_weak_ptr)
{
  // Each write has its own marks (one per thread, one per write), so two
  // threads writing at once each keep their weak_ptrs.
  std::vector<std::shared_ptr<GenericObjectMap>> maps{sample_map(),
                                                      sample_map()};
  std::vector<int> bad(2, 0);
  {
    std::vector<std::jthread> threads;
    threads.reserve(2);
    for(std::size_t i = 0; i < 2; ++i)
      threads.emplace_back([&, i] {
        for(int rep = 0; rep < 50; ++rep) {
          auto mr = serialize_read_binary_string<GenericObjectMap>(
              serialize_write_binary_string(maps[i]));
          if(!mr->get<GenericObjectC>("c")->a())
            ++bad[i];
        }
      });
  }
  BOOST_CHECK_EQUAL(bad[0], 0);
  BOOST_CHECK_EQUAL(bad[1], 0);
}
#endif

BOOST_AUTO_TEST_SUITE_END()
