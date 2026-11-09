# Plan: keep Boost.Serialization and Blitz and reduce the exposure to them; `std::stacktrace`; the last SWIG names

**Date:** 2026-11-09
**Status:** In progress (2026-11-09). The maintainer said to execute the plan, so decisions D19 to D30 are taken as
recommended (D26 is decided in E7 step 6); work is committed phase by phase on `modernize`, for this plan only.
Decisions D19 to D30 below have each a recommendation. Extended the same day (maintainer): E7, the switch to `std::stacktrace` with a fallback for
platforms that don't have it (macOS), and E8, removing the remaining SWIG names. The file keeps its name.
**Input:** `claude_notes/code_review_2026-11-09_fresh_look.md` §9 ("the review").
**Goal:** when every step is done,
- the oldest and the newest supported compiler and Boost are each tested by a build that is run with the others;
- class code no longer names Boost; one macro layer does, so a later change of engine, or of how `serialize()`
  bodies are written, is a change to that layer;
- the decisions to stay on Boost.Serialization and Blitz are written where a new reader finds them, with what
  would reopen each;
- `Exception::stacktrace()` uses `std::stacktrace` where the standard library has it, and the Boost.Stacktrace
  fallback elsewhere; the `addr2line` code is gone;
- no file, class or module is named after SWIG, and comments mention SWIG only where it is a fact about data
  (archives) or about the migration tools;
- geocal and framework have a list of what to take into their own plans.

The archive formats and the test results stay the same. E0 to E6 change no behavior. E7 and E8 do; see "Intended
behavior changes".

Rules (as in the earlier fix plans): work on `modernize`; stage with `git add`, never commit; `clang-format -i` on
C++ you change and `ruff format` on python you change; update the `.sample` files with `script/samples.py --write`,
not by hand; a step is done when its checks pass and the full test suite passes. After each phase, add a line to the
progress log at the end of this file. Phases are named E0 to E9 (E for engine; the earlier plans used R, F and T).
E1, E2 to E3, E7 and E8 don't depend on each other and can be done in any order; E9 is last.

## Intended behavior changes

| Change | Step | Who notices |
|---|---|---|
| `Exception::stacktrace()` text comes from `std::stacktrace`: same `N# function at file:line` shape, but some function names are shorter, and a frame without debug information shows what the standard library gives for it | E7 | Anything that parses the text (nothing here does beyond the first characters) |
| The first trace turned into text in a process loads the debug information of the libraries in it and keeps it (measured: +92 MB for the skeleton's debug build). Later traces are fast (0.2 ms; they were 2 s each) | E7 | Long-running debug builds that print a trace |
| `addr2line` is no longer looked for by `configure` or needed at run time | E7 | Nobody |
| Python: `skeleton.swig_shelve` becomes `skeleton.cxx_shelve`; `IostreamSwig` becomes `IostreamSample`; `skeleton_cxx.all` is removed (D29). No old names are kept | E8 | Code that imports the module by name or uses the sample class. `read_shelve`, `write_shelve` and the other names imported from `skeleton` don't change |
| C++: `iostream_swig.h` becomes `iostream_sample.h`, class `IostreamSample` | E8 | Nobody outside the skeleton (a sample) |

## What was checked while planning

Run on 2026-11-09 in throwaway environments in the session scratch directory, C++ library and tests only (the python
module was not built there):

| Toolchain | Result |
|---|---|
| gcc 16.2, Boost 1.92, Blitz 1.0.2, `-std=c++26` | 0 warnings, 71 test cases pass (golden archives included) |
| gcc 14.4, Boost 1.84, Blitz 1.0.2, `-std=c++23` (the documented minimums) | 0 warnings, 71 test cases pass |
| gcc 16.2 `-std=c++26 -freflection`: `claude_notes/reflection_serialize_probe.cc` | A `serialize()` body generated from the members writes and reads a Boost XML archive |

Two facts from this that shape the plan:

1. **No scratch build tests the Boost minimum.** `configure` asks for Boost >= 1.84, and
   `afids-conda-package/Manifest_linux.yml` (geocal's environment) has 1.84.0. Every scratch build here has 1.90.
   The run above says 1.84 works today; nothing keeps it so.
2. **The canary is not known to be green for the python module.** nanobind 3.1.0 has not been compiled here with
   gcc 16. E1 finds out.

Counts of the direct Boost names the macro layer (E2) removes from class code:

| Pattern | skeleton | geocal | framework |
|---|---|---|---|
| `friend class boost::serialization::access` | 23 | 276 lines in 186 files | 302 in 251 |
| `BOOST_SERIALIZATION_BASE_OBJECT_NVP` | 11 | 147 in 103 | 283 in 198 |
| `boost::serialization::split_member` | 3 | 23 in 22 | 50 in 28 |
| `boost::serialization::base_object`, `make_nvp`, `BOOST_SERIALIZATION_NVP` used directly | 0 | 13 in 6 | 3 in 2 |

## Decisions for the maintainer

- **D19. The oldest build.** *A:* pin `build-gcc14` to Boost 1.84 as well (`libboost-devel = "1.84.*"`), so one
  build is "everything at its minimum". *B:* a separate `build-oldest`. *C:* raise the Boost minimum in `configure`
  to what the builds have (1.90). *Recommendation: A.* geocal's manifest is on 1.84, so the minimum is real, and A
  costs no new directory.
- **D20. The newest build.** *A:* a new scratch build `build-newest` (gcc 16, newest Boost, python and nanobind from
  conda-forge without pins), in the `check_all.sh` list, where a failure is reported and looked at but does not
  block other work. *B:* the same, as a gate like the other builds. *C:* no build; rerun by hand before upgrades.
  *Recommendation: A.* Its purpose is early warning about things we don't control. A red canary is a finding to
  record (and a note for geocal), not a broken tree.
- **D21. Macro names and shape (E2).** The five macros in E2 step 1. *A:* as proposed. *B:* other names. The names
  matter more for geocal and framework (`GEOCAL_*`, `FP_*`) than here, since about 1,100 lines there will carry
  them. *Recommendation: A.*
- **D22. Guard (E3).** *A:* a script in `check_all.sh` that fails if class code names Boost's serialization
  directly. *B:* a convention in the README only. *Recommendation: A.* Without it the pattern comes back with the
  next class copied from an old one. It is a 30-line script.
- **D23. Do geocal and framework convert existing classes, or only new ones?** *A:* convert everything with a
  script, in the same pass as their other mechanical changes, checked by their golden archives. *B:* new and
  touched classes only. *Recommendation: A.* The change is textual, the archives can't change (the macros expand
  to the same code), and a half-converted tree gets none of the benefit.
- **D24. Blitz package (E5).** *A:* add a compile-and-run test to the `libblitz` recipe in `afids-conda-package`,
  and decide which build the manifest should list. No new patches. *B:* also patch in `blitz/llvm/bzconfig.h` so
  clang needs no shim. *C:* nothing. *Recommendation: A.* The skeleton stays on conda-forge's Blitz on purpose (it
  shows the code needs no patched Blitz), so the shim has to stay here whatever the package has, and B would
  remove one line of one script in geocal.

- **D25. Fallback where the standard library has no `<stacktrace>` (E7).** macOS is wanted where it isn't
  expensive, and libc++ has no `<stacktrace>` (the patch has been in review since 2025). *A:* keep the
  Boost.Stacktrace path that is already in `skeleton_exception.cc` (its `#else` branch, six lines: addresses and
  exported names, no file and line). *B:* no trace on such platforms (`stacktrace()` returns an empty string).
  *Recommendation: A.* The code exists, and it costs one header-only Boost library that is already a dependency.
  It can't be tested on a mac here, so E7 adds a `configure` switch that forces the fallback and a scratch build
  that uses it; a real mac build is still needed once to know it links.
- **D26. Module names for frames with no debug information (E7).** The present code prints
  `<address> in <library>` for those. `std::stacktrace` gives the function name from the symbol table or nothing.
  *A:* for an entry with no description, add the library name with `dladdr` (POSIX, also on macOS; a few lines).
  *B:* print what the standard library gives. *Recommendation: decide in E7 step 6*, after comparing real traces:
  A only if frames visibly lose information.
- **D27. The memory cost (E7).** *A:* accept it and document it (`Exception::capture_stacktrace(false)` and "don't
  ask for the text" are the ways to avoid it). *B:* a run-time switch that makes `stacktrace()` print addresses
  only. *Recommendation: A.* It is paid only by builds with debug information that ask for a trace.
- **D28. Names (E8).** `swig_shelve` → **`cxx_shelve`** (the maintainer's suggestion, and mine: it matches
  `skeleton_cxx` and `cxx_python_rules`, and keeps "shelve", which the function names `read_shelve` and
  `write_shelve` have and will keep after the sqlite code is gone). Considered and not preferred: `shelve` (the
  name of a standard library module), `sqlite_shelf` (geocal's name; names the deprecated part),
  `serialize_shelve`, `archive_file`. `IostreamSwig`/`iostream_swig` → **`IostreamSample`/`iostream_sample`**, like
  the other `*_sample` classes. The alias `skelswig` goes: import the functions used. *Recommendation: these.*
- **D29. `skeleton_cxx/all.py`.** It exists because each SWIG `.i` file was its own module. *A:* remove it;
  `skeleton/__init__.py` imports from `skeleton_cxx` directly. *B:* keep it and reword its comment.
  *Recommendation: A*, since breaking the API is allowed and geocal's and framework's packages can do the same when
  they convert.
- **D30. Comments that mention SWIG (E8).** *A:* three kinds, treated differently (E8 step 4): reword where SWIG
  is only history; keep where it is a fact about data or about the migration tools. *B:* remove every mention.
  *Recommendation: A.* "Archives written by the SWIG bindings still load" and the `SwigDirector_` class names in
  archives are things a reader needs.

## E0. Baseline

1. `script/check_all.sh` over `build`, `build-gcc14`, `build-noserial`, `build-asan`, `build-clang`; `build-cmake`
   with `ctest`. Record the summary as `baseline/check_all_e0.txt` (today in `build`: 246 passed, 1 xfailed, no
   warnings, golden, format, lint and samples ok).
2. API snapshot as `baseline/api_e0.txt` (`script/api_snapshot.py`). E2 must leave it identical, docstrings
   included.
3. For E7: save the text of one trace from C++ (`skeleton_exception_test`) and one from python through a python
   subclass (the script used in the review, §5.1) as `baseline/stacktrace_e0_cpp.txt` and `_python.txt`, in `build`
   and in `build-clang`.

## E1. Test both ends of the supported range (review §9.2 item 1, §9.3 item 3)

1. **Oldest (D19).** In `build-gcc14/pixi.toml` add `libboost-devel = "1.84.*"`; reinstall, reconfigure, clean
   build, `make check`, `make golden-check`. The directory keeps its name; its meaning becomes "the minimums"
   (gcc 14, Boost 1.84, python 3.13). If python 3.13 and Boost 1.84 can't be solved together on conda-forge today,
   take the oldest Boost that can and say so in CLAUDE.md; then D19 C applies to the difference.
2. **Newest (D20).** New `build-newest` with its own `pixi.toml`: the `build` environment's list with
   `gxx = "16.*"` (and the matching `gcc`, `gfortran` if `compilers` needs it) and nothing else pinned except
   `mdspan` and the clang tools. Configure as `build`, build, `make check`, `make golden-check`.
3. In `build-newest`, also compile once with C++26 to see what is coming:
   `make clean && make CXXFLAGS="... -std=c++26"` if `configure`'s `-std=c++23` can be overridden that way, or a
   second configure with the flag otherwise. This is a look, not a build to keep; record what it shows.
4. Whatever fails in 2 or 3 is a finding, not a blocker. For each: is it ours (fix it in this plan if small,
   otherwise a new item), nanobind's, Boost's, or Blitz's? Write it in the progress log and in the notes for geocal.
   The fork `cxx_python_rules/lib/serialize_shared_ptr.h` and the `static_assert` on the nanobind version in
   `gc_shared_ptr.h` are the two places most likely to speak up.
5. `script/check_all.sh`: no change to the script. The documented command line grows by
   `build-newest@build-newest/pixi.toml`; the summary table already shows one row per build. Say in the usage
   comment and in CLAUDE.md that `build-newest` is the canary and what a failure there means (D20).
6. CLAUDE.md "Scratch build/test environment": `build-gcc14` is the minimums build; `build-newest` is the canary;
   refresh it (`pixi update`) before each run, since its point is to move.

Checks: both builds configured and run; results recorded; the other builds unchanged.

## E2. Boost's name out of class code (review §9.2 item 2)

Today a serialized class names Boost in three ways: the `friend` line with the `serialize` (or `save`/`load`)
declarations in the header, `BOOST_SERIALIZATION_BASE_OBJECT_NVP` in the `.cc` file, and
`boost::serialization::split_member` where a class has `serialize` plus `save`/`load`. Everything else already goes
through `SKELETON_*` macros.

1. **New macros** (D21). The first three go in `lib/generic_object.h`, next to `SKELETON_EXPORT_KEY`, because
   headers use them; each expands to nothing in a build without serialization. The last two go in
   `lib/skeleton_serialize_support.h`, which `.cc` files include.

   | Macro | Expands to | Replaces |
   |---|---|---|
   | `SKELETON_SERIALIZABLE()` | the `friend` line and `template<class Archive> void serialize(Archive&, const unsigned int)` | 4 lines in most classes |
   | `SKELETON_SERIALIZABLE_SPLIT()` | the `friend` line, the `save` and `load` declarations, and Boost's split-member `serialize` | the same lines plus `SKELETON_SPLIT_MEMBER()` (`FileReferenceSample`) |
   | `SKELETON_SERIALIZABLE_WITH_SPLIT()` | the `friend` line and the `serialize`, `save` and `load` declarations | `Observer`, `CacheInvalidatedObserver`, `Observable` and classes like them, whose `serialize` writes something and then splits |
   | `SKELETON_BASE_OBJECT_NVP(BASE)` | `BOOST_SERIALIZATION_BASE_OBJECT_NVP(BASE)` | the same |
   | `SKELETON_SPLIT_SAVE_LOAD(ar, version)` | `boost::serialization::split_member(ar, *this, version)` | the same |

   Each of the first three ends without a semicolon, so the use is `SKELETON_SERIALIZABLE();` and clang-format
   treats it as a declaration (as `SKELETON_SPLIT_MEMBER();` is today). They don't change the access level: they go
   where the `friend` line is now, in the private part. `SKELETON_SPLIT_MEMBER()` stays, for code not yet converted.
   Include `boost/serialization/base_object.hpp` explicitly where `SKELETON_BASE_OBJECT_NVP` is defined.
2. **Without serialization**, the first three expand to nothing, so the classes no longer declare a `serialize`
   that is never defined, and the forward declaration of `boost::serialization::access` in `generic_object.h` can
   go. Check `build-noserial`.
3. **Convert `lib/`**: the 23 friend blocks, 11 base-object lines and 3 `split_member` calls (and the two inside
   `SKELETON_OBSERVER_SERIALIZE` in `observer_serialize_support.h`). Write the conversion as a script,
   `script/serialize_macros.py`, with `--dry-run`, in the style of `script/boost_to_std_ptr.py`, and take the
   prefix (`SKELETON`, `GEOCAL`, `FP`) as an argument: geocal and framework have about 1,100 such lines between
   them (D23). The script must leave alone anything it doesn't recognize exactly and list it.
4. **Doxygen.** The docstring generator runs doxygen with macro expansion limited to `PREDEFINED`, so it sees
   `SKELETON_SERIALIZABLE();` as text. In a private section it is ignored (`EXTRACT_PRIVATE = NO`). Check that the
   API snapshot is identical. If a macro in a public section shows up as a member, add the macros to `PREDEFINED`
   through an environment variable set by `nanobind.am` and `CMakeLists.txt` (the configuration file is shared, and
   the prefix differs by project).
5. **Samples.** `script/samples.py --write`; `generic_object.h.sample` and `serialize_support.h.sample` gain the
   macros with the `GEOCAL_` prefix.
6. **Documentation.** `cxx_python_rules/README.md` gets a short "Writing a serialized class" section: the header
   line, the `.cc` body with `SKELETON_GENERIC_BASE`, `SKELETON_BASE_OBJECT_NVP` and `SKELETON_NVP_`, the
   `SKELETON_IMPLEMENT` line, and the three shapes (plain, split, serialize plus split). One example each, taken
   from `lib/`.

Checks: `make golden-check` byte for byte in every build (the macros expand to the code that was there, so any
difference is a mistake); API snapshot identical to E0; no warnings; `build-noserial`, `build-clang` and
`build-cmake` pass; `script/samples.py --check` passes.

## E3. Keep it that way (D22)

1. `script/check_engine_names.py`: over the tracked `.h` and `.cc` files in `lib/` and `cxx_python_rules/`, fail on
   `boost::serialization`, `boost::archive`, `BOOST_SERIALIZATION_` or `BOOST_CLASS_` outside an allow-list, and
   print file and line. The allow-list is the engine layer, named in the script with one line of reason each:
   `generic_object.h`, `skeleton_serialize_support.h`, `observer_serialize_support.h`,
   `blitz_array_serialize_support.{h,cc}`, `cxx_python_rules/lib/serialize_function.cc`,
   `serialize_shared_ptr.h`, `weak_ptr_serialize_support.h`, `cxx_python_rules/nanobind/cxx_python_rules_nb.h`,
   the golden archive generator, and the tests that read or write archives directly. Comments don't count.
2. Run it from `script/check_all.sh` next to the samples check (it needs no build directory).
3. The script takes the directories and the allow-list as arguments or a small table at its top, so geocal and
   framework can use it with their own lists.

Checks: the script passes on the tree after E2; a `friend class boost::serialization::access;` added to a sample
class makes `check_all.sh` fail; removed again.

## E4. Write the decisions down (review §9.2 items 3 and 4, §9.3 items 2 and 4)

Nothing here changes code. The point is that the next reader, or the next review, finds the reasons and the
conditions instead of rediscovering them.

1. `cxx_python_rules/README.md`, new section "Why Boost.Serialization and Blitz":
   - **Serialization.** What it has to do (the requirements table of `serialization_options.md` §1, shortened),
     why nothing else does it, that archives are trusted input (and that CVE-2026-11460 is the kind of reason),
     and **what would reopen the question**: Boost dropping or breaking the library with no fix in a release;
     the fork in `serialize_shared_ptr.h` failing on a new Boost in a way a small change can't repair; a real need
     for a format Boost can't write. **The exit**: vendor the library (Boost license), or convert the XML files of
     the last year with a script.
   - **Reflection.** When gcc 16 can be the minimum, simple classes can let reflection write the member list
     (`claude_notes/reflection_serialize_probe.cc`). Conditions for a class to qualify: the members in declaration
     order are exactly what `serialize` writes today, with the `SKELETON_NVP_` names; no version checks; no split.
     With E2 done this is a change to the macro layer plus deleting bodies, checked by the golden archives. Not
     scheduled.
   - **Blitz.** Why it stays (use counts, framework's automatic differentiation, `.reference()`, Fortran order),
     that it is frozen and builds clean with gcc 16 in C++26 mode, and **what would reopen the question**: a
     compiler break that a patch in the package can't absorb; arrays needing more than 2^31 elements along one
     dimension; a need for GPU or explicit SIMD; the standard gaining an owning array with arithmetic. If it is
     reopened: prototype framework's `ArrayAd` first.
2. `cxx_python_rules/README.md`, in the existing array section, **the interface rule**: Blitz inside, `mdspan` at
   interfaces. A new or changed function that takes or fills a buffer (a pointer plus sizes, or a Blitz array used
   only as a buffer) takes an `mdspan`; `lib/raster_sample.{h,cc}` is the model. A function whose argument takes
   part in Blitz arithmetic, and anything bound to python as a numpy array, keeps `blitz::Array`. Existing
   signatures change only when they are being changed anyway.
3. CLAUDE.md: one line each under "Architecture" pointing to the two README sections, and the plan's status line
   under "Current work".
4. `claude_notes/serialization_options.md` and `modernization_ideas.md` §3: a line at the top of each saying the
   decision and its conditions are now in `cxx_python_rules/README.md`, so the long discussions read as history.

Checks: the README sections exist and agree with this plan; no code or test change in this phase.

## E5. The Blitz package (D24; work in `afids-conda-package`, not here)

This is the only Blitz work left, and it is small. It is listed here so it isn't lost; it is done in that
repository, when the maintainer says so.

1. **A real test in `libblitz/recipe.yaml`.** Today the tests check that files exist. Add a script test that
   compiles and runs a short program with `${{ compiler('cxx') }}`, `-std=c++23 -Wall -Wextra -Werror -pthread`:
   make arrays of rank 1 to 3, an expression with a `Range` slice, `reference()`, a column-major array, `sum`, and
   compare with numbers computed by hand; and `#ifndef BZ_THREADSAFE #error` so a build that loses
   `--enable-threadsafe` fails. A toolchain change that breaks Blitz then fails when the package is built.
2. **Which Blitz does the manifest mean?** `Manifest_linux.yml` lists conda-forge's `libblitz 1.0.2 h9c3ff4c_3`;
   the channel has the local `hb0f4dca_1000` with `fix-gcc-warnings.patch`. Both are the same source and both are
   thread safe, so nothing is wrong today. Decide which is meant and make the manifest say it (geocal's recipe
   lists plain `libblitz`, so the channel order decides).
3. **No API patches.** Record in `libblitz/README.md`, above the copied feedstock text: patches are for building
   only (warnings, compiler fixes); code must keep building against conda-forge's unpatched 1.0.2; if the patches
   grow past a few, move them to a fork and point `source` at it.

Nothing changes in this repository for E5. The clang shim in `script/run_clang_tidy.sh`,
`script/make_compile_commands.py` and `build-clang/configure_clang.sh` stays (D24).

## E6. (moved)

The final check is E9, after the two phases added on 2026-11-09.

## E7. `std::stacktrace`, with a fallback (review §5.1; D25 to D27)

What the review's tests showed (gcc 14.4, 15.3 and 16.2; clang 22 with gcc's libstdc++; inside python through
`_bindings.so` and `libskeleton.so`): it works, with `-lstdc++exp` on every one of those compilers. The costs are
in "Intended behavior changes" and in the review.

1. **`configure`** (`config/m4_local/skeleton_common.m4`), replacing the `addr2line` check:
   - Link a program that calls `std::stacktrace::current()` and `std::to_string` on it: first with no extra
     library, then with `-lstdc++exp`. If one links, define `SKELETON_HAVE_STD_STACKTRACE` in the private
     `skeleton_build_config.h` and substitute the library as `STACKTRACE_LIBS`.
   - If `-lstdc++exp` was needed and the linker accepts it, add `-Wl,--exclude-libs,libstdc++exp.a` to
     `STACKTRACE_LIBS`. That library is static and exports 21 `__glibcxx_backtrace_*` functions; without the flag,
     two libraries built by different gcc versions and loaded into one python would share the first copy (checked:
     with the flag, none are exported).
   - `--without-std-stacktrace` forces the fallback, so it can be built and tested on linux.
   - The summary at the end of `configure` says which one is used.
2. **`lib/lib.am`**: `STACKTRACE_LIBS` on `libskeleton.la`'s link line only (nothing else uses it). The fallback
   needs `-ldl`, as now.
3. **CMake**: the same check with `check_cxx_source_compiles` and `CMAKE_REQUIRED_LIBRARIES`, a
   `SKELETON_STD_STACKTRACE` option for the switch, and the library and flag as `PRIVATE` link options of
   `skeleton`. Remove `find_program(ADDR2LINE ...)` and the `SKELETON_ADDR2LINE` lines.
4. **`lib/skeleton_exception.h`**: `Data::trace` becomes `std::shared_ptr<const void>` (what it points to is known
   only to the `.cc` file), so the header includes neither `<stacktrace>` nor Boost. Copies of an `Exception`
   already share `Data`; a copy made by `own()` shares the trace too, which is right, since the trace never
   changes. Rewrite the class comment's paragraph about Boost.Stacktrace.
5. **`lib/skeleton_exception.cc`**:
   - With `SKELETON_HAVE_STD_STACKTRACE`: `capture()` stores `std::stacktrace::current(1)` (skip `capture`
     itself); `stacktrace()` writes one line per entry in the present format, `{:2}# {description}` and
     ` at {file}:{line}` when the entry has a source file. Both stay `try`/`catch`: a failure to get a trace must
     not replace the error being reported.
   - Otherwise (D25 A): today's `#else` branch, Boost.Stacktrace's addresses and `to_string(frame)`. On macOS
     Boost.Stacktrace wants `BOOST_STACKTRACE_GNU_SOURCE_NOT_REQUIRED` defined before its header; define it in
     that branch under `#ifdef __APPLE__`.
   - Delete `is_et_dyn`, `shell_quote`, `locate`, `addr2line`, `symbolize`, and the includes only they use
     (`<elf.h>`, `<dlfcn.h>`, `<cstdio>`, `<fstream>`, `<map>`, ...). This also removes the two `reinterpret_cast`,
     the `const_cast` and the `NOLINT(bugprone-command-processor)`. (`<elf.h>` doesn't exist on macOS, so today's
     code can't compile there if `addr2line` is found.)
6. **Compare** the new text with the E0 baselines, frame by frame, in `build` and `build-clang`. Expected: the same
   frames; some shorter function names; different text for frames without debug information. Decide D26 from
   what is seen, and write the decision and an example in the progress log.
7. **`env/linux/pixi.toml`**: drop `binutils` (it is there only for `addr2line`). Leave the scratch environments;
   they are disposable.
8. **A fallback build**: `build-nostdtrace`, configured like `build` plus `--without-std-stacktrace`, in the
   `check_all.sh` list while it is cheap (or folded into `build-noserial`, which is already the "less of
   everything" build, if one directory fewer is wanted).
9. **Tests.** The existing ones stay (`stacktrace` in `skeleton_exception_test.cc`; `test_exception_stacktrace`
   and `test_raised_exception_stacktrace` in `printing_test.py`, which check ` 0# `). Add, for the
   `std::stacktrace` path only (skipped in the fallback build, which has no file and line): in a debug build the
   trace of an exception thrown in a test names that test's source file; a trace taken inside a python subclass
   override called from C++ has frames from both `_bindings` and `libskeleton`; `capture_stacktrace(false)` still
   gives an empty string. Run the new python test in a subprocess, so the debug information it loads doesn't stay
   in the pytest worker.
10. **Documentation.** `cxx_python_rules/README.md` and the class comment: where the trace comes from, the
    fallback, the memory cost and how to avoid it (D27), `--exclude-libs` and why. CLAUDE.md: the build
    requirements line (no `addr2line`), `--without-std-stacktrace`, the new scratch build.

Checks: all builds pass, including `build-gcc14` (gcc 14 with `-lstdc++exp`), `build-clang`, `build-asan` (ASan
and LeakSanitizer quiet about the trace code; add a suppression only with a reason), `build-cmake` and the fallback
build; `nm -D --defined-only .libs/libskeleton.so | grep -c __glibcxx_backtrace` is 0; no warnings; lint clean
(two `NOLINT` fewer); memory and timing measured again in the real build and recorded.

Not checked by this plan: a build on macOS. The fallback is written to compile there, but only a mac build shows
it. Note it for whoever next has one.

## E8. The last SWIG names (D28 to D30)

It is fine to break the API (maintainer, 2026-11-09), so no old names are kept as aliases.

1. **`swig_shelve` → `cxx_shelve`** (`git mv`, so history follows):
   - `python/skeleton/swig_shelve.py` → `cxx_shelve.py`; `python/tests/unit/swig_shelve_test.py` →
     `cxx_shelve_test.py`.
   - In the module: `import skeleton_cxx as skelswig` goes; import the five functions it uses
     (`serialize_read_generic`, `serialize_read_binary_generic`, `serialize_write`, `serialize_write_binary`,
     `archive_base_directory_scope`). Drop the stale comments while there ("python 3 only", "needed by python 3,
     but not python 2") and `MutableMapping as DictMixin`.
   - `make update-init` in `python/` (mkinit) to regenerate the block in `skeleton/__init__.py`.
   - `script/samples.py`: the two pairs become `cxx_python_rules/python/cxx_shelve.py.sample` and
     `cxx_shelve_test.py.sample` (`git mv` the old samples, then `--write`); `cxx_python_rules.am` `EXTRA_DIST`.
2. **`IostreamSwig` → `IostreamSample`**: `lib/iostream_swig.{h,cc}` → `iostream_sample.{h,cc}`,
   `iostream_swig_nb.cc` → `iostream_sample_nb.cc` (function `init_iostream_sample`),
   `python/tests/unit/iostream_swig_test.py` → `iostream_sample_test.py`; `lib/lib.am` (three lines),
   `lib/skeleton_nb_module.cc` (two), `package_test.py` (which uses `IostreamSwig` as its example class), and the
   class name in the test.
3. **`skeleton_cxx/all.py`** (D29): remove `cxx_python_rules/all.py`, its line in `cxx_python_rules.am`,
   `nanobind.am` and `CMakeLists.txt` (the `foreach` that copies the package files); `skeleton/__init__.py`
   imports `from skeleton_cxx import *` and builds `__all__` from `skeleton_cxx`. `package_test.py` checks the
   star import still gives the C++ classes.
4. **Comments** (D30). About 120 mentions in 40 files, of three kinds:
   - *History only*: "as SWIG did", "the SWIG typemaps", "kept from the SWIG bindings" where the sentence just
     describes what the code does. Reword to say what the code does. Most of the mentions in `lib/*_nb.cc`,
     `cxx_python_rules/nanobind/*.h`, `_nanobind_support.py` and the python tests are this kind.
   - *Facts about data*: keep. Archives and shelves written by the SWIG bindings still load; the class name
     `SwigDirector_<Name>` inside archives (`CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION`,
     `unit_test_data/golden/director_python*.xml`, `director_golden.py`, `golden_archive_test.py`); the pickle form
     in `_nanobind_support.py` that matches what SWIG wrote. Where such a comment says "SWIG" only in passing,
     make it say which data.
   - *Tools and history documents*: keep. `cxx_python_rules/nanobind/i_to_nanobind.py` and
     `script/boost_to_std_ptr.py` (geocal and framework need them until they are converted; then they can go),
     `README.md`'s naming paragraph, `README.git`, CLAUDE.md, `DirectorNotes.md`'s history section, and everything
     in `claude_notes/`.
5. **`config/m4/ax_pkg_swig.m4`, `ax_swig_enable_cxx.m4`, `ax_swig_python.m4`**: unused here, but they come with
   the shared `config/m4` subtree, and geocal uses them until its bindings are converted. Leave them; note them
   in the README as unused.
6. **A list instead of a guard.** At the end, `git grep -il swig` with the exclusions above should list only the
   files of the second and third kind. Put that command and the expected list in the progress log, so a later
   reader can rerun it.
7. CLAUDE.md, `cxx_python_rules/README.md`, `cxx_python_rules/nanobind/README.md`: the new names;
   `implementation_plan.md` §0 "Naming" gets the three renames as a second table.

Checks: all builds and `make installcheck` pass (the python install must not leave a stale `swig_shelve.py` in the
prefix: the uninstall-before-install rule covers it, confirm it); API snapshot differs from E0 only by
`IostreamSwig` → `IostreamSample`; `script/samples.py --check` passes; golden archives identical; mypy and
`ruff format --check` clean.

## E9. Final check

1. `script/check_all.sh` over the whole list including `build-newest` and the fallback build; `build-cmake` with
   `ctest`. Compare with `baseline/check_all_e0.txt`: same counts, plus the new tests and builds. Save as
   `baseline/check_all_e9.txt`.
2. API snapshot: identical to E0 except the E8 rename; golden archives identical in every build.
3. Bring the "Notes for geocal and framework" table below up to date with what was actually done and found, and
   update the rows in the "Notes for geocal" table in `implementation_plan.md` §0 that point here.
4. `code_review_2026-11-09_fresh_look.md` §4.5, §5.1 and §9: add "done in `serialization_blitz_plan.md`" to each
   item, or the reason it was left.

## Not doing, with reasons

| Item | Reason |
|---|---|
| Replacing Boost.Serialization (cereal or anything else) | Review §9.2: nothing else meets the requirements; a format break and a rewrite of about 480 files for no gain a user would see |
| Replacing Blitz | Review §9.3: about 8,600 uses, framework's automatic differentiation, no equivalent of `.reference()` |
| Blitz source in the build tree or in `cxx_python_rules/` | The projects can share one python process and must share one Blitz; it already is a package |
| A patch giving Blitz a public way to adopt a memory block | Code would stop building against conda-forge's Blitz. The private member access in `blitz_mdspan.cc` works with any 1.0.2 |
| `blitz/llvm/bzconfig.h` patch | D24: the shim stays here anyway |
| Reflection-generated `serialize()` now | Needs gcc 16 as the minimum; E2 and E4 prepare for it |
| Fixing the sqlite shelve's defects | Deprecated instead (maintainer, 2026-11-09); it warns, and is to be removed once nothing uses it |
| Other packaging changes (pytest and ruff settings, automake `foreign`) | Maintainer, 2026-11-09: the project stays on autotools. `setup.py` → `pyproject.toml` was done separately the same day |
| Keeping the `addr2line` path next to `std::stacktrace` on linux | Two linux paths to keep working, for the memory cost alone; D27 |
| A guard script against the word "swig" | Some mentions are right (E8 step 4); a list in the progress log is enough |
| A JSON or other new archive format | No request for one; XML and binary cover the uses |
| Compile-time work (precompiled headers and the like) | Measured: 2 to 8 seconds a file. Not a problem |

## Notes for geocal and framework

To take into geocal's plan (`claude_documents/cpp_modernization_and_library_plan.md`) and, when it has one,
framework's. "Decision" rows are for copying as decisions; the others are work.

| Item | Kind | What geocal and framework do |
|---|---|---|
| **Stay on Boost.Serialization and Blitz** | Decision | Confirmed again on 2026-11-09 with measurements (review §9). Copy the "what would reopen the question" lists from `cxx_python_rules/README.md` (E4) into the project's own notes, so the question isn't argued again without one of those causes |
| **Test the minimums** (E1, D19) | Work | Have one build at the documented minimum compiler and Boost. geocal's manifest is on Boost 1.84 while development environments move ahead; the build that proves 1.84 still works should be a standing one. framework: the same with whatever its minimums become |
| **A newest-toolchain canary** (E1, D20) | Work | One build with the newest gcc and Boost from conda-forge, run with the others, where a failure is a finding and not a gate. Take the skeleton's `build-newest/pixi.toml` as the start, and read the skeleton's progress log for what the canary found there first |
| **Serialization macros** (E2, D21, D23) | Work | Take the five macros with the project prefix (`GEOCAL_`, `FP_`; they come with `generic_object.h.sample` and `serialize_support.h.sample`), then run `script/serialize_macros.py` over the tree: geocal about 450 lines in about 190 files, framework about 640 lines in about 260 files. The archives must not change: run the golden archive check before and after. framework's `FP_OBSERVER_SERIALIZE` and geocal's observer macro contain `split_member` and need the same edit as `SKELETON_OBSERVER_SERIALIZE`. A handful of direct `boost::serialization::base_object` and `make_nvp` uses (geocal 13 lines, framework 3) are converted by hand to the existing `*_NVP2` and the new base-object macro |
| **Guard script** (E3, D22) | Work | Copy `script/check_engine_names.py` with the project's own allow-list, and run it in the project's check list (and CI when there is one) |
| **Doxygen and the new macros** (E2 step 4) | Check | If the project's docstrings come from doxygen with limited macro expansion, confirm the API snapshot is unchanged after the conversion; use the `PREDEFINED` route if E2 needed it |
| **Interface rule: Blitz inside, `mdspan` at interfaces** (E4) | Decision | Applies to new and changed signatures only. geocal's `RasterImage::read_ptr` family is the first place (already in geocal's plan from S7); framework's Fortran interfaces keep `blitz::Array` with column-major storage |
| **Reflection later** (E4) | Decision | Not scheduled. When gcc 16 becomes the minimum, qualifying classes can drop their member lists. Until then, when writing a new class, keep `serialize` writing the members in declaration order with the `*_NVP_` names where there is no reason not to, so it qualifies |
| **`libblitz` package** (E5, D24) | Work, in `afids-conda-package` | The compile-and-run test in the recipe; the manifest names the build that is meant; patches for building only. framework: it also carries `thirdparty/blitz/blitz-7bcf9cf.tar.gz` and builds it when no Blitz is found. When framework is modernized, use the package, and keep the tarball only if a build without conda is still needed; check then whether commit `7bcf9cf` differs from 1.0.2 in anything framework relies on |
| **Start removing `.db` shelves now** (maintainer, 2026-11-09) | Work, can start before anything else here | The sqlite shelve is deprecated and gives a `FutureWarning` (always shown) for `SQLiteShelf` and for `file_name:key` names in `read_shelve`, `write_shelve` and `shelve_time_after`. Only `.xml` and `.bin` (and `.gz` of them) are supported going forward. In each project: (1) take the warning (`swig_shelve.py.sample`, or after E8 `cxx_shelve.py.sample`); (2) list every use: `git grep -n -E "SQLiteShelf|\.db[:\"']|:[a-z_]+[\"']\)"` in the python package, `python/bin` and the tests; (3) change each to a `.xml` or `.bin` file per object (one file where there was one key; a `GenericObjectMap` in one file where several keys must share objects), or retire the program; (4) when the list is empty, say so, and the class can be removed everywhere. Found in geocal on 2026-11-09: `python/bin/abachd` (reads and writes `<file>.db:dem_initial`, `:igc_sba`, `end_to_end.db:dem_mask`), `sba`, `shelve_dir`, `shelve_show`, `shelve_image`, `shelve_igccol`, `shelve_airmspi_igc`, `igc_to_rpc`, `airmspi_dem`, and `tests/bintest/sba_bin_test.py` (`sqlite_shelf.db:igc`, `:dem_initial`). `shelve_dir` and `shelve_show` exist only to look inside a `.db` and go with it. The "_extra_python_init" key has its `.xml`/`.bin` equivalent already (`extra_python_init.py` next to the file). framework: not surveyed; do the same search. Also check job files and saved runs outside the repositories (ecostress-level1 uses a `.json` shelve, which is not affected) |
| **`std::stacktrace`** (E7, D25 to D27) | Work, after the skeleton's E7 | Copy `skeleton_exception.{h,cc}`'s trace code and the `configure` (or CMake) check, including `-Wl,--exclude-libs,libstdc++exp.a` on the library's own link line: geocal and framework are the case it is for (two libraries, possibly built by different gcc versions, in one python). Expect the memory cost in debug builds to be several times the skeleton's 92 MB; measure once and record it. Drop `binutils`/`addr2line` from the environment and recipe if nothing else needs it. macOS: the fallback is Boost.Stacktrace (addresses and exported names); a mac build is wanted where it is cheap, not required. Do not copy the present `addr2line` code |
| **SWIG names** (E8, D28 to D30) | Work, with the bindings conversion | Use the skeleton's names so the three projects match: the shelve module is `cxx_shelve` (geocal's is `sqlite_shelf.py`, framework's `swig_shelve.py`); no `all.py` in the `*_cxx` package; no `skelswig`-style aliases. Breaking the python API is allowed in these changes. Comments: reword history, keep facts about data (`SwigDirector_` names in archives stay, or old archives stop loading) |
| **`python-install` and a stale `python/build`** (E8 finding) | Work, small | `make install` of a python package built by pip from the source tree reuses setuptools' `python/build`, so a module deleted or renamed in the source stays in `build/lib` and is installed again, even after the uninstall-before-install step (it is in the new RECORD). In the skeleton `python-install` now runs `rm -rf python/build` before a normal install (`python/python.am`). Check geocal's and framework's equivalent |
| **Python 3.15 on conda-forge has no `libpython`** (E1 finding, fixed) | Work, take the m4 | `config/m4/ax_python_devel.m4` linked `-lpython3.15` in its "consistency" check and stopped `configure`. Fixed 2026-11-09 in the skeleton's `config/m4` (a commit here; the push to `general-autoconf` is separate): if the link fails, it compiles the same program, and if that works it accepts the headers alone and clears `PYTHON_LIBS` (an extension module needn't link libpython). `build-newest` is back on unpinned python (3.15.2, numpy 2.5.4, nanobind 3.1.0): 248 passed, golden ok. geocal uses the same file, so it needs the fix before its environment moves to 3.15; its SWIG-era targets that really embed python would still need a libpython |
| **gcc 16 and the `compilers` metapackage** (E1 finding) | Check | conda-forge's `compilers` can't be combined with `gxx 16`; use `gxx_linux-64` and `gcc_linux-64` pinned to 16 (see `build-newest/pixi.toml` in the scratch area). nanobind 3.1.0, Boost 1.92 and numpy 2.5 built and passed everywhere else, and `-std=c++26` builds with 0 warnings |
| **Test code can have less debug information than the library** (E7 finding) | Check | A test that checks file and line in a stack trace must look at each frame that has a file, not assume frame N has one: the test programs of the conda-compiler builds had none for the test itself while the library had. See `stacktrace_source_file` in `lib/skeleton_exception_test.cc` |
| **CI is a local script** (`local_ci.md`, maintainer 2026-11-09) | Decision, work later | No Actions or runner; `script/ci_local.sh` clones a ref clean and runs the configurations. Its list should be this plan's builds: default (build, check, install, installcheck), the minimums (gcc 14, Boost 1.84, python 3.13), the canary (`build-newest`, failure reported but not blocking: D20), `--without-boost-serialization`, `--without-std-stacktrace`, `--without-python-bindings`, CMake, style, and `check_all.sh`'s engine-name and samples steps. A clean clone also catches what the scratch builds can't: a new script missing from `EXTRA_DIST`, or an untracked file. geocal keeps its own list in the same script |
| **Archives are trusted input** | Decision | Already the rule. CVE-2026-11460 (an input validation report against Boost.Serialization, acknowledged, no fix) is a reason to keep it and to say so wherever a project reads archives from outside |

## Progress log

| Step | Status | Notes |
|---|---|---|
| Plan written | done | 2026-11-09. Scratch runs in "What was checked while planning". A row pointing here added to `implementation_plan.md` §0 "Notes for geocal"; a line in CLAUDE.md |
| Decisions D19 to D30 | open | D25 to D30 added 2026-11-09 with E7 and E8 |
| E0 baseline | done | 2026-11-09. `check_all.sh` over `build`, `build-gcc14`, `build-noserial`, `build-asan`, `build-clang`: all ok, 0 warnings, 247 passed and 1 xfailed, golden, format, lint, samples ok (build area `baseline/check_all_e0.txt`). `baseline/api_e0.txt` is the API snapshot. Stacktraces from python (through a python subclass override) saved as `baseline/stacktrace_e0_python_build.txt` and `_build-clang.txt`; the C++-only baseline was not saved separately (the python one has the C++ frames and `skeleton_exception_test` checks the shape) |
| E1 oldest and newest builds | done | 2026-11-09. **Oldest:** `build-gcc14` pinned to `libboost-devel = "1.84.*"`; it solves with python 3.13.15 and gcc 14; clean build, 247 passed, golden ok, 0 warnings. **Newest:** `build-newest` (gcc 16.2, Boost 1.92, nanobind 3.1.0, numpy 2.5.4): `compilers` can't be combined with gcc 16, so the pixi file uses `gxx_linux-64 = "16.*"` and `gcc_linux-64 = "16.*"`. 0 warnings, 247 passed, golden ok. nanobind 3.1.0 compiles with gcc 16 (the canary question of the plan: yes). **Finding 1:** conda-forge python 3.15.2 has no `libpython3.15`, and `config/m4/ax_python_devel.m4` ("consistency of all components") links it, so `configure` stops; the canary is pinned to python 3.14 for now. An extension module needn't link libpython, so the check wants relaxing in the shared `config/m4` (not done: it is a shared subtree and geocal uses it). **Finding 2:** `-std=c++26` on gcc 16.2 (CXX overridden): builds with 0 warnings, 247 passed. The lint step fails in `build-gcc14` and `build-newest` only because their environments have no clang headers (lint runs in the first directory, which is `build`). `check_all.sh` usage and CLAUDE.md say what the two builds are |
| E2 macro layer | done | 2026-11-09. `SKELETON_SERIALIZABLE()`, `_SPLIT()`, `_WITH_SPLIT()` in `lib/generic_object.h` (expand to nothing without serialization; the forward declaration of `boost::serialization::access` became `#include <boost/serialization/access.hpp>` inside the `#ifdef`, since a `friend class boost::serialization::access` needs it declared), `SKELETON_BASE_OBJECT_NVP` and `SKELETON_SPLIT_SAVE_LOAD` in `skeleton_serialize_support.h`. `script/serialize_macros.py --prefix` converted 42 places in 19 files (also the two `split_member` calls in `SKELETON_OBSERVER_SERIALIZE`); `--dry-run` after is 0 changes. Doxygen: the API snapshot is identical to `api_e0.txt`, so `PREDEFINED` wasn't needed. `samples.py --write` updated four samples. README "Writing a serialized class". Checks: `build`, `build-gcc14`, `build-noserial`, `build-asan`, `build-clang`, `build-newest` all ok with golden byte for byte; `build-cmake` builds with 0 warnings, ctest 3/3 |
| E3 guard | done | 2026-11-09. `script/check_engine_names.py` (table of allowed files with reasons at its top; `--root`, `--dirs`, `--allow`), run by `check_all.sh` as step `engine_names`. A `friend class boost::serialization::access;` in a new `lib/` header makes it fail (tried, removed) |
| E4 decisions written down | done | 2026-11-09. `cxx_python_rules/README.md`: "Why Boost.Serialization and Blitz" and the interface rule; CLAUDE.md pointers; notes at the top of `serialization_options.md` and `modernization_ideas.md` |
| E5 Blitz package (other repository) | done, not built | 2026-11-09, in `../afids-conda-package/libblitz` (that repository has no commits yet, so the changes are in its working tree, untracked). `blitz_test.cc` (rank 1 to 3, a `Range` expression, `reference()`, a column-major array, `sum`, `#error` without `BZ_THREADSAFE`) and a second script test in `recipe.yaml` that compiles it with `$CXX -std=c++23 -Wall -Wextra -Werror -pthread` and runs it. Checked here by compiling and running the same program against the conda-forge Blitz of the `build` environment (`blitz_test ok`, no warnings); the recipe itself was not built (no `rattler-build` in these environments). README: the rules (patches for building only; code builds against unpatched conda-forge 1.0.2) and which Blitz the manifests mean (conda-forge's; the local build is the same source with warning fixes; channel order decides for geocal, either is correct). The tarball in framework is not touched |
| E7 `std::stacktrace` | done | 2026-11-09. `configure` (`skeleton_common.m4`, after the C++23 check, which it needs): links a program with `std::stacktrace::current()`, first plain, then `-lstdc++exp` (needed by gcc 14 to 16), then the same with `-Wl,--exclude-libs,libstdc++exp.a`; `--without-std-stacktrace`; `SKELETON_HAVE_STD_STACKTRACE` in the private `skeleton_build_config.h`; `STACKTRACE_LIBS` on `libskeleton.la` only (`skeleton.am`; `-ldl` stays for the fallback); the summary says "Stack traces: std::stacktrace" or "Boost.Stacktrace". CMake: the same check (`SKELETON_STD_STACKTRACE` option; `CMAKE_CXX_STANDARD 23` for the check, since CMake's default `-std=c++17` otherwise comes after the flag). `Exception::Data::trace` is `std::shared_ptr<const void>`; the header names neither library; `skeleton_exception.cc` lost `is_et_dyn`, `shell_quote`, `locate`, `addr2line`, `symbolize` and their includes (two `reinterpret_cast`, a `const_cast` and the `popen` NOLINT are gone; one `reinterpret_cast` with a NOLINT is new, for `dladdr`). `binutils` out of `env/linux/pixi.toml`. New scratch build `build-nostdtrace` (the `build` environment, `--without-std-stacktrace`). **D26: A.** Without it a frame with no debug information printed `27# ` (nothing) or a bare function name, where the old text had `__libc_init_first in /usr/lib64/libc.so.6`; so an entry with no description prints its address, and one with no source file gets ` in <module>` from `dladdr`. The unwinder's end marker (`0xffff...`) is dropped. Compared with `stacktrace_e0_python_build.txt`: same frames; function names shorter (`value at exception_sample_nb.cc:14`, not `(anonymous namespace)::PyExceptionSample::value() const at ...`); file names as in the debug information (`../../cxx-python-skeleton/lib/...`, relative to the build directory, where the old text had the absolute path); `[clone .constprop.0]` suffixes gone. Measured in `build`: first `stacktrace()` 370 ms and +87 MB (`ru_maxrss`), later ones 0.5 ms (they were about 2 s each). `nm -D --defined-only .libs/libskeleton.so | grep -c __glibcxx_backtrace` is 0 in `build`, `build-gcc14`, `build-newest`, `build-asan`, `build-clang` and in the CMake library. Tests: C++ `stacktrace_source_file` (each frame that has a file must name the right one; the test is on the stack; this build's test programs may have no debug information while the library has, which broke a stricter first version in the conda-compiler builds) and python `test_stacktrace_through_python_subclass` (in a subprocess). Lint found the `dladdr` cast (`performance-no-int-to-ptr`); NOLINT with the reason. All builds: 248 passed, 0 warnings, golden ok, including `build-nostdtrace`; `build-cmake` ctest 3/3. Not checked: macOS (the fallback is written to compile there: `BOOST_STACKTRACE_GNU_SOURCE_NOT_REQUIRED` under `__APPLE__`; needs one real mac build) |
| E8 SWIG names | done | 2026-11-09. D28 to D30 as recommended. `git mv` of `swig_shelve.py` → `cxx_shelve.py` (+ test, + both samples; `samples.py`, `cxx_python_rules.am`), `iostream_swig.{h,cc}`, `iostream_swig_nb.cc`, `iostream_swig_test.py` → `iostream_sample.*` (class `IostreamSample`, `init_iostream_sample`, `str()` is `IostreamSampleTest`), `cxx_python_rules/all.py` removed (`nanobind.am`, `python.am`, `CMakeLists.txt`, README); `skeleton/__init__.py` does `from skeleton_cxx import *` and builds `__all__` from `skeleton_cxx` (`package_test.py` checks the star import); the shelve module imports its five functions by name, `MutableMapping` replaces `DictMixin`, and the stale python 2/3 comments are gone; `make update-init` (mkinit) regenerated the block. Comments reworded in 25 files (history only → what the code does; the facts about archives kept: `SwigDirector_` names, the pickle form, `golden_archive_test.py`, `director_golden.py`). The three `ax_*swig*.m4` stay (README note). **Finding:** `make install` left a stale `swig_shelve.py` in the prefix although the uninstall-before-install rule ran: the pip install builds in `python/build` (setuptools reuses it, git-ignored), which still had `build/lib/skeleton/swig_shelve.py`, so the file was installed again, listed in RECORD. Fix in `python.am` `python-install`: `rm -rf python/build` before a normal install (geocal's has the same problem, see the notes table). A stale `skeleton_cxx/all.py` also stays in a prefix installed before this change, since automake's install doesn't remove files; deleted by hand in `build` (a fresh prefix has none). Checks: `check_all.sh` over all seven builds ok (248 passed, 1 xfailed, 0 warnings, golden, format, lint, samples, engine names); `make install` + `make installcheck` in `build`: 248 passed, no stale file; `build-cmake` 0 warnings, ctest 3/3; mypy and `ruff format --check` clean. API snapshot against `api_e0.txt`: only `IostreamSwig` → `IostreamSample` plus the docstring changes of E7 (the `Exception` class comment and `stacktrace()`). **The list (step 6):** `git grep -il swig -- . ':!claude_notes' ':!configure' ':!aclocal.m4' ':!*Makefile.in'` lists only: `CLAUDE.md`, `README.md`, `README.git` (naming history); `config/m4/ac_msp.m4`, `ax_pkg_swig.m4`, `ax_swig_enable_cxx.m4`, `ax_swig_python.m4` (shared subtree, geocal uses them); `cxx_python_rules/README.md`, `nanobind/README.md`, `lib/DirectorNotes.md`, `nanobind/i_to_nanobind.py`, `script/boost_to_std_ptr.py` (history and migration tools); `cxx_python_rules/nanobind/cxx_python_rules_nb.h`, `blitz_array.h`, `type_registry.h`, `cxx_python_rules/_nanobind_support.py`, `unit_test_data/golden/director_python.xml`, `director_python_user.xml` (facts about archives, the SWIG typemaps replaced, and the class named in them); and the python tests that say how the SWIG bindings behaved (`array_typemap_sample_test.py`, `column_major_sample_test.py`, `cxx_python_rules_sample_test.py`, `director_example_test.py`, `golden_archive_test.py`, `multi_base_example_test.py`, `numpy_sample_test.py`, `observer_example_test.py`, `overload_thread_test.py`, `printing_test.py`, `fixtures/director_golden.py`). Anything else is new |
| E9 final check | done | 2026-11-09. Every build cleaned first, then `check_all.sh` over `build`, `build-gcc14`, `build-noserial`, `build-asan`, `build-clang`, `build-newest`, `build-nostdtrace`: all ok, 0 warnings, 248 passed and 1 xfailed (E0: 247; +1 python stack trace test; the C++ `stacktrace_source_file` test is the 72nd case), golden, format, lint, samples and engine names ok (build area `baseline/check_all_e9.txt`). `build-cmake`: 0 warnings, ctest 3/3. API snapshot differs from `api_e0.txt` only by the `IostreamSample` rename and the E7 docstrings. The notes table above and `implementation_plan.md` §0 are updated, and the review's §4.5, §5.1 and §9 point here. `local_ci.md` (rifle's CI research, added to this commit) replaces the JPL-runner CI plan: row in the notes table, `implementation_plan.md` §0, CLAUDE.md and the second fix plan say so. Not done: E5 (other repository); a macOS build; the python 3.15 `configure` check (shared `config/m4`) |
