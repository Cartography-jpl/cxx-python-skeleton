#pragma once
#include "generic_object.h"
#include <concepts>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace CXX_PYTHON_RULES_NAMESPACE {
//-----------------------------------------------------------------------
/// Write and read one object (and everything it points to) with boost
/// serialization: XML or binary, to a file (gzip compressed if the name
/// ends in ".gz") or in memory. Errors throw std::runtime_error (or a
/// boost::archive exception).
///
/// Names: "_binary" is the binary format (no "_binary" is XML),
/// "_generic" returns a GenericObject (the templates return a T, which
/// must derive from GenericObject; null if the object isn't a T), and
/// "_string" works in memory; without "_string" the first argument is a
/// file name. The in-memory archive is bytes; an XML archive holding a
/// python subclass object isn't valid UTF-8.
//-----------------------------------------------------------------------

bool skip_weak_ptr_handling();
void skip_weak_ptr_handling(bool Skip);
bool have_serialize_supported();
void serialize_write(const std::filesystem::path& Fname,
                     const std::shared_ptr<GenericObject>& Obj);
void serialize_write_binary(const std::filesystem::path& Fname,
                            const std::shared_ptr<GenericObject>& Obj);

std::string serialize_write_string(const std::shared_ptr<GenericObject>& Obj);
std::string
serialize_write_binary_string(const std::shared_ptr<GenericObject>& Obj);

[[nodiscard]] std::shared_ptr<GenericObject>
serialize_read_generic(const std::filesystem::path& Fname);
[[nodiscard]] std::shared_ptr<GenericObject>
serialize_read_binary_generic(const std::filesystem::path& Fname);

[[nodiscard]] std::shared_ptr<GenericObject>
serialize_read_generic_string(std::string_view Data);
[[nodiscard]] std::shared_ptr<GenericObject>
serialize_read_binary_generic_string(std::string_view Data);

//-----------------------------------------------------------------------
/// Read a binary archive in memory, with relative file names in it
/// resolved against Base_dir (see archive_base_directory below), or
/// against the current base directory if Base_dir is empty. Used by
/// pickle_serialization_dir.
//-----------------------------------------------------------------------

[[nodiscard]] std::shared_ptr<GenericObject>
serialize_read_binary_generic_string(std::string_view Data,
                                     const std::filesystem::path& Base_dir);

template<class T>
  requires std::derived_from<T, GenericObject>
[[nodiscard]] std::shared_ptr<T>
serialize_read(const std::filesystem::path& Fname)
{
  return std::dynamic_pointer_cast<T>(serialize_read_generic(Fname));
}

template<class T>
  requires std::derived_from<T, GenericObject>
[[nodiscard]] std::shared_ptr<T>
serialize_read_binary(const std::filesystem::path& Fname)
{
  return std::dynamic_pointer_cast<T>(serialize_read_binary_generic(Fname));
}

template<class T>
  requires std::derived_from<T, GenericObject>
[[nodiscard]] std::shared_ptr<T> serialize_read_string(std::string_view Data)
{
  return std::dynamic_pointer_cast<T>(serialize_read_generic_string(Data));
}

template<class T>
  requires std::derived_from<T, GenericObject>
[[nodiscard]] std::shared_ptr<T>
serialize_read_binary_string(std::string_view Data)
{
  return std::dynamic_pointer_cast<T>(
      serialize_read_binary_generic_string(Data));
}

//-----------------------------------------------------------------------
/// Relative file names inside an archive (e.g. an object that reads a
/// file in its load()) are relative to the archive's directory, not the
/// current directory. Reading an archive from a file sets this base
/// directory for the time of the read; an object opens
/// resolve_archive_path(Name) instead of Name. The base is per thread
/// (so loads on different threads don't interfere; a thread started
/// during a load doesn't see it), and empty when nothing sets it.
///
/// (Changing the process's current directory during a load instead would
/// break relative file access on every other thread.)
//-----------------------------------------------------------------------

const std::filesystem::path& archive_base_directory();

//-----------------------------------------------------------------------
/// Set the base directory for this thread, returning the previous one.
/// A relative Dir is made absolute (against the current directory now);
/// an empty one stays empty. Prefer ArchiveBaseDirectory, which restores
/// it.
//-----------------------------------------------------------------------

std::filesystem::path set_archive_base_directory(std::filesystem::path Dir);

//-----------------------------------------------------------------------
/// P if it is absolute or no base directory is set, otherwise the base
/// directory / P.
//-----------------------------------------------------------------------

[[nodiscard]] std::filesystem::path
resolve_archive_path(const std::filesystem::path& P);

//-----------------------------------------------------------------------
/// Set the archive base directory for a scope, and restore the previous
/// one at the end (so nested loads work). Thread safety: it sets the
/// base directory of the thread that makes it.
//-----------------------------------------------------------------------

class ArchiveBaseDirectory final {
public:
  explicit ArchiveBaseDirectory(std::filesystem::path Dir)
    : prev_(set_archive_base_directory(std::move(Dir)))
  {
  }
  ~ArchiveBaseDirectory() { set_archive_base_directory(std::move(prev_)); }
  ArchiveBaseDirectory(const ArchiveBaseDirectory&) = delete;
  ArchiveBaseDirectory& operator=(const ArchiveBaseDirectory&) = delete;
private:
  std::filesystem::path prev_;
};

//-----------------------------------------------------------------------
/// The write side of archive_base_directory: the (absolute) directory
/// of the archive file being written on this thread, empty when not
/// writing to a file. Writing to a file sets it for the time of the
/// write. Writing to a string leaves it as it is: empty at the top
/// level, so a copy made through serialization saves absolute names,
/// and the directory of the file when nested in a file write (e.g. the
/// pickled part of a python subclass), so that part moves with the
/// file too. Code that needs absolute names inside a file write clears
/// it (ArchiveWriteDirectory with an empty path). Per thread, like the
/// base directory. See archive_save_path.
//-----------------------------------------------------------------------

const std::filesystem::path& archive_write_directory();

//-----------------------------------------------------------------------
/// Set the write directory for this thread, returning the previous one.
/// Prefer ArchiveWriteDirectory, which restores it.
//-----------------------------------------------------------------------

std::filesystem::path set_archive_write_directory(std::filesystem::path Dir);

//-----------------------------------------------------------------------
/// The name to save for a file an object opened, given the name as it
/// was written (given to a constructor, or read from an archive) and
/// the absolute path it resolved to. An empty or absolute Written is
/// saved as it is. A relative one is saved as it is if it still names
/// the same file from archive_write_directory() (e.g. saved in place),
/// otherwise relative to that directory, comparing physical paths
/// (symlinks resolved), so an object loaded from one directory and
/// saved into another still finds its file, and an archive moved
/// together with its files still loads. The absolute Resolved is saved
/// when there is no write directory (a string at the top level, e.g. a
/// copy made through serialization), when the paths can't be resolved,
/// or when the two have only the root in common.
//-----------------------------------------------------------------------

[[nodiscard]] std::filesystem::path
archive_save_path(const std::filesystem::path& Written,
                  const std::filesystem::path& Resolved);

//-----------------------------------------------------------------------
/// Set the archive write directory for a scope, restoring the previous
/// one at the end. Thread safety: it sets the write directory of the
/// thread that makes it.
//-----------------------------------------------------------------------

class ArchiveWriteDirectory final {
public:
  explicit ArchiveWriteDirectory(std::filesystem::path Dir)
    : prev_(set_archive_write_directory(std::move(Dir)))
  {
  }
  ~ArchiveWriteDirectory() { set_archive_write_directory(std::move(prev_)); }
  ArchiveWriteDirectory(const ArchiveWriteDirectory&) = delete;
  ArchiveWriteDirectory& operator=(const ArchiveWriteDirectory&) = delete;
private:
  std::filesystem::path prev_;
};
}
