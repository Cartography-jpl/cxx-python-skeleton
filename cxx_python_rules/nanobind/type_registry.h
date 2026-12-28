#pragma once
// Registry of the classes bound with nanobind, keyed by the C++ type.
//
// nanobind gives each class one bound base, and a virtual base can't be a
// nanobind base at all (it crashes). So for
// the GenericObject hierarchy, which has secondary and virtual bases
// everywhere, nanobind alone can't:
//  * return a shared_ptr<Base> as the most derived python type when the
//    most derived class reaches Base through a secondary or virtual base,
//  * accept a derived object for a parameter typed as such a base (or as
//    GenericObject).
// This registry does both: for each bound class B it has a function from
// GenericObject* to B* (a dynamic_cast, which handles virtual bases), and
// a function from a python object of type B to shared_ptr<GenericObject>.
// The shared_ptr caster (gc_shared_ptr.h) uses it. It replaces
// SwigTypeMapperBase of the SWIG bindings.
//
// The registry lives in a capsule in the builtins module, so every
// extension module of the project that uses these types (e.g. a
// downstream module) shares it. The key has the project's namespace in
// it: each project (geocal, framework) has its own registry, of its own
// Map type, even when they are loaded into one python process. The
// capsule's name has the layout of Entry and Map and the rules library's
// version (cxx_python_rules_version.h): a module whose name differs fails
// to import, naming both, instead of using a registry of another layout
// or making a second one. Bump registry_layout if Entry or Map changes
// (and CXX_PYTHON_RULES_VERSION with it).
#include <nanobind/nanobind.h>
#include "cxx_python_rules_version.h"
#include "generic_object.h"
#include "value_type.h"
#include <boost/preprocessor/stringize.hpp>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <vector>

namespace CXX_PYTHON_RULES_NAMESPACE {
namespace nbreg {
namespace nb = nanobind;

struct Entry {
  // The bound type (for a trampoline alias, the class it overrides).
  const std::type_info* bound;
  // GenericObject* -> pointer to the bound type B (as void*), or null.
  void* (*from_generic)(GenericObject*);
  // python object of type B (or a python subclass) -> shared_ptr.
  std::shared_ptr<GenericObject> (*to_generic)(nb::handle);
  // A copy of an object whose dynamic type is B, made by B's copy rule
  // (value_type_copy, value_type.h), or null if B can't be copied
  // (abstract, no copy constructor), is marked not a value
  // (is_not_value_type), or is a trampoline alias (a copy as B would lose
  // the python part). Used by override_arg for a value hierarchy
  // (CXX_PYTHON_RULES_VALUE_HIERARCHY), and by the value class caster for
  // a derived object given as a base with a copy rule.
  std::shared_ptr<GenericObject> (*copy)(const GenericObject&);
};

// Hash for heterogeneous lookup: find() looks up the type name as a
// std::string_view, without making a std::string.
struct NameHash {
  using is_transparent = void;
  std::size_t operator()(std::string_view S) const noexcept
  {
    return std::hash<std::string_view>{}(S);
  }
};

// Keyed by type name, not type_info address: the same type_info can be
// duplicated across shared libraries.
using Map = std::unordered_map<std::string, Entry, NameHash, std::equal_to<>>;

// A python exception class for a C++ exception class T
// (cxx_python_rules_nb::exception_class).
struct ExceptionClass {
  // True if the C++ exception is a T (a dynamic_cast).
  bool (*is)(const std::exception&);
  // The python class (a strong reference, never released).
  PyObject* type;
  // Throws a T made from the message and the python exception, for a
  // python exception of this class raised in an override; null if T can't
  // be made from them.
  void (*raise)(const std::string&, nb::handle);
  // Sets extra attributes of the python exception from the C++ one, or
  // null.
  void (*attributes)(const std::exception&, nb::handle);
};

// What the capsule holds, shared by the modules of a project: the type
// registry and the exception classes (in the order registered, a base
// before its derived classes).
struct Shared {
  Map types;
  std::vector<ExceptionClass> exceptions;
};

#define CXX_PYTHON_RULES_REGISTRY_LAYOUT 3

inline constexpr const char* registry_key =
    "__cxx_python_rules_nb_type_registry_" BOOST_PP_STRINGIZE(
        CXX_PYTHON_RULES_NAMESPACE) "__";

// The key before the version check (rules library version 1).
inline constexpr const char* old_registry_key =
    "__cxx_python_rules_nb_type_registry_v2_" BOOST_PP_STRINGIZE(
        CXX_PYTHON_RULES_NAMESPACE) "__";

inline constexpr const char* registry_capsule_name =
    "cxx_python_rules_registry_layout_" BOOST_PP_STRINGIZE(
        CXX_PYTHON_RULES_REGISTRY_LAYOUT) "_rules_" BOOST_PP_STRINGIZE(CXX_PYTHON_RULES_VERSION);

//-----------------------------------------------------------------------
/// Check that the registry in this process (if a module made one) is of
/// this module's layout and rules version, and that no module of the
/// rules library before the version check is loaded; else ImportError
/// naming both. A plain function, called by init_statics in every module:
/// shared()'s static below is one symbol for all modules of the process
/// with gcc (STB_GNU_UNIQUE), so a check in its initializer would run in
/// the first module only (step 2 review F1).
//-----------------------------------------------------------------------

inline void check_registry_version()
{
  nb::dict b = nb::borrow<nb::dict>(PyEval_GetBuiltins());
  if(b.contains(old_registry_key)) {
    std::string msg =
        "A module built with an older cxx_python_rules (registry key "
        "__cxx_python_rules_nb_type_registry_v2_..., before the version "
        "check) is loaded in this process; this module has rules version ";
    msg += BOOST_PP_STRINGIZE(CXX_PYTHON_RULES_VERSION);
    msg += ". Rebuild it with the rules library of the version it is used "
           "with.";
    throw nb::import_error(msg.c_str());
  }
  if(!b.contains(registry_key))
    return;
  nb::handle cap = b[registry_key];
  const char* name =
      PyCapsule_CheckExact(cap.ptr()) ? PyCapsule_GetName(cap.ptr()) : nullptr;
  if(!name || std::strcmp(name, registry_capsule_name) != 0) {
    PyErr_Clear();
    std::string msg =
        std::string("The type registry ") + registry_key +
        " was made by a module with " + (name ? name : "(not a capsule)") +
        ", but this module has " + registry_capsule_name +
        ": the modules of a project must be built with the same version "
        "of the rules library (cxx_python_rules).";
    throw nb::import_error(msg.c_str());
  }
}

inline Shared& shared()
{
  // A function-local static is initialized exactly once, even with
  // several threads. (With gcc, m and its guard variable are both one
  // symbol for all modules (STB_GNU_UNIQUE), which agrees with the shared
  // registry; the capsule shares it where they aren't. Compare support()
  // in cxx_python_rules_nb.h, where only the guard was shared.) The
  // version check is check_registry_version, which init_statics calls in
  // every module before this.
  static Shared* m = [] {
    nb::dict b = nb::borrow<nb::dict>(PyEval_GetBuiltins());
    if(b.contains(registry_key)) {
      nb::handle cap = b[registry_key];
      return static_cast<Shared*>(
          PyCapsule_GetPointer(cap.ptr(), PyCapsule_GetName(cap.ptr())));
    }
    // Never freed: modules can't be unloaded, and the entries hold
    // function pointers into them.
    auto* r = new Shared;
    b[registry_key] = nb::capsule(r, registry_capsule_name);
    return r;
  }();
  return *m;
}

inline Map& registry()
{
  return shared().types;
}

inline std::vector<ExceptionClass>& exception_classes()
{
  return shared().exceptions;
}

inline const Entry* find(const std::type_info& T)
{
  auto& r = registry();
  auto i = r.find(std::string_view(T.name()));
  return i == r.end() ? nullptr : &i->second;
}

//-----------------------------------------------------------------------
/// Record on the python class of a value class B whether it has a copy
/// rule (value_copy specialized), as _cxx_copy_rule, for
/// check_value_types.py: in a hierarchy of value classes all have a rule
/// or none (rules aren't inherited: a derived object given as a base
/// reference is copied by the base's rule or constructor, so a rule on one
/// class only is skipped or applied to the wrong class). Not set for a
/// class that isn't a value class.
//-----------------------------------------------------------------------

template<class B> void mark_copy_rule(nb::handle T)
{
  if(T.is_valid())
    nb::setattr(T, "_cxx_copy_rule", nb::bool_(has_value_copy_rule<B>));
}

//-----------------------------------------------------------------------
/// Give a bound class the __init_subclass__ that refuses python
/// subclasses that couldn't work (_nanobind_support.py,
/// add_subclass_check): one that defines NAME where C++ calls _v_NAME
/// (geocal code quality review DR33), and one with an __init__ of a class
/// bound with nb::new_, whose super().__init__(...) does nothing.
/// Subclasses inherit it.
//-----------------------------------------------------------------------

inline void add_subclass_check(nb::handle T)
{
  nb::module_::import_(CXX_PYTHON_RULES_NB_PACKAGE "._nanobind_support")
      .attr("add_subclass_check")(T);
}

//-----------------------------------------------------------------------
/// Register a bound GenericObject class B (call after nb::class_<B>): its
/// registry entry (the conversions to and from GenericObject, and the copy
/// function of a value class, see Entry), and the marks on the python
/// class (_cxx_generic_object, _cxx_copy_rule for a value class, and
/// add_subclass_check).
//-----------------------------------------------------------------------

template<class B> void register_type()
{
  static_assert(std::is_base_of_v<GenericObject, B>);
  std::shared_ptr<GenericObject> (*copy)(const GenericObject&) = nullptr;
  if constexpr(std::is_copy_constructible_v<B> && !std::is_abstract_v<B> &&
               !is_not_value_type<B>::value)
    copy = [](const GenericObject& g) -> std::shared_ptr<GenericObject> {
      return std::make_shared<B>(value_type_copy(dynamic_cast<const B&>(g)));
    };
  registry()[typeid(B).name()] = Entry{
      &typeid(B), [](GenericObject* g) -> void* { return dynamic_cast<B*>(g); },
      [](nb::handle h) -> std::shared_ptr<GenericObject> {
        return nb::cast<std::shared_ptr<B>>(h);
      },
      copy};
  // Mark the python class as a GenericObject in C++, for the stubs
  // (stub_postprocess.py): GenericObject isn't a nanobind base, so
  // isinstance(x, GenericObject) is False, but functions taking one (e.g.
  // serialize_write) take any of these.
  nb::handle t = nb::type<B>();
  if(t.is_valid()) {
    nb::setattr(t, "_cxx_generic_object", nb::bool_(true));
    if constexpr(std::is_copy_constructible_v<B> && !std::is_abstract_v<B> &&
                 !is_not_value_type<B>::value)
      mark_copy_rule<B>(t);
    // Python subclasses that couldn't work are a TypeError at the class
    // statement, see _nanobind_support.py.
    add_subclass_check(t);
  }
}

//-----------------------------------------------------------------------
/// Register a C++ class that isn't bound but should be returned to
/// python as the bound class B (a trampoline class for B).
//-----------------------------------------------------------------------

template<class Alias, class B> void register_alias()
{
  Entry e = registry().at(typeid(B).name());
  // An Alias object is a python subclass object: copying it as a B would
  // drop its python part, so override_arg passes it by reference.
  e.copy = nullptr;
  registry()[typeid(Alias).name()] = e;
}

//-----------------------------------------------------------------------
/// Python object -> shared_ptr<GenericObject>, or null if it isn't a
/// registered type.
//-----------------------------------------------------------------------

inline std::shared_ptr<GenericObject> to_generic(nb::handle h)
{
  // An object whose C++ part was never made (a python subclass whose
  // __init__ doesn't call super().__init__()) isn't a GenericObject yet.
  // The cast in Entry::to_generic would fail and come back here, until
  // the stack overflows.
  if(!nb::inst_check(h) || !nb::inst_ready(h))
    return nullptr;
  const Entry* e = find(nb::type_info(h.type()));
  if(!e)
    return nullptr;
  return e->to_generic(h);
}
}
}
