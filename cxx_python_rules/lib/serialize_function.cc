#include "serialize_function.h"
#include "serialize_shared_ptr.h"
#include "director_hook.h"
#include "weak_ptr_serialize_support.h"
#include "value_type.h"
#include <atomic>
#include <cerrno>
#include <system_error>
#include <fcntl.h>
#include <fstream>
#include <ios>
#include <locale>
#include <memory>
#include <new>
#include <optional>
#include <spanstream>
#include <sys/stat.h>
#include <unistd.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <iterator>
#include <type_traits>
#include <utility>
#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
#include <boost/archive/polymorphic_binary_iarchive.hpp>
#include <boost/archive/polymorphic_binary_oarchive.hpp>
#include <boost/archive/polymorphic_xml_iarchive.hpp>
#include <boost/archive/polymorphic_xml_oarchive.hpp>
#include <boost/iostreams/categories.hpp>
#include <boost/iostreams/filter/gzip.hpp>
#include <boost/iostreams/filtering_stream.hpp>
#endif
using namespace CXX_PYTHON_RULES_NAMESPACE;

//-----------------------------------------------------------------------
// The archive base directory (see serialize_function.h).
//-----------------------------------------------------------------------

namespace {
thread_local std::filesystem::path archive_base_dir;
thread_local std::filesystem::path archive_write_dir;
}

const std::filesystem::path&
CXX_PYTHON_RULES_NAMESPACE::archive_base_directory()
{
  return archive_base_dir;
}

std::filesystem::path CXX_PYTHON_RULES_NAMESPACE::set_archive_base_directory(
    std::filesystem::path Dir)
{
  // Absolute, so names resolved against it don't follow the current
  // directory. An empty Dir (no archive being read) stays empty.
  if(!Dir.empty())
    Dir = std::filesystem::absolute(Dir);
  std::swap(Dir, archive_base_dir);
  return Dir;
}

std::filesystem::path
CXX_PYTHON_RULES_NAMESPACE::resolve_archive_path(const std::filesystem::path& P)
{
  if(P.is_absolute() || archive_base_dir.empty())
    return P;
  return archive_base_dir / P;
}

const std::filesystem::path&
CXX_PYTHON_RULES_NAMESPACE::archive_write_directory()
{
  return archive_write_dir;
}

std::filesystem::path CXX_PYTHON_RULES_NAMESPACE::set_archive_write_directory(
    std::filesystem::path Dir)
{
  std::swap(Dir, archive_write_dir);
  return Dir;
}

std::filesystem::path CXX_PYTHON_RULES_NAMESPACE::archive_save_path(
    const std::filesystem::path& Written, const std::filesystem::path& Resolved)
{
  if(Written.empty() || Written.is_absolute())
    return Written;
  if(archive_write_dir.empty())
    return Resolved;
  std::error_code ec;
  // If the name as written still finds the same file from the write
  // directory (e.g. an object loaded and saved in place), keep it, so
  // the archive gets the same name back.
  if(std::filesystem::equivalent(archive_write_dir / Written, Resolved, ec))
    return Written;
  // Compare physical paths: with a symlink in either, a lexical
  // comparison gives a name that climbs out of the tree and back in,
  // which doesn't move with the archive.
  std::filesystem::path dir =
      std::filesystem::weakly_canonical(archive_write_dir, ec);
  if(ec)
    return Resolved;
  std::filesystem::path res = std::filesystem::weakly_canonical(Resolved, ec);
  if(ec)
    return Resolved;
  // With only the root in common (another tree or mount), a relative
  // name keeps no useful relation: save the absolute one, which at
  // least still loads if the archive moves alone.
  int ncommon = 0;
  for(auto d = dir.begin(), r = res.begin();
      d != dir.end() && r != res.end() && *d == *r; ++d, ++r)
    ++ncommon;
  if(ncommon <= 1)
    return Resolved;
  std::filesystem::path rel = res.lexically_relative(dir);
  return rel.empty() ? Resolved : rel;
}

namespace {
std::atomic<bool> skip_weak_ptr_handling_val = false;
}

//-----------------------------------------------------------------------
/// As described in weak_ptr_serialize_support.h, writing an archive goes
/// through the serialization twice: once to mark the objects we
/// encounter, and once to write, keeping only the weak_ptrs to marked
/// objects. If you don't need that for std::weak_ptr, turn it off to
/// avoid the cost of the first pass.
//-----------------------------------------------------------------------

bool CXX_PYTHON_RULES_NAMESPACE::skip_weak_ptr_handling()
{
  return skip_weak_ptr_handling_val;
}

void CXX_PYTHON_RULES_NAMESPACE::skip_weak_ptr_handling(bool Skip)
{
  skip_weak_ptr_handling_val = Skip;
}

#ifdef CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION
//-----------------------------------------------------------------------
/// Return true if we were built with serialization support, false
/// otherwise.
//-----------------------------------------------------------------------

bool CXX_PYTHON_RULES_NAMESPACE::have_serialize_supported()
{
  return true;
}

namespace {
using boost::serialization::make_nvp;
// The element name of the top object. "geocal_object" for compatibility
// with archives written before this code was shared.
constexpr const char* top_name = "geocal_object";

//-----------------------------------------------------------------------
// ": " and the system's reason for a failed open, if there is one. errno
// is cleared before opening: std::fstream doesn't promise to set it.
// std::generic_category().message is thread safe, unlike strerror.
//-----------------------------------------------------------------------

std::filesystem::path clear_errno(const std::filesystem::path& Fname)
{
  errno = 0;
  return Fname;
}

std::string errno_text()
{
  if(errno == 0)
    return "";
  return ": " + std::generic_category().message(errno);
}

//-----------------------------------------------------------------------
// The first error writing a file: what CheckedSink records.
//-----------------------------------------------------------------------

struct WriteError {
  std::string reason; // empty: no error
};

//-----------------------------------------------------------------------
// The end of OutputFile's filter chain: passes the data to the file's
// buffer, and throws on a short write. A std::ofstream at the end of the
// chain would report a short write only by the count it returns, and the
// gzip filter retries such a write forever (a full disk hung the
// program). Boost.Iostreams swallows a sink's exceptions while flushing
// and closing the chain, so the sink also records the error, which
// OutputFile::close checks. The record is shared: the chain copies the
// sink.
//-----------------------------------------------------------------------

class CheckedSink {
public:
  using char_type = char;
  using category = boost::iostreams::sink_tag;
  CheckedSink(std::ofstream& F, std::shared_ptr<WriteError> Err)
    : f(&F), err(std::move(Err))
  {
  }
  std::streamsize write(const char* S, std::streamsize N)
  {
    if(err->reason.empty()) {
      errno = 0;
      if(f->rdbuf()->sputn(S, N) == N)
        return N;
      err->reason =
          errno != 0 ? std::generic_category().message(errno) : "write failed";
    }
    throw std::runtime_error(err->reason);
  }
private:
  std::ofstream* f;
  std::shared_ptr<WriteError> err;
};

//-----------------------------------------------------------------------
// A file opened for writing (reading), gzip compressed (decompressed)
// if its name ends in ".gz". Opening errors throw, naming the file.
//
// The data goes to a temporary file in the same directory, which close()
// renames to the file name. So a write that fails (a full disk, an
// exception part way through) leaves an existing file as it was, rather
// than a truncated one, and a reader never sees a file that is half
// written. Exceptions: if the name is something other than a regular file
// (/dev/stdout, a pipe), or we can't create a file in the directory, we
// write to the name directly. A symbolic link stays, and the file it
// points to is replaced.
//
// Call close() after the archive is destroyed (its destructor writes the
// closing tag): it writes the rest of the data, and throws if any write
// failed. The destructor only cleans up after an error. The stream has no
// exception mask on purpose: a failed write in the archive's destructor
// would then call std::terminate. A write error sets badbit instead, and
// the record or close() reports it.
//-----------------------------------------------------------------------

class OutputFile final {
public:
  explicit OutputFile(const std::filesystem::path& Fname)
    : fname(Fname), dest(Fname)
  {
    create_temporary();
    f.open(clear_errno(tmp.empty() ? Fname : tmp));
    if(!f) {
      std::string msg = "Trouble opening file " + Fname.string() +
                        " for writing" + errno_text();
      remove_temporary();
      throw std::runtime_error(msg);
    }
    if(Fname.extension() == ".gz")
      sb.push(boost::iostreams::gzip_compressor());
    sb.push(CheckedSink(f, err));
  }
  std::ostream& stream() { return os; }
  void close()
  {
    os.flush();
    sb.reset(); // closes the filter chain: writes the gzip trailer
    clear_errno(fname);
    f.close();
    throw_if_error();
    if(f.fail() || os.bad())
      throw std::runtime_error("Trouble writing file " + fname.string() +
                               errno_text());
    if(!tmp.empty()) {
      clear_errno(fname);
      if(std::rename(tmp.c_str(), dest.c_str()) != 0)
        throw std::runtime_error("Trouble writing file " + fname.string() +
                                 errno_text());
      tmp.clear();
    }
  }
  OutputFile(const OutputFile&) = delete;
  OutputFile& operator=(const OutputFile&) = delete;
  // Without a close() that succeeded, the write failed: remove the
  // temporary file.
  ~OutputFile() { remove_temporary(); }
  // If a write failed, throw an exception naming the file and the reason.
  void throw_if_error() const
  {
    if(!err->reason.empty())
      throw std::runtime_error("Trouble writing file " + fname.string() + ": " +
                               err->reason);
  }
private:
  // Create the temporary file, setting tmp to its name and dest to the
  // file it will replace. tmp is left empty if we should write to fname
  // directly.
  void create_temporary()
  {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path p(fname);
    fs::file_status st = fs::symlink_status(p, ec);
    if(!ec && fs::is_symlink(st)) {
      // Replace what the link points to, not the link.
      fs::path target = fs::weakly_canonical(p, ec);
      if(ec)
        return;
      p = target;
      st = fs::status(p, ec);
    }
    if(fs::exists(st) && !fs::is_regular_file(st))
      return;
    static std::atomic<unsigned> count{0};
    // The name is unique for this process and call, and O_EXCL makes sure
    // nothing else has it. open() gives the file the permissions a new
    // file gets (the umask applies).
    std::string t = p.string() + ".tmp" + std::to_string(getpid()) + "_" +
                    std::to_string(count++);
    int fd = ::open(t.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    if(fd == -1)
      return;
    ::close(fd);
    // Keep the permissions of a file we are replacing.
    if(struct stat old{}; fs::exists(st) && stat(p.c_str(), &old) == 0)
      chmod(t.c_str(), old.st_mode & 07777);
    tmp = t;
    dest = p;
  }
  void remove_temporary() noexcept
  {
    if(tmp.empty())
      return;
    if(f.is_open())
      f.close();
    unlink(tmp.c_str());
    tmp.clear();
  }
  std::filesystem::path fname;
  // The temporary file we are writing (empty if we write to fname
  // directly), and the file it replaces.
  std::filesystem::path tmp, dest;
  std::shared_ptr<WriteError> err = std::make_shared<WriteError>();
  // Declaration order matters: the filter (sb, which may hold
  // compressed data still to write) is destroyed before the file (f).
  std::ofstream f;
  boost::iostreams::filtering_ostreambuf sb;
  std::ostream os{&sb};
};

class InputFile final {
public:
  explicit InputFile(const std::filesystem::path& Fname) : f(clear_errno(Fname))
  {
    if(!f)
      throw std::runtime_error("Trouble opening file " + Fname.string() +
                               " for reading" + errno_text());
    if(Fname.extension() == ".gz")
      sb.push(boost::iostreams::gzip_decompressor());
    sb.push(f);
  }
  std::istream& stream() { return is; }
private:
  std::ifstream f;
  boost::iostreams::filtering_istreambuf sb;
  std::istream is{&sb};
};

//-----------------------------------------------------------------------
// Go through the serialization once, marking all pointers we encounter
// (see skip_weak_ptr_handling). The scope's marks start empty, so
// skipping the first pass means no weak_ptr to a GenericObject is kept.
//-----------------------------------------------------------------------

void mark_pointer(const std::shared_ptr<GenericObject>& Obj)
{
  if(skip_weak_ptr_handling())
    return;
  std::ostringstream os_first_pass;
  boost::archive::polymorphic_binary_oarchive oa(os_first_pass);
  oa << make_nvp(top_name, Obj);
  // Don't actually want output, just side effect of marking pointers
}

template<class OArchive>
void write(std::ostream& Os, const std::shared_ptr<GenericObject>& Obj)
{
  // Marks of our own for the mark pass and the write, so a write nested
  // in this one doesn't disturb them (weak_ptr_serialize_support.h).
  PtrSerializeScope scope;
  mark_pointer(Obj);
  // The classic locale: Boost's XML archive writes numbers with the
  // stream's locale, which is the global one, so a program that set a
  // locale with a decimal comma wrote 1,5 (and the reader then failed or
  // read another number). Archives are the same in every locale.
  Os.imbue(std::locale::classic());
  OArchive oa(Os);
  oa << make_nvp(top_name, Obj);
}

//-----------------------------------------------------------------------
// Write Obj to a file with the archive OArchive. If the archive throws
// because a write failed (boost reports "output stream error"), throw
// the recorded error instead, which names the file and the reason.
//-----------------------------------------------------------------------

template<class OArchive>
void write_file(const std::filesystem::path& Fname,
                const std::shared_ptr<GenericObject>& Obj)
{
  OutputFile out(Fname);
  ArchiveWriteDirectory write_dir(
      std::filesystem::absolute(Fname).parent_path());
  try {
    write<OArchive>(out.stream(), Obj);
  } catch(...) {
    out.throw_if_error();
    throw;
  }
  out.close();
}

//-----------------------------------------------------------------------
// An input archive that checks each object and pointer it is asked to
// read, before Boost reads anything of it, against the value types whose
// stand-in it has read (value_type.h, ValueStandIn: a GenericObjectMap
// written before the value types moved that mixes a bare value with one
// held in another entry is refused, not read wrong).
//-----------------------------------------------------------------------

template<class Route, class Impl>
class ValueTypeCheckedIArchive final : public Route {
public:
  explicit ValueTypeCheckedIArchive(std::istream& Is) : Route(Is) {}
private:
  value_type_detail::LoadState* state_ = nullptr;
  void check(const boost::serialization::extended_type_info& Eti)
  {
    if(!state_)
      state_ = &value_type_detail::load_state(
          static_cast<boost::archive::polymorphic_iarchive&>(*this));
    value_type_detail::check_object(*state_, Eti);
  }
  void
  load_object(void* T,
              const boost::archive::detail::basic_iserializer& Bis) override
  {
    check(Bis.get_eti());
    Impl::load_object(T, Bis);
  }
  const boost::archive::detail::basic_pointer_iserializer* load_pointer(
      void*& T, const boost::archive::detail::basic_pointer_iserializer* Bpis,
      const boost::archive::detail::basic_pointer_iserializer* (*Finder)(
          const boost::serialization::extended_type_info&)) override
  {
    if(Bpis)
      check(Bpis->get_eti());
    return Impl::load_pointer(T, Bpis, Finder);
  }
};

template<class IArchive> struct CheckedArchive;
template<> struct CheckedArchive<boost::archive::polymorphic_xml_iarchive> {
  using type =
      ValueTypeCheckedIArchive<boost::archive::polymorphic_xml_iarchive,
                               boost::archive::xml_iarchive>;
};
template<> struct CheckedArchive<boost::archive::polymorphic_binary_iarchive> {
  using type =
      ValueTypeCheckedIArchive<boost::archive::polymorphic_binary_iarchive,
                               boost::archive::binary_iarchive>;
};

template<class IArchive> std::shared_ptr<GenericObject> read(std::istream& Is)
{
  // Drops a python subclass object a failed read left unclaimed
  // (director_hook.h).
  DirectorReadScope director_scope;
  // The classic locale, as for writing (write above).
  Is.imbue(std::locale::classic());
  typename CheckedArchive<IArchive>::type ia(Is);
  std::shared_ptr<GenericObject> obj;
  ia >> make_nvp(top_name, obj);
  return obj;
}

//-----------------------------------------------------------------------
// boost's xml_iarchive doesn't check the end tag of the top object (it
// doesn't check the tag names "at highest level"). An archive that has
// lost that tag is read, the object taking the archive's own end tag, and
// the archive's destructor then finds the stream at its end and throws:
// an exception leaving a destructor ends the process (bug hunt finding
// 76). So the end of an XML archive is checked before the archive is
// made: the top object's end tag, then boost's, with only white space
// between and after them.
//-----------------------------------------------------------------------

bool xml_archive_end_ok(std::string_view Data)
{
  constexpr std::string_view space = " \t\r\n";
  // After the archive also NUL and Ctrl-Z, which some tools pad a file
  // with (geocal review R33: such an archive read before finding 76's
  // check)
  constexpr std::string_view space_after{" \t\r\n\0\x1a", 6};
  constexpr std::string_view archive_end = "</boost_serialization>";
  const std::string top_end = std::string("</") + top_name + ">";
  auto trim = [&](std::string_view& S, std::string_view Space) {
    std::size_t i = S.find_last_not_of(Space);
    S = S.substr(0, i == std::string_view::npos ? 0 : i + 1);
  };
  std::string_view t = Data;
  trim(t, space_after);
  if(!t.ends_with(archive_end))
    return false;
  t.remove_suffix(archive_end.size());
  trim(t, space);
  return t.ends_with(top_end);
}

std::string xml_archive_end_message()
{
  return std::string("the XML archive doesn't end with </") + top_name +
         "> and </boost_serialization>";
}

//-----------------------------------------------------------------------
// Read a file. Relative names inside the archive are relative to the
// archive's directory (archive_base_directory()); the file name itself,
// if relative, is resolved against the current base directory too, so a
// nested read (an object loading another archive) finds its file as it
// did when this code changed the current directory.
//
// A file that isn't an archive of this kind, or is damaged or cut short,
// makes boost (or the gzip filter) throw an error that says nothing about
// the file ("input stream error"), or std::bad_alloc for a binary archive.
// Throw one that names the file instead; for a class or archive version
// newer than this build knows, one that says so. An exception from the
// code of the class being loaded is passed on as it is.
//-----------------------------------------------------------------------

// The refusal of a mixed map written before the value types moved
// (value_type.h), a type of its own so read_file can add the file's name.
struct PreMoveMixedError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

template<class IArchive>
std::shared_ptr<GenericObject> read_file(const std::filesystem::path& Fname)
{
  std::filesystem::path f = resolve_archive_path(Fname);
  InputFile in(f);
  ArchiveBaseDirectory base(std::filesystem::absolute(f).parent_path());
  auto fail = [&](const std::string& Why) {
    return std::runtime_error(
        "Trouble reading file " + Fname.string() + ": " + Why +
        " (the file isn't an archive of the kind its name says, or it is "
        "damaged or incomplete)");
  };
  try {
    if constexpr(std::is_same_v<IArchive,
                                boost::archive::polymorphic_xml_iarchive>) {
      // The whole archive, so its end can be checked first (see
      // xml_archive_end_ok)
      std::string data{std::istreambuf_iterator<char>(in.stream().rdbuf()),
                       std::istreambuf_iterator<char>()};
      if(!xml_archive_end_ok(data))
        throw fail(xml_archive_end_message());
      std::ispanstream is(data);
      return read<IArchive>(is);
    } else
      return read<IArchive>(in.stream());
  } catch(const PreMoveMixedError& e) {
    throw std::runtime_error("Trouble reading file " + Fname.string() + ": " +
                             e.what());
  } catch(const boost::archive::archive_exception& e) {
    // A class or archive version this build doesn't know: the file is
    // fine, the reader is older than the writer.
    if(e.code == boost::archive::archive_exception::unsupported_class_version ||
       e.code == boost::archive::archive_exception::unsupported_version)
      throw std::runtime_error(
          "Trouble reading file " + Fname.string() + ": " + e.what() +
          " (the file was written by a newer version of the library)");
    throw fail(e.what());
  } catch(const std::ios_base::failure& e) {
    throw fail(e.what());
  } catch(const std::bad_alloc&) {
    throw fail("out of memory");
  }
}

// A string read (a pickle, serialize_read_string): the same sentence for a
// class or archive version this build doesn't know. Other errors pass on
// as they are.
template<class IArchive>
std::shared_ptr<GenericObject> read_string_stream(std::istream& In)
{
  try {
    return read<IArchive>(In);
  } catch(const boost::archive::archive_exception& e) {
    if(e.code == boost::archive::archive_exception::unsupported_class_version ||
       e.code == boost::archive::archive_exception::unsupported_version)
      throw std::runtime_error(
          std::string("Trouble reading an archive string: ") + e.what() +
          " (the string was written by a newer version of the library)");
    throw;
  }
}
}

void CXX_PYTHON_RULES_NAMESPACE::serialize_write(
    const std::filesystem::path& Fname,
    const std::shared_ptr<GenericObject>& Obj)
{
  write_file<boost::archive::polymorphic_xml_oarchive>(Fname, Obj);
}

void CXX_PYTHON_RULES_NAMESPACE::serialize_write_binary(
    const std::filesystem::path& Fname,
    const std::shared_ptr<GenericObject>& Obj)
{
  write_file<boost::archive::polymorphic_binary_oarchive>(Fname, Obj);
}

std::string CXX_PYTHON_RULES_NAMESPACE::serialize_write_string(
    const std::shared_ptr<GenericObject>& Obj)
{
  std::ostringstream os;
  write<boost::archive::polymorphic_xml_oarchive>(os, Obj);
  return os.str();
}

std::string CXX_PYTHON_RULES_NAMESPACE::serialize_write_binary_string(
    const std::shared_ptr<GenericObject>& Obj)
{
  std::ostringstream os;
  write<boost::archive::polymorphic_binary_oarchive>(os, Obj);
  return os.str();
}

std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_generic(
    const std::filesystem::path& Fname)
{
  return read_file<boost::archive::polymorphic_xml_iarchive>(Fname);
}

std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic(
    const std::filesystem::path& Fname)
{
  return read_file<boost::archive::polymorphic_binary_iarchive>(Fname);
}

std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_generic_string(std::string_view Data)
{
  if(!xml_archive_end_ok(Data))
    throw std::runtime_error(
        "Trouble reading an archive string: " + xml_archive_end_message() +
        " (it is damaged or incomplete)");
  // A stream over the caller's data, without copying it.
  std::ispanstream is(Data);
  return read_string_stream<boost::archive::polymorphic_xml_iarchive>(is);
}

std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic_string(
    std::string_view Data)
{
  std::ispanstream is(Data);
  return read_string_stream<boost::archive::polymorphic_binary_iarchive>(is);
}

std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic_string(
    std::string_view Data, const std::filesystem::path& Base_dir)
{
  std::optional<ArchiveBaseDirectory> base;
  if(!Base_dir.empty())
    base.emplace(Base_dir);
  return serialize_read_binary_generic_string(Data);
}

//-----------------------------------------------------------------------
// value_type.h: the id of the archive helper that records what a load
// has seen (one address for every module of the project), and the error
// for a mixed map written before the value types moved.
//-----------------------------------------------------------------------

void* CXX_PYTHON_RULES_NAMESPACE::value_type_detail::load_state_id()
{
  static char id;
  return &id;
}

void CXX_PYTHON_RULES_NAMESPACE::value_type_detail::throw_pre_move_mixed(
    const char* Name)
{
  throw PreMoveMixedError(
      std::string("This archive was written before ") + Name +
      " became a value type (not a GenericObject), and holds a bare " + Name +
      " next to an object holding one (a GenericObjectMap with both). The "
      "file has one class entry for the two, where the reader now has two, "
      "so it can't be read correctly. Load it with the version of the "
      "library that wrote it, and write the map's entries separately.");
}

#else
//-----------------------------------------------------------------------
// Built without boost serialization: every read and write throws.
//-----------------------------------------------------------------------

bool CXX_PYTHON_RULES_NAMESPACE::have_serialize_supported()
{
  return false;
}

namespace {
[[noreturn]] void no_serialization()
{
  throw std::runtime_error(
      "This library was built without boost::serialization support");
}
}

void CXX_PYTHON_RULES_NAMESPACE::serialize_write(
    const std::filesystem::path&, const std::shared_ptr<GenericObject>&)
{
  no_serialization();
}
void CXX_PYTHON_RULES_NAMESPACE::serialize_write_binary(
    const std::filesystem::path&, const std::shared_ptr<GenericObject>&)
{
  no_serialization();
}
std::string CXX_PYTHON_RULES_NAMESPACE::serialize_write_string(
    const std::shared_ptr<GenericObject>&)
{
  no_serialization();
}
std::string CXX_PYTHON_RULES_NAMESPACE::serialize_write_binary_string(
    const std::shared_ptr<GenericObject>&)
{
  no_serialization();
}
std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_generic(const std::filesystem::path&)
{
  no_serialization();
}
std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic(
    const std::filesystem::path&)
{
  no_serialization();
}
std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_generic_string(std::string_view)
{
  no_serialization();
}
std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic_string(
    std::string_view)
{
  no_serialization();
}
std::shared_ptr<GenericObject>
CXX_PYTHON_RULES_NAMESPACE::serialize_read_binary_generic_string(
    std::string_view, const std::filesystem::path&)
{
  no_serialization();
}
#endif
