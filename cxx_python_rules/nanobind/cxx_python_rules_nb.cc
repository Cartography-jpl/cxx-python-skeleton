// Compiled once into the python extension module (not into the C++
// library). See cxx_python_rules_nb.h.
#include "cxx_python_rules_nb.h"
#include <blitz/range.h>
#include <boost/core/demangle.hpp>
#include <boost/rational.hpp>
#include <cctype>
#include <cstdlib>

namespace cxx_python_rules_nb {
std::map<GenericObject*, nb::object>& pending_director()
{
  // Per thread: a python subclass object read from an archive is made
  // (director_load) and claimed (director_hook_func) on the same thread,
  // during one read. Never freed, like the module objects: freeing would
  // release python references after python may be gone.
  thread_local auto* m = new std::map<GenericObject*, nb::object>;
  return *m;
}

std::shared_ptr<GenericObject>
director_hook_func(const std::shared_ptr<GenericObject>& V)
{
  auto& p = pending_director();
  auto i = p.find(V.get());
  if(i == p.end())
    return nullptr;
  nb::object inst = std::move(i->second);
  p.erase(i);
  // A shared_ptr that owns a reference to the python object (which owns
  // the C++ object).
  return nb::cast<std::shared_ptr<GenericObject>>(inst);
}

namespace {
// blitz::Range's own checks are assertions (BZPRECHECK: an abort in a
// BZ_DEBUG build, nothing otherwise, and then a division by zero for a
// stride of 0). Found by geocal's bug hunt probe (script/bug_hunt, last
// in geocal commit 68f92b5db).
void check_range(int First, int Last, int Stride)
{
  if(First == blitz::fromStart || Last == blitz::toEnd)
    return;
  if(Stride == 0)
    throw nb::value_error("Range: stride can't be 0");
  if(!(First == Last || (First < Last && Stride > 0) ||
       (First > Last && Stride < 0)))
    throw nb::value_error("Range: the stride goes the wrong way");
  if((static_cast<long long>(Last) - First) % Stride != 0)
    throw nb::value_error("Range: the stride must evenly divide the range");
}

// director_read_end_hook (director_hook.h): the outermost read on this
// thread has ended, so an entry still in pending_director is from a read
// that failed after making it. Python owns that object; dropping it frees
// it.
void director_read_end_func() noexcept
{
  auto& p = pending_director();
  if(p.empty())
    return;
  nb::gil_scoped_acquire gil;
  // Swapped out first: dropping an object runs python code (__del__).
  std::map<GenericObject*, nb::object> unclaimed;
  unclaimed.swap(p);
}
}

void bind_common_types(nb::module_& m)
{
  // nb::dynamic_attr() and nb::is_weak_referenceable(), as for every class
  // without a nanobind base (README, "Rules for binding code").
  nb::class_<blitz::Range>(m, "Range", nb::dynamic_attr(),
                           nb::is_weak_referenceable())
      // nb::new_ for all three (nanobind doesn't mix it with nb::init),
      // the one without arguments first.
      .def(nb::new_([]() { return blitz::Range(); }))
      .def(nb::new_(
               [](int Slice_position) { return blitz::Range(Slice_position); }),
           nb::arg("slice_position"))
      .def(nb::new_([](int First, int Last, int Stride) {
             check_range(First, Last, Stride);
             return blitz::Range(First, Last, Stride);
           }),
           nb::arg("first"), nb::arg("last"), nb::arg("stride") = 1)
      .def("first", [](const blitz::Range& r) { return r.first(); })
      .def("last", [](const blitz::Range& r) { return r.last(); })
      .def("stride", [](const blitz::Range& r) { return r.stride(); })
      .def("length", [](const blitz::Range& r) {
        // Blitz asserts (an abort in a BZ_DEBUG build) for an open range
        // (first() and last() of an open end give their argument)
        if(r.first(blitz::fromStart) == blitz::fromStart ||
           r.last(blitz::toEnd) == blitz::toEnd)
          throw nb::value_error("an open Range (all, or to an end) has no "
                                "length of its own");
        return (r.last() - r.first()) / static_cast<int>(r.stride()) + 1;
      });
  using R = boost::rational<int>;
  nb::class_<R>(m, "rational_int", nb::dynamic_attr(),
                nb::is_weak_referenceable())
      .def(nb::init<int, int>(), nb::arg("numerator"),
           nb::arg("denominator") = 1)
      .def_prop_ro("numerator", [](const R& r) { return r.numerator(); })
      .def_prop_ro("denominator", [](const R& r) { return r.denominator(); })
      .def("__float__",
           [](const R& r) { return boost::rational_cast<double>(r); })
      .def("__repr__", [](const R& r) {
        return "rational_int(" + std::to_string(r.numerator()) + ", " +
               std::to_string(r.denominator()) + ")";
      });
}

nb::handle copy_as_dynamic_type(const GenericObject& G,
                                const std::type_info& Static_type,
                                nb::detail::cleanup_list* Cleanup) noexcept
{
  try {
    const auto* e = CXX_PYTHON_RULES_NAMESPACE::nbreg::find(typeid(G));
    if(!e || !e->copy) {
      std::string msg =
          "Can't copy a " + boost::core::demangle(typeid(G).name()) +
          " given as a " + boost::core::demangle(Static_type.name()) +
          " with the copy rule of its own class: the class "
          "isn't bound, can't be copied (not copyable, abstract, "
          "or marked not a value: is_not_value_type), or is a python "
          "subclass (value_type.h, value_copy)";
      PyErr_SetString(PyExc_TypeError, msg.c_str());
      return nb::handle();
    }
    std::shared_ptr<GenericObject> c = e->copy(G);
    return nb::detail::make_caster<std::shared_ptr<GenericObject>>::from_cpp(
        c, nb::rv_policy::automatic, Cleanup);
  } catch(...) {
    set_error_from_current_exception();
    return nb::handle();
  }
}

nb::object printable_repr(nb::handle Self)
{
  std::string name = nb::cast<std::string>(Self.type().attr("__name__"));
  std::string t;
  try {
    t = nb::cast<std::string>(nb::str(Self));
  } catch(const std::exception&) {
    // nb::python_error (str raised) or a C++ exception: python's default
    return nb::module_::import_("builtins")
        .attr("object")
        .attr("__repr__")(Self);
  }
  while(!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
    t.pop_back();
  if(t.starts_with(name + ":"))
    return nb::str(("<" + t + ">").c_str());
  return nb::str(("<" + name + ": " + t + ">").c_str());
}

// The leak switch is process wide: with no NB_DOMAIN set, nanobind's
// internals (and print_leak_warnings) are shared with every nanobind module
// of the same ABI in the process. Importing a release module silences
// another package's leak report, and with several modules calling this the
// last finish_module wins.
void finish_module(nb::module_& m, bool Leak_warnings)
{
  nb::list all;
  nb::dict d = nb::borrow<nb::dict>(nb::getattr(m, "__dict__"));
  for(nb::handle k : d.keys()) {
    std::string n = nb::cast<std::string>(k);
    if(!n.starts_with("_"))
      all.append(k);
  }
  m.attr("__all__") = all;
  if(const char* e = std::getenv("CXX_PYTHON_RULES_LEAK_WARNINGS"))
    Leak_warnings = (std::string(e) == "1");
  nb::set_leak_warnings(Leak_warnings);
}

void init_module(nb::module_& m)
{
  CXX_PYTHON_RULES_NAMESPACE::director_hook() = director_hook_func;
  CXX_PYTHON_RULES_NAMESPACE::director_read_end_hook() = director_read_end_func;
  init_statics();
  // For tests: python subclass objects read but not claimed (0 after
  // every read, also a failed one).
  m.def("_pending_director_count", &pending_director_count);
  // For tests: the size of the docstring table (0 if the module was built
  // without doxygen), and the names a binding asked for that it doesn't
  // have (see docstring_missing; complete once the module is imported).
  m.def("_docstring_count", [] { return docstring_table().size(); });
  // (A list, not a std::vector: a project may bind std::vector<std::string>
  // as an opaque type.)
  m.def("_docstring_missing", [] {
    nb::list res;
    for(const auto& n : docstring_missing())
      res.append(n);
    return res;
  });
  // For tests: is the class registered with register_type (or
  // register_alias)? A bound GenericObject class that isn't would come
  // back from C++ as the wrong python type.
  m.def("_is_registered", [](nb::handle T) {
    return nb::type_check(T) &&
           CXX_PYTHON_RULES_NAMESPACE::nbreg::find(nb::type_info(T)) != nullptr;
  });
}
}
