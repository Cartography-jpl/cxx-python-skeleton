This contains generic rules for wrapping C++ code for python.

These were SWIG rules (`swig_rules`, repository `swig-rules`) until the bindings moved to nanobind,
and were renamed in 2026-11. The directory holds the
nanobind rules (`nanobind/`, see `nanobind/README.md`) and the C++ support code they use (`lib/`). The python package
with the extension module is `<package>_cxx`, the module `<package>_cxx._bindings`.

This is not standalone code, it is meant to be included in a larger piece
of code.

Look for example at the [cxx-python-skeleton](https://github.jpl.nasa.gov/Cartography/cxx-python-skeleton) repository for a skeleton of using
this. A more full example can be found at 
[geocal](https://github.jpl.nasa.gov/Cartography/geocal).

Getting the rules into a repository
-----------------------------------

The rules are copied as files, not merged with git subtree. The skeleton
([cxx-python-skeleton](https://github.jpl.nasa.gov/Cartography/cxx-python-skeleton))
has the canonical copy; a project copies `cxx_python_rules/` from it and
commits the copy, naming the skeleton commit in the message (geocal:
"Phase 6 step 1: copy cxx_python_rules/ from cxx-python-skeleton
(modernize fe36707), unchanged", "Rules library copied back from
cxx-python-skeleton (c4970bf, 156d817)", "rules library copied from
skeleton 180f2fd"; `git log --oneline -- cxx_python_rules` lists them).
A fix made in a project's copy is copied back to the skeleton by hand, and
then from there to the other projects. To see how a copy differs from the
skeleton, compare the directories:

    diff -r ../cxx-python-skeleton/cxx_python_rules cxx_python_rules

(The older `cxx-python-rules` repository, and the `git subtree` workflow
that used it, are from the SWIG version of the rules.)

Classes needed in code that uses this
-------------------------------------
All C++ classes exposed to python should derive (even indirectly, and usually
virtually) from a class `GenericObject` with `std::enable_shared_from_this`, in
the namespace given as `CXX_PYTHON_RULES_NAMESPACE`. `lib/generic_object.h.sample`
and `lib/printable.h.sample` are examples (the specific code isn't required).
`Printable` maps the C++ `operator<<` to `print_to_string`, which the bindings
use for `__str__`, and `printable` in the bindings also gives `__repr__` (`<Name: str()>`).
Small value classes can add `value_equality` (`==`, `!=`, no hash) and
`unpackable` (`len`, iteration, a one line `__repr__`), and a module calls
`finish_module` last (`__all__`, nanobind's leak report at exit); see
`nanobind/README.md`.

The project's configuration header (the one `generic_object.h` includes; in
the skeleton `skeleton_config.h`, from `configure.ac`) defines
`CXX_PYTHON_RULES_NAMESPACE` (e.g. `#define CXX_PYTHON_RULES_NAMESPACE GeoCal`)
and, if Boost.Serialization is used, `CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION`.
Every header here reaches it through `generic_object.h`, so code using the
installed headers needs no `-D` flags. (They used to be command-line flags;
a header used without them silently put its code in a namespace literally
called `CXX_PYTHON_RULES_NAMESPACE`. `cxx_python_rules_mdspan.h` now stops
with an `#error` instead.)

`lib/serialize_function.cc`, `lib/weak_ptr_serialize_support.cc`,
`lib/director_hook.cc` and `lib/blitz_mdspan.cc` are compiled into the C++
library.
`lib/cxx_python_rules_mdspan.h` makes mdspan (the Kokkos implementation)
available as `CXX_PYTHON_RULES_NAMESPACE::md`, and `lib/blitz_mdspan.h` has
views between `blitz::Array` and mdspan, the C++ half of the numpy bridge
in `nanobind/blitz_array.h`.

The interface rule: Blitz inside, `mdspan` at interfaces. A new or changed
function that takes or fills a buffer (a pointer plus sizes, or a Blitz
array used only as a buffer) takes an `mdspan`; the skeleton's
`lib/raster_sample.{h,cc}` is the model. A function whose argument takes
part in Blitz arithmetic, and anything bound to python as a numpy array,
keeps `blitz::Array`. Existing signatures change only when they are being
changed anyway.

Serialization (boost) gives pickling; `lib/serialize_support.h.sample` is
the pattern for the library's own support header.

The `.sample` files (here and in `python/`) are written from the skeleton's
own files by `script/samples.py --write`, with the names replaced (`Skeleton`
becomes `GeoCal` and so on). In the skeleton, edit the file in `lib/` or
`python/`, not the sample; `script/samples.py --check` (run by
`script/check_all.sh`) finds a sample that has drifted. Lines only a sample
has are kept between `// sample only:` and `// end sample only`.

Relative file names inside an archive (an object that opens a file in its
`load()`) are relative to the archive's directory: reading an archive from
a file sets a per-thread *archive base directory* (`serialize_function.h`),
and such an object opens `resolve_archive_path(name)`. Writing an archive
to a file sets a per-thread *archive write directory*, and
`archive_save_path(written, resolved)` gives the name to save: the written
one if it still names the file from there, otherwise one relative to it
(or absolute for a string written at the top level, e.g. a pickle).
Python pickles made with `pickle_serialization_dir` load with the
directory they were made in, and `archive_base_directory_scope(dir)` and
`archive_write_directory_scope(dir)` (python) or `ArchiveBaseDirectory`
and `ArchiveWriteDirectory` (C++) set them for a block of code (e.g.
`read_shelve` and `write_shelve` for a jsonpickle `.json` file). Nothing
changes the process's current directory during a load, which broke
relative file access on every other thread. `lib/DirectorNotes.md`
describes python subclasses of C++ classes (ownership, `weak_ptr`,
serialization, threads).

Writing an archive to a file (`serialize_write`, `serialize_write_binary`)
throws if any part of the write fails, including the last buffer and the
gzip trailer, which are written after the archive itself: the message
names the file and the reason (e.g. "No space left on device"). A gzip
write error used to hang.

C++ functions that take a `std::ostream`/`std::istream` get a python file
object through `nanobind/iostream.h`. An exception from the file object's
`write`/`read` comes out of the call; the binding flushes the output
stream explicitly after the C++ call, so a failed last write is raised too
(see the comment at the top of `iostream.h`).

The python package files (`__init__.py`, `_nanobind_support.py`,
`py.typed`) are installed next to the extension module.

Writing a serialized class
--------------------------
Class code doesn't name Boost: the project's macros do (`generic_object.h`
for headers, `serialize_support.h` for `.cc` files; the skeleton's are
`SKELETON_*`, `script/check_engine_names.py` fails the checks if class
code names `boost::serialization` directly). So a change of engine, or of
how `serialize()` bodies are written, is a change to the macro layer. In
the header, in the private part, one line says how the class is
serialized; in the `.cc` file, inside `#ifdef <PREFIX>_HAVE_BOOST_SERIALIZATION`,
the body writes the members, and `SKELETON_IMPLEMENT` instantiates it for the
polymorphic archives. `SKELETON_GENERIC_BASE(NAME)` registers the cast to
`GenericObject` and `SKELETON_NVP_(x)` writes the member `x_` as an XML
element named `x`; `SKELETON_BASE_OBJECT_NVP(BASE)` writes a base class, and
`SKELETON_NVP2("Name", SKELETON_BASE_OBJECT(BASE))` writes it under a name
chosen here (a template base, or an archive that used another name). A class
template instantiates its own `save`/`load` (`SKELETON_SPLIT_INSTANTIATE`) and
exports each instance's alias with `SKELETON_EXPORT_IMPLEMENT(ALIAS)`
(`TemplateSample` in `generic_object_sample.{h,cc}`). Unused `version`
parameters are `[[maybe_unused]] const unsigned int version`.
Three shapes, with an example of each in the skeleton's `lib/`:

* One `serialize()` (`GenericObjectA` in `generic_object_sample.{h,cc}`):

      // header
      SKELETON_SERIALIZABLE();
      // .cc
      template<class Archive>
      void GenericObjectA::serialize(Archive& ar, const unsigned int)
      {
        SKELETON_GENERIC_BASE(GenericObjectA);
        ar& SKELETON_NVP_(v);
      }
      SKELETON_IMPLEMENT(GenericObjectA);

* Separate `save()` and `load()` (`FileReferenceSample`, which opens a file in
  `load()`): `SKELETON_SERIALIZABLE_SPLIT();` in the header, `save()` (const)
  and `load()` in the `.cc` file, `SKELETON_SPLIT_IMPLEMENT(NAME)` at the end.

* A `serialize()` that writes something and then goes on to `save()` and
  `load()` (`ObserverExample` in `observer_example.{h,cc}`):
  `SKELETON_SERIALIZABLE_WITH_SPLIT();` in the header, and the body of
  `serialize()` ends with `SKELETON_SPLIT_SAVE_LOAD(ar, version);`.

Each of the header macros ends without a semicolon (write `;` after it) and
doesn't change the access level. Without Boost.Serialization they expand to
nothing. `script/serialize_macros.py --prefix PREFIX PATH...` converts
existing classes (it leaves what it doesn't recognize alone, and lists it).

Blitz array members (`blitz_array_serialize_support.{h,cc}`):

* The archive has the shape and the values in row-major order, and a loaded
  array is always row-major with base 0. **A column-major (Fortran order)
  member is converted in the class's own `load()`**, after Boost has
  constructed the object empty (a private default constructor):
  `ColumnMajorSample` in `lib/array_sample.{h,cc}` is the sample. Without
  the conversion the values are right through `operator()`, but Fortran
  code given `dataFirst()` reads them in the wrong order.
* The element types are `PREFIX_BLITZ_SERIALIZE_TYPES` in the header (the
  standard and language types; the same in every project). A project's own
  element types (a class, such as an `AutoDerivative`) go in its
  `<prefix>_blitz_serialize_types.h`, which the header includes if it
  exists: `PREFIX_BLITZ_SERIALIZE_PROJECT_TYPES(X)` and
  `PREFIX_BLITZ_SERIALIZE_PROJECT_INCLUDE` (the skeleton's,
  `lib/skeleton_blitz_serialize_types.h`, has `AutoDerivativeLike`). A class
  element is written with its own `serialize()`, element by element. The
  archive format is that of framework's per-rank code (tested byte for
  byte, `blitz_array_serialize_support/framework_form`).

Blitz arrays as members: the copy rule
--------------------------------------
A `blitz::Array` **shares its data when copy constructed and copies the
elements when assigned**. So the memberwise copies of a class with a Blitz
member (rule of zero, or defaulted copies) make `std::swap`, `std::sort` and
erasing from a `std::vector` by value duplicate values: the swap's
temporary shares the first object's array, and the assignment into the
first object writes through it. The rule:

* a class with a Blitz member can be swapped, sorted or erased by value
  only if it has a user-written **deep copy** (copy constructor and
  assignment that copy the array, as `AutoDerivativeLike` in
  `lib/auto_derivative_like.h` and framework's and geocal's
  `AutoDerivative` do);
* a class with a deep copy **never gets defaulted moves** (a move copies;
  `.clang-tidy` allows the missing moves);
* framework's **`ArrayAd` is not a deep-copy class**: its copy constructor
  shares the arrays, its assignment copies elements, and swapping two fails
  the same way.

`lib/blitz_copy_rule_test.cc` pins all four shapes (geocal Phase 1 and
framework's reviews found this; `framework_prototype_plan.md` P1).

Archives are trusted input
--------------------------
Archives and shelves can hold pickles (python subclass objects, python
objects in a shelve), and Boost.Serialization doesn't validate what it
reads, so loading one can run arbitrary code. Load only files you trust.

Stack traces
------------
The skeleton's `Exception` records a stack trace when it is created and
turns it into text in `stacktrace()` (`lib/skeleton_exception.{h,cc}`; the
header names no library). Where the standard library has `<stacktrace>`
(gcc: linked from `libstdc++exp`, which `configure` or CMake finds) the
trace is a `std::stacktrace`, with function, file and line, and the library
name for a frame without debug information. Elsewhere (libc++, so macOS
for now) it is Boost.Stacktrace's addresses and exported names, with no
file and line; `--without-std-stacktrace` (CMake
`-DSKELETON_STD_STACKTRACE=OFF`) forces that on linux, so it can be tested.
Cost: the first `stacktrace()` in a process loads the debug information of
the libraries in it and keeps it (measured: +87 MB for the skeleton's debug
build and 0.4 s; later traces take under a millisecond), so a long-running
debug build that prints a trace pays that once. `Exception::capture_stacktrace(false)`,
or not asking for the text, avoids it. `libstdc++exp.a` is static and
exports its `__glibcxx_backtrace_*` functions from whatever links it, so
two libraries built by different gcc versions loaded into one python
would share the first copy; `-Wl,--exclude-libs,libstdc++exp.a` on the
library's own link line (put there by `configure`, in `STACKTRACE_LIBS`)
stops the export. There is no `addr2line` any more.

Why Boost.Serialization and Blitz
---------------------------------
Both were reviewed again on 2026-11-09, with measurements, and kept.
Reopen either question only for one of the causes listed here, so it
isn't argued again from nothing.

Serialization. What it has to do: graphs of `shared_ptr` with runtime
polymorphism; shared identity within one archive and none across
archives; a format chosen at run time (XML, binary, gzip) through the
polymorphic archives, so each `serialize()` is instantiated once; the
`weak_ptr` rule (keep it only if its target is in the archive, two
passes); the python pickle bridge and python subclasses inside the same
archive; private constructors (`friend`); Blitz arrays; class versions.
Nothing else does all of that without a rewrite of the framework and a
break of every archive written so far (cereal has no polymorphic archives
and no hook into how a `shared_ptr` is loaded). Archives are trusted input
(see above); a report such as CVE-2026-11460 (input validation, acknowledged,
no fix) is the kind of reason to keep saying so, not to change library.
What would reopen the question:
- Boost dropping or breaking the library with no fix in a release.
- The fork in `cxx_python_rules/lib/serialize_shared_ptr.h` failing on a new Boost in a way
  a small change can't repair.
- A real need for a format Boost can't write.
The exit: vendor the library (the Boost license allows it), or convert
the XML files of the last year with a script.

Reflection. When gcc 16 can be the minimum, a simple class can let
reflection write the member list (`claude_notes/reflection_serialize_probe.cc`
in the skeleton, a `serialize()` generated from the members that writes and
reads a Boost XML archive). A class qualifies when the members in
declaration order are exactly what `serialize` writes today, with the
`*_NVP_` names; no version checks; no split save/load. With the macros of
"Writing a serialized class" this is a change to the macro layer plus
deleting bodies, checked by the golden archives. Not scheduled.

Blitz. It stays: about 8,600 uses in geocal and framework, framework's
automatic differentiation on Blitz arrays, `.reference()` (arrays sharing
a memory block, which is how the numpy bridge works), and Fortran
(column-major) storage. It is frozen and builds clean with gcc 16 in C++26
mode. What would reopen the question:
- A compiler break that a patch in the conda package can't absorb.
- Arrays needing more than 2^31 elements along one dimension.
- A need for GPU or explicit SIMD.
- The standard gaining an owning array with arithmetic.
If it is reopened: prototype framework's `ArrayAd` first.

Threads
-------
What can be used from several threads at once:
- `serialize_write*` and `serialize_read*`: yes, on different threads. Each
  write has its own record of the objects in it for the `weak_ptr` rule
  (`weak_ptr_serialize_support.h`), per thread, and the archive base
  directory is per thread.
- The skeleton's `Exception`: copies can be used on any thread (copying
  can't throw; copies share the data, copy on write).
- Blitz arrays: copies share their memory with a reference count, which
  is atomic only if Blitz was built with `--enable-threadsafe`. Configure
  reports it ("Blitz thread safe" in its summary) and warns if not; then
  classes that copy Blitz arrays can't be used from several threads at
  once.
- The `Observer`/`Observable` classes (in the skeleton's `lib/`): no.
  Register, notify and destroy observers on one thread, and don't destroy
  an observer while it is being notified.
- The binding code in `nanobind/`: it relies on the GIL. The python
  modules it keeps (`<package>._nanobind_support` and numpy) are imported
  when the extension module is imported (`init_statics`), under the
  import lock, not at first use.

Free-threaded python (no GIL) is a goal for later, not supported now. What
is left for it:
- Build with nanobind's free-threaded support (CMake `FREE_THREADED`, and
  the matching setting in `nanobind.am`).
- Lock the type registry (`nanobind/type_registry.h`) while modules
  register their types at import; its one-time setup is already safe.
- `Observable::notify_update_do` is const but removes expired entries from
  its lists. Moving that to add/remove changes the bytes of archives
  rewritten after loading (they hold empty entries for observers outside
  the archive), so it was left; a mutex around the lists covers it.
- A mutex around `Observable`'s lists, and a decision on observers
  destroyed on another thread while being notified (the `weak_ptr` to an
  observer doesn't keep it alive).
- Classes with shared scratch space in the skeleton (`CalcRasterSample`,
  `BufferRasterSample`'s copy counter).
- Run the python tests on a free-threaded python (conda-forge
  `python-freethreading`).

Build
-----
Autotools: `cxx_python_rules.am` (C++ support code) and `nanobind/nanobind.am`
(the extension module), with `config/m4/ac_nanobind.m4` in configure. See
the comment at the top of `nanobind.am` for the variables to set.

`config/m4/ax_pkg_swig.m4`, `ax_swig_enable_cxx.m4` and `ax_swig_python.m4` are
unused here. They come with the shared `config/m4` directory; projects
whose bindings are still SWIG use them.

`nanobind/i_to_nanobind.py`, the one-time converter from SWIG `.i` files, is
kept for projects still converting (ECOSTRESS). geocal's bindings are
converted, and geocal no longer uses it.
