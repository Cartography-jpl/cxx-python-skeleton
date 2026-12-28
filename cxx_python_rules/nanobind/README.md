# nanobind rules

The nanobind replacement for the SWIG rules.

| File | What |
|---|---|
| `cxx_python_rules_nb.h`, `cxx_python_rules_nb.cc` | Include first in every binding file. Exception translation, pickling helpers (`pickle_serialization`, `pickle_init`, ...), `printable`, docstring lookup (`doc`, and `docs` for one class), director serialization (`CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION`), `abstract_init` (the `__init__` of an abstract class with a trampoline: `TypeError` for the class itself, a python subclass constructs), `unhashable` (`__hash__ = None` for a class whose `==` compares values), `printable_repr_def`, `value_equality`, `unpackable` and `finish_module` (below), and the override macros (nanobind's `NB_OVERRIDE_NAME`/`NB_OVERRIDE_PURE_NAME` redefined, and `CXX_PYTHON_RULES_NB_OVERRIDE_REF(S)`): an override that returns the wrong type is a `TypeError` naming it. `blitz::Range` and `boost::rational<int>`. |
| `gc_shared_ptr.h` | Fork of nanobind's `std::shared_ptr` caster (nanobind 3.1.0), for classes with virtual bases. The changes are marked `CXX_PYTHON_RULES FORK`; re-check against upstream at each nanobind upgrade. Never include `nanobind/stl/shared_ptr.h` as well. |
| `type_registry.h` | Bound classes by C++ type: most derived python type for a returned `shared_ptr`, and passing a derived object for a parameter typed as a secondary or virtual base (or `GenericObject`). Shared by all extension modules through a capsule in `builtins`. |
| `blitz_array.h` | numpy <-> `blitz::Array<T, N>` through an `mdspan` view (`cxx_python_rules/lib/blitz_mdspan.h`). An argument of another dtype (or a list) is converted with `numpy.asarray`, as the SWIG typemaps did (integer widths, integer to float, strings to numbers, complex to float with a numpy warning), except that a float or complex array (or a list of floats) is never converted to an integer or `bool` array: it doesn't match, so a function taking only an integer array raises `TypeError` rather than truncating. When no overload matches exactly, nanobind takes the first that converts, so bind a `double` overload before an `int` one. A returned array keeps the C++ object alive only when it is a view of memory blitz doesn't own. |
| `std_array.h` | `std::array<number, N>` <-> numpy. Use instead of `nanobind/stl/array.h`. A returned array is a read only copy (a write to it would change nothing). |
| `iostream.h` | A python file object as `std::istream` / `std::ostream`. |
| `nanobind.am`, `nb_combined.cc` | Automake rules: nanobind's source compiled once, the extension module, docstrings, `.pyi` stubs. |
| `doxy2nanobind.py`, `doxygen_nanobind.cfg` | Docstrings from the doxygen comments. |
| `i_to_nanobind.py` | One-time converter from SWIG `.i` files (written with the old `swig_rules` macros) to `*_nb.cc` binding code. Run it on all the `.i` files of a project together; see its docstring for what it converts and what it leaves for hand conversion (marked `HAND CONVERT`). It writes the style below (member pointers, `docs`, `"name"_a`); check the keyword names (taken from the `.i`) and add `.none()` where C++ accepts null. geocal's bindings are converted and no longer use it (ECOSTRESS still does, for its `.i` files). |

## Writing bindings

The bindings are ordinary nanobind code: anyone who knows nanobind (or pybind11) can read them,
and nanobind's documentation applies. One file per header, `lib/<name>_nb.cc`, with
`void init_<name>(nb::module_& m)`. A class looks like this:

```cpp
#include "skeleton_nb_opaque.h"   // the project's opaque vectors; includes cxx_python_rules_nb.h
#include "foo.h"

namespace nb = nanobind;
using namespace nb::literals;
using namespace Skeleton;

void init_foo(nb::module_& m)
{
  const auto doc = cxx_python_rules_nb::docs("Skeleton::Foo");
  nb::class_<Foo> c(m, "Foo", doc(), nb::dynamic_attr(), nb::is_weak_referenceable());
  c.def(nb::new_([](int Count) { return std::make_shared<Foo>(Count); }), "Count"_a);
  c.def("sum", &Foo::sum, "A"_a, doc("sum"));
  c.def("value", nb::overload_cast<>(&Foo::value, nb::const_), doc("value"));
  c.def("value", nb::overload_cast<int>(&Foo::value), "V"_a, doc("value"));
  c.def_prop_ro("count", &Foo::count, doc("count"));
  cxx_python_rules_nb::printable(c);
  cxx_python_rules_nb::pickle_serialization(c);
  cxx_python_rules_nb::register_type<Foo>();
}
```

* **Member pointers**, with `nb::overload_cast<Args...>(&C::f[, nb::const_])` for an overloaded
  name. This works for methods declared in a base that isn't the nanobind base (a secondary or
  virtual base) too: `class_<T>::def` calls the member pointer through a `T*`.
* **Keyword names are the C++ parameter names in lower snake case** (`Count` in the header is
  `"count"_a`; `NAIF_CODE` `naif_code`, `LsmMatcher` `lsm_matcher`; a python keyword gets a trailing
  `_`, `in_`), with the same defaults. The rule is `keyword_names.py`, used by the converter, the
  docstrings (so `help()` shows the keyword names; the descriptions keep the C++ names),
  `check_keyword_names.py` (run by `script/check_all.sh` on hand-written bindings) and
  `rename_keywords.py` (renames existing bindings, the `*_nb.cc` files and the binding headers). A
  keyword that isn't its C++ name lowercased goes in the project's table (`NB_KEYWORD_TABLE`,
  `--keyword-table`; geocal's `lib/nb_keyword_table.txt`). They are part of the python API.
  `tests/unit/nanobind_test.py` pins a few.
* **Docstrings** come from the doxygen comments: `doc()` for the class, `doc("f")` for a member
  of it. A member documented under another class (its base) uses
  `cxx_python_rules_nb::doc("Ns::Base::f")`. `NB_DOXYGEN_INPUT` lists the library's `.cc` files
  as well as its headers, so a `///` comment at a definition counts too. Doxygen gives a comment
  followed by `namespace {` to the namespace: put an anonymous namespace above the comment.
* **`register_type<T>()` for every class** (and `register_alias<Tramp, T>()` for a
  trampoline). `nanobind_test.py::test_every_class_registered` fails if one is missing.
* A **lambda only where it does something**:
  * the *director dispatch* for a virtual function of a class with a trampoline:
    `if(dynamic_cast<const PyFoo*>(&self)) return self.Foo::f(); return self.f();`. A python
    override that calls `super().f()` reaches the bound function, which would call the
    virtual `f` and come back through the trampoline. nanobind notices that re-entry and
    calls the C++ base (so there is no infinite recursion), but by then the python override
    has run a second time. Calling `Foo::f` directly avoids that. Write one comment per file
    saying so;
  * a parameter that is a *reference to a secondary or virtual base*, taken as a `shared_ptr`
    (the type registry converts any derived object) and dereferenced;
  * *output arguments* returned as a tuple, an argument C++ should get a *copy* of
    (`A.copy()`), *stream* arguments (`py_ostream`/`py_istream`, `iostream.h`; call
    `os.flush()` after the C++ call, so an error in the last write is raised), and a
    `std::array` member set with `to_std_array`;
  * `nb::new_` constructors returning `std::make_shared` (non-director classes);
  * conversions the python API needs (e.g. `std::filesystem::path` results as `str`, archives
    as `bytes`).
* A **virtual property** (one a python subclass overrides) goes through `_v_<name>` methods and
  a `def_prop_rw` that calls them (the SWIG `%python_attribute_virtual` pattern). Its getter
  and setter take `nb::handle`, so give their python types with
  `nb::for_getter(nb::sig("def name(self) -> T"))` and
  `nb::for_setter(nb::sig("def name(self, arg: T, /) -> None"))` (stubgen would write
  `object`). So does any other setter taking `nb::handle` (e.g. one that checks a
  `std::array`'s length itself, `to_std_array`).
* Bind a template instance, or a pattern used by several classes, with a function template
  rather than copies (`lib/observer_nb.h` for `Observer<T>`/`Observable<T>`; geocal's
  `with_parameter_nb.h` and `image_ground_connection_nb.h` bind an interface whose base
  python can't inherit, each class calling the template).
* **Module init** is plain code: one file (the skeleton's `skeleton_nb_module.cc`, geocal's
  `lib/geocal_nb_init.cc`) declares the `init_<name>` functions and calls them, base classes
  first.

## Rules for binding code

* **A class without a nanobind base** (and every `nb::bind_vector`) gets `nb::dynamic_attr()`
  and `nb::is_weak_referenceable()`; derived classes inherit both. Python code may then set its
  own attributes on an object and take weak references to it, as with SWIG.
  `tests/unit/rules_behavior_test.py` checks every bound class.
* **An abstract class with a trampoline** is constructed with
  `cxx_python_rules_nb::abstract_init<Args...>(c, "Arg"_a...)`, not `nb::init`: `nb::init`
  constructs the trampoline for the class itself too, so the class could be constructed and its
  pure virtual functions failed later. With `abstract_init` it is a `TypeError`; a python
  subclass constructs.
* **A class whose `==` compares values** and whose objects can change is
  `cxx_python_rules_nb::unhashable` (`__hash__ = None`, python's rule, which nanobind doesn't
  apply). So is every `nb::bind_vector` (a list is unhashable).
* **`__repr__`**: `printable(c)` also gives the class a `__repr__`, `<Name: text>`, from what `str()`
  gives (not repeated when the text starts with `Name:`; trailing white space dropped; python's
  default repr if `str()` raises). For a class with its own `__str__` instead of `printable`, call
  `cxx_python_rules_nb::printable_repr_def(c)` (just the `__repr__`). It doesn't round trip: the angle
  brackets say so, and pickle is the round trip.
* **`cxx_python_rules_nb::value_equality(c)`**: python `==` and `!=` from the C++ `operator==` (another
  type is unequal, not an error) and `unhashable`. Needs only `C::Type` and `operator==`.
* **`cxx_python_rules_nb::unpackable(c, as_tuple[, extra])`** for a small class of a few numbers (a
  coordinate, a look vector): `__len__`, `__iter__` (`line, sample = ic`) and a one line
  `__repr__`, `<Name: (1.0, 2.0)>`. `as_tuple` gives the components as an `nb::tuple`; the optional
  `extra` gives text for what `==` compares and the components don't show. No `__getitem__`, on
  purpose (numpy would treat a list of them as a sequence of sequences). Call it after `printable`
  (it assigns `__repr__`; a later `printable` would define its own over it, with no error).
* **`cxx_python_rules_nb::finish_module(m, leak_warnings)`**: call last in `NB_MODULE`. It sets the
  module's `__all__` (its public names, so a package can write `__all__ += _bindings.__all__`) and
  turns nanobind's report of objects still alive at exit off, unless `leak_warnings` is true (a
  project passes true for debug builds); `CXX_PYTHON_RULES_LEAK_WARNINGS` set to 1 or 0 overrides
  it. The switch is process wide, so with several nanobind modules in one process the last
  `finish_module` wins.
* **The library's exception class** calls `cxx_python_rules_nb::exception_pickle(c)`, so a
  library error raised in a `multiprocessing` worker reaches the parent.
* **The library's exceptions are python exception classes**, made with
  `cxx_python_rules_nb::exception_class<T>(m, "Name", doc, {bases...})`, a base before the classes
  derived from it (the base's bases `{PyExc_RuntimeError}`, a derived class's `{base}`, or several,
  `{base, PyExc_IndexError}`). The translator raises the class of the most derived registered class
  a thrown exception is (still with `cpp_exception`, the bound C++ base, and `cpp_source`). A python
  override that raises one is thrown to its C++ caller as `T(message)` (or what the `Raise`
  function given makes from the message and the python exception, e.g. geocal's `VicarException`
  reads its `status`; with a null one it goes through unchanged): only exactly the registered
  classes, so a python subclass of one becomes its registered class. The python traceback is lost
  there. Every override call goes through the macros or `cxx_python_rules_nb::call_python`;
  `check_trampolines.py` fails on a python override called directly. Keep
  the names of the python classes off the bound C++ classes (geocal binds its base as
  `CppException`).
* **`None` is a null `shared_ptr` only where C++ accepts a null**: an argument declared
  `"name"_a.none()`, and the elements of a list, vector, map or optional given for such an
  argument (nanobind passes the argument's flags down to the element caster). Anywhere else
  `None` is a `TypeError`: `IgcArray([None])`, `Vector_X([None])`, `.extend([None])`, and
  `nb::cast` of `None` (bind_vector converts with it). To allow null elements, declare the list
  argument `.none()`. A python override returning `None` for a `shared_ptr` result still gives
  a null (`override_result`), and a pickled vector holding one still loads (`pickle_vector`).
* **A trampoline's by-value parameter of a class type is `const`** (`position_cf(const Time T)`):
  `override_arg` copies a value argument for python, but a non-const lvalue looks the same as an
  in/out reference (`Time& T`), which goes by reference. `check_trampolines.py` checks it
  (`script/check_all.sh` runs it).
* **An abstract base whose objects are values** (geocal's `GroundCoordinate`, `CartesianFixed`,
  `CartesianInertial`) is marked `CXX_PYTHON_RULES_VALUE_HIERARCHY(Ns::Base)` in a header every
  binding file includes: an override then gets a copy of the argument's dynamic type (the type
  registry's `copy`), not a reference the C++ caller may move or free. Not for objects whose
  identity matters (a `Dem`, a `Camera`), and a python subclass object of a class with a trampoline
  (a trampoline alias) still goes by reference. A python subclass of a concrete value class
  *without* a trampoline (a python class deriving from `Ecr`) has the bound class as its C++
  dynamic type, so it arrives as a plain copy of that class, without its python part.
* **Value types** (`cxx_python_rules/lib/value_type.h`; skeleton sample `lib/value_type_sample.h`,
  `python/tests/unit/value_type_sample_test.py`). A copyable, not abstract `GenericObject` class
  is a value by default: python gets a copy whenever it crosses from C++ by reference (a const
  reference property, a reference argument of an override; finding 112, NB2). A class that isn't a
  `GenericObject` (a plain class, the size of its members, no virtual base) is a value only when
  marked `template<> struct Ns::is_value_type<T> : std::true_type {}` in its header (a partial
  specialization for a class template). Its binding calls `register_value_type<T>()` instead of
  `register_type`, prints through `PrintableValue<T>` (printable.h: no virtual base; a value
  hierarchy's root declares `print` virtual) with `printable(c)` as before, and pickles with
  `pickle_serialization(c)` as before: a bare value goes into an archive (a pickle, a shelve, a
  `GenericObjectMap`) in a `ValueStandIn<T>` exported with T's old name
  (`CXX_PYTHON_RULES_VALUE_STAND_IN_KEY`/`_IMPLEMENT`), which writes the bytes T wrote as a
  `GenericObject`, and comes back to python as the T. Keep T's default serialization traits (not
  `object_serializable`). The copy rule `value_copy<T>` (default: the copy constructor) is
  specialized for a class whose copy constructor shares data (a Blitz member). A copyable class
  that is deliberately not a value is marked `is_not_value_type` (needed for a `GenericObject`
  class, whose default is value) and registered with `register_not_value_type<T>()`.
  `check_value_types.py MODULE` fails on a bound class that is none of: registered
  (`register_type`), a value type, marked not a value, a tuple struct, a bound container, or named
  in its allow list. The python class of a value type has `_cxx_value_type` (in the stub too).
  * The three traits (`is_value_type`, `is_not_value_type`, `value_copy`) are class templates,
    so a partial specialization marks a class template (`template<class T> struct
    is_value_type<ToyArray<T>>`) and a constrained one marks a whole hierarchy:
    `template<std::derived_from<Base> T> struct is_not_value_type<T> : std::true_type {};`
    (framework's components). A full specialization is still one class.
  * Marks and copy rules aren't inherited. A copy rule returns a `T`, so it would slice a
    derived object: in a `GenericObject` hierarchy each class whose copy constructor shares
    data has its own rule, and the bindings copy an object given as a base through the rule
    of its dynamic type (the type registry's copy function, which uses `value_type_copy`; a
    class not bound, or a python subclass, is a `TypeError` naming both types). A plain
    polymorphic class can have a rule only if it is `final` (`value_type_copy`
    static_asserts `value_copy_rule_allowed_v`); its default rule copies the dynamic type.
    A rule that throws reaches python with its message (a `RuntimeError`).
    **In a hierarchy of value classes, all have a rule or none**: a class whose base has a rule
    needs one too (its implicit copy constructor calls the base's copy constructor, so it shares
    what the base's rule copies deeply), and the base of a class with a rule needs one (a derived
    object given as a `const Base&` isn't copied by the derived class's rule). `register_type`
    and `register_value_type` record `_cxx_copy_rule` on each value class, and
    `check_value_types.py` fails when a class and a bound base (python base or `_cxx_bases`)
    disagree, in both directions. A `_cxx_bases` name is looked up only in the modules given
    to `check_value_types.py`: pass a downstream module together with the module of its C++
    bases (python bases are followed across modules).
  * A type that **was** a `GenericObject` class (geocal's `Time`): pin its tracking,
    `CXX_PYTHON_RULES_VALUE_TRACK_ALWAYS(T)` in the header (its export made Boost track it;
    after the move only a serialized `shared_ptr<T>` somewhere would). A `GenericObjectMap`
    written before the move that holds a bare `T` next to an entry holding a `T` (by value or
    through a `shared_ptr<T>`) has one class entry where the reader has two; in binary it would
    read wrong values silently. The map's version 1 marks archives written after the move;
    loading a version 0 map calls `value_type_mark_pre_move(ar)`, the stand-in records the bare
    `T` it read, and the input archives of `serialize_function.cc` (every read through it:
    files, strings, pickles, shelves) then refuse any later object of `T`, or pointer to one,
    before Boost reads its class preamble (naming the fix: load with the old version, write the
    entries separately). A check in `T`'s `serialize` would not do: a misread preamble can make
    Boost take the object for one already read and skip `serialize`. An archive made directly
    with a Boost archive class has no such check. The other order (the held `T` first) fails in
    Boost with "unregistered class". A reader from before the move refuses every
    `GenericObjectMap` written after it (Boost: "class version", the file's version is newer).
    A `GenericObjectMap` holds a value as a copy in its stand-in: changing the value after
    putting it in the map doesn't change the entry. Two limits of the pre-move mark: it is one
    shot (it means "the map's version is below 1", for every type), so a second batch of types
    moving off `GenericObject` needs a mark per type (the load state keeps the map's version,
    each stand-in says from which map version its type is a value) and a higher map version;
    and only the map marks: a project's own class with `shared_ptr<GenericObject>` members gets
    no mark unless it calls `value_type_mark_pre_move` itself (from its class version).
* **One name, one kind of binding, in a class.** A later `.def`/`.def_prop_*`/`.def_static` of a
  name replaces the earlier one without an error (nanobind sets an attribute), so a method and a
  property of the same name leave only the property. Overloads (several `.def` of one name) are
  fine. `check_binding_names.py` finds the others (`script/check_all.sh` runs it), and
  `i_to_nanobind.py` marks them `HAND CONVERT`. It reads one class at a time and doesn't follow
  helper functions; a name in a derived class hiding a base class name of another kind is found
  by a test over the module (`rules_behavior_test.py`,
  `test_no_attribute_hides_a_base_attribute_of_another_kind`: copy it for a project).
* Never declare a virtual base as a nanobind base (`nb::class_<Derived, VirtualBase>`): nanobind
  uses a static offset, which is wrong for a virtual base and crashes. Bind the first
  non-virtual base only; bind the other bases' methods on the class (the converter does).
* Bind constructors of non-director classes with `nb::new_` returning `std::make_shared`, and
  call `cxx_python_rules_nb::register_type<T>()` for each class (`register_alias` for a trampoline).
  `nb::new_` makes the object in `__new__`, from the arguments a python subclass is called with, and
  its `__init__` does nothing: a python subclass with an `__init__` of its own is a `TypeError` at the
  class statement unless it defines `__new__` too. Bind a hand written `__init__` (placement new) for
  a class that is meant to be subclassed with other arguments.
* A `shared_ptr` argument accepts `None` only with `nb::arg(...).none()`. Add it only where C++
  handles a null pointer (a setter that clears, an optional link). Elsewhere leave it off, so
  nanobind rejects `None` with a `TypeError`; with `.none()` on a parameter C++ dereferences,
  python crashes. (SWIG accepted `None` everywhere, and the converter added `.none()` to every
  `shared_ptr` parameter.) C++ functions that dereference a pointer argument also check it and
  throw, since C++ callers can pass null too.
* Arguments from python are untrusted: check indices (`.at()`, `range_check`), including blitz
  `A(i, j)`, which only checks bounds in a `BZ_DEBUG` build. A C++ exception becomes a python
  exception through our translator: `std::out_of_range` becomes `RuntimeError` (not
  nanobind's `IndexError`, since our catch-all translator is tried first), and
  `Exception`/`TypeError` from the library become `RuntimeError`/`TypeError`.
* A trampoline override whose argument is a reference to a bound class uses
  `CXX_PYTHON_RULES_NB_OVERRIDE_REF`, not `NB_OVERRIDE_NAME`: the latter copies the object
  for the call into python. With more arguments, `CXX_PYTHON_RULES_NB_OVERRIDE_REFS`
  (`CXX_PYTHON_RULES_NB_OVERRIDE_PURE_REFS` for a pure virtual), which pass each object of a
  bound class by reference and convert the other arguments as usual.
* An override that changes an argument in place that isn't an object of a bound class (a
  `blitz::Array&`, a `std::vector&`, framework's `blitz::Array<std::string, 1>&`) uses
  `CXX_PYTHON_RULES_NB_OVERRIDE_INOUT` (`_PURE_INOUT`): the argument goes to python converted, and
  what python left in it is converted back into the C++ argument (a blitz array of another shape
  is resized). Bound objects still go by reference. Sample: `lib/in_place_sample_nb.cc`.
* A trampoline that is a class template (the overrides of a class template's virtual functions,
  reused by derived directors) and any trampoline whose class's methods are bound elsewhere also
  derive from `cxx_python_rules_nb::trampoline_tag`, and the bound methods check
  `dynamic_cast<const trampoline_tag*>(&self)` to call the C++ implementation for a python
  `super()` call (`lib/sub_state_sample_nb.cc`, `virtual_diamond_example_nb.cc`).
* A virtual property overridden from python: the property calls `self._v_NAME()`, the trampoline
  overrides with the name `_v_NAME` (`NB_OVERRIDE_PURE_NAME` where it is pure), and each class that
  implements it binds `_v_NAME` with the dispatch above, so a subclass of an implementing class
  that doesn't override gets the C++ function (`lib/virtual_property_sample_nb.cc`).
  `register_type` gives every class an `__init_subclass__` (`add_subclass_check`) that makes a
  python subclass defining `NAME` (and not `_v_NAME`) a `TypeError` at the class statement: C++
  would never call it. A class that also defines `_v_NAME`, or whose python base does, is fine.
* For a `std::shared_ptr` argument (an `Observer<std::shared_ptr<X>>`), `NB_OVERRIDE_NAME`:
  python gets the object it points to (`observer_nb.h`).
* Python methods added to a bound class go in a module of the package that attaches them after
  import (`python/skeleton/spectrum_extension.py`); the stub shows them.
* Compile the binding files *without* `-fvisibility=hidden` (see `nanobind.am`); nanobind's own
  source keeps it.
* Run the binding tests under AddressSanitizer at each change: a wrong pointer adjustment can
  give the right answer by luck.

## The rules library's version, and downstream modules

`cxx_python_rules_version.h` has one number, `CXX_PYTHON_RULES_VERSION`, and `_nanobind_support.py` the
same as `RULES_VERSION`. Bump both for any change to state shared between modules (the type registry's
`Entry` or `Map`, the exception list, the capsules) or to the type casters. An extension module checks at
import (`init_statics`) that its python half has its version, and the type registry's capsule (one per
project namespace, in `builtins`) has the layout and rules version in its name: a module of another version
fails to import with an `ImportError` naming both, instead of silently making a second registry. A module
built before the check (registry key `..._v2_...`) is refused the same way.

A module that doesn't go through `init_module` (a second module in the same project) must call `init_statics()`
itself: that is where the registry version check runs, and a module that calls neither is not checked at all. From
the first push of the rules library on, a change to the types in the shared exception list (such as the type of the
`raise` pointer) is a version bump, as is any other change to the shared state listed above.

A downstream module (a second module of the project, or a project built against an installed one, such as
ECOSTRESS against geocal) builds with **its own complete copy** of the rules library at the version of the
library it builds against: the headers (`nanobind.am` puts its own copy ahead of the installed ones), and the
parts that aren't headers (`_nanobind_support.py`, `cxx_python_rules_nb.cc`, the docstring generator,
`nanobind.am`), which only come from that copy. geocal's `geocal.pc` has the version as
`cxx_python_rules_version`, for a downstream configure to compare with its own.

## Python versions

* Python 3.13 or later: the exception translator uses `PyErr_GetRaisedException` /
  `PyErr_SetRaisedException` (new in 3.12; the `PyErr_Fetch` family is deprecated since 3.12), and
  `blitz_array.h` calls `Py_IsFinalizing` (public since 3.13). `configure` and `CMakeLists.txt`
  check it (`SKELETON_PYTHON_MINIMUM` in `config/m4_local/skeleton_common.m4`).
* **Free-threaded python (3.13t, 3.14t) is not supported.** The modules aren't declared
  `FREE_THREADED` in `NB_MODULE`, so a free-threaded interpreter turns the GIL back on when it
  imports them (with a warning), and everything works with the GIL as usual. Supporting it for real
  would need at least: a lock (or `std::call_once`) around the first use of the type registry
  (`nbreg::registry()` in `type_registry.h`) and of the cached module handles (`support()`,
  `numpy()`), a lock around `pending_director()` (director serialization), and a review of every
  binding for objects shared between threads.
