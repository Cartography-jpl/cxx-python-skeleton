# Code quality and modernization: a fresh look (2026-11-09)

Branch `modernize` at `634dbee` (after the third fix plan, T9). Read on frenchpeas. This is a summary, not a fix
plan: nothing in the code was changed.

## 1. Verdict

**The code this repository owns reads like C++ written today.** The core library, the rules library and the nanobind
bindings use C++23 where it helps, have no warnings under a strict flag set, and pass every check. A reviewer who
did not know the history would not guess that most of it was C++03 with SWIG a few weeks ago.

**It does not look like a project started today in four places**, and in each the cause is something older that the
code is tied to, not the way the code is written:

1. **Boost.Serialization** shapes every serialized class: macros, `friend class boost::serialization::access`, a
   `serialize` template defined in the `.cc` file and instantiated by hand.
2. **Blitz** is the array type of the whole API. It has had no release since 2019. The `mdspan` bridge isolates it
   well, at the price of one private-member access trick.
3. **The build and packaging**: autotools as the primary build, generated files in git, `setup.py`, no CI.
4. **`python/skeleton/swig_shelve.py`**, the oldest code in the repository, which has real defects (§4.1).

None of the four is a surprise, and the first two are plan-of-record choices that keep geocal's and framework's
archives and APIs working. So the answer to "does it conform to what we would expect today" is: yes for the code,
no for the foundations, and the foundations are a deliberate trade.

There is one item that is not about code and needs the maintainer: **the three license statements disagree**
(§4.2).

## 2. What was checked

| Check | Result |
|---|---|
| `script/check_all.sh build@build/pixi.toml` (gcc 15.3, Boost 1.90, python 3.13.15, nanobind 3.1.0), run today | build ok with no warnings (incremental build), `make check` ok (python: 246 passed, 1 xfailed), golden ok, format ok, lint ok (59 files), samples ok |
| Source read | All of `lib/` core headers, `cxx_python_rules/lib/`, `cxx_python_rules/nanobind/`, the python package, `configure.ac`, `CMakeLists.txt`; the samples, bindings and tests by sampling |
| Size | 99 C++ files, 10,165 lines (without the two upstream copies); 27 binding files; 12 C++ test files with 71 test cases; 154 python test functions |
| clang-tidy with a much wider check set than `.clang-tidy` (all of `modernize`, `cppcoreguidelines`, `readability`, `misc`, `cert`, `portability`, `concurrency`), as a probe | 3,158 distinct findings, nearly all taste (§6). Nothing new from `bugprone-*` or `performance-*`, which the project already runs |
| `ruff check` (0.16.6, its default rules; the repository sets none), `ruff format --check`, `mypy --disallow-untyped-defs` | 7 findings in `skeleton` and `tests`, 25 in `script/` and `cxx_python_rules/`; format clean; mypy clean |
| Two small experiments | `SQLiteShelf` behavior (§4.1); `std::stacktrace` with gcc 14 and gcc 15 across a shared library (§5.1) |

Not run today: the other scratch builds (gcc 14, clang, ASan, no-serialization, CMake), `make installcheck`, and
coverage. The fix plans record them as passing on 2026-11-07 and the code has not changed since.

## 3. Scorecard

| Area | State | Comment |
|---|---|---|
| Core library (`GenericObject`, `Printable`, `Exception`, `GenericObjectMap`, range checks) | Modern | Concepts, `std::format` with compile-time checked format strings, `std::source_location`, `std::formatter` for `Printable`, heterogeneous lookup, `[[nodiscard]]` where a result must be used |
| Rules library (`serialize_function`, `blitz_mdspan`, weak pointer support) | Modern, careful | RAII scopes, thread-local state instead of globals, `std::filesystem`, `std::ispanstream`, write errors reported with the file name and reason |
| nanobind support (`type_registry`, casters, `iostream.h`) | Modern, hard problems solved | The virtual-base registry and the forked `shared_ptr` caster are the most intricate code here; both are documented and tested |
| Bindings (`*_nb.cc`) | Modern, uniform | Hand-written, one pattern throughout. Some repetition (§5.3) |
| Serialization of classes | Dated by necessity | Boost's macro and friend style. Well tested: golden archives byte for byte |
| Arrays | Dated dependency, modern edge | Blitz inside, `mdspan` at the boundary. `raster_sample` is a good model for geocal |
| Observer | Sound, old design | The `this_obj` non-owning `shared_ptr` is kept on purpose (decision 5); per-class boilerplate (§5.2) |
| C++ tests | Good | Boost.Test; the important parts are covered, including error paths |
| Python tests | Good | Run against the build tree and the install, in parallel |
| Python package | Mixed | Typed and formatted; `swig_shelve.py` is the weak file |
| Tooling | Strong | clang-format, clang-tidy as errors, strict warnings on three compilers, sanitizers, golden files, API snapshot, one `check_all.sh` |
| Build and packaging | Dated | §4.3 |
| Repository hygiene | Mostly good | License conflict, duplicate README, a few leftovers (§4.2, §4.5) |

Numbers behind "modern" (without the two upstream copies): no `NULL`, no `std::endl`, `override` on every override
(clang-tidy enforces it), 34 `std::format` uses, every header `#pragma once`, 16 `NOLINT`, each with a reason. The
five raw `new` are all deliberate and commented (module statics that must outlive python, the Blitz memory block,
the registry). The `const_cast`s are each at a boundary with Blitz, numpy or Boost, or are the point of a test
sample, except `const_pointer` (§5.4).

## 4. Findings worth acting on

Ordered by value. "geocal" marks an item that applies there too.

### 4.1 `SQLiteShelf` and `read_shelve` (python, geocal and framework)

**Decided (maintainer, 2026-11-09): deprecate, don't fix.** Only the `.xml` and `.bin` forms are in use; the
sqlite shelve has not been used for some time and is kept in case something old still depends on it. Done the
same day: `SQLiteShelf` and the `file_name:key` form of `read_shelve`, `write_shelve` and `shelve_time_after`
give a `FutureWarning` that names the caller's line (first a `DeprecationWarning`; changed the same day, because
python shows that one only for code run as `__main__` and under pytest, and the point is that every remaining user
sees it); the docstrings say so and list the known problems below
as not being fixed; `test_sqlite_deprecated` checks the warning and that `.xml` and `.bin` give none. The existing
sqlite tests stay while the code does. geocal and framework are to start removing their `.db` uses now
(`serialization_blitz_plan.md`, "Notes for geocal and framework"). Removal is a later decision. The findings below are kept as the record.

`python/skeleton/swig_shelve.py` is a `MutableMapping` that does not keep the mapping contract. Run today against
the build tree:

| Call | Result |
|---|---|
| `SQLiteShelf("missing.db", "r")` | Creates `missing.db`. A read-only open of a file that isn't there should fail |
| `len(shelf)`, `list(shelf)`, `shelf.items()` | `RuntimeError: Not implemented yet` |
| `read_shelve("x.db")` (no `:key`) | `IndexError: list index out of range`, not a message about the name |

Also, from reading:
- "r" mode only blocks writes in python. The connection is opened read-write and `CREATE TABLE IF NOT EXISTS`
  runs. `sqlite3.connect("file:...?mode=ro", uri=True)` is the real read-only open.
- No `__enter__`/`__exit__`. `read_shelve` and `shelve_time_after` never close what they open and rely on `__del__`,
  which commits.
- `str(f).split(":")` breaks on any path with a second colon.
- Stale comments ("python 3 only", "needed by python 3, but not python 2"), `MutableMapping as DictMixin`, and the
  module alias `skelswig`.

The file is small (309 lines) and has a test file, so this is a contained cleanup. The `.sample` copy is generated
from it, so geocal and framework get the fix by copying.

### 4.2 Three license statements that disagree (maintainer)

**Decided (maintainer, 2026-11-09): `LICENSE` is right.** The software is copyrighted by Caltech and released for
use under the BSD 3-clause license in `LICENSE`. `COPYING` stays as it is, although it reads differently: JPL
required that notice at one point. `setup.py`'s "Apache 2.0" was simply wrong, copied from a repository released
under another license. Done: `python/pyproject.toml` now says `license = "BSD-3-Clause"`, with a comment giving
this reason. `AUTHORS` and the two files are otherwise untouched.

| File | Says |
|---|---|
| `LICENSE` | BSD 3-clause, Copyright 2021 Caltech |
| `COPYING` | "ALL RIGHTS RESERVED", commercial use must be negotiated, Copyright 2022 |
| `python/setup.py` | `license="Apache 2.0"` |

Also `AUTHORS` has one line naming a person who may not be the author of this code, and `setup.py` has version
`0.1.0` where `configure.ac` and `CMakeLists.txt` have `0.10`. I can't tell which license is right; whichever it
is, the other two should go or agree. A new project copied from this skeleton inherits the confusion.

### 4.3 Build and packaging

**Decided (maintainer, 2026-11-09): leave packaging alone; the project stays on autotools.** The table below is
kept as a description, not as work. CI stays deferred as before. One row was then done the same day at the maintainer's
request: `python/setup.py` is gone and its metadata is in `[project]` in `python/pyproject.toml` (version `0.10`,
as in `configure.ac`; `requires-python >= 3.13`; setuptools >= 77). The license field was first carried over
(`Apache-2.0`) and then corrected to `BSD-3-Clause` (§4.2). Checked: a normal and an editable `pip install
--prefix`, `make install` (which replaced the installed `skeleton-0.1.0` with `0.10`) and `make installcheck`
(247 passed, 1 xfailed). Seen while testing, not changed: the environment has no setuptools, so `make install`
has pip fetch it from PyPI into an isolated build environment each time; it needs the network.

What a project started today would have, and this one doesn't:

| Item | Today | Comment |
|---|---|---|
| CI | None; `script/check_all.sh` by hand | Already decided and deferred (D11). It is still the largest gap: every guarantee in §2 depends on someone running the script |
| Primary build | autotools, with `configure` (29,754 lines), `Makefile.in`, `aclocal.m4` and `config/*` in git | A new C++/python project would use CMake or meson with `scikit-build-core`. The CMake reference build here is already close to complete; it lacks only the python install. Staying on autotools is reasonable while geocal does |
| Python package metadata | `setup.py` plus a `pyproject.toml` with only `[build-system]` | Move name, version and license into `[project]` and delete `setup.py`. Small |
| pytest and ruff settings | `pytest.ini`; no ruff settings | Put both in `pyproject.toml`. With no `[tool.ruff]`, the lint result depends on the ruff version: 0.16.6 reports 7 findings in `skeleton` and `tests` (4 files opened without `with`, a `subprocess.run` without `check`) and 25 in `script/` and `cxx_python_rules/` (unused variables and imports among them) |
| Python lint in the check list | Not in `check_all.sh` | `ruff check` and `mypy` are documented as optional. Once the findings above are fixed, adding them costs nothing |
| `README` | `README` and `README.md` are the same file twice | automake's default strictness wants `README`, `NEWS`, `AUTHORS`, `ChangeLog`. `AM_INIT_AUTOMAKE([foreign tar-pax])` removes the need, and then `README`, the empty `ChangeLog`, the one-line `NEWS` and the generic `INSTALL` can go |

### 4.4 `init_*` functions have no header

`lib/skeleton_nb_module.cc` declares the 21 `init_<name>(nb::module_&)` functions by hand, and each `*_nb.cc`
defines one without having seen a declaration. A mismatch in the signature would be a link error at best. A
`skeleton_nb_init.h` with the 21 declarations, included by the module file and by each binding file, lets the
compiler check them. (clang-tidy's `misc-use-internal-linkage` points at the same thing 25 times.)

### 4.5 Small leftovers

- **Debug lines in tests**: `if(false) std::cerr << d1 << d2;` in `generic_object_map_test.cc` (4 places) and
  `blitz_array_serialize_support_test.cc` (1).
- **SWIG-era names** (**done**, `serialization_blitz_plan.md` E8, 2026-11-09; API breaks were allowed) that the
  2026-11-06 rename left: `lib/iostream_swig.{h,cc}`, `iostream_swig_nb.cc`,
  `iostream_swig_test.py`, `swig_shelve.py` and its test, `cxx_python_rules/all.py` ("kept from the SWIG bindings").
  If `swig_shelve` is kept because geocal and framework import it by that name, a line saying so in the file would
  stop the next reader from asking. The `SwigDirector_` class names inside archives must stay.
- **`config/m4/ax_pkg_swig.m4`, `ax_swig_enable_cxx.m4`, `ax_swig_python.m4`** are unused here now; they come with
  the shared m4 subtree. (Left in place on purpose, noted in the README: E8 step 5.)
- **`script/setup_skeleton.sh`** puts the same `site-packages` directory on `PYTHONPATH` twice.
- **`IostreamSwig::read`** could be `const`.

## 5. Design points, optional

None of these is wrong. Each is where a design from scratch would likely differ, with my view on whether to act.

### 5.1 The stack trace code could be `std::stacktrace` now (done in `serialization_blitz_plan.md` E7, 2026-11-09)

`skeleton_exception.cc` spends about 130 lines on reading ELF headers, `dladdr`, and running `addr2line` through
`popen`, because Boost.Stacktrace's own backend gives wrong answers for shared libraries. The class comment says
`std::stacktrace` was not used because gcc 14 needs `-lstdc++exp`.

**What was tried (2026-11-09).** All with `-std=c++23 -g -O2 -lstdc++exp`:

| Test | Result |
|---|---|
| A function in a shared library captures the trace, called from a program; gcc 14.4 and gcc 15.3 | Function, file and line for every frame of ours |
| The same with clang 22 and gcc's libstdc++ (the `build-clang` setup) | Works |
| Inside python: a python subclass of `DirectorExample` whose `func` calls (through `ctypes`) a small library that captures and prints the trace, so the stack runs through `_bindings.so`, `libskeleton.so`, python and libffi | Works; frames in all of them resolved, with file and line where there is debug information |

Measured in that last test, against the present code (`skeleton.Exception("x").stacktrace()` at the same place;
debug build, libraries of 26 and 37 MB; rough numbers, the machine was busy):

| | `std::stacktrace` | Present code (`addr2line`) |
|---|---|---|
| First trace as text | 1.4 s | 2.6 s |
| Each later one | 0.2 ms | 2.0 s (a new `addr2line` process per module each time) |
| Memory | +92 MB in the process, kept until it exits | +1 MB (the work is in the child process) |
| Capture (what every `Exception` pays) | about the same: 2 microseconds in C++ | |
| Needs at run time | nothing | `addr2line` at the path `configure` found |

**Reasons not to simply switch:**

1. **macOS.** libc++ has no `<stacktrace>`: the patch has been in review since 2025 and is not in LLVM 22.
   `afids-conda-package` has `Manifest_osx.yml` and `pixi-osx`, so a mac build matters. The switch therefore can't
   delete Boost.Stacktrace; it becomes "`std::stacktrace` where `__cpp_lib_stacktrace` is defined, otherwise
   Boost.Stacktrace as now". That is still simpler than today (the ELF, `dladdr` and `popen` code goes, and that
   code is linux-only anyway), but it is two paths, not one.
2. **Memory.** libstdc++ reads the debug information of every module in the trace into the process and keeps it.
   92 MB here; for geocal or framework built with `-g` it will be several times that, once, the first time a trace
   is turned into text. Nothing is paid by a build without debug information, or by a process that never asks for
   the text. A long-running debug process that prints one trace pays it for the rest of its life.
3. **`-lstdc++exp` is a static library with exported symbols.** Linking it into `libskeleton.so` exports 21
   `__glibcxx_backtrace_*` functions. If geocal and framework each carry a copy built by different gcc versions
   and are loaded into one python, the first copy wins for both, and this "experimental" library promises no
   compatibility between versions. `-Wl,--exclude-libs,libstdc++exp.a` hides them (checked: 0 exported). It has
   to be in the link line of every library that uses it, in autotools and in CMake.
4. **The names are sometimes shorter.** With debug information libstdc++ prints the name from it, which for some
   functions is the bare name (`func at director_example_nb.cc:19`, where the present code prints the class and
   arguments). File and line are right, so this is cosmetic, but tests that look for a qualified name need a look.
5. **Small ones.** `configure` needs a link test for `-lstdc++exp`. A `stacktrace_entry` can't be rebuilt from an
   address, so `Exception` keeps a `std::stacktrace` rather than `std::vector<void*>`; it is behind the shared
   `Data`, which can hold it through a pointer so the header doesn't need `<stacktrace>`. The line format is
   nearly the same (`   0# name at file:line`).

**View.** Worth doing, as a two-path change with `--exclude-libs`, and before geocal copies the present code: it
removes a `popen` of a configure-time path from the library, makes repeated traces free, and works where
`addr2line` isn't installed. The memory point is the one real cost, and it falls only on debug builds that ask for
a trace. **Planned (maintainer, 2026-11-09): `serialization_blitz_plan.md` E7**, with the Boost.Stacktrace
fallback for macOS (wanted where it isn't expensive, not required).

### 5.2 `Observable` asks every class for the same two overrides

`Observable<T>::add_observer` and `remove_observer` are pure virtual, and each observed class writes

```c++
void add_observer(Observer<CameraLike>& Obs) override { add_observer_do(Obs, *this); }
void remove_observer(Observer<CameraLike>& Obs) override { remove_observer_do(Obs, *this); }
```

`Observable<T>` already knows that only `T` derives from it (private constructor, `friend T`), so the base could
supply these itself with `static_cast<T&>(*this)`, as long as `Observable<T>` is a non-virtual base of `T` (it is
in the samples). The functions could stay virtual for a class that needs something else. This removes two members
from each of geocal's and framework's observable classes. But the header is a copy of framework's on purpose, so
change it only as a change to all three. Low priority.

### 5.3 Repetition in the bindings

Almost every class block ends with

```c++
cxx_python_rules_nb::printable(c);
cxx_python_rules_nb::pickle_serialization(c);
cxx_python_rules_nb::register_type<T>();
```

and docstrings are looked up by strings (`docs("Skeleton::DirectorExample")`, `doc("value_to_add")`).
`test_every_class_registered` catches a forgotten `register_type`. Nothing catches a misspelled docstring name: the
lookup returns `""`. A rough count on the built module: of 331 public classes, members and functions, about 177
have no docstring text. Most of those are sample members with no doxygen comment in the header, which is fine for
samples, but a typo would hide among them. Two cheap options: have `doc()` record misses and a test compare them
with an allowed list; or leave it for the samples and add the check in geocal, where the docstrings matter.
A `bind_generic<T>(m, "Name")` helper that makes the class and does the three calls would shorten every block; for
geocal the converter writes these lines, so the gain is mostly here.

### 5.4 Smaller API points

- **`const_pointer(const T&)`** (`null_deleter.h`) returns `std::shared_ptr<T>`, not `<const T>`: it removes
  `const` silently. The comment says callers need it. Worth checking in geocal whether they still do.
- **`to_blitz` has no form for `mdspan<const T>`**, so `MemoryRasterSample::write_from` needs a `const_cast`.
  Blitz has no array of const elements, so the cast has to live somewhere; a `to_blitz_const` returning
  `const blitz::Array<T, N>` would put it in one place instead of in each caller.
- **Nine `serialize_*` functions** named by combination (`_binary`, `_generic`, `_string`). From scratch this would
  be `write(obj, format)` and `read<T>(source, format)`. The names are the python API and geocal's, so leave them.
- **In-memory archives are `std::string`**. `std::span<const std::byte>` is the modern type for bytes; Boost's
  archives want a `char` stream, so `std::string` is the practical choice.
- **Process-wide switches**: `Exception::capture_stacktrace`, `skip_weak_ptr_handling`, `director_hook()`. The
  first two are atomic and the third is set once at import, so they are safe; `skip_weak_ptr_handling` changes
  what every thread's next write does, which the header could say.
- **Non-private data**: `Observable`'s lists, `CacheInvalidatedObserver::cache_valid` and
  `CalcRasterSample::data` are `protected` data. The first is needed by the serialization macro; the other two
  mirror geocal and framework.
- **`int` for sizes and indices** throughout the API (`number_line()`, `number_observer()`). This follows Blitz;
  `raster_sample` shows the right way to cross to `std::ptrdiff_t`.

### 5.5 Waiting on something else

| Item | Waits for |
|---|---|
| `std::mdspan` instead of the Kokkos package | gcc 16 as the minimum; a one-file change (`cxx_python_rules_mdspan.h`), already prepared |
| Range formatting | gcc 15 as the minimum (decision 22) |
| C++20 modules | Not worth it with autotools and these compilers. No action |
| Replacing Blitz | A project-level decision for geocal and framework. The bridge means new interfaces can take `mdspan` now, so the dependency shrinks from the outside in |
| Replacing Boost.Serialization | See `serialization_options.md`. The golden archives are what make any change here safe |
| The upstream copies (`gc_shared_ptr.h`, `serialize_shared_ptr.h`) | nanobind and Boost. `gc_shared_ptr.h` has a `static_assert` on the nanobind version, which is the right guard. `serialize_shared_ptr.h` is the one file still in pre-C++11 style (`typedef`, `BOOST_STATIC_ASSERT`, mpl), kept that way to diff against Boost |
| Free-threaded python | D9, later |

## 6. Checked and not recommended

The wide clang-tidy probe, 3,158 distinct findings, by check:

| Check | Count | View |
|---|---|---|
| `readability-identifier-length` | 860 | Taste. Short names (`m`, `c`, `i`, `os`) are the house style and fine in small scopes |
| `misc-include-cleaner` | 693 | Include what you use. Mostly bindings reaching nanobind through the one rules header, which is the documented rule. Already declined |
| `modernize-use-trailing-return-type` | 428 | Taste |
| `readability-braces-around-statements` | 209 | House style, set in `.clang-format` |
| `misc-const-correctness` | 160 | 122 in tests. Declined as D18 |
| magic numbers | 145 | 126 in tests |
| `misc-use-internal-linkage` | 107 | 81 are Boost.Test's generated functions; the 25 real ones are §4.4 |
| unchecked container access | 79 | 50 in tests; the library's are index loops over fixed ranks |
| `google-build-using-namespace` | 75 | `using namespace Skeleton;` in `.cc` files only. No header has one at global scope |
| `misc-multiple-inheritance` | 55 | The design: `Printable`, `Observable`, virtual `GenericObject` |
| `portability-avoid-pragma-once` | 38 | `#pragma once` is the right choice |
| everything else | 259 | Looked at one by one: the items in §4.4, §4.5 and §5.4, and otherwise taste or deliberate test code (`throw 1;`) |

Also not recommended, as before: `std::expected` (the library reports errors by exception, and python needs
exceptions), `std::print` (the stream interface is the point of `Printable`), `final` on the samples, and a change
of test framework (Boost.Test is already a dependency through Boost).

Deducing `this` (C++23, gcc 14 has it) could turn `Printable<T>` into a non-template. It would change the base
class of every printable class and the type registry's view of them, for no gain a user would see. No.

(Confirmed 2026-11-30, reviewed again in geocal: deducing `this` deduces the static type, so it can't replace the
virtual `print`, and the type registry uses `typeid` through `GenericObject`, not the template. If a non-template
form is ever wanted, fold printing into `GenericObject` instead, bundled with another edit of the whole hierarchy.
The one cost of the template, a class with two `Printable` bases, geocal fixes per class with `using` declarations
and an `operator<<`; see `implementation_plan.md` §11.)

## 7. Suggested order, if any of this is taken up

| # | Item | Size | Who decides |
|---|---|---|---|
| 1 | License, version number (§4.2) | Done 2026-11-09: `LICENSE` (BSD 3-clause) is right, `COPYING` stays; version `0.10` | - |
| 2 | `SQLiteShelf` and `read_shelve` (§4.1) | Done 2026-11-09: deprecated, not fixed | geocal and framework copy the file |
| 3 | Packaging (§4.3) | `setup.py` → `pyproject.toml` done 2026-11-09; the rest not doing (stays on autotools) | - |
| 4 | `skeleton_nb_init.h`; test leftovers; the remaining SWIG names or a note on why they stay (§4.4, §4.5) | An hour or two | Names: maintainer |
| 5 | `std::stacktrace` (§5.1) | Spike done 2026-11-09; the switch is about a day, with the costs listed there | Maintainer, before geocal copies the present code |
| 6 | CI (deferred, D11) | At JPL | - |
| 7 | `Observable` defaults, binding helper, docstring check (§5.2, §5.3) | Small each | With framework and geocal |

## 8. Notes for geocal

| Item | What geocal does |
|---|---|
| §4.1 | The sqlite shelve is deprecated (2026-11-09), not fixed. Take `swig_shelve.py` from the samples; first search the project and its scripts for `SQLiteShelf` and `:key` shelve names, since each use now warns. geocal also has `sqlite_shelf.py` and `job_database.py`: check whether they use this class |
| §4.2 | Check the license in geocal's and framework's `setup.py`/`pyproject.toml` against their `LICENSE` file: the skeleton's said Apache 2.0, copied from another repository, where `LICENSE` is BSD 3-clause. `COPYING` (the JPL copyright notice) stays next to `LICENSE` on purpose |
| §4.3 | `python/setup.py` replaced by `[project]` in `pyproject.toml` (2026-11-09). geocal and framework can do the same; check whether `make install` there also needs the network for setuptools. The build stays on autotools |
| §5.1 | Decide on `std::stacktrace` before copying `Exception`'s stack trace code; §5.1 has the measurements and the costs (macOS has none, memory in debug builds, `--exclude-libs`) |
| §5.3 | With real docstrings, a test for misspelled `doc("...")` names is worth having |
| §5.4 | Look at the callers of `const_pointer` |

## 9. Boost.Serialization and Blitz: are they still the right choices? (added 2026-11-09; the actions are done in `serialization_blitz_plan.md` E0 to E4 and E9, except E5, the Blitz package, in the other repository)

Asked after the review: both were kept by earlier decisions (`serialization_options.md`, `modernization_ideas.md`
§3 and §10). Short answer: **yes to both, and the case is stronger than "nothing better exists"**, because the two
costs people usually fear, compile time and breaking with new compilers, turn out to be small when measured. What
can be improved is not the choice but how exposed the code is to it.

### 9.1 What was measured today

| Question | Result |
|---|---|
| Do they still build with the newest toolchain? | A throwaway environment with conda-forge **gcc 16.2, Boost 1.92, Blitz 1.0.2**: the whole C++ library and its tests compiled with `-std=c++26` and the main warning flags, **0 warnings, 71 test cases pass**, the golden archives included. (C++ only; the python module was not built there.) |
| Is compile time a real cost? | No. In the `build` directory (gcc 15, debug flags), a file that uses neither takes 2.0 s; with serialization 2.3 to 4.5 s; the Blitz serialization file, the worst, 8.4 s; a binding file 5 to 7 s |
| Can the per-class boilerplate go away without leaving Boost? | Yes, with C++26 reflection, which gcc 16 has (`-freflection`). `claude_notes/reflection_serialize_probe.cc`: a 12-line helper writes the `serialize()` body for any class from its members, with the element names the `SKELETON_NVP_` convention gives (member name without the trailing `_`), in declaration order. It wrote and read back a Boost XML archive, private members included |

### 9.2 Boost.Serialization

**Still right.** What the projects need is unchanged: graphs of polymorphic objects with shared identity, a format
chosen at run time, the "keep a `weak_ptr` only if its target is in the archive" rule, a hook for python
subclasses, XML files from the last year that must still load, and about 480 files of `serialize()` in geocal and
framework. The field has not moved: cereal, the only close alternative, has had no release since 1.3.2 (2022) and
has no run-time archive choice; everything newer (glaze, reflect-cpp) serializes trees of values, not graphs. A
switch would cost a format break and a rewrite, and buy nothing a user would notice.

Two things to know about its health. It is maintained thinly: a low-severity input validation report
(CVE-2026-11460) was acknowledged and postponed, and has no fix. That fits the rule already written down here,
that archives are trusted input. And the one fragile piece is ours, the fork in `serialize_shared_ptr.h`; it works
with Boost 1.90 and with 1.92 (both run today).

Suggestions, in order of value:

1. **A newest-toolchain canary build.** Add a scratch build with the newest gcc and Boost conda-forge has
   (today 16.2 and 1.92) to the `check_all.sh` list. It is the early warning for both dependencies and for the
   `serialize_shared_ptr.h` fork, and today's run shows it starts green.
2. **Keep Boost's name out of class code.** Class code names Boost directly in three patterns: `friend class
   boost::serialization::access` (23 places here), `BOOST_SERIALIZATION_BASE_OBJECT_NVP` (11) and
   `boost::serialization::split_member` (3). Everything else already goes through `SKELETON_*` macros. Three more
   macros (for example `SKELETON_SERIALIZABLE` for the friend line and the declaration) would make the macro layer
   the only place that knows the engine. That changes no archive, makes the classes read cleaner, and means a
   later change of engine, or of how bodies are written, touches one header. geocal and framework can do it with a
   script.
3. **Plan for reflection, don't wait on a new library.** When gcc 16 can be the minimum, simple classes can drop
   their hand-written member lists (probe above), keeping Boost as the engine and the archive format. Limits:
   the declaration order must match the order an existing class writes; base classes, versioned loads and split
   save/load stay by hand. Nothing to do now except item 2, which makes it a local change later.
4. **Know the exit.** If Boost.Serialization were ever dropped or broke for good, it can be vendored (Boost
   license, one small compiled library), and the long-lived files are XML, which a script can convert. So the worst
   case is bounded, and there is no reason to pay for it in advance.

### 9.3 Blitz

**Still right, for a different reason.** Blitz is not maintained (last release 1.0.2, October 2019, written for
C++98), but it is frozen rather than failing: it builds clean in C++26 mode with gcc 16. Against that stand about
8,600 uses in geocal and framework, framework's automatic differentiation built on it, 1,300 `.reference()`
rebinds that no other library has an equivalent for, and Fortran-order arrays. xtensor is still the only library
close in spirit; it is alive (0.27.1 in 2026), but its python bridge is for pybind11, not nanobind, and its future
is no more certain than a frozen Blitz. `std::mdspan` is a view, not an array library, and the owning `mdarray`
did not make C++26. Replacing Blitz would be the largest change in either project, for no new capability.

Suggestions:

1. **Treat Blitz as code the projects own, as a package, which is what `afids-conda-package/libblitz` already
   is** (revised the same day, after reading that repository). It is conda-forge's recipe at build number 1000
   with one patch (`fix-gcc-warnings.patch`), built into `afids-conda-channel`. That is the right form. Not the
   source in each build tree, and not in `cxx_python_rules/`: geocal, framework and the skeleton can be loaded
   into one python process and pass arrays to each other, so they must share one Blitz; Blitz's configuration
   header is generated by its own configure; and `cxx_python_rules/` is copied between projects by hand. What I
   would change is small:
   - **Patches only for building, never for the API.** I first suggested a patch adding a public way to give an
     array a memory block, to replace the private member access in `blitz_mdspan.cc`. I withdraw that: code that
     needs a patched Blitz no longer builds against conda-forge's, which the skeleton's environments and
     `Manifest_linux.yml` use. The access trick is ugly but works with any 1.0.2. Good patches are the kind there
     is one of now: warnings, a `blitz/llvm/bzconfig.h` so clang needs no shim, and later whatever a new compiler
     breaks.
   - **A real test in the recipe.** Its tests only check that files exist. Add one that compiles and runs a small
     program with the current compilers and `-std=c++23 -Wall -Werror`, so a toolchain change that breaks Blitz
     fails when the package is built, not later in geocal.
   - **Use it, or know that you don't.** `Manifest_linux.yml` lists conda-forge's build (`h9c3ff4c_3`), not the
     local `_1000`, and the skeleton's `pixi.toml` takes conda-forge's too. Both builds are the same source and both
     are thread safe (`BZ_THREADSAFE 1`; my earlier "thread safety on by default" point was already true), so
     nothing is wrong today. But the patched package only protects what is built against it.
   - **framework has a third copy**: `thirdparty/blitz/blitz-7bcf9cf.tar.gz`, built when no Blitz is found. When
     framework is modernized, point it at the package and keep the tarball only as a fallback, or drop it.
   - If the patches grow past a few, move them to a fork (a branch on top of tag 1.0.2) and point the recipe's
     `source` at it. Not needed yet.
2. **Make the direction a rule: Blitz inside, `mdspan` at interfaces.** New or changed signatures that pass a
   buffer take an `mdspan` (`raster_sample` is the model); Blitz stays for the arithmetic. This needs no migration,
   and each such signature is one less place a future array change would touch.
3. **The same canary build** as in 9.2.
4. **Write down what would reopen the question**, so it isn't argued again without cause: a compiler break that
   the patch set can't absorb; arrays needing more than 2^31 elements along one dimension (Blitz extents are
   `int`); a need for GPU or explicit SIMD; or the standard gaining an owning array with arithmetic. If it is ever
   reopened, prototype framework's `ArrayAd` first, as `modernization_ideas.md` says.

Sources for the outside facts: gcc 16.1 release notes (reflection), the Blitz and cereal release pages, xtensor's
changelog, and the CVE-2026-11460 advisory.
