# Prototypes for framework (plan)

**Date:** 2026-11-12. **Status:** plan only; nothing here has been built. Code work starts when the maintainer
says so (`CLAUDE.md`).
**Written from:** a review of framework's plan (`../refractor-framework/claude_notes/modernization_plan.md`, its
§11 "What is worth prototyping in the skeleton") against what geocal found in its Phase 0 and Phase 1
(`../geocal-repo/claude_notes/modernization_progress_log.md` and the "Current state and open items" block of
`cpp_modernization_and_library_plan.md`, both of 2026-11-12), and against this repository's tree at `b10b11a`
plus the staged `env/` and `script/ci_local.sh` work.

## 1. What this is for

framework (ReFRACtor) follows geocal through the same modernization, with about 300 binding files where the
skeleton has 20. Some of its questions are about the shared rules library or about a pattern used 50 to 300
times, and are cheaper to settle here, where every build flavor and check already exists, than there.

Rules for this work:

* **framework is a peer, not a follower** (its plan §0). Nothing here is a gate for framework: if a step turns
  out to cost more here than trying it in framework would, drop it and say so in the log below.
* **Only questions the skeleton can answer cheaply.** What needs framework's code, data or Fortran is listed in
  §5 and stays there.
* **The shared rules stay buildable with gcc 14.** framework's floor is gcc 16; the skeleton's and geocal's is
  gcc 14. A gcc 16 feature goes behind a feature-test macro, and the `minimums` configuration proves the gcc 14
  side still builds.
* **Each step ends with a result framework can copy:** a sample and its tests, a converter test, or a written
  decision. The result also gets a row in `implementation_plan.md` §0 "Notes for geocal (and framework)", so
  geocal sees it too.
* **Commit policy:** `CLAUDE.md` (stage, don't commit), unless the maintainer says otherwise for this plan as
  was done for the E steps.
* Steps are named **P** (prototype), so they can't be confused with S, R, F, T and E here, geocal's numbered
  phases, or framework's F phases ("framework F5" below always means framework's plan).

## 2. What geocal's Phase 0 and 1 changed in the picture

Only the findings that bear on what to prototype. framework's plan §13 has the full sync note.

| geocal finding (2026-11-10 to 12) | Bearing here |
|---|---|
| `serialize_macros.py --prefix GEOCAL` converted 292 files but needed two macros the skeleton doesn't have (`GEOCAL_BASE_OBJECT(BASE)`, a base written without a name of its own; `GEOCAL_EXPORT_IMPLEMENT(NAME)`, a class that instantiates its own `serialize`) and hand edits for a base type with a comma in it and a `friend` line between the declarations | The skeleton's macro set and script have drifted from their first real user. framework has more template bases (`SubStateVectorArray<T>`, `Observer<T>`) and already has part of a macro layer (`FP_NVP`, `FP_BASE`, `FP_GENERIC_BASE`, `FP_IMPLEMENT`, 658 `FP_IMPLEMENT`/`FP_EXPORT_KEY` lines). P1, P3 |
| geocal's `.clang-tidy` now differs from the skeleton's with reasons: `cppcoreguidelines-prefer-member-initializer` off (its fixes moved assignments ahead of the code they depend on), `performance-enum-size` off, `AllowMissingMoveFunctions` instead of `AllowMissingMoveFunctionsWhenCopyIsDeleted` | "The same file in all three" is no longer true. P1 |
| **Blitz arrays share data when copy-constructed and copy elements when assigned**, so defaulted move operations on a class with a Blitz member break `std::swap`. `ArrayAd` and `AutoDerivative` stay copy-only | The same classes are the core of framework. The skeleton has no test that pins this. P1 |
| Naming a suite in `--run_test` also runs its test cases marked `disabled()` | framework's ctest names each suite this way, and so would any per-suite list in the skeleton's CMake build. P4 |
| Per test case run directories (`GlobalFixture` changes into `test_runs/<suite>/<case>/`) found four tests that read another test's files | The skeleton's `GlobalFixture` doesn't do this. P4 |
| The first debug build with Blitz bounds checks, and the sanitizer build, each found library bugs; the hand-configured ASan build of the skeleton had not used ASan at all | framework copies its build options from the CMake reference build, which has neither option. P4 |
| The Blitz serialization fix was taken as the skeleton has it: a loaded array is always row-major. Right for geocal, which has no column-major array | **Not right for framework**, see P2 |
| `modernize-make-shared` doesn't see `boost::shared_ptr`; geocal moved the conversion to after the pointer script | No skeleton work; framework's plan is corrected |

## 3. What the skeleton has today, against framework's list

Checked 2026-11-12 by reading the tree (nothing was built).

| framework §11 item | In the skeleton today | Step |
|---|---|---|
| 1. Converter support for framework's macros | `i_to_nanobind.py` knows `%python_attribute` and its `_with_set_virtual`, `_abstract`, `2` and `_std_array` forms, `%base_import`, `%python_export`, `%pickle_*`, `%feature("director")`, one director-serialization macro name (an option). It does not expand file-local `%define` macros, and has no `_derived`/`_nonconst` forms, `%fp_shared_ptr`, `%rename`, `%set_output`. **There is no test of the converter**: the `.i` files it was run on were deleted in S6.6 | P5 |
| 2. Template-instance directors beyond `Observer<T>` | `observer_nb.h` binds `Observer<T>`/`Observable<T>` from function templates, with `T` a class only | P6 |
| 3. Abstract virtual properties overridden from Python | The converter writes them (`pure=`), but the only sample is `_with_set_virtual` (`_v_weight`) | P6 |
| 4. A class-template family bound from one function template | None | P7 |
| 5. `blitz::Array<AutoDerivative<double>, N>` across the boundary | None; the skeleton has no `AutoDerivative`-like type | P7 |
| 6. A test that pins the `ABCMeta` conflict | None | P8 |
| 7. Python subclass with a Python mixin, pickled and deep-copied | None (`serialize_nested_test.py` covers the nested write only) | P8 |
| 8. Column-major array as a serialized member | `ColumnMajorSample` exists and crosses the Python boundary; **it is not serialized**, and its comment says a class like it "would copy into column-major order after loading" | P2 |
| 9. CMake reference build at parity | Library, module, docstring table, tests as two ctests (`cpp`, `python`), the stacktrace check, install and a consumer test; `ci_local.sh` has a `cmake` configuration. No sanitizer, coverage or `-Werror` option, no stubs, no per-suite tests | P4 |
| 10. Checked `layout_left` views (`fortran_view`) | `blitz_mdspan.h` makes `layout_left` views; nothing checks and throws | P9 |
| 11. luabind with `std::shared_ptr` holders | Not here: see §5 | — |
| (new) `md` = `std::mdspan` with gcc 16 | The alias header is Kokkos only. `md::submdspan` is used once (`raster_sample.cc`); libstdc++ 16 has it only in C++26 | P0 |
| (new) clang 22 against libstdc++ 16 | `env/clang` uses gcc 15's libstdc++; `env/newest` has gcc 16 but builds with gcc | P0 |

## 4. The steps

Order: P0 to P4 are small and are wanted before framework's F0 and F1. P5 to P8 are wanted before framework's
F5 rehearsal (its F5 step 0), and P5 is the largest. P9 waits for framework's F6.

### P0. The shared rules with gcc 16: `std::mdspan`, clang

*Question.* framework's `md` is `std::mdspan`, and its lint and clang builds run against libstdc++ 16. Nobody
has built the rules that way.

1. `cxx_python_rules_mdspan.h`: use `<mdspan>` and `namespace md = std;` when `__cpp_lib_mdspan` is defined,
   Kokkos otherwise, with one macro to force Kokkos (a project on gcc 16 that still wants `submdspan` in C++23).
2. Build and test in `env/newest` (gcc 16) both ways. List every place the two differ; the known one is
   `md::submdspan`. Decide what `raster_sample.cc` does under `std` (slice through Blitz and take the view, or
   a small `layout_stride` helper in `blitz_mdspan.h`), since framework's Tier B code will copy it.
3. A clang 22 build and `make lint` against gcc 16's libstdc++ in C++23 mode (an `env/clang16`, or a switch on
   the existing configuration). If clang 22 can't parse it, find the version that can.

*Done when:* `minimums` (gcc 14, Kokkos) and `newest` (gcc 16, `std`) both pass with the same header, and the
clang result is written down. *Goes to:* framework F0 step 5 (the "check clang first" item) and §7.1.

### P1. Carry geocal's Phase 1 findings back

*Question.* Which of geocal's deviations from the skeleton are geocal's own, and which should the shared files
have? Copies drift (geocal plan §0.3 item 5); this is the first exchange in the geocal → skeleton direction.

1. `.clang-tidy`: diff with geocal's and decide each difference (`prefer-member-initializer`,
   `performance-enum-size`, the `special-member-functions` option, the `bugprone-*` exclusions). Where the
   skeleton keeps a check geocal dropped, say why in the file.
2. The two macros geocal added (`*_BASE_OBJECT`, `*_EXPORT_IMPLEMENT`): add them to `generic_object.h.sample`
   and `serialize_support.h.sample` with a sample class each, or record why they are geocal's alone.
3. **A test that pins the Blitz copy rule:** a class with a `blitz::Array` member and defaulted move operations,
   `std::swap` of two of them, and the result written in `cxx_python_rules/README.md` ("classes holding Blitz
   arrays are copy-only"). Ten lines, and it is the reason for a `.clang-tidy` option in all three projects.
4. Smaller: `[[maybe_unused]]` on the `version` parameter of `serialize` in the samples (geocal's choice for
   unused parameters; framework has an `UNUSED()` macro in 303 files and can then follow either).

*Done when:* the diff of the two `.clang-tidy` files is only comments and paths, or each remaining difference
has its reason in both. *Goes to:* framework F1 step 5.

### P2. Blitz serialization: loading into a column-major member

*Question.* What should `load` do when the array it loads into is column-major? This is the one place where
the fix geocal took is not enough for framework.

*Facts (read 2026-11-12, not run).* The skeleton's and geocal's `load` always makes a new row-major array.
framework's own copy saves through `to_c_order` (so the archive is row-major) and loads with
`A.resize(...)` followed by a raw read into `A.data()`: if the target is column-major, `resize` keeps that
order and the row-major values land scrambled. A member that Fortran reads through `dataFirst()` must be
column-major after loading, so "always row-major" trades a scrambled array for one in the wrong order for its
user. (framework's LIDORT and VLIDORT `*_masters` classes serialize through a Fortran file instead, so they
don't use this path; which other classes hold column-major members is framework's F0 step 9 check.)

1. Serialize `ColumnMajorSample`, with a constructor that makes its member column-major (as framework's
   classes do) and a default constructor that Boost uses on load.
2. Try both rules and pick one: (a) `load` keeps the target's storage order when the target has one that
   isn't the default, filling it element by element; (b) always row-major, and the class converts in its own
   `load`. (a) needs no code in the classes; check what it does for a default-constructed target, a reversed
   one, and a target that is a view.
3. The archive must not change: the golden files byte for byte, plus a new golden entry for the sample.
4. Tests: save column-major and load into column-major, row-major into column-major, column-major into
   row-major, each compared element by element and by passing `dataFirst()` to an `extern "C"` function that
   reads the buffer in Fortran order.

*Done when:* the rule is decided (a decision row in `implementation_plan.md` §13), implemented in the
`.sample` files, and geocal's copy is shown to be unaffected (it has no column-major arrays).
*Goes to:* framework F0 step 9 (the Blitz serialization row).

### P3. `serialize_macros.py` on framework's shapes

*Question.* How much of framework's serialization code does the script convert, and what does it leave?

1. Run the script with `--prefix FP` in dry-run mode over a copy of framework's `lib/` (read-only for
   framework) and record: files changed, places changed, and every construct it leaves, grouped by shape.
2. Expect at least: bases with a comma (`SubStateVectorArray<X>`, the hand case geocal met), framework's
   existing `FP_BASE`/`FP_GENERIC_BASE` (a `void_cast_register`, not a `base_object`), `FP_IMPLEMENT`, the
   observer macros (`FP_EXPORT_OBSERVER_KEY`, `FP_OBSERVER_SERIALIZE`), `UNUSED(version)`, and code inside
   `#ifdef FP_HAVE_BOOST_SERIALIZATION` (framework deletes those guards first, its F0 step 7).
3. For each shape seen more than a few times: a sample here and a script test, so the script handles it. The
   script has no tests today; add the ones for the shapes it already handles while there.

*Done when:* the dry run leaves a list short enough to do by hand, with its count recorded.
*Goes to:* framework F1 step 8.

### P4. The CMake reference build at parity

*Question.* framework builds with CMake and copies from `CMakeLists.txt`. What does the autotools build have
that the CMake one lacks?

1. Options, with the names framework's plan uses as a pattern: sanitizers (ASan and UBSan, `-DBZ_DEBUG` dropped
   with UBSan, the leak suppressions, the Python tests preloading the runtimes), coverage, `-Werror`. For the
   sanitizer option, check the flags really are on the compile lines.
2. Debug builds get `-DBZ_DEBUG` and no `-DNDEBUG` under conda's activation (the autotools fix T6.11; check
   what CMake does with conda's `CPPFLAGS`).
3. **One ctest per Boost suite**, from `--list_content`, with the two things geocal found: a suite named in
   `--run_test` also runs its `disabled()` cases, so exclude them by name; and the list must fail when it is
   out of date. Add a `disabled()` case to a sample suite to prove the first.
4. **Per test case run directories** in `GlobalFixture` (geocal's Phase 0 step 7: `test_runs/<suite>/<case>/`,
   emptied first and kept afterwards), for both builds. Run in random order once.
5. Stubs (`nanobind.stubgen` as a build step) and the docstring-name test, if the CMake build lacks them.
6. `ci_local.sh cmake` runs the sanitizer variant too.

*Done when:* each row of a short table "autotools has / CMake has" in `README.md` or `CLAUDE.md` is yes on
both sides or has a reason. *Goes to:* framework FT0 (the disabled tests, test directories), F0 step 4.

### P5. The converter: framework's vocabulary, and tests

*Question.* What does `i_to_nanobind.py` do with framework's 302 `.i` files, and can its output be trusted
after it is changed?

1. **Tests first.** The converter has none. Take the `.i` files of the last SWIG commit (`277b657`) as input
   fixtures with the committed `*_nb.cc` style as expected output, so a change to the converter shows as a
   diff. Small fixtures, one per feature.
2. **A dry run over framework's `.i` files** (read-only there), counting per file: converted, `HAND CONVERT`
   blocks and their kinds, parse failures. This is the measurement framework's F5 step 0 needs, a week or
   more before it is needed.
3. Then the vocabulary, most frequent first (framework's counts): `%fp_shared_ptr` (570; a name option, like
   the director-serialization macro), the `_derived`, `_nonconst` and `_derived_nonconst` attribute forms
   (about 70), expansion of file-local `%define` macros (`%sub_state_virtual_func`, `%array_ad_template`,
   `%map_interpolate_template`, 7 local macros), explicit `template<> class X<T>` specializations, nested
   enums used across files, `%rename`, `%set_output`. Each with a fixture.
4. The generated RT interface `.i` files (about 7.5k lines, regular) as one fixture family: they must convert
   with no `HAND CONVERT` at all, since nobody will fix them by hand.

*Done when:* the dry run's `HAND CONVERT` count is recorded before and after, and what is left is listed by
kind. *Goes to:* framework F5 steps 0, 2, 3.

### P6. Director shapes framework has and the skeleton doesn't

One sample class each, C++ test, binding, Python test with a subclass (override called from C++, exception
through C++, pickle, kept alive by C++), under ASan:

1. `Observer<T>` with `T` a `std::shared_ptr<X>` and a `std::vector<std::shared_ptr<X>>`: `notify_update`
   gets a `const std::shared_ptr<X>&`. Does `CXX_PYTHON_RULES_NB_OVERRIDE_REF` handle it, and does the Python
   override see the same object?
2. **A class template with virtuals as a director** (`SubStateVectorArray<T>`-like): one trampoline template
   and one binding function template, instantiated for two `T`, plus a class derived from an instance.
3. **A director deep in a virtual diamond**: a director class added under `VirtualDiamondExample`'s
   `Diamond` (framework's `ObservationSvImpBase`, `GenericStateImpBase`).
4. **A pure virtual property** (`%python_attribute_abstract`): the `_v_<name>` override, and the error a
   subclass gets when it doesn't override.

*Goes to:* framework §6.4, F5 step 4.

### P7. A class-template family and auto-derivative arrays

1. `ArrayAd<T, N>`-like: a small class template over rank bound from one function template with the Python
   names framework uses (`X_double_1` ... `X_double_4`), pickled, and returned from a method of another class.
2. A minimal `AutoDerivative`-like value type (a value and a gradient array) with its arithmetic operators
   bound by hand (framework's are in `%extend` and `%pythoncode`), and the decision framework's §6.5 asks for:
   a `blitz::Array<AD, N>` argument converted from a numpy object array, or refused in favor of the `ArrayAd`
   class. geocal has the same types (`ArrayAd`, `AutoDerivative`), so the answer serves both.

*Goes to:* framework §6.5, its open question on `blitz::Array<AutoDerivative<double>, N>`.

### P8. Python-side contracts downstream code relies on

Tests only, no new C++ beyond what P6 adds. Each pins behavior refractor-muses depends on (framework §3.3):

1. `class X(Base, metaclass=abc.ABCMeta)` raises `TypeError: metaclass conflict`: a test that expects it, so
   the behavior is pinned and a nanobind release that changes it is noticed.
2. A Python subclass of a director with a **Python mixin as a second base**, in both base orders: construct,
   override, `pickle` and `copy.deepcopy` while it holds C++ objects (with a `weak_ptr` among them, the case
   F1.1 fixed), `__reduce__`/`__getstate__` defined by the subclass.
3. `None` for a `shared_ptr` argument whose C++ default is null, and the `TypeError` where it isn't allowed.
4. Keyword arguments named after the C++ parameters, and `isinstance` against a primary and a secondary base
   (the documented `False`).

*Goes to:* framework FT6 (the contract suite is written against these), §6.7, §9.

### P9. Checked column-major views (waits for framework F6)

`fortran_view(A)` (a `layout_left` `mdspan` over a Blitz array, throwing unless it is contiguous and
column-major) and `fortran_copy(A)`, with an `extern "C"` callee that takes a pointer and extents, as
`raster_sample` does for row-major. Decide whether they belong in `blitz_mdspan.h` (shared) or in framework.
Under `std::mdspan` there is no `submdspan` in C++23 (P0).

### Also worth doing once: the size of 300 binding files

Not a pattern but a measurement the skeleton makes cheaply: generate about 300 small synthetic classes and
their binding files (a script, not committed), build the module, and record build time (serial and parallel),
module size, import time and stub generation time, with and without `NB_STATIC`. framework's §6.8 says
"measure the build time before and after"; this gives the "after" early enough to change the design (one
module or several object libraries).

## 5. Not for the skeleton

| Item | Why not here | Where |
|---|---|---|
| luabind with `std::shared_ptr` holders and `enable_shared_from_this` on a virtual base (framework §11 item 11) | Needs Lua and luabind, which the skeleton doesn't have and shouldn't gain; it is a twenty-line standalone program | framework's Lua compile-check environment (its F0 step 2), before its F4 step 4 |
| The RT interface generator and its templates | Another repository and framework's Fortran | framework Q19, at its F1 |
| GSL wrappers, HDF5, the Fortran drivers, `ArrayAd` itself | framework's code; the skeleton exercises none of these libraries | framework F6 |
| The configuration fixtures, golden corpus, timing and numerical baselines | framework's data | framework F0 |
| The VLIDORT package, the supplement's environment | Packaging | `refractor-build-supplement` |

## 6. Progress log

| Date | Step | Result |
|---|---|---|
| 2026-11-12 | Plan written | This document. Not reviewed by a second session yet |
