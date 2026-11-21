#pragma once
#include "generic_object.h"
#include <memory>

namespace CXX_PYTHON_RULES_NAMESPACE {
//-----------------------------------------------------------------------
/// Hook for serialize_shared_ptr.h, so a python subclass of a C++ class
/// (a nanobind trampoline object) read from an archive is owned by its
/// python object. The python extension module sets it; without one (pure
/// C++) it is null. Given the object just read, it returns the
/// shared_ptr to use for it, or null to use a normal one. This keeps the
/// C++ library free of python.
//-----------------------------------------------------------------------

using DirectorHook =
    std::shared_ptr<GenericObject> (*)(const std::shared_ptr<GenericObject>&);
DirectorHook& director_hook();

//-----------------------------------------------------------------------
/// Hook run when the outermost archive read on a thread ends, normally or
/// by an exception (DirectorReadScope). A python subclass object read
/// from an archive waits until director_hook claims it for its
/// shared_ptr; a read that fails in between (in the object's own data, or
/// in a later object) leaves it unclaimed. The python extension module's
/// hook drops those (python owns them, so they are freed). Null without
/// python.
//-----------------------------------------------------------------------

using DirectorReadEndHook = void (*)() noexcept;
DirectorReadEndHook& director_read_end_hook();

//-----------------------------------------------------------------------
/// Put one in every archive read (serialize_function.cc does): counts
/// the reads in progress on this thread, and runs director_read_end_hook
/// when the outermost one ends.
//-----------------------------------------------------------------------

class DirectorReadScope {
public:
  DirectorReadScope() noexcept { ++depth(); }
  DirectorReadScope(const DirectorReadScope&) = delete;
  DirectorReadScope& operator=(const DirectorReadScope&) = delete;
  ~DirectorReadScope()
  {
    if(--depth() == 0 && director_read_end_hook())
      director_read_end_hook()();
  }
private:
  static int& depth() noexcept;
};
}
