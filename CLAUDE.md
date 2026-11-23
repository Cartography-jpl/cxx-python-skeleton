# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Current work: modernization (read first)

A modernization of this repository is in progress. It rehearses the steps planned for geocal (and later framework):
C++20 (now C++23), Boost → std, `std::shared_ptr`, and replacing SWIG with nanobind.
- **Plan of record and handoff notes: `claude_notes/implementation_plan.md`.** Start with its §0 ("Handoff: where
  to pick up"), which has the current status, the progress log, the next step, and the locations of related repos
  and build areas. Update the progress log there as steps complete.
- **Working on geocal (or framework) and reviewing this repository?** §0 of that plan has a "Notes for geocal"
  table of fixes found here that geocal should also make (e.g. `python-install` uninstall-before-install, the
  `"blah"` printing bug). Check each one against geocal and apply it there or record why not.
- Work on the **`modernize`** branch. Don't modify `master`.
- **Stage changes with `git add`; never commit or push.** The maintainer reviews and commits.
- Don't `git subtree push` to `cxx-python-rules-repo`; this repo's `cxx_python_rules/` is allowed to drift from it.
- Phases S4–S6 are done: the bindings are nanobind now (SWIG was removed in S6.6). S7 (C++23, minimum still gcc 14;
  an `mdspan` sample for raw pointer plus size interfaces) is done too, see the plan. Use only library features gcc 14
  has (no range formatting; for mdspan use `Skeleton::md`, which is `std::mdspan` with gcc 16 and the Kokkos package
  otherwise, so only what both have: no `md::submdspan`, see `cxx_python_rules_mdspan.h`).
- Renamed 2026-11-06 from the SWIG-era names (plan §0 "Naming"): repository `swig-rules-skeleton` →
  `cxx-python-skeleton`, `swig_rules/` → `cxx_python_rules/` (upstream `swig-rules` → `cxx-python-rules`), python
  package `skeleton_swig._swig_wrap` → `skeleton_cxx._bindings`. On 2026-11-09 the last SWIG names went too:
  `skeleton.swig_shelve` → `skeleton.cxx_shelve`, `IostreamSwig` → `IostreamSample`, `skeleton_cxx.all` removed (import
  from `skeleton_cxx`). Older notes in `claude_notes/` use the old names. The
  local checkouts and scratch build directories were renamed to match (paths below).
- Code work starts only when the maintainer says so.
- The second code review (`claude_notes/code_review_2026-11-07.md`) and its fix plan
  (`claude_notes/code_review_2026-11-07_fix_plan.md`, phases F0–F10, progress log at its end) followed S7. CI is
  now planned as a local script run by hand, `script/ci_local.sh`, not written yet (`claude_notes/local_ci.md`; it replaces
  the JPL runner of that plan).
- A third review (`claude_notes/code_review_2026-11-07_third.md`) found five bugs at the boundaries (python file
  errors dropped, archive write errors lost or a gzip hang, python minimum, drifted samples, star import). Its fix
  plan (`claude_notes/code_review_2026-11-07_third_fix_plan.md`, phases T0–T9, progress log at its end) is done
  (2026-11-07).
- A fresh review on 2026-11-09 (`claude_notes/code_review_2026-11-09_fresh_look.md`) confirmed keeping
  Boost.Serialization and Blitz. Its plan, `claude_notes/serialization_blitz_plan.md` (phases E0–E9: builds at the
  minimum and the newest toolchain, macros that keep Boost's name out of class code, the decisions written down,
  `std::stacktrace` with a fallback, the last SWIG names), is being executed (2026-11-09, maintainer: "execute the plan",
  committing as it goes for this plan only, for the maintainer to review as a block; decisions D19–D30 taken as the plan
  recommends); progress log at its end. E5 (the Blitz package, in `../afids-conda-package`) is done in that repository's working tree, untested as a recipe build.
- The sqlite shelve (`SQLiteShelf`, `file:key` names) is deprecated (2026-11-09) and gives a `FutureWarning`; use
  `.xml` or `.bin`. Don't fix it and don't add uses. The build stays on autotools (maintainer, 2026-11-09); `python/setup.py` was
  replaced by `[project]` in `python/pyproject.toml` the same day.

## What this repo is

This is a skeleton/example repository demonstrating use of the
[cxx-python-rules](https://github.jpl.nasa.gov/Cartography/cxx-python-rules) subtree — a shared, reusable set of
autoconf/automake rules and (since S6) nanobind support code for wrapping C++ in Python. The `cxx_python_rules/` directory
is *not* standalone code owned by this repo; it's pulled in from the separate `cxx-python-rules` repository via
`git subtree` and is meant to be included in a larger C++/Python project (e.g. the `geocal` repository, a
"full" example of this pattern). The rest of the repo (`lib/`, `python/`) is sample/test code showing the
pattern in use, and is expected to be deleted/replaced when this skeleton is used to bootstrap a new project.

## Build system

Autotools (autoconf/automake) is the primary build. A small CMake reference build (`CMakeLists.txt`: library,
python module, tests) exists as an example for CMake projects such as framework. Its options match configure's:
`-DSKELETON_SANITIZERS=ON` (or a list; configure it in `env/asan`), `-DSKELETON_COVERAGE=ON` with the target
`coverage`, `-DSKELETON_WERROR=ON`, `-DSKELETON_STD_STACKTRACE=OFF`; `-DCMAKE_BUILD_TYPE=Debug` gives
`_GLIBCXX_ASSERTIONS`, `-DBZ_DEBUG` and `-Og`.

The CMake build also has a pip build (`pyproject.toml` at the top, scikit-build-core; `framework_prototype_plan.md`
P10). Both install one layout, everything in the python package: `skeleton/`, and `skeleton_cxx/` with the
modules, `lib/libskeleton.so` and the C++ SDK (`include/skeleton/`, `lib/cmake/skeleton/`; components `python`
and `sdk`, `-DSKELETON_INSTALL_SDK=OFF` or `-C install.components=python` without the SDK). A downstream CMake
build gets `skeleton_DIR` from `python -m skeleton --cmakedir` (`skeleton.get_cmake_dir()`), or, built with
scikit-build-core, needs no hint (the `cmake.prefix` entry point). Data files are in `skeleton/data/`, found by
`skeleton.data_path()` (`$SKELETON_DATA_DIR` overrides).

```sh
pip install --no-deps --no-build-isolation --ignore-installed --prefix <p> -C build-dir=<dir> .
cmake --install <cmake build> --prefix $CONDA_PREFIX   # the same files in site-packages, with a dist-info
```

- `--ignore-installed`: without it, `pip install --prefix` uninstalls a `skeleton` from the environment.
- A plain `cmake --install` writes `skeleton-<version>.dist-info` (`cmake/write_dist_info.cmake.in`), so `pip show
  skeleton` and `pip uninstall skeleton` work. `pip install .` reusing a ctest build directory (`-C build-dir=`)
  reconfigures it (`Release`, `SKBUILD`) and rebuilds everything; install from the tested build with `cmake
  --install` instead (decision 26 in `implementation_plan.md`).
- A second `pip install` with the same `build-dir`: 6.5 s with nothing changed (configure check, wheel, install),
  6.9 s after touching a library `.cc`, 7.6 s after touching a binding `.cc` (rifle, -j by default).
- The modules' RPATH is `$ORIGIN/lib`, ahead of conda's `$CONDA_PREFIX/lib`, so the package's `libskeleton.so` is
  loaded even with an old one in the environment's `lib/`. A downstream module without an RPATH to
  `skeleton_cxx/lib` works after `import skeleton` (the library is loaded by then), not alone.

```sh
./bootstrap                 # regenerate configure/Makefile.in from .am/.ac files (autoreconf)
./configure                 # standard autotools configure
make                         # build the C++ library and the nanobind python extension module
make check                   # C++ unit tests, then the python tests against the build tree (no install needed)
make skeleton-check           # C++-only unit tests (faster loop)
make installcheck             # the python tests against the installed package
make golden-check             # the golden archive generator writes unit_test_data/golden byte for byte
script/check_all.sh DIR[@MANIFEST]...   # build (no warnings), check, golden-check, format-check, lint; summary
```

Useful `configure` options:
- `--without-python-bindings` — build only the C++ library and its tests (also automatic without nanobind).
- `--without-documentation` — skip doxygen (the python docstrings then come out empty; they are generated from the
  doxygen XML of the headers by `cxx_python_rules/nanobind/doxy2nanobind.py`).
- `--without-boost-serialization` — disable boost-serialization support code. This builds only the C++ library and
  its tests (the python extension needs serialization for pickling, so it isn't built).
- `--enable-sanitizers[=LIST]` — build with AddressSanitizer and UndefinedBehaviorSanitizer (or the ones in LIST,
  e.g. `address`). `make check` sets the sanitizer options (`script/lsan.supp` has the one accepted Boost leak,
  `script/ubsan.supp` is for third-party findings) and preloads the runtimes for the python tests. On frenchpeas,
  configure it in the `build-rpath` environment (conda's compiler activation); in the plain `build` environment the
  sanitizer runtime links against the host's libraries. The scratch build is `build-asan`. With the undefined
  sanitizer, configure leaves out Blitz's bounds checks (`-DBZ_DEBUG`): gcc takes over half an hour on the Blitz
  serialization with both.
- `--without-std-stacktrace` — `Exception::stacktrace()` uses Boost.Stacktrace (addresses and exported names, no file
  and line) instead of `std::stacktrace`. The fallback for platforms without `<stacktrace>` (macOS); configure picks it
  by itself there. The scratch build for it is `build-nostdtrace`.
- `--without-std-mdspan` — `md` is the Kokkos mdspan package even where the compiler has `std::mdspan` (gcc 16;
  configure picks `std::mdspan` there by itself, and records it as `CXX_PYTHON_RULES_STD_MDSPAN` in the installed
  `skeleton_config.h`). CMake: `-DSKELETON_STD_MDSPAN=OFF`.
- `--enable-coverage` — `-O0 -g --coverage`, for `make coverage` (then `make install`, `make coverage`; report
  in `coverage/`).
- `--enable-debug` — debug flags (conda's `DEBUG_*FLAGS` in an env with its compiler activation, without
  `-DNDEBUG`), `-DBZ_DEBUG` (Blitz bounds checks) and `-D_GLIBCXX_ASSERTIONS` (libstdc++ bounds and precondition
  checks).
- `--enable-python-editable-mode` — `make install` installs the pure python code in `python/` as an editable pip
  install (`pip install -e`) instead of copying it. Can also be selected for one run with
  `make install PYTHON_EDITABLE_MODE=t` (use `PYTHON_EDITABLE_MODE=` to force a normal install when configure enabled
  it). The extension modules (`.so`) are always a full install. The source tree must stay in place.

Building requires: python >= 3.13 (checked by configure), boost (>=1.84), blitz, nanobind (found through the configured
python, `config/m4/ac_nanobind.m4`),
mdspan (conda-forge `mdspan`, pinned snapshot) and doxygen for the docstrings. `configure` (via `AFIDS_PYTHON`,
`config/m4/afids_python.m4`) also requires numpy, scipy, matplotlib, sphinx, and sqlite3 to be importable by the
configured Python, plus a `pytest`/`py.test` program on `PATH`. A pixi-based dev environment is provided at
`env/linux/pixi.toml` as a convenient way to get a working toolchain.

### Python version compatibility note

`config/m4/ac_python.m4`, `config/m4/ac_python_module_with_version.m4`, and `config/m4/afids_python.m4` used
to shell out to `distutils` (version comparison, `sysconfig`, numpy include dirs) — this breaks entirely on
Python >=3.12, which removed `distutils` from the stdlib. These were rewritten to use `sys.version_info`
(interpreter version check), `packaging.version.Version` (third-party module version checks — the actual
PEP 440-compliant replacement for `distutils.version.LooseVersion`), stdlib `sysconfig.get_path(...)`
(replacing `distutils.sysconfig.get_python_lib(...)`), and `numpy.get_include()` (replacing
`numpy.distutils.misc_util.get_numpy_include_dirs()`). `config/m4/ac_python_pytest.m4` was also updated to
look for `pytest` before falling back to the old `py.test` script name, since pytest >=6 no longer installs
`py.test`. `packaging` is now a required dependency for running `configure`; it's declared in
`env/linux/pixi.toml`. These `config/m4/*.m4` files are themselves a `git subtree` from a separate shared
repo (`general-autoconf`, remote `autoconf-repo`) — after editing them, re-run `./bootstrap` to regenerate
`configure`/`aclocal.m4`, and consider pushing the fix upstream via `git subtree push --prefix config/m4
autoconf-repo master` since other projects built on the same macros hit the identical distutils breakage.

After configure, `source script/setup_skeleton.sh` (generated from `script/setup_skeleton.sh.in`) sets
`PYTHONPATH`/`PATH`/`SKELETONTOP` so the built library and python bindings are importable — this is done
automatically by the test scripts below but is needed if running things manually.

### Machines and paths

Work happens on two machines with different paths: `rifle` (work) and `frenchpeas` (home). Tell them apart by
`hostname`, or just check which path exists, since only one is valid on each machine. Paths in `claude_notes/` were
mostly written on rifle; the full mapping (this repo, scratch builds, geocal, framework and their builds) is in the
Locations table in §0 of `claude_notes/implementation_plan.md`.

| | rifle | frenchpeas |
|---|---|---|
| This repo | `/home/smyth/Local/cxx-python-skeleton` | `/data2/smythdata/cxx-python-skeleton` |
| Scratch build | `/home/smyth/Local/cxx-python-skeleton-build/build-pixi` | `/data2/smythdata/cxx-python-skeleton-build/build` |
| geocal | `/ssdata/smyth/geocal-repo` | `/data2/smythdata/geocal-repo` |
| framework | `/home/smyth/Local/framework` | `/data2/smythdata/framework` |

### Scratch build/test environment

The scratch build directory above is a pixi environment (outside this repo) that can be used to actually
configure/build/run tests against, e.g. (from inside it):
```sh
../../cxx-python-skeleton/configure --prefix=$CONDA_PREFIX --enable-maintainer-mode --enable-debug
```
It's fine to modify this environment's `pixi.toml`/add packages to it as needed to get a build working — it's
disposable scratch space, not something to be precious about.

On rifle (2026-11-23) the scratch area is `/ldata/smyth/cxx-python-skeleton-build`: `build-pixi` is the pixi
environment only (its old build files are stale); builds are `auto`, `cmake` (in `build-pixi`'s env),
`cmake-asan` (`env/asan`), `auto-coverage`, `cmake-coverage`, `noser`, `gcc14` (`env/gcc14`), `gcc16-std`,
`gcc16-kokkos`, `cmake-gcc16` (`env/gcc16`) and `clang16` (`env/clang16`, its `run.sh`).

Other scratch builds next to it (frenchpeas names): `build-gcc14` (own pixi environment; the minimums build: gcc 14,
Boost 1.84, python 3.13), `build-newest` (own pixi environment; the canary: gcc 16, the newest Boost, nanobind and numpy
from conda-forge, python 3.15, which has no libpython: `config/m4/ax_python_devel.m4` now accepts the headers alone when the link test
fails, 2026-11-09, to be pushed upstream to `general-autoconf` separately; run `pixi update` before each use, since its point is to move; a failure there is a finding to look at
and record, not a broken tree), `build-noserial`
(`--without-boost-serialization`), `build-nostdtrace` (`--without-std-stacktrace`, in the `build` environment), `build-asan` (`--enable-sanitizers`, in the `build-rpath` environment),
`build-clang` (clang 22 with conda gcc's libstdc++; configured by its `configure_clang.sh`), `build-cmake`. Run
the checks over several with e.g. `script/check_all.sh build@build/pixi.toml build-gcc14@build-gcc14/pixi.toml`;
`baseline/` has the API snapshot and clang-tidy baselines of the fix plans.

## Formatting

C++ (`.h`, `.cc` in `lib/`, `cxx_python_rules/lib/` and `cxx_python_rules/nanobind/`) is formatted with clang-format, using `.clang-format` at the
repository root (clang-format 22 from the pixi env, pinned). Format what you change: `clang-format -i <files>`, or
`make format` for everything; `make format-check` only checks, and `make lint` runs clang-tidy with the checks in
`.clang-tidy` (fails on any finding; also writes the clangd `compile_commands.json`). The project's code compiles
with `-Wall -Wextra -Wpedantic -Wshadow -Wold-style-cast -Wsuggest-override -Wnon-virtual-dtor -Wconversion
-Wsign-conversion -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wcast-qual -Wformat=2
-Wdeprecated-copy-dtor` (set by configure, `config/m4_local/skeleton_common.m4`; `--enable-werror` for errors) and
has no warnings with gcc 14, gcc 15 or clang 22; keep it that way.
`.clang-format-ignore` excludes copies of upstream code (`cxx_python_rules/lib/serialize_shared_ptr.h`,
`cxx_python_rules/nanobind/gc_shared_ptr.h`), which keep their upstream style. `.sample` files are generated: edit the live file
in `lib/` or `python/` and run `script/samples.py --write` (`--check`, also run by `script/check_all.sh`, compares;
lines only a sample has go between `// sample only:` and `// end sample only`). Python uses `ruff format`.

## Tests

`script/ci_local.sh` tests a commit (or `--staged`) from a clean copy in 15 configurations (one runs every test in a decimal comma locale), with the pixi environments
under `env/` (`env/README.md`); see `claude_notes/local_ci.md`. `script/ci_local.sh --list` shows them.

**C++ tests** (Boost.Test, binary `skeleton_test_all`, built from `lib/test_all.cc` + `*_test.cc` files):
```sh
lib/test_all.sh                              # runs all C++ unit tests (sources setup_skeleton.sh itself)
run_test=<expr> lib/test_all.sh               # run a subset (Boost.Test filter expression)
log_test=1 lib/test_all.sh                    # verbose per-test logging
valgrind=1 lib/test_all.sh                    # run under valgrind
gdb=1 lib/test_all.sh                         # run under gdb
```
Edit `lib/test_all.sh` locally for a fast inner loop, but it should be restored/left running all tests before
committing (per the comment header in that file). `lib/unit_test_support.h` has `SKELETON_CHECK_MATRIX_CLOSE` and
`SKELETON_CHECK_MATRIX_CLOSE_TOL` for comparing Blitz arrays (geocal's names have a `BOOST_` prefix).

**Python tests** (pytest, run from a directory with the environment sourced):
```sh
python/test.sh [pytest-args]                  # sets PYTHONPATH, runs py.test -rxXs --log-cli-level=info
# e.g. python/test.sh tests/unit/director_example_test.py
```
`make check` runs the python suite against the build tree (the modules from `.libs`, put together in `nb_pkg/`), and
`make installcheck` against the installed package, both in parallel via `pytest -n $(PYTEST_NJOB)` against
`python/tests` (default 10 workers; override with `PYTEST_NJOB=`, extra flags via `PYTEST_EXTRAFLAGS=` e.g.
`--instafail` or `--timeout=20`).

The pure-python side of `python/` is laid out like a normal pip package rather than being listed file-by-file
in `.am` files: source lives in `python/skeleton/` (the importable `skeleton` package — glob-imports its own
`*.py` siblings plus `from skeleton_cxx import *`), and tests live in `python/tests/` (`unit/` for the test
files, `fixtures/` for pytest fixtures wired in via `tests/conftest.py`'s `pytest_plugins`). `python/pyproject.toml`
makes `skeleton` pip-installable (`INSTALL_EXEC_HOOK` in `python.am` runs
`pip install --prefix=@prefix@ python` as part of `make install`); `python/Makefile` has dev-convenience
targets (`install`, `check`, `lint`, `format`, `mypy`) for working on the python code directly with pip/pytest
instead of going through the top-level autotools build.

## Architecture: the nanobind bindings

- The bindings are `lib/*_nb.cc`, one `init_<name>(nb::module_&)` per header group, called in dependency order from
  `lib/skeleton_nb_module.cc` to make one extension module, `skeleton_cxx._bindings`.
  Every binding file includes `lib/skeleton_nb_opaque.h` (the `nb::bind_vector` types), which includes
  `cxx_python_rules/nanobind/cxx_python_rules_nb.h` (the rules library). They are ordinary hand-written nanobind code
  (rules and an example in `cxx_python_rules/nanobind/README.md`, "Writing bindings"): member pointers
  (`nb::overload_cast` for overloads), keyword names equal to the C++ parameter names (`"Count"_a`), a
  `cxx_python_rules_nb::docs` helper per class, and lambdas only for director dispatch and conversions.
  `lib/observer_nb.h` binds any `Observer<T>`/`Observable<T>`. `.none()` only where C++ accepts a null pointer.
  `lib/downstream_nb.cc` is a second module (`_skeleton_downstream`) that tests using the main module's types from
  another module. `script/api_snapshot.py` writes the python API (signatures, keywords, docstrings) for comparing
  before and after a change.
- All C++ classes exposed to python should derive (usually virtually) from `GenericObject` (`lib/generic_object.h`),
  which has `std::enable_shared_from_this`. Each bound class calls `cxx_python_rules_nb::register_type<T>()`: the type
  registry (`cxx_python_rules/nanobind/type_registry.h`) and the forked `shared_ptr` caster (`gc_shared_ptr.h`) use it to
  return the most derived python type and to accept a derived object for a parameter typed as a secondary or virtual
  base. Never declare a virtual base as a nanobind base (crashes); see `cxx_python_rules/nanobind/README.md`.
- Non-director classes are constructed with `nb::new_` + `std::make_shared`; director classes (python may subclass
  them) have a trampoline and `nb::init`.
- `Printable` (`lib/printable.h`): `print_to_string` is bound and used for `__str__`.
- numpy <-> `blitz::Array` goes through an `mdspan` view (`cxx_python_rules/lib/cxx_python_rules_mdspan.h`,
  `cxx_python_rules/lib/blitz_mdspan.h`, C++ tested in
  `blitz_mdspan_test.cc`; python side `cxx_python_rules/nanobind/blitz_array.h`): zero copy for the right dtype, the blitz
  array keeps the numpy array alive. Index an mdspan with `m[i, j]` (C++23); inside a macro such as
  `BOOST_CHECK_EQUAL` it needs extra parentheses, `(m[i, j])`, since the comma splits the macro arguments.
- `lib/raster_sample.{h,cc}` is the sample for replacing a raw pointer plus sizes with an `mdspan` (geocal's
  `RasterImage::read_ptr` and `CalcRaster` patterns).
- Class code doesn't name Boost: the `SKELETON_SERIALIZABLE*`, `SKELETON_BASE_OBJECT_NVP` and
  `SKELETON_SPLIT_SAVE_LOAD` macros do (README "Writing a serialized class"); `script/check_engine_names.py` (in
  `check_all.sh`) fails when class code names `boost::serialization`. Why Boost.Serialization and Blitz stay, and what
  would reopen that: `cxx_python_rules/README.md`, "Why Boost.Serialization and Blitz". Interface rule: Blitz inside,
  `mdspan` for buffers at interfaces (same README, array section).
- Pickling uses boost serialization (`cxx_python_rules_nb::pickle_serialization`, `__reduce__`); see
  `lib/skeleton_serialize_support.h` and the `*.sample` files under `cxx_python_rules/lib/`.
- Serialization functions (`serialize_function.h`): `_binary` is the binary format, `_generic` returns a
  `GenericObject`, `_string` works in memory (bytes in python), otherwise the argument is a file name. Archives can hold
  pickles: treat them as trusted input. Thread safety per class is in the class comments and the "Threads" section of
  `cxx_python_rules/README.md` (free-threaded python is a later goal).
- `cxx_python_rules/lib/serialize_function.cc`, `weak_ptr_serialize_support.cc`, `director_hook.cc` and
  `blitz_mdspan.cc` are compiled into the C++ library. `CXX_PYTHON_RULES_NAMESPACE` (`Skeleton`) and `CXX_PYTHON_RULES_HAVE_BOOST_SERIALIZATION` are defined
  in `skeleton_config.h` (from `lib/skeleton_config.h.in`; installed, only `SKELETON_*`/`CXX_PYTHON_RULES_*` macros),
  not with `-D`. The autoheader output is the private `skeleton_build_config.h`. The library stays free of python.
- Relative file names inside an archive resolve against the archive's directory through a per-thread archive base
  directory (`resolve_archive_path`, `ArchiveBaseDirectory` in `serialize_function.h`; python
  `archive_base_directory_scope`); the C++ readers don't change the current directory. `read_shelve`
  (`python/skeleton/cxx_shelve.py`) also changes to the shelve's directory while reading, so code that doesn't use
  the resolver (python `__setstate__`, C++ classes not converted yet) still finds its files.

## Python subclasses of C++ classes

Read `cxx_python_rules/lib/DirectorNotes.md` before touching anything related to trampolines, `shared_ptr` or `weak_ptr` in
the bindings. Summary:

- A python object owns its C++ object; passing it to C++ gives a `shared_ptr` that holds a python reference, so C++
  keeps the python object alive.
- A `weak_ptr` to an object owned only by python expires at once (no C++ owner); decided, see the notes.
- Python subclass objects can be in boost archives (`CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION`); archives written by the
  SWIG bindings still load.
- `lib/director_example.{h,cc}`, `lib/director_example_nb.cc` and `python/tests/unit/director_example_test.py` are the
  reference example/tests; `nanobind_test.py` has the `weak_ptr` matrix.

## Pulling in cxx_python_rules upstream changes

(Not done during the modernization: `cxx_python_rules/` here is allowed to drift from `cxx-python-rules-repo`; geocal copies it
from this repository. Kept for reference. The subtree was added as `swig_rules/` and moved to `cxx_python_rules/` in
the 2026-11 rename, so `git subtree pull/push --prefix cxx_python_rules` won't find its earlier history: sync once by
diff and copy (or a fresh `git subtree add`) before using the commands below.)

`cxx_python_rules/` is a `git subtree`, not a submodule — its contents are actual files in this repo's history. To
sync with the upstream `cxx-python-rules` repo (added as remote `cxx-python-rules-repo`):

```sh
git subtree pull --prefix cxx_python_rules cxx-python-rules-repo master     # pull upstream changes in
git subtree push --prefix cxx_python_rules cxx-python-rules-repo master     # push local changes upstream
git fetch cxx-python-rules-repo && git diff HEAD:cxx_python_rules cxx-python-rules-repo/master   # diff without merging
```
If subtree push complains "tip of current branch is behind" even after a pull, this is a known subtree quirk —
try `git push cxx-python-rules-repo $(git subtree split --prefix cxx_python_rules master):master --force` (see
`README.git` for more detail/links).

## Claude-generated documentation

Place any documentation you generate (reviews, analysis notes, design writeups, etc.) in `claude_notes/`
unless the user directs you to put it somewhere else.
