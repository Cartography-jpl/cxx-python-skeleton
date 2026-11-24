#pragma once
// The nanobind rules library: include this (first) in every binding file.
//
// Needs CXX_PYTHON_RULES_NAMESPACE (the namespace of GenericObject and of
// serialize_function.h), which the project's configuration header defines
// (reached through generic_object.h), and CXX_PYTHON_RULES_NB_PACKAGE (the
// python package the extension module is in, e.g. "geocal_cxx"), which
// nanobind.am passes on the command line.
#include "generic_object.h"
#include <nanobind/nanobind.h>
#include <initializer_list>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/vector.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/complex.h>
#include <nanobind/stl/bind_vector.h>
#include <nanobind/trampoline.h>
#include "gc_shared_ptr.h"
#include "type_registry.h"
#include "blitz_array.h"
#include "std_array.h"
#include "iostream.h"
#include "serialize_function.h"
#include "director_hook.h"
#include <boost/archive/polymorphic_iarchive.hpp>
#include <boost/archive/polymorphic_oarchive.hpp>
#include <boost/serialization/base_object.hpp>
#include <boost/serialization/export.hpp>
#include <boost/serialization/nvp.hpp>
#include <boost/serialization/string.hpp>
#include <exception>
#include <functional>
#include <map>
#include <set>
#include <string_view>
#include <string>
#include <vector>
#include <tuple>
#include <type_traits>
#include <utility>

#ifndef CXX_PYTHON_RULES_NB_PACKAGE
#error                                                                         \
    "Define CXX_PYTHON_RULES_NB_PACKAGE, the python package of the extension module"
#endif

namespace cxx_python_rules_nb {
namespace nb = nanobind;
using GenericObject = CXX_PYTHON_RULES_NAMESPACE::GenericObject;
using CXX_PYTHON_RULES_NAMESPACE::nbblitz::to_std_array;
using CXX_PYTHON_RULES_NAMESPACE::nbreg::register_alias;
using CXX_PYTHON_RULES_NAMESPACE::nbreg::register_type;

//-----------------------------------------------------------------------
/// The python helper module (cxx_python_rules/_nanobind_support.py, installed
/// as <package>._nanobind_support).
//-----------------------------------------------------------------------

inline nb::module_& support()
{
  // Constant initialized, set on first use (with the GIL; init_statics
  // does it at import). Not "static T* m = new ...": gcc makes the guard
  // variable of such a static one symbol shared by every module
  // (STB_GNU_UNIQUE), while m itself is per module (nb::module_ is
  // hidden). The first module to initialize it sets the shared guard, and
  // every other module's m stays null.
  static nb::module_* m = nullptr;
  if(!m)
    m = new nb::module_(
        nb::module_::import_(CXX_PYTHON_RULES_NB_PACKAGE "._nanobind_support"));
  return *m;
}

//-----------------------------------------------------------------------
/// Import the python modules the bindings keep (support() and numpy())
/// now, while the extension module is imported (under the import lock),
/// instead of at their first use, which may be on any thread. Each
/// extension module has its own copies: init_module calls this, and a
/// second module that doesn't call init_module (the skeleton's
/// _skeleton_downstream) calls it in its NB_MODULE, after importing the
/// main module.
//-----------------------------------------------------------------------

inline void init_statics()
{
  support();
  CXX_PYTHON_RULES_NAMESPACE::nbblitz::numpy();
}

//-----------------------------------------------------------------------
/// Docstrings, filled in from the doxygen documentation by the generated
/// docstrings file (doxy2nanobind.py). Returns "" if there is none
/// (nanobind crashes on a null docstring).
//-----------------------------------------------------------------------

std::map<std::string, const char*, std::less<>>& docstring_table();
/// The names doxygen knows that have no documentation (generated too).
std::set<std::string, std::less<>>& docstring_undocumented();

//-----------------------------------------------------------------------
/// The names doc() was asked for that doxygen doesn't know (the module's
/// _docstring_missing() returns them, for a test that every name a
/// binding uses is documented; a name that doesn't exist is usually a
/// typo or a renamed member).
//-----------------------------------------------------------------------

inline std::set<std::string, std::less<>>& docstring_missing()
{
  static std::set<std::string, std::less<>> res;
  return res;
}

inline const char* doc(std::string_view Name)
{
  auto& t = docstring_table();
  auto i = t.find(Name);
  if(i != t.end())
    return i->second;
  // A template instance, e.g. Ns::Observer<Ns::Foo>::notify_update is
  // documented as Ns::Observer::notify_update.
  std::string s;
  int depth = 0;
  for(char c : Name) {
    if(c == '<')
      ++depth;
    else if(c == '>')
      --depth;
    else if(depth == 0)
      s += c;
  }
  i = t.find(s);
  if(i != t.end())
    return i->second;
  const auto& u = docstring_undocumented();
  if(!u.contains(Name) && !u.contains(s))
    docstring_missing().emplace(Name);
  return "";
}

//-----------------------------------------------------------------------
/// The docstrings of one class: doc() for the class, doc("f") for its
/// member f. Make one per bound class:
///
///   const auto doc = cxx_python_rules_nb::docs("Ns::Foo");
///   nb::class_<Ns::Foo> c(m, "Foo", doc());
///   c.def("f", &Ns::Foo::f, doc("f"));
///
/// A member declared in a base class is documented under the base's name;
/// use cxx_python_rules_nb::doc("Ns::Base::f") for it.
//-----------------------------------------------------------------------

class docs {
public:
  explicit docs(std::string Class) : cls(std::move(Class)) {}
  const char* operator()() const { return doc(cls); }
  const char* operator()(std::string_view Member) const
  {
    std::string name = cls;
    name.append("::").append(Member);
    return doc(name);
  }
private:
  std::string cls;
};

//-----------------------------------------------------------------------
/// Classes the rules need: blitz::Range (for std::optional<blitz::Range>)
/// and boost::rational<int> ("rational_int"), under the names they have had
/// since the SWIG bindings.
//-----------------------------------------------------------------------

void bind_common_types(nb::module_& m);

//-----------------------------------------------------------------------
/// Set up the module: the hook for python subclasses in archives, and
/// init_statics. Call first in NB_MODULE, after register_exceptions.
//-----------------------------------------------------------------------

void init_module(nb::module_& m);

//-----------------------------------------------------------------------
/// Exception translation (the same as the SWIG bindings had):
///  * a python exception raised in an override (nb::python_error) comes
///    back unchanged (nanobind does this);
///  * TypeErrorT (a library exception type, so the C++ library doesn't
///    depend on python) -> TypeError;
///  * nb::cast_error (e.g. a python override returned the wrong type) ->
///    TypeError;
///  * any other std::exception -> RuntimeError with what(). (nanobind's
///    default maps some std exceptions to ValueError/IndexError; we keep
///    RuntimeError.)
///  * ExceptionT (the library's exception base, bound to python)
///    additionally gets attributes cpp_exception (a copy of the C++
///    exception, e.g. cpp_exception.stacktrace()) and cpp_source (where it
///    was thrown) on the python exception.
///  * anything else -> RuntimeError("unknown C++ exception").
//-----------------------------------------------------------------------

inline void set_error(PyObject* Type, const char* Msg)
{
  PyErr_SetString(Type, Msg);
}

//-----------------------------------------------------------------------
/// Make the bound library exception class C (the ExceptionT of
/// register_exceptions) picklable, so the python exception that carries
/// it as cpp_exception can be pickled too. multiprocessing pickles an
/// exception to send it from a worker to the parent; without this the
/// parent got MaybeEncodingError in place of the error (geocal Phase 10
/// finding 12). The copy is rebuilt from what() alone, as an object of
/// C (a derived class's own constructor arguments aren't known here),
/// and has no stack trace: the trace is addresses in another process.
//-----------------------------------------------------------------------

template<class C> void exception_pickle(C& c)
{
  using T = C::Type;
  c.def("__reduce__", [](const T& self) {
    return nb::make_tuple(nb::type<T>(),
                          nb::make_tuple(std::string(self.what())));
  });
}

template<class ExceptionT, class TypeErrorT> void register_exceptions()
{
  // Translators are tried newest first, so register the catch all first.
  nb::register_exception_translator([](const std::exception_ptr& p, void*) {
    try {
      std::rethrow_exception(p);
    } catch(nb::python_error& e) {
      e.restore();
    } catch(nb::builtin_exception&) {
      throw;
    } catch(const std::bad_cast& e) {
      // Includes nb::cast_error (an alias of std::bad_cast)
      set_error(PyExc_TypeError, e.what());
    } catch(const TypeErrorT& e) {
      set_error(PyExc_TypeError, e.what());
    } catch(const ExceptionT& e) {
      set_error(PyExc_RuntimeError, e.what());
      // Take the exception just set (a new reference, already
      // normalized), add the attributes, and set it again (which steals
      // the reference). Python >= 3.12.
      PyObject* value = PyErr_GetRaisedException();
      try {
        // A copy of the C++ exception (it only holds the stack trace as
        // addresses, symbol lookup happens if python calls stacktrace()),
        // and where it was thrown.
        nb::handle v(value);
        v.attr("cpp_exception") = nb::cast(ExceptionT(e));
        auto& l = e.source_location();
        v.attr("cpp_source") = std::string(l.file_name()) + ":" +
                               std::to_string(l.line()) + " " +
                               l.function_name();
      } catch(...) { // NOLINT(bugprone-empty-catch)
        // Deliberate: if adding the attributes fails, keep the RuntimeError
        // without them rather than replace the error being reported.
      }
      PyErr_SetRaisedException(value);
    } catch(const std::exception& e) {
      set_error(PyExc_RuntimeError, e.what());
    } catch(...) {
      set_error(PyExc_RuntimeError, "unknown C++ exception");
    }
  });
}

//-----------------------------------------------------------------------
/// Pickling with boost serialization: __reduce__
/// gives (_new_from_serialization, (serialize_write_binary_string(self),)).
/// Works for python subclasses of a class with director serialization
/// too (the python class and __dict__ are in the archive).
//-----------------------------------------------------------------------

inline nb::bytes serialize_self(nb::handle self)
{
  auto obj = nb::cast<std::shared_ptr<GenericObject>>(self);
  std::string d =
      CXX_PYTHON_RULES_NAMESPACE::serialize_write_binary_string(obj);
  return nb::bytes(d.data(), d.size());
}

template<class C> void pickle_serialization(C& cls)
{
  cls.def("__reduce__", [](nb::handle self) {
    return nb::make_tuple(support().attr("_new_from_serialization"),
                          nb::make_tuple(serialize_self(self)));
  });
}

//-----------------------------------------------------------------------
/// Like pickle_serialization, but also records the directory, and loads
/// from there (for objects with relative file names).
//-----------------------------------------------------------------------

template<class C> void pickle_serialization_dir(C& cls)
{
  cls.def("__reduce__", [](nb::handle self) {
    nb::object cwd = nb::module_::import_("os").attr("getcwd")();
    return nb::make_tuple(support().attr("_new_from_serialization_dir"),
                          nb::make_tuple(cwd, serialize_self(self)));
  });
}

//-----------------------------------------------------------------------
/// Pickled as the constructor arguments, read from the given attributes.
//-----------------------------------------------------------------------

template<class C>
void pickle_init(C& cls, int Version, std::vector<std::string> Attr)
{
  cls.def_static("pickle_format_version", [Version]() { return Version; });
  cls.def("__reduce__", [Version, Attr = std::move(Attr)](nb::handle self) {
    nb::list args;
    args.append(self.type());
    args.append(Version);
    for(const auto& a : Attr)
      args.append(self.attr(a.c_str()));
    return nb::make_tuple(support().attr("_new_from_init"), nb::tuple(args));
  });
}

//-----------------------------------------------------------------------
/// Pickling for a bind_vector type.
//-----------------------------------------------------------------------

template<class C> void pickle_vector(C& cls)
{
  cls.def_static("pickle_format_version", []() { return 1; });
  cls.def("__reduce__", [](nb::handle self) {
    return nb::make_tuple(support().attr("_new_vector"),
                          nb::make_tuple(self.type(), 1, nb::list(self)));
  });
}

//-----------------------------------------------------------------------
/// print_to_string as __str__.
//-----------------------------------------------------------------------

template<class C> void printable(C& cls)
{
  using T = C::Type;
  cls.def("print_to_string", [](const T& s) { return s.print_to_string(); });
  cls.def("__str__", [](const T& s) { return s.print_to_string(); });
}

//-----------------------------------------------------------------------
/// Record the C++ base classes of a bound class that aren't its nanobind
/// base: a virtual base, or a second base (nanobind has single, non
/// virtual inheritance only), by their python names. Python doesn't
/// inherit from them (isinstance is False), but:
///  * the stubs list them as bases (stub_postprocess.py, run after
///    nanobind.stubgen), so mypy follows the C++ hierarchy;
///  * python code adding a method to such a base can add it to these
///    classes too (they are in the class's own _cxx_bases).
//-----------------------------------------------------------------------

template<class C>
void cxx_bases(C& cls, std::initializer_list<const char*> Bases)
{
  nanobind::list l;
  for(const char* b : Bases)
    l.append(b);
  cls.attr("_cxx_bases") = nanobind::tuple(l);
}

//-----------------------------------------------------------------------
/// A second base of a trampoline that is a class template (the
/// overrides of a class template's virtual functions, reused by the
/// trampolines of classes derived from an instance). A bound method can
/// then tell any such trampoline, not only one named type, when a python
/// override calls super():
///
///   if(dynamic_cast<const trampoline_tag*>(&self))
///     return self.T::f();   // the C++ implementation
///   return self.f();        // the virtual function
///
/// Example: lib/sub_state_sample_nb.cc.
//-----------------------------------------------------------------------

struct trampoline_tag {};

//-----------------------------------------------------------------------
/// A constructor for an abstract class with a trampoline: use
/// abstract_init<Args...>(cls, extra...) where nb::init<Args...>() would
/// go. nb::init constructs the trampoline for the class itself too
/// (the class can't be constructed, the trampoline can), so the class was
/// constructible from python and its pure virtual functions then failed.
/// This raises TypeError unless the python type is a subclass.
//-----------------------------------------------------------------------

template<class... Args, class C, class... Extra>
void abstract_init(C& cls, const Extra&... extra)
{
  using T = C::Type;
  using Alias = C::Alias;
  static_assert(!std::is_same_v<T, Alias>,
                "abstract_init is for a class with a trampoline");
  cls.def(
      "__init__",
      [](nb::pointer_and_handle<T> v, Args... args) {
        if(!nb::inst_python_derived(v.h))
          throw nb::type_error(
              (std::string(nb::type_name(v.h.type()).c_str()) +
               " is abstract: only a python subclass of it can be "
               "constructed")
                  .c_str());
        new(static_cast<void*>(v.p)) Alias(std::forward<Args>(args)...);
      },
      extra...);
}

//-----------------------------------------------------------------------
/// The same, for a class with more than one Printable base (print_to_string
/// is then ambiguous): use Base's. Each Printable calls the same virtual
/// print, so any base gives the same text.
//-----------------------------------------------------------------------

template<class Base, class C> void printable_via(C& cls)
{
  using T = C::Type;
  cls.def("print_to_string",
          [](const T& s) { return s.Base::print_to_string(); });
  cls.def("__str__", [](const T& s) { return s.Base::print_to_string(); });
}

//-----------------------------------------------------------------------
/// Director serialization: a python subclass
/// of a C++ class, inside a boost archive. The C++ part is written as
/// the C++ base class, plus "python_object", a pickle of the python
/// class and __dict__ (in the form the SWIG bindings wrote, so archives
/// written by them still load), or of what the class's own __getstate__
/// returns (then its __setstate__ restores it). Reading it makes the python object first, and
/// the C++ object in place (the python object owns it); director_hook
/// then gives the archive's shared_ptr ownership of the python object.
//-----------------------------------------------------------------------

std::map<GenericObject*, nb::object>& pending_director();
std::shared_ptr<GenericObject>
director_hook_func(const std::shared_ptr<GenericObject>& V);

inline std::string director_dumps(nb::handle Self)
{
  nb::bytes b = nb::cast<nb::bytes>(support().attr("director_dumps")(Self));
  return std::string(b.c_str(), b.size());
}

// Make the python object for the C++ object at D (not yet constructed;
// Boost allocated the memory). Construct must placement-new the C++
// object at D.
//
// The python object is made first, because nanobind's trampoline
// constructor finds it by address, but only as a reference to D, not its
// owner. Until D is constructed and the python state restored, a failure
// must leave the memory to Boost (which frees it or not, by version, as
// for any object whose construction failed) and must not have python run
// the destructor of an object that was never constructed. So python owns
// D only once nothing else can fail. (geocal review pass 2 §3.13: this
// took ownership first.)
template<class Tramp, class Construct>
void director_load(const std::string& Python_object, Tramp* D,
                   Construct Construct_func)
{
  nb::tuple cs = nb::cast<nb::tuple>(support().attr("director_loads")(
      nb::bytes(Python_object.data(), Python_object.size())));
  nb::object inst = nb::inst_reference(cs[0], static_cast<void*>(D));
  Construct_func(D);
  try {
    // __setstate__ if the class has one, else __dict__.update.
    support().attr("director_set_state")(inst, cs[1]);
    pending_director()[static_cast<GenericObject*>(D)] = inst;
  } catch(...) {
    // inst doesn't own D, so dropping it leaves D alone.
    D->~Tramp();
    throw;
  }
  // Python owns D from here: it runs the destructor and frees the memory
  // when the python object goes. An entry director_hook_func doesn't
  // claim (the read fails later) is dropped by director_read_end_func.
  nb::inst_set_state(inst, true, true);
}

// The number of python subclass objects read but not yet claimed, on this
// thread. For tests: 0 after any read.
inline std::size_t pending_director_count()
{
  return pending_director().size();
}
}

//-----------------------------------------------------------------------
/// NB_OVERRIDE_NAME for a virtual function whose one argument is a
/// reference to a bound class (e.g. Observer<T>::notify_update(const T&)).
/// NB_OVERRIDE_NAME passes a C++ reference to python with nanobind's
/// default policy for calls into python, which *copies* the object: the
/// python override got a copy (for an Observable, with a copy of its
/// observer list), not the object, and a class that can't be copied
/// aborts. This passes the object itself (rv_policy::reference, the
/// existing python object if it has one). As with any
/// reference, python must not keep it after the call returns unless the
/// object is owned elsewhere.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_NB_OVERRIDE_REF(name, func, arg)                      \
  using nb_ret_type = decltype(NBBase::func(arg));                             \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, false);     \
  if(nb_ticket.key.is_valid()) {                                               \
    return cxx_python_rules_nb::override_result<nb_ret_type>(                  \
        nb_trampoline.base().attr(nb_ticket.key)(                              \
            nanobind::cast(&(arg), nanobind::rv_policy::reference)),           \
        name);                                                                 \
  } else                                                                       \
    return NBBase::func(arg)

namespace cxx_python_rules_nb {
//-----------------------------------------------------------------------
/// An argument passed to a python override: an object of a bound class
/// by reference (the object itself, not a copy; see
/// CXX_PYTHON_RULES_NB_OVERRIDE_REF), anything else (numbers, strings,
/// arrays, shared_ptrs) converted as usual.
//-----------------------------------------------------------------------

template<class T> nanobind::object override_arg(const T& X)
{
  if constexpr(nanobind::detail::is_base_caster_v<
                   nanobind::detail::make_caster<T>>)
    return nanobind::cast(const_cast<T*>(&X), nanobind::rv_policy::reference);
  else
    return nanobind::cast(X);
}

template<class... A>
nanobind::object call_override(nanobind::handle F, const A&... Args)
{
  return F(override_arg(Args)...);
}

//-----------------------------------------------------------------------
/// An in/out argument of a python override (CXX_PYTHON_RULES_NB_OVERRIDE_INOUT):
/// an object of a bound class goes by reference, as in override_arg; a
/// non-const reference to anything else (a std::vector, a blitz::Array)
/// is converted, and after the override has run the python object, which
/// it may have changed in place, is converted back into the C++ argument.
/// A blitz::Array of another shape is resized. Only a python object that
/// can change in place carries a change back: a std::string& becomes a
/// str, which can't, so the C++ argument keeps its value.
//-----------------------------------------------------------------------

template<class T> void assign_back(T& Ref, std::type_identity_t<T>&& V)
{
  if constexpr(requires { Ref.resize(V.shape()); }) {
    if(!all(Ref.shape() == V.shape()))
      Ref.resize(V.shape());
    Ref = V;
  } else
    Ref = std::move(V);
}

// A blitz::Array of something numpy can't hold (std::string, a bound
// class) is a nested tuple in python; an in/out argument gets nested lists,
// which an override can change in place.
template<class T> inline constexpr bool is_object_blitz_array = false;
template<class E, int N>
inline constexpr bool is_object_blitz_array<blitz::Array<E, N>> =
    !CXX_PYTHON_RULES_NAMESPACE::nbblitz::is_numpy_scalar<E>;

inline nanobind::object tuples_to_lists(nanobind::handle H)
{
  if(!nanobind::isinstance<nanobind::tuple>(H))
    return nanobind::borrow(H);
  nanobind::list l;
  for(nanobind::handle x : H)
    l.append(tuples_to_lists(x));
  return l;
}

// Hidden, as nanobind's own types are (it holds a nanobind object).
template<class T> struct __attribute__((visibility("hidden"))) inout_arg {
  static constexpr bool by_reference = nanobind::detail::is_base_caster_v<
      nanobind::detail::make_caster<std::remove_const_t<T>>>;
  static constexpr bool copy_back =
      !by_reference && !std::is_const_v<T> && !std::is_arithmetic_v<T>;
  T& ref;
  nanobind::object obj;
  explicit inout_arg(T& X) : ref(X)
  {
    if constexpr(by_reference)
      obj = nanobind::cast(const_cast<std::remove_const_t<T>*>(&X),
                           nanobind::rv_policy::reference);
    else if constexpr(is_object_blitz_array<std::remove_const_t<T>> &&
                      !std::is_const_v<T>)
      obj = tuples_to_lists(nanobind::cast(X));
    else
      obj = nanobind::cast(X);
  }
  void back()
  {
    if constexpr(copy_back)
      assign_back(ref, nanobind::cast<std::remove_const_t<T>>(obj));
  }
};

template<class... A>
nanobind::object call_override_inout(nanobind::handle F, A&... Args)
{
  std::tuple<inout_arg<A>...> a{inout_arg<A>(Args)...};
  nanobind::object r = std::apply([&](auto&... x) { return F(x.obj...); }, a);
  std::apply([](auto&... x) { (x.back(), ...); }, a);
  return r;
}

//-----------------------------------------------------------------------
/// Make a bound class unhashable (__hash__ = None), for a class whose ==
/// compares values and whose objects can change: python's rule for such a
/// class, which nanobind doesn't apply (it keeps the identity hash, so
/// two equal objects would be two dictionary keys). Returns cls.
//-----------------------------------------------------------------------

template<class C> C unhashable(C cls)
{
  cls.attr("__hash__") = nanobind::none();
  return cls;
}

//-----------------------------------------------------------------------
/// The result of a python override as the C++ return type T. If it
/// isn't one, a TypeError that names the override and what it returned
/// (nanobind's cast gives only "std::bad_cast").
//-----------------------------------------------------------------------

template<class T> T override_result(nanobind::handle R, const char* Name)
{
  try {
    return nanobind::cast<T>(R);
  } catch(const nanobind::cast_error&) {
    throw nanobind::type_error(
        (std::string("python override of ") + Name + " returned " +
         nanobind::type_name(R.type()).c_str() +
         ", which doesn't convert to the C++ return type")
            .c_str());
  }
}

template<> inline void override_result<void>(nanobind::handle, const char*)
{
}
}

//-----------------------------------------------------------------------
/// NB_OVERRIDE_NAME and NB_OVERRIDE_PURE_NAME for a virtual function with
/// any number of arguments, where an argument that is an object of a
/// bound class goes to python by reference (see
/// CXX_PYTHON_RULES_NB_OVERRIDE_REF for why), e.g.
/// ground_coordinate(int Image_index, const ImageCoordinate& Ic).
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_NB_OVERRIDE_REFS(name, func, ...)                     \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, false);     \
  if(nb_ticket.key.is_valid()) {                                               \
    return cxx_python_rules_nb::override_result<nb_ret_type>(                  \
        cxx_python_rules_nb::call_override(                                    \
            nb_trampoline.base().attr(nb_ticket.key), __VA_ARGS__),            \
        name);                                                                 \
  } else                                                                       \
    return NBBase::func(__VA_ARGS__)

#define CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS(name, func, ...)                \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, true);      \
  return cxx_python_rules_nb::override_result<nb_ret_type>(                    \
      cxx_python_rules_nb::call_override(                                      \
          nb_trampoline.base().attr(nb_ticket.key), __VA_ARGS__),              \
      name)

//-----------------------------------------------------------------------
/// The same, for a virtual function whose python override changes an
/// argument in place that isn't an object of a bound class, e.g.
/// state_vector_name(const StateVector&, blitz::Array<std::string, 1>&):
/// the argument goes to python converted, and comes back converted
/// (call_override_inout). Arguments of bound classes go by reference, as
/// with _REFS. Pure and non-pure forms.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_NB_OVERRIDE_INOUT(name, func, ...)                    \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, false);     \
  if(nb_ticket.key.is_valid()) {                                               \
    return cxx_python_rules_nb::override_result<nb_ret_type>(                  \
        cxx_python_rules_nb::call_override_inout(                              \
            nb_trampoline.base().attr(nb_ticket.key), __VA_ARGS__),            \
        name);                                                                 \
  } else                                                                       \
    return NBBase::func(__VA_ARGS__)

#define CXX_PYTHON_RULES_NB_OVERRIDE_PURE_INOUT(name, func, ...)               \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, true);      \
  return cxx_python_rules_nb::override_result<nb_ret_type>(                    \
      cxx_python_rules_nb::call_override_inout(                                \
          nb_trampoline.base().attr(nb_ticket.key), __VA_ARGS__),              \
      name)

//-----------------------------------------------------------------------
/// nanobind's NB_OVERRIDE_NAME and NB_OVERRIDE_PURE_NAME (trampoline.h),
/// the same except that a result of the wrong type is a TypeError naming
/// the override (override_result).
//-----------------------------------------------------------------------

#undef NB_OVERRIDE_NAME
#define NB_OVERRIDE_NAME(name, func, ...)                                      \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, false);     \
  if(nb_ticket.key.is_valid()) {                                               \
    return cxx_python_rules_nb::override_result<nb_ret_type>(                  \
        nb_trampoline.base().attr(nb_ticket.key)(__VA_ARGS__), name);          \
  } else                                                                       \
    return NBBase::func(__VA_ARGS__)

#undef NB_OVERRIDE_PURE_NAME
#define NB_OVERRIDE_PURE_NAME(name, func, ...)                                 \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, true);      \
  return cxx_python_rules_nb::override_result<nb_ret_type>(                    \
      nb_trampoline.base().attr(nb_ticket.key)(__VA_ARGS__), name)

//-----------------------------------------------------------------------
/// Boost serialization of the trampoline TRAMP for BASE (NAME is BASE
/// without the namespace). The class name in the archive is
/// "SwigDirector_" NAME and the base part is element NAME, as the SWIG
/// bindings wrote them, so their archives load. TRAMP needs a public default constructor. Use
/// at namespace scope in a .cc file.
//-----------------------------------------------------------------------

// (TRAMP and BASE are type names, so they can't be in parentheses.)
// NOLINTBEGIN(bugprone-macro-parentheses)
#define CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION(TRAMP, BASE, NAME)          \
  namespace boost {                                                            \
  namespace serialization {                                                    \
  template<class Archive>                                                      \
  void serialize(Archive& ar, TRAMP& D, const unsigned int)                    \
  {                                                                            \
    ar& boost::serialization::make_nvp(                                        \
        BOOST_PP_STRINGIZE(NAME), boost::serialization::base_object<BASE>(D)); \
  }                                                                            \
  template<class Archive>                                                      \
  void save_construct_data(Archive& ar, const TRAMP* d, const unsigned int)    \
  {                                                                            \
    std::string python_object =                                                \
        cxx_python_rules_nb::director_dumps(d->nb_trampoline.base());          \
    ar& BOOST_SERIALIZATION_NVP(python_object);                                \
  }                                                                            \
  template<class Archive>                                                      \
  void load_construct_data(Archive& ar, TRAMP* d, const unsigned int)          \
  {                                                                            \
    std::string python_object;                                                 \
    ar& BOOST_SERIALIZATION_NVP(python_object);                                \
    cxx_python_rules_nb::director_load(python_object, d,                       \
                                       [](TRAMP* p) { ::new(p) TRAMP(); });    \
  }                                                                            \
  }                                                                            \
  }                                                                            \
  BOOST_CLASS_EXPORT_KEY2(TRAMP, "SwigDirector_" BOOST_PP_STRINGIZE(NAME));    \
  BOOST_CLASS_EXPORT_IMPLEMENT(TRAMP);                                         \
  template void boost::serialization::serialize(                               \
      boost::archive::polymorphic_oarchive&, TRAMP&, const unsigned int);      \
  template void boost::serialization::serialize(                               \
      boost::archive::polymorphic_iarchive&, TRAMP&, const unsigned int);      \
  template void boost::serialization::save_construct_data(                     \
      boost::archive::polymorphic_oarchive&, const TRAMP*,                     \
      const unsigned int);                                                     \
  template void boost::serialization::load_construct_data(                     \
      boost::archive::polymorphic_iarchive&, TRAMP*, const unsigned int);
// NOLINTEND(bugprone-macro-parentheses)
