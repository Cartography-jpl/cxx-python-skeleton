#include "director_hook.h"

CXX_PYTHON_RULES_NAMESPACE::DirectorHook&
CXX_PYTHON_RULES_NAMESPACE::director_hook()
{
  // Set once, by the python extension module when it is imported.
  static DirectorHook h = nullptr;
  return h;
}

CXX_PYTHON_RULES_NAMESPACE::DirectorReadEndHook&
CXX_PYTHON_RULES_NAMESPACE::director_read_end_hook()
{
  // Set once, by the python extension module when it is imported.
  static DirectorReadEndHook h = nullptr;
  return h;
}

int& CXX_PYTHON_RULES_NAMESPACE::DirectorReadScope::depth() noexcept
{
  thread_local int d = 0;
  return d;
}
