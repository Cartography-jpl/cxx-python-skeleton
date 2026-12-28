#pragma once
// The nanobind rules library: include this (first) in every binding file.
//
// Needs CXX_PYTHON_RULES_NAMESPACE (the namespace of GenericObject and of
// serialize_function.h), which the project's configuration header defines
// (reached through generic_object.h), and CXX_PYTHON_RULES_NB_PACKAGE (the
// python package the extension module is in, e.g. "geocal_cxx"), which
// nanobind.am passes on the command line.
#include "generic_object.h"
#include "value_type.h"
#include <nanobind/nanobind.h>
#include <array>
#include <type_traits>
#include <utility>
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
#include <ranges>
#include <set>
#include <string_view>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>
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
  // The python half must be of the rules version this module was compiled
  // with (cxx_python_rules_version.h): a downstream module builds with its
  // own complete copy of the rules library, and its headers and its
  // _nanobind_support.py must be of one version.
  nb::object v = nb::getattr(support(), "RULES_VERSION", nb::none());
  if(v.is_none() || !nb::isinstance<nb::int_>(v) ||
     nb::cast<long>(v) != CXX_PYTHON_RULES_VERSION) {
    std::string have =
        v.is_none() ? std::string("(none)") : nb::cast<std::string>(nb::str(v));
    std::string msg = "This module was compiled with cxx_python_rules version ";
    msg += BOOST_PP_STRINGIZE(CXX_PYTHON_RULES_VERSION);
    msg +=
        ", but " CXX_PYTHON_RULES_NB_PACKAGE "._nanobind_support is version ";
    msg += have;
    msg += ": build the module and its python package with the rules library "
           "of one version.";
    throw nb::import_error(msg.c_str());
  }
  // The type registry of this process, if a module made one, must be of
  // this module's version (checked in every module), then found or made.
  CXX_PYTHON_RULES_NAMESPACE::nbreg::check_registry_version();
  CXX_PYTHON_RULES_NAMESPACE::nbreg::registry();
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
/// typo or a renamed member). The set is one for the whole process (with
/// gcc the static is a unique symbol): a second module's missing names,
/// a downstream's or another project's, appear in it too.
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
  // documented as Ns::Observer::notify_update. Only the class part: an
  // operator's name (operator<, operator<=) keeps its '<'.
  const auto op = Name.rfind("::operator");
  const std::string_view cls_part =
      op == std::string_view::npos ? Name : Name.substr(0, op);
  std::string s;
  int depth = 0;
  for(char c : cls_part) {
    if(c == '<')
      ++depth;
    else if(c == '>')
      --depth;
    else if(depth == 0)
      s += c;
  }
  if(op != std::string_view::npos)
    s.append(Name.substr(op));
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
/// Finish the module: call last in NB_MODULE.
///  * __all__, the module's public names (not starting with "_"), so a
///    package can export them by name ("__all__ += _bindings.__all__",
///    which mypy follows; the stub lists them).
///  * nanobind's report of objects still alive at exit (about 40 lines
///    when a python object held by a C++ one is alive at exit, e.g. a
///    python camera in a connection at module level) is off unless
///    Leak_warnings is true; the environment variable
///    CXX_PYTHON_RULES_LEAK_WARNINGS set to 1 or 0 overrides it. A project
///    passes true for its debug builds. The switch is process wide
///    (nanobind's internals are shared with every nanobind module of the
///    same ABI, unless NB_DOMAIN is set): importing a release module
///    silences another package's report, and the last finish_module wins.
//-----------------------------------------------------------------------

void finish_module(nb::module_& m, bool Leak_warnings);

//-----------------------------------------------------------------------
/// Exception translation:
///  * a python exception raised in an override (nb::python_error) comes
///    back unchanged (nanobind does this), unless it is an instance of a
///    class registered with exception_class: then the override macros
///    throw the C++ class to the C++ caller, and it comes back to python
///    as that class (see exception_class);
///  * TypeErrorT (a library exception type, so the C++ library doesn't
///    depend on python) -> TypeError;
///  * nb::cast_error (e.g. a python override returned the wrong type) ->
///    TypeError;
///  * any other std::exception -> RuntimeError with what(). (nanobind's
///    default maps some std exceptions to ValueError/IndexError; we keep
///    RuntimeError.)
///  * ExceptionT (the library's exception base) -> the python class of
///    the most derived class registered with exception_class (else
///    RuntimeError), with attributes cpp_exception (a copy of the C++
///    exception as ExceptionT, bound to python, e.g.
///    cpp_exception.stacktrace()) and cpp_source (where it was thrown).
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

//-----------------------------------------------------------------------
/// A python exception class for the C++ exception class T, named Name in
/// module m, with the python bases given (a tuple of exception classes:
/// RuntimeError for the library's base, the base's python class for a
/// derived one, or several, e.g. {base, PyExc_IndexError}). Register a
/// base before the classes derived from it. Returns the class.
///
/// register_exceptions' translator raises the python class of the most
/// derived registered class a thrown ExceptionT is (a dynamic_cast), with
/// its cpp_exception and cpp_source attributes, and Attributes(e, value)
/// for any of the class's own. In the other direction, a python override
/// that raises one of these classes (or a python subclass of it) is
/// thrown to its C++ caller as a T made by Raise(message, exception) (the
/// python exception, so Raise can read attributes Attributes set, e.g. a
/// status; by default T(message), if T has that constructor; with a null
/// Raise, the python exception goes through unchanged), so C++ code that
/// catches T sees it.
/// The python traceback is lost there; the message is kept.
///
/// The list is in the capsule the modules of a project share (Shared in
/// type_registry.h), so a downstream module's classes are found by the
/// main module's translator.
//-----------------------------------------------------------------------

template<class T> constexpr auto default_raise()
{
  if constexpr(std::is_constructible_v<T, std::string>)
    return +[](const std::string& W, nb::handle) { throw T(W); };
  else
    return static_cast<void (*)(const std::string&, nb::handle)>(nullptr);
}

template<class T>
nb::handle exception_class(nb::module_& m, const char* Name, const char* Doc,
                           std::initializer_list<nb::handle> Bases,
                           void (*Raise)(const std::string&,
                                         nb::handle) = default_raise<T>(),
                           void (*Attributes)(const std::exception&,
                                              nb::handle) = nullptr)
{
  nb::list b;
  for(nb::handle h : Bases)
    b.append(h);
  std::string full = nb::cast<std::string>(m.attr("__name__")) + "." + Name;
  PyObject* t = PyErr_NewExceptionWithDoc(
      full.c_str(), (Doc && *Doc) ? Doc : nullptr, nb::tuple(b).ptr(), nullptr);
  if(!t)
    throw nb::python_error();
  m.attr(Name) = nb::handle(t);
  CXX_PYTHON_RULES_NAMESPACE::nbreg::exception_classes().push_back(
      {[](const std::exception& E) {
         return dynamic_cast<const T*>(&E) != nullptr;
       },
       t, Raise, Attributes});
  return t;
}

//-----------------------------------------------------------------------
/// A python exception raised in an override (e) that is an instance of
/// a registered exception class with a Raise function: throw the C++
/// exception (see exception_class). Otherwise returns, and the caller
/// rethrows e.
//-----------------------------------------------------------------------

inline void python_error_to_cpp(nb::python_error& e)
{
  // Newest first: the list has a base before its derived classes.
  for(const auto& c : std::views::reverse(
          CXX_PYTHON_RULES_NAMESPACE::nbreg::exception_classes()))
    if(e.matches(c.type)) {
      if(!c.raise)
        return;
      std::string msg = nb::cast<std::string>(nb::str(e.value()));
      c.raise(msg, e.value());
    }
}

//-----------------------------------------------------------------------
/// Call the python override F with Args, as python_error_to_cpp says.
//-----------------------------------------------------------------------

template<class... A>
nanobind::object call_python(nanobind::handle F, A&&... Args)
{
  try {
    return F(std::forward<A>(Args)...);
  } catch(nb::python_error& e) {
    python_error_to_cpp(e);
    throw;
  }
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
      // The python class of the most derived registered class e is (the
      // list has bases first), else RuntimeError.
      const CXX_PYTHON_RULES_NAMESPACE::nbreg::ExceptionClass* cls = nullptr;
      try {
        auto& l = CXX_PYTHON_RULES_NAMESPACE::nbreg::exception_classes();
        for(auto i = l.rbegin(); i != l.rend() && !cls; ++i)
          if(i->is(e))
            cls = &*i;
      } catch(...) { // NOLINT(bugprone-empty-catch)
        // Deliberate: without the list, a RuntimeError.
      }
      set_error(cls ? cls->type : PyExc_RuntimeError, e.what());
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
        if(cls && cls->attributes)
          cls->attributes(e, v);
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
  if(nb::inst_check(self) && !nb::inst_ready(self))
    throw nb::type_error(
        "This object can't be saved: its C++ part was never made. Does the "
        "__init__ of its python class call super().__init__()?");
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
/// from there (for objects with relative file names). Inside a write
/// with an archive write directory (e.g. a .json file holding pickles)
/// no directory is recorded: names are saved relative to the write
/// directory, and the reader sets the base directory to the file's.
//-----------------------------------------------------------------------

template<class C> void pickle_serialization_dir(C& cls)
{
  cls.def("__reduce__", [](nb::handle self) {
    nb::object dir =
        CXX_PYTHON_RULES_NAMESPACE::archive_write_directory().empty()
            ? nb::object(nb::module_::import_("os").attr("getcwd")())
            : nb::object(nb::str(""));
    return nb::make_tuple(support().attr("_new_from_serialization_dir"),
                          nb::make_tuple(dir, serialize_self(self)));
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
  using T = C::Type;
  using V = T::value_type;
  cls.def_static("pickle_format_version", []() { return 1; });
  // Build the vector from the pickled list (support's _new_vector). A
  // vector of shared_ptr can hold null pointers, pickled as None, which
  // the bound append refuses (geocal review R19: such a vector pickled
  // and couldn't be loaded).
  cls.def_static("_from_list", [](const nb::list& L) {
    T res;
    for(nb::handle h : L) {
      if constexpr(requires(V p) { p.reset(); }) {
        if(h.is_none()) {
          res.push_back(V());
          continue;
        }
      }
      res.push_back(nb::cast<V>(h));
    }
    return res;
  });
  cls.def("__reduce__", [](nb::handle self) {
    return nb::make_tuple(support().attr("_new_vector"),
                          nb::make_tuple(self.type(), 1, nb::list(self)));
  });
}

//-----------------------------------------------------------------------
/// print_to_string as __str__.
//-----------------------------------------------------------------------

inline constexpr const char* print_to_string_doc =
    "Print to a string, the text str() gives (C++ operator<<).";

//-----------------------------------------------------------------------
/// The __repr__ printable gives a class: "<Name: text>", where text is
/// what str() gives (trailing white space removed, so a multi-line print
/// keeps its lines) and Name the python class's name, or "<text>" when
/// the text already starts with "Name:" (a class whose print gives
/// "Point: (1, 2)" has the repr "<Point: (1, 2)>", not "<Point: Point: (1,
/// 2)>"). It doesn't round trip (pickle does); the angle
/// brackets say so, as python's own repr of such objects. If str()
/// raises, python's default repr ("<Name object at 0x...>").
//-----------------------------------------------------------------------

nb::object printable_repr(nb::handle Self);

// Just the __repr__, for a class with its own __str__.
template<class C> void printable_repr_def(C& cls)
{
  cls.def("__repr__", &printable_repr, nb::sig("def __repr__(self, /) -> str"));
}

template<class C> void printable(C& cls)
{
  using T = C::Type;
  cls.def(
      "print_to_string", [](const T& s) { return s.print_to_string(); },
      print_to_string_doc);
  cls.def("__str__", [](const T& s) { return s.print_to_string(); });
  cls.def("__repr__", &printable_repr, nb::sig("def __repr__(self, /) -> str"));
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
  cls.def(
      "print_to_string", [](const T& s) { return s.Base::print_to_string(); },
      print_to_string_doc);
  cls.def("__str__", [](const T& s) { return s.Base::print_to_string(); });
  cls.def("__repr__", &printable_repr, nb::sig("def __repr__(self, /) -> str"));
}

//-----------------------------------------------------------------------
/// Director serialization: a python subclass
/// of a C++ class, inside a boost archive. The C++ part is written as
/// the C++ base class, plus "python_object", a pickle of the python
/// class and __dict__ (in the form the SWIG bindings wrote, so archives
/// written by them still load), or of what the class's own __getstate__
/// returns (then its __setstate__ restores it; the archive says which
/// form it holds). Reading it makes the python object first, and the C++
/// object in place (the python object owns it); director_hook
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
/// aborts. This passes the argument as override_arg does: a value class
/// (value_class_v: ImageCoordinate, Time, ...) given as a const
/// reference or by value as a copy, which python may keep; any other
/// bound class (and a value class given as a non-const reference) as the
/// object itself (rv_policy::reference, the existing python object if it
/// has one), which python must not keep after the call returns unless
/// the object is owned elsewhere.
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_NB_OVERRIDE_REF(name, func, arg)                      \
  using nb_ret_type = decltype(NBBase::func(arg));                             \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, false);     \
  if(nb_ticket.key.is_valid()) {                                               \
    return cxx_python_rules_nb::override_result<nb_ret_type>(                  \
        cxx_python_rules_nb::call_python(                                      \
            nb_trampoline.base().attr(nb_ticket.key),                          \
            cxx_python_rules_nb::override_arg(arg)),                           \
        name);                                                                 \
  } else                                                                       \
    return NBBase::func(arg)

namespace cxx_python_rules_nb {
//-----------------------------------------------------------------------
/// A value class (value_type.h): a copyable, not abstract class that is
/// a GenericObject or marked is_value_type, and not marked
/// is_not_value_type. Python gets a copy of one whenever it crosses from
/// C++ by reference, made by its copy rule (value_copy): a const
/// reference returned by a property getter (def_prop_ro, def_prop_rw,
/// def_rw), which nanobind would give as a view of the member
/// (rv_policy::reference_internal), a reference returned by a method, an
/// argument given to a python override (override_arg).
///
/// A view of a const member is wrong for python: nanobind objects are
/// never const, so an in place operator on the value (f *= 2) wrote into
/// the C++ object past its setter, and a value read before a set changed
/// with it (t0 = orb.epoch; orb.epoch = t0 + 10 left t0 the new epoch;
/// geocal Phase 10 finding 112). Methods (def) already copy a returned
/// reference (rv_policy::automatic); this makes properties do the same.
/// A non-const reference (T&) is still a view, for a getter meant to be
/// written through. A getter that must give a view of a const member
/// anyway can use rv_policy::reference with nb::keep_alive<0, 1>().
/// (Arrays: a const reference to a blitz::Array is a read only view, see
/// blitz_array.h.)
///
/// A class with its own copy rule (value_copy specialized: a deep copy of
/// a Blitz member) has it applied to a result returned by value too.
//-----------------------------------------------------------------------

template<class T>
inline constexpr bool value_class_v =
    CXX_PYTHON_RULES_NAMESPACE::is_value_type_v<T>;

// The name before value types (rules library version 2).
template<class T> inline constexpr bool copy_const_ref_v = value_class_v<T>;

template<class T>
inline constexpr bool has_value_copy_rule_v =
    CXX_PYTHON_RULES_NAMESPACE::has_value_copy_rule<T>;

//-----------------------------------------------------------------------
/// Set the python error from the C++ exception being handled (call in a
/// catch block): the message kept, as a TypeError for a failed cast,
/// else a RuntimeError. For a caster, whose from_cpp can't throw.
//-----------------------------------------------------------------------

inline void set_error_from_current_exception() noexcept
{
  try {
    throw;
  } catch(nb::python_error& e) {
    e.restore();
  } catch(const std::bad_cast& e) {
    PyErr_SetString(PyExc_TypeError, e.what());
  } catch(const std::exception& e) {
    PyErr_SetString(PyExc_RuntimeError, e.what());
  } catch(...) {
    PyErr_SetString(PyExc_RuntimeError, "unknown C++ exception");
  }
}

//-----------------------------------------------------------------------
/// A copy of G as its dynamic type, made by that type's copy rule (the
/// type registry's copy function), as the most derived python class. On
/// failure sets the python error and returns a null handle: a TypeError
/// if the registry can't copy it (not bound, not copyable, a python
/// subclass), naming its type and Static_type, the type it was given as.
//-----------------------------------------------------------------------

nb::handle copy_as_dynamic_type(const GenericObject& G,
                                const std::type_info& Static_type,
                                nb::detail::cleanup_list* Cleanup) noexcept;
}

NAMESPACE_BEGIN(NB_NAMESPACE)
NAMESPACE_BEGIN(detail)
template<class T>
struct type_caster<T,
                   std::enable_if_t<cxx_python_rules_nb::value_class_v<T>, int>>
  : type_caster_base<T> {
  template<typename T_>
  NB_INLINE static handle from_cpp(T_&& value, rv_policy policy,
                                   cleanup_list* cleanup) noexcept
  {
    using V = std::remove_reference_t<T_>;
    if constexpr(std::is_lvalue_reference_v<T_> && std::is_const_v<V>) {
      if(policy == rv_policy::reference_internal)
        policy = rv_policy::copy;
    }
    if constexpr(cxx_python_rules_nb::has_value_copy_rule_v<T> &&
                 !std::is_pointer_v<V>) {
      // A by value result (moved) or a copy: the copy rule makes it.
      constexpr bool by_value = !std::is_lvalue_reference_v<T_>;
      if(by_value || policy == rv_policy::copy ||
         policy == rv_policy::automatic ||
         policy == rv_policy::automatic_reference) {
        try {
          if constexpr(std::is_polymorphic_v<T> && !std::is_final_v<T> &&
                       std::is_base_of_v<
                           CXX_PYTHON_RULES_NAMESPACE::GenericObject, T>) {
            // A derived object: the rule of its dynamic type, through
            // the type registry (register_type's copy uses value_copy),
            // as the most derived python class.
            if(typeid(value) != typeid(T))
              return cxx_python_rules_nb::copy_as_dynamic_type(
                  static_cast<const CXX_PYTHON_RULES_NAMESPACE::GenericObject&>(
                      value),
                  typeid(T), cleanup);
          }
          return type_caster_base<T>::from_cpp(
              CXX_PYTHON_RULES_NAMESPACE::value_type_copy<T>(value),
              rv_policy::move, cleanup);
        } catch(...) {
          // nanobind would report "Unable to convert function return
          // value": keep the copy rule's own message instead.
          cxx_python_rules_nb::set_error_from_current_exception();
          return handle();
        }
      }
    }
    return type_caster_base<T>::from_cpp(std::forward<T_>(value), policy,
                                         cleanup);
  }
};
NAMESPACE_END(detail)
NAMESPACE_END(NB_NAMESPACE)

namespace cxx_python_rules_nb {
//-----------------------------------------------------------------------
/// Register a bound value type T that isn't a GenericObject (marked
/// is_value_type; call after nb::class_<T>, where a GenericObject class
/// calls register_type). Then:
///  * functions taking a GenericObject (serialize_write, a shelve, a
///    GenericObjectMap, pickle_serialization) take a T, as a copy in its
///    ValueStandIn (value_type.h), which writes the archive a T wrote
///    when it was a GenericObject;
///  * a stand-in read from an archive (an old pickle of a bare T, a
///    GenericObjectMap entry) comes to python as the T;
///  * the python class has _cxx_value_type (the stub marks the class,
///    and lists GenericObject as its base, since those functions take
///    it; check_value_types.py finds it marked).
/// T's stand-in must be exported (CXX_PYTHON_RULES_VALUE_STAND_IN_KEY and
/// _IMPLEMENT). Pickle T with pickle_serialization, as before: old and
/// new pickles are the same bytes.
//-----------------------------------------------------------------------

template<class T> void register_value_type()
{
  static_assert(!std::is_base_of_v<GenericObject, T>,
                "A GenericObject class: use register_type");
  static_assert(CXX_PYTHON_RULES_NAMESPACE::is_value_type<T>::value,
                "Mark the class a value type (is_value_type, value_type.h)");
  static_assert(value_class_v<T>,
                "A value type must be copyable, not abstract, and not "
                "marked is_not_value_type");
  static_assert(!CXX_PYTHON_RULES_NAMESPACE::is_not_value_type<T>::value,
                "Marked both a value type and not a value type");
  using S = CXX_PYTHON_RULES_NAMESPACE::ValueStandIn<T>;
  namespace nbreg = CXX_PYTHON_RULES_NAMESPACE::nbreg;
  // Python T -> a stand-in, for a parameter typed GenericObject. A python
  // object of T is never a GenericObject in C++, so from_generic finds
  // nothing.
  nbreg::registry()[typeid(T).name()] =
      nbreg::Entry{&typeid(T), [](GenericObject*) -> void* { return nullptr; },
                   [](nb::handle h) -> std::shared_ptr<GenericObject> {
                     return std::make_shared<S>(
                         CXX_PYTHON_RULES_NAMESPACE::value_type_copy<T>(
                             nb::cast<const T&>(h)));
                   },
                   nullptr};
  // A stand-in -> python T: gc_shared_ptr.h's from_cpp gives python the
  // value inside the stand-in (the address from_generic returns, as the
  // bound type T), and keeps the stand-in alive with it.
  nbreg::registry()[typeid(S).name()] = nbreg::Entry{
      &typeid(T),
      [](GenericObject* g) -> void* {
        auto* s = dynamic_cast<S*>(g);
        return s ? static_cast<void*>(&s->value()) : nullptr;
      },
      [](nb::handle) -> std::shared_ptr<GenericObject> { return nullptr; },
      nullptr};
  nb::handle t = nb::type<T>();
  if(t.is_valid()) {
    nb::setattr(t, "_cxx_value_type", nb::bool_(true));
    nb::setattr(t, "_cxx_generic_object", nb::bool_(true));
    CXX_PYTHON_RULES_NAMESPACE::nbreg::mark_copy_rule<T>(t);
    CXX_PYTHON_RULES_NAMESPACE::nbreg::add_subclass_check(t);
  }
}

//-----------------------------------------------------------------------
/// Record that the bound class T is copyable but deliberately not a value
/// (it goes to python as the object itself), for check_value_types.py:
/// sets _cxx_not_value_type on the python class. A copyable GenericObject
/// class must also be marked is_not_value_type (value_type.h); call
/// register_type for it as well.
//-----------------------------------------------------------------------

template<class T> void register_not_value_type()
{
  static_assert(!value_class_v<T>,
                "T is a value class: mark it is_not_value_type (value_type.h)");
  nb::handle t = nb::type<T>();
  if(t.is_valid())
    nb::setattr(t, "_cxx_not_value_type", nb::bool_(true));
}
}

namespace cxx_python_rules_nb {
//-----------------------------------------------------------------------
/// A hierarchy of value classes with an abstract base (geocal's
/// GroundCoordinate, CartesianFixed, CartesianInertial): an argument of the
/// base type goes to a python override as a copy of its dynamic type (an
/// Ecr, a Geodetic), as a value class does (see override_arg), not as a
/// reference to an object the C++ caller may change or free after the call
/// (geocal code quality review CR7: image_coordinate_jac_cf_fd moves one
/// point between calls). nanobind's rv_policy::copy can't do this (it
/// aborts when the dynamic type isn't copyable); the type registry has a
/// copy function for each bound copyable class. Not automatic: a project
/// marks such a base, in a header every binding file includes, with
///
///   CXX_PYTHON_RULES_VALUE_HIERARCHY(Ns::GroundCoordinate)
///
/// at namespace scope. A Dem or Camera given to an override stays the
/// object itself (identity, cost). An object whose dynamic type has no
/// copy function (not bound, not copyable, or a python subclass) goes by
/// reference.
//-----------------------------------------------------------------------

template<class T> inline constexpr bool value_hierarchy = false;

#define CXX_PYTHON_RULES_VALUE_HIERARCHY(T)                                    \
  template<>                                                                   \
  inline constexpr bool cxx_python_rules_nb::value_hierarchy<T> = true;

//-----------------------------------------------------------------------
/// An argument passed to a python override:
///
/// - a value class (value_class_v: a copyable, not abstract class
///   derived from GenericObject or marked a value type, e.g.
///   ImageCoordinate, Time) given as a const reference or by value, as a
///   copy made by its copy rule. The C++ caller often passes
///   a temporary (a computed Time, a shifted ImageCoordinate), so a
///   reference that python kept (in a list, as a dict key) read freed
///   memory later: wrong numbers, then a crash (geocal code quality
///   review NB2). The copy is small.
/// - a value class given as a non-const reference (an argument the
///   override fills in place) by reference, so python's changes reach
///   the caller. A trampoline whose parameter is by value should declare
///   it const (const Time T: the same signature), so it is copied: a
///   non-const local looks the same as such a reference here.
/// - an object of a value hierarchy (value_hierarchy, e.g. a
///   GroundCoordinate) given as a const reference or by value, as a copy
///   of its dynamic type, if the registry can copy it.
/// - any other object of a bound class (an Observer, a Dem, an ArrayAd,
///   an abstract or non-copyable class) by reference: the object itself,
///   not a copy, since its identity matters (see
///   CXX_PYTHON_RULES_NB_OVERRIDE_REF).
///
/// Python must not keep an argument passed by reference after the call
/// unless the object is owned elsewhere. Anything else (numbers,
/// strings, arrays, shared_ptrs) is converted as usual, as a const
/// reference.
//-----------------------------------------------------------------------

template<class T> nanobind::object override_arg(T&& X)
{
  using U = std::remove_cvref_t<T>;
  constexpr bool in_place = std::is_lvalue_reference_v<T> &&
                            !std::is_const_v<std::remove_reference_t<T>>;
  if constexpr(value_class_v<U> && !in_place)
    return nanobind::cast(std::as_const(X), nanobind::rv_policy::copy);
  else if constexpr(value_hierarchy<U> && !in_place) {
    // A copy, as its dynamic type, if the registry can make one (see
    // value_hierarchy); else by reference, as below.
    const auto* e = CXX_PYTHON_RULES_NAMESPACE::nbreg::find(typeid(X));
    if(e && e->copy)
      return nanobind::cast(
          e->copy(static_cast<const GenericObject&>(std::as_const(X))));
    return nanobind::cast(const_cast<U*>(&X), nanobind::rv_policy::reference);
  } else if constexpr(nanobind::detail::is_base_caster_v<
                          nanobind::detail::make_caster<U>>)
    return nanobind::cast(const_cast<U*>(&X), nanobind::rv_policy::reference);
  else
    return nanobind::cast(std::as_const(X));
}

template<class... A>
nanobind::object call_override(nanobind::handle F, A&&... Args)
{
  return call_python(F, override_arg(std::forward<A>(Args))...);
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
  nanobind::object r =
      std::apply([&](auto&... x) { return call_python(F, x.obj...); }, a);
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
/// python == and != from the C++ operator== (an object of another type is
/// unequal, not an error), and no hash (__hash__ = None, see unhashable:
/// for a class whose objects can change). A class with a value hash
/// defines __hash__ after this call. Independent of GenericObject and
/// Printable: it needs only C::Type and operator==. Returns nothing; for
/// iteration over the components see unpackable.
//-----------------------------------------------------------------------

template<class C> void value_equality(C& cls)
{
  using T = C::Type;
  cls.def(
      "__eq__", [](const T& A, const T& B) { return A == B; },
      nb::is_operator(), nb::sig("def __eq__(self, other: object, /) -> bool"));
  cls.def(
      "__ne__", [](const T& A, const T& B) { return !(A == B); },
      nb::is_operator(), nb::sig("def __ne__(self, other: object, /) -> bool"));
  unhashable(cls);
}

//-----------------------------------------------------------------------
/// A small class of two or three numbers (an image coordinate, a ground
/// coordinate, a look vector) that unpacks: __len__ and __iter__ over its
/// components (line, sample = ic; x, y, z = ecr), and a one line __repr__
/// from them, "<Name: (1.0, 2.0)>" (Name is the python class's name;
/// str() is unchanged). As_tuple gives the components (a nb::tuple of
/// floats). No __getitem__ on purpose: numpy would then take a list of
/// them as a sequence of sequences, where it now makes an array of
/// objects, and a later __getitem__ would let a coordinate pass where an
/// array is expected.
///
/// Call this after printable on the same class: unpackable assigns
/// __repr__, and a later printable would def its own __repr__ over it
/// (nanobind replaces a function of another scope), with no error.
///
/// The optional Extra gives text for a part of the object that == compares
/// but the components don't show (T -> std::string), added after the
/// components: "<Planet: (1.0, 2.0, 3.0), naif_code=499>" (a class that
/// compares a code besides its three numbers).
//-----------------------------------------------------------------------

template<class C, class F, class G> void unpackable(C& cls, F As_tuple, G Extra)
{
  using T = C::Type;
  cls.def("__len__",
          [As_tuple](const T& V) { return nb::len(nb::tuple(As_tuple(V))); });
  cls.def(
      "__iter__", [As_tuple](const T& V) { return nb::iter(As_tuple(V)); },
      nb::sig("def __iter__(self, /) -> typing.Iterator[float]"));
  // Assigned, not def: a def would chain behind the __repr__ that
  // printable gave the class (nanobind tries the first definition first).
  cls.attr("__repr__") = nb::cpp_function(
      [As_tuple, Extra](nb::handle Self) {
        std::string name = nb::cast<std::string>(Self.type().attr("__name__"));
        const T& v = nb::cast<const T&>(Self);
        return nb::str(
            ("<" + name + ": " +
             nb::cast<std::string>(nb::repr(nb::tuple(As_tuple(v)))) +
             std::string(Extra(v)) + ">")
                .c_str());
      },
      nb::is_method(), nb::sig("def __repr__(self, /) -> str"));
}

template<class C, class F> void unpackable(C& cls, F As_tuple)
{
  using T = C::Type;
  unpackable(cls, As_tuple, [](const T&) { return std::string(); });
}

//-----------------------------------------------------------------------
/// Bind a plain C++ struct of results (public members, no base class,
/// not serialized: e.g. a function's several return values, with names)
/// as a python class with read only fields that also behaves as the
/// tuple of its fields, in field order: it unpacks (a, b = f()), has
/// __len__, __getitem__ (an index or a slice) and __iter__, a __repr__
/// naming the fields, a _fields class attribute (like a namedtuple), and
/// it pickles (by value, through __init__). It is made from the fields
/// (T(a, b), keywords are the field names) or from a tuple of them
/// (T((a, b))), and a tuple of the right length converts to it
/// implicitly, so a python override that returns a tuple instead
/// converts with override_result. The struct needs aggregate
/// initialization in field order (T{a, b}). Use:
///
///   nb::class_<MatchResult> c(m, "MatchResult", doc(), nb::dynamic_attr(),
///                             nb::is_weak_referenceable());
///   cxx_python_rules_nb::tuple_struct(
///       c, {"location", "line_sigma", "sample_sigma", "success",
///           "diagnostic"},
///       &MatchResult::location, &MatchResult::line_sigma,
///       &MatchResult::sample_sigma, &MatchResult::success,
///       &MatchResult::diagnostic);
///
/// The stub gets the fields' real types; indexing and iteration are
/// typing.Any (mypy then accepts any use of an unpacked value).
//-----------------------------------------------------------------------

namespace tuple_struct_detail {
template<class T, class... F, std::size_t... I>
void bind(nb::class_<T>& cls,
          const std::array<const char*, sizeof...(F)>& Names,
          std::tuple<F T::*...> Mem, std::index_sequence<I...>)
{
  constexpr std::size_t n = sizeof...(F);
  cls.def(
      "__init__", [](T* self, const F&... v) { new(self) T{v...}; },
      nb::arg(Names[I])...);
  cls.def(
      "__init__",
      [](T* self, const nb::tuple& t) {
        if(nb::len(t) != n)
          throw nb::type_error(("expected a tuple of " + std::to_string(n) +
                                " values, got " + std::to_string(nb::len(t)))
                                   .c_str());
        new(self) T{nb::cast<F>(nb::object(t[I]))...};
      },
      nb::arg("values"));
  nb::implicitly_convertible<nb::tuple, T>();
  (cls.def_ro(Names[I], std::get<I>(Mem)), ...);
  // Copies of the fields: a reference would make python views of the
  // struct's members.
  auto as_tuple = [Mem](nb::handle self) {
    const T& t = nb::cast<const T&>(self);
    return nb::make_tuple(F(t.*std::get<I>(Mem))...);
  };
  cls.attr("_fields") = nb::make_tuple(Names[I]...);
  cls.def("__len__", [](nb::handle) { return n; });
  cls.def(
      "__getitem__",
      [as_tuple](nb::handle self, nb::handle index) {
        return as_tuple(self).attr("__getitem__")(index);
      },
      nb::sig("def __getitem__(self, index: typing.SupportsIndex | slice, /) "
              "-> typing.Any"));
  cls.def(
      "__iter__",
      [as_tuple](nb::handle self) { return nb::iter(as_tuple(self)); },
      nb::sig("def __iter__(self, /) -> typing.Iterator[typing.Any]"));
  cls.def("__repr__", [as_tuple, Names](nb::handle self) {
    nb::tuple t = as_tuple(self);
    std::string res = nb::cast<std::string>(self.type().attr("__name__"));
    res += "(";
    for(std::size_t i = 0; i < n; ++i) {
      if(i > 0)
        res += ", ";
      res += Names[i];
      res += "=";
      res += nb::repr(nb::object(t[i])).c_str();
    }
    return res + ")";
  });
  cls.def("__reduce__", [as_tuple](nb::handle self) {
    return nb::make_tuple(self.type(), as_tuple(self));
  });
}
}

template<class T, class... F>
void tuple_struct(nb::class_<T>& cls,
                  const std::array<const char*, sizeof...(F)>& Names,
                  F T::*... Member)
{
  tuple_struct_detail::bind(cls, Names, std::make_tuple(Member...),
                            std::index_sequence_for<F...>{});
}

//-----------------------------------------------------------------------
/// The result of a python override as the C++ return type T. If it
/// isn't one, a TypeError that names the override and what it returned
/// (nanobind's cast gives only "std::bad_cast").
//-----------------------------------------------------------------------

template<class T> inline constexpr bool is_shared_ptr = false;
template<class T>
inline constexpr bool is_shared_ptr<std::shared_ptr<T>> = true;

template<class T> T override_result(nanobind::handle R, const char* Name)
{
  // A python override may return None for a shared_ptr result: a null
  // pointer (nb::cast refuses None, see gc_shared_ptr.h).
  if constexpr(is_shared_ptr<T>)
    if(R.is_none())
      return T();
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
        cxx_python_rules_nb::call_python(nb_trampoline.base().attr(            \
            nb_ticket.key) __VA_OPT__(, ) __VA_ARGS__),                        \
        name);                                                                 \
  } else                                                                       \
    return NBBase::func(__VA_ARGS__)

#undef NB_OVERRIDE_PURE_NAME
#define NB_OVERRIDE_PURE_NAME(name, func, ...)                                 \
  using nb_ret_type = decltype(NBBase::func(__VA_ARGS__));                     \
  constexpr uint64_t nb_hash = nanobind::detail::str_hash(name);               \
  nanobind::detail::ticket nb_ticket(nb_trampoline, name, nb_hash, true);      \
  return cxx_python_rules_nb::override_result<nb_ret_type>(                    \
      cxx_python_rules_nb::call_python(nb_trampoline.base().attr(              \
          nb_ticket.key) __VA_OPT__(, ) __VA_ARGS__),                          \
      name)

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
