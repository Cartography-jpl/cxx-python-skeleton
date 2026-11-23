This is a skeleton showing the use of the [cxx-python-rules repository](https://github.jpl.nasa.gov/Cartography/cxx-python-rules). This includes some sample code and
tests of the python bindings.

**Naming.** The python bindings used SWIG until the 2026 modernization (phase S6 of
`claude_notes/implementation_plan.md`); they now use [nanobind](https://nanobind.readthedocs.io).
So in 2026-11 the repository was renamed from `swig-rules-skeleton` to `cxx-python-skeleton`, the `swig_rules/`
directory (and its upstream repository `swig-rules`) to `cxx_python_rules/` (`cxx-python-rules`), and the python
package with the extension module from `skeleton_swig._swig_wrap` to `skeleton_cxx._bindings`. `cxx_python_rules/`
holds the nanobind rules and the C++ support code they use. Pickles written before the rename don't load (they name
the old module); boost archives and shelves do.

This is also a good skeleton for a new system, just remove the source code
we have here but otherwise use the system.

It is useful to build this with a pixi environment, particularly since that gives you
a simple way to test out newer compiler and nanobind versions. We have a pixi.toml that can
be used as a starting point in env/linux. Note we often have Makefile in env in our other
repository for building the environment. We can add that, but at this point everything
is so simple that we don't currently have a Makefile there, although we can add one if it
ends up being useful.

autotools is the main build (`./bootstrap`, `configure`, `make`, `make check`). There is also a
small CMake reference build (`CMakeLists.txt`) of the library, the python module and the tests,
as an example for projects that use CMake.

What each build has (framework copies the CMake one; `claude_notes/framework_prototype_plan.md` P4):

| | autotools (`configure`) | CMake (`-D...`) |
|---|---|---|
| Sanitizers (ASan, UBSan; no `-DBZ_DEBUG` with UBSan; leak suppressions; runtimes preloaded for python) | `--enable-sanitizers[=LIST]` | `SKELETON_SANITIZERS=ON` or a list |
| Coverage (`-O0 -g --coverage`, report target) | `--enable-coverage`, `make coverage` | `SKELETON_COVERAGE=ON`, target `coverage` |
| Warnings as errors | `--enable-werror` | `SKELETON_WERROR=ON` |
| Debug: `_GLIBCXX_ASSERTIONS`, `-DBZ_DEBUG`, no `-DNDEBUG` (also not from `blitz.pc`) | `--enable-debug` | `CMAKE_BUILD_TYPE=Debug` (`-Og` under conda's flags) |
| `Exception::stacktrace()` fallback (Boost.Stacktrace) | `--without-std-stacktrace` | `SKELETON_STD_STACKTRACE=OFF` |
| `md` = Kokkos even where `std::mdspan` exists | `--without-std-mdspan` | `SKELETON_STD_MDSPAN=OFF` |
| Docstrings from doxygen, and the test that every `doc("...")` name exists | yes | yes |
| Stubs (`_bindings.pyi`: `nanobind.stubgen` and `stub_postprocess.py`) | yes, installed | yes, in the build tree (the module isn't installed; P10) |
| C++ tests, python tests from the build tree | `make check` | `ctest` (`cpp`, `python`) |
| Installed package used by a consumer program | no (the other build system) | `ctest` `consumer` |
| Python tests against the install | `make installcheck` | no: CMake doesn't install the python module (P10) |
| Golden archives written byte for byte | `make golden-check` | no: the generator isn't built (one build checking it is enough) |
| No Boost.Serialization, no python bindings | `--without-boost-serialization`, `--without-python-bindings` | no: framework has neither option |
| `format`, `format-check`, `lint` | `make` targets | no (`compile_commands.json` is written; `script/run_clang_tidy.sh` uses it) |
| Editable python install | `--enable-python-editable-mode` | no (P10's pip build) |
