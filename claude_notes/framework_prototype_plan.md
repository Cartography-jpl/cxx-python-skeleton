# Prototypes for framework (plan)

**Date:** 2026-11-12, revised the same day after an independent review (§6). **Status:** plan only. Nothing
has been built; two of the planned dry runs were tried by the reviewer and their results are recorded below
(P3, P5). Code work starts when the maintainer says so (`CLAUDE.md`).
**Written from:** a review of framework's plan (`../refractor-framework/claude_notes/modernization_plan.md`, its
§11 "What is worth prototyping in the skeleton") against what geocal found in its Phase 0 and Phase 1
(`../geocal-repo/claude_notes/modernization_progress_log.md` and the "Current state and open items" block of
`cpp_modernization_and_library_plan.md`, both of 2026-11-12), and against this repository's tree at `b10b11a`
plus the `env/` and `script/ci_local.sh` work committed in `0d40e1c`.

## 1. What this is for

framework (ReFRACtor) follows geocal through the same modernization, with about 300 binding files where the
skeleton has 20. Some of its questions are about the shared rules library or about a pattern used 50 to 300
times, and are cheaper to settle here, where every build flavor and check already exists, than there.

Rules for this work:

* **framework is a peer, not a follower** (its plan §0). Nothing here is a gate for framework: if a step turns
  out to cost more here than trying it in framework would, drop it and say so in the log below. Each step
  says what framework does if the step isn't done in time.
* **Only questions the skeleton can answer cheaply.** What needs framework's code, data or Fortran is listed in
  §5 and stays there.
* **The shared rules stay buildable with gcc 14.** framework's floor is gcc 16; the skeleton's and geocal's is
  gcc 14. A gcc 16 feature goes behind a feature-test macro, and the `minimums` configuration proves the gcc 14
  side still builds.
* **Edit the live files, not the samples.** `.sample` files are generated (`CLAUDE.md`): change the file in
  `lib/` and run `script/samples.py --write`.
* **Each step ends with a result framework can copy:** a sample and its tests, a converter test, or a written
  decision. The result also gets a row in `implementation_plan.md` §0 "Notes for geocal (and framework)", so
  geocal sees it too.
* **Commit policy:** `CLAUDE.md` (stage, don't commit), unless the maintainer says otherwise for this plan as
  was done for the E steps.
* Steps are named **P** (prototype), so they can't be confused with S, R, F, T and E here, geocal's numbered
  phases, or framework's phases. Below, "framework F5" and the like always mean framework's plan, and
  "second fix plan F1.1" and the like always name one of this repository's fix plans.

## 2. What geocal's Phase 0 and 1 changed in the picture

Only the findings that bear on what to prototype. framework's plan §13 has the full sync note.

| geocal finding (2026-11-10 to 12) | Bearing here |
|---|---|
| `serialize_macros.py --prefix GEOCAL` converted 292 files but needed two macros the skeleton doesn't have (`GEOCAL_BASE_OBJECT(BASE)`, a base written without a name of its own; `GEOCAL_EXPORT_IMPLEMENT(NAME)`, a class that instantiates its own `serialize`) and hand edits for a base type with a comma in it and a `friend` line between the declarations | The skeleton's macro set and script have drifted from their first real user. P1, P3 |
| geocal's `.clang-tidy` now differs from the skeleton's with reasons: `cppcoreguidelines-prefer-member-initializer` off (its fixes moved assignments ahead of the code they depend on), `performance-enum-size` off, `AllowMissingMoveFunctions` instead of `AllowMissingMoveFunctionsWhenCopyIsDeleted`, four more `bugprone-*` checks off, `bugprone-exception-escape.CheckedSwapFunctions`; and three checks waiting for its Phase 6 (`modernize-pass-by-value`, `performance-unnecessary-value-param`, `modernize-avoid-c-arrays`) | "The same file in all three" is no longer true. framework's maintainer decided (2026-11-12) to take geocal's settings where the reason holds. P1 |
| **Blitz arrays share data when copy-constructed and copy elements when assigned**, so geocal keeps `ArrayAd` and `AutoDerivative` without defaulted moves | The same classes are the core of framework. A probe by framework's reviewer (gcc 16.2) showed more: **any** class with a Blitz member and memberwise copies, with or without moves, breaks `std::swap`; only a user-written deep copy is safe. The skeleton has no test that pins this. P1 |
| The first debug build with Blitz bounds checks, and the sanitizer build, each found library bugs; the hand-configured ASan build of the skeleton had not used ASan at all | framework copies its build options from the CMake reference build, which has neither option. P4 |
| The Blitz serialization fix was taken as the skeleton has it: a loaded array is always row-major | **Fits framework too** (corrected by the review): its classes with column-major members load into an empty array and convert in their own `load`. What is missing is a sample of that convention and two element types. P2 |
| Naming a suite in `--run_test` also runs its `disabled()` cases; per test case run directories found four tests that read another test's files | framework already has one ctest per suite and takes the directory change from geocal directly. Useful to the skeleton's own CMake build, not a framework prototype: §5 |
| `modernize-make-shared` doesn't see `boost::shared_ptr`; geocal moved the conversion to after the pointer script | No skeleton work; framework's plan is corrected |

## 3. What the skeleton has today, against framework's list

Checked 2026-11-12 by reading the tree, and checked again by the reviewer.

| framework §11 item | In the skeleton today | Step |
|---|---|---|
| 1. Converter support for framework's macros | `i_to_nanobind.py` knows `%python_attribute` and its `_with_set_virtual`, `_abstract`, `_nonconst`, `2` and `_std_array` forms, `%base_import`, `%python_export`, `%pickle_*`, `%feature("director")`, one director-serialization macro name (an option). **It accepts but mis-converts** the `_derived` and `_derived_nonconst` forms (a plain property with no `_v_<name>` override in the trampoline, so a Python override is ignored) and **drops `%rename` without a mark**. `%fp_shared_ptr` and `%shared_ptr` become `HAND CONVERT`. It does not expand file-local `%define` macros or know `%set_output`. **There is no test of the converter** (the `.i` files it was run on were deleted in S6.6; `277b657` has all 22), and **it aborts on framework's files** (P5) | P5 |
| 2. Template-instance directors beyond `Observer<T>` | `observer_nb.h` binds `Observer<T>`/`Observable<T>` from function templates, instantiated for two class types | P6 |
| 3. Abstract virtual properties overridden from Python | The converter writes them (`pure=`), but the samples (`_v_weight`, `_v_cache_valid_flag`) are both `_with_set_virtual` | P6 |
| 4. A class-template family bound from one function template | None | P7 |
| 5. `blitz::Array<AutoDerivative<double>, N>` and `blitz::Array<std::string, N>` across the boundary | None; the caster supports "only numbers and bool" (`blitz_array.h`), and the skeleton has no `AutoDerivative`-like type | P7 |
| 6. A test that pins the `ABCMeta` conflict | None | P8 |
| 7. Python subclass with a Python mixin, pickled and deep-copied | None (`serialize_nested_test.py` covers the nested write only) | P8 |
| 8. Column-major array as a serialized member | `ColumnMajorSample` exists and crosses the Python boundary; **it is not serialized**, and its comment says a class like it "would copy into column-major order after loading" | P2 |
| 9. CMake reference build at parity | Library, module, docstring table, three ctests (`cpp`, `python`, `consumer`), the stacktrace check, install; `ci_local.sh` has a `cmake` configuration. One option (`SKELETON_STD_STACKTRACE`): no sanitizer, coverage or `-Werror` option, no stubs | P4 |
| 10. Checked `layout_left` views (`fortran_view`) | **Nothing to build on:** `blitz_mdspan.h`'s `to_mdspan` returns a `layout_stride` view for every array; `layout_left` appears only in a test, as input to `to_blitz` | P9 |
| 11. luabind with `std::shared_ptr` holders | Not here: see §5 | — |
| (new) `md` = `std::mdspan` with gcc 16 | The alias header is Kokkos only. `md::submdspan` is used once (`raster_sample.cc:85`); libstdc++ 16.2 defines `__cpp_lib_submdspan` only above C++23 | P0 |
| (new) clang 22 against libstdc++ 16 | `env/clang` locks gcc and libstdc++ 15.3; `env/newest` has gcc 16 but builds with gcc. One data point: clang++ 22.1.8 with `--gcc-install-dir` at gcc 16.2 parsed `<mdspan>` in C++23 mode | P0 |
| (new) Director virtuals with several arguments, one changed in place | `CXX_PYTHON_RULES_NB_OVERRIDE_REF` takes exactly one argument; the converter writes `HAND CONVERT` for anything else | P6 |

## 4. The steps

**Order, against framework's** (FT0, FT, F0, F1, ..., the F5 rehearsal):

1. Before framework's F0: P4's coverage option (framework adds its own in FT1, before F0; do this first or
   framework writes its own), then P2, P0 and the rest of P4.
2. Before framework's F1: P1, P3.
3. As early as possible, because it is a measurement others wait for: **P5 step 1**, which makes the converter
   run on framework's files at all.
4. Before framework's F5 rehearsal: the rest of P5, P6, P7, the 300-file measurement. P8 before F5's
   acceptance.
5. P9 waits for framework's F6.

Nothing here is needed by framework's FT0.

### P0. The shared rules with gcc 16: `std::mdspan`, clang

*Question.* framework's `md` is `std::mdspan`, and its lint and clang builds run against libstdc++ 16. Nobody
has built the rules that way.

1. `cxx_python_rules_mdspan.h`: use `<mdspan>` and `namespace md = std;` when `__cpp_lib_mdspan` is defined,
   Kokkos otherwise, with one macro to force Kokkos (a project on gcc 16 that still wants `submdspan` in C++23).
   Record the choice in the installed configuration header, so a consumer compiled with another `-std` gets
   the same `md` as the library.
2. Build and test in `env/newest` (gcc 16) both ways. List every place the two differ; the known one is
   `md::submdspan`. Decide what `raster_sample.cc` does under `std` (slice through Blitz and take the view, or
   a small `layout_stride` helper in `blitz_mdspan.h`), since framework's Tier B code will copy it.
3. A clang 22 build and `make lint` against gcc 16's libstdc++ in C++23 mode (an `env/clang16`, or a switch on
   the existing configuration). If clang 22 can't parse it, find the version that can.
4. Reword `CLAUDE.md`'s "no `std::mdspan`: use `Skeleton::md`" to match.

*Done when:* `minimums` (gcc 14, Kokkos) and `newest` (gcc 16, `std`) both pass with the same header, and the
clang result is written down. *Goes to:* framework F0 step 5 (the "check clang first" item) and §7.1.
*If not done:* framework tries clang on one of its own files first, as its plan already says.

### P1. Carry geocal's Phase 1 findings back

*Question.* Which of geocal's deviations from the skeleton are geocal's own, and which should the shared files
have? Copies drift (geocal plan §0.3 item 5); this is the first exchange in the geocal → skeleton direction.

1. `.clang-tidy`: diff with geocal's and decide each difference: `prefer-member-initializer`,
   `performance-enum-size`, the `special-member-functions` option, the four extra `-bugprone-*` exclusions,
   `bugprone-exception-escape.CheckedSwapFunctions`, and the three checks geocal holds back until its
   Phase 6 (they are on here because the skeleton has no SWIG). Where the skeleton keeps a check geocal
   dropped, say why in the file.
2. The two macros geocal added (`*_BASE_OBJECT`, `*_EXPORT_IMPLEMENT`): add them to `lib/generic_object.h` and
   `lib/skeleton_serialize_support.h` with a sample class each (then regenerate the samples), or record why
   they are geocal's alone.
3. **A test that pins the Blitz copy rule**, three classes with a `blitz::Array` member: memberwise copy and
   move (rule of zero), defaulted copy with no moves, and a user-written deep copy. `std::swap` two objects of
   each; the first two end with the same values in both, the third is correct. Write the result in
   `cxx_python_rules/README.md`: a class with a Blitz member is safe to swap, sort or erase only with a deep
   copy, and a class with a deep copy never gets defaulted moves.
4. Smaller: `[[maybe_unused]]` on the `version` parameter of `serialize` in the samples (geocal's choice for
   unused parameters; framework has an `UNUSED()` macro in 303 files and can then follow either).

*Done when:* the diff of the two `.clang-tidy` files is only comments, paths and the SWIG-held checks, or each
remaining difference has its reason in both. *Goes to:* framework F1 step 5.
*If not done:* framework starts from the skeleton's list with geocal's settings (its §0, tenth round).

### P2. Blitz serialization: a column-major member, and two element types

*Question.* Is the rules library's Blitz serialization ready for framework's classes? (The first version of
this step asked whether `load` should keep a column-major target's order. The review answered it: no.)

*Facts (read by two reviewers, 2026-11-12; not run).* The skeleton's `load` makes a new row-major array and
rebinds the target to it. framework's own copy saves through `to_c_order` and loads with `A.resize(...)`,
which keeps the target's storage order, then reads raw into `A.data()`; that would scramble a column-major
target, but it never meets one. The nine serialized framework classes with column-major members
(`twostream_interface.h`, `first_order_interface.h`) have empty default constructors, so Boost loads into an
empty row-major array, and each class's `load` converts afterwards (`x_.reference(to_fortran(x_))`, 304
lines). So framework already uses "always row-major, the class converts", and the skeleton's fix is safer than
its current code. "`load` keeps the target's order" would be new behavior nothing needs: rejected.

1. Serialize `ColumnMajorSample` the way framework's classes do it: a default constructor that leaves the
   member empty, and a `load` that converts to column-major. This is the sample of the convention.
2. Tests: save column-major and load, compared element by element and by passing `dataFirst()` to an
   `extern "C"` function that reads the buffer in Fortran order; a class that forgets the conversion, to show
   what the mistake looks like; a golden entry for the sample; the existing golden files unchanged.
3. **Element types framework serializes and the type list rejects:** `blitz::Array<char, N>` and an array of
   a class type (`blitz::Array<AutoDerivative<double>, N>` there; here P7's auto-derivative type, or a small
   struct until P7 exists). Add both to the type list with tests and golden entries. This, not storage order,
   is what stops framework from taking the file.
4. Note in the header comment what framework's old code did with a reversed target (`A.data()` after `resize`
   points at the logical first element, so the raw read ran out of bounds; read from the Blitz source, not
   run), since a session porting the fix will meet the old code.

*Done when:* the sample, the two element types and their golden entries are in, and geocal's archives are
byte for byte unchanged. *Goes to:* framework F0 step 9 (the Blitz serialization row).
*If not done:* framework adds the two element types to its own copy of the file and offers them back.

### P3. `serialize_macros.py` on framework's shapes

*Result (the reviewer ran the script's `--dry-run`, which writes nothing, 2026-11-12).*
`script/serialize_macros.py --dry-run --prefix FP lib` over framework: **634 changes in 455 files.** Left
alone: 163 lines in 14 files, of which 152 are in the support files that are allowed to name Boost
(`blitz_array_serialize_support.{h,cc}`, `boost_rational_serialize_support.*`, `fp_serialize_support.h`,
`generic_object.h`). The rest: **10 direct `void_cast_register` lines in 7 files** (`array_ad.cc`,
`array_ad_with_unit.cc`, `array_with_unit.cc`, `auto_derivative.cc`, `auto_derivative_with_unit.cc`,
`linear_interpolate.cc`, `scattering_moment_interpolator.cc`) and one `friend ... access`
(`state_mapping_basis_matrix.h:56`). framework's `FP_BASE`, `FP_GENERIC_BASE`, `FP_IMPLEMENT` and observer
macros are the same layer the skeleton already has (`SKELETON_BASE`, `SKELETON_IMPLEMENT`, ...), so the script
has nothing to do with them, and no comma-in-a-base case showed up.

What is left of the step:

1. Tests for the script (it has none): one per shape it handles, and the shapes geocal did by hand.
2. One decision: a `*_BASE` form that takes a template type, for the 10 `void_cast_register` lines of
   framework's class templates, or leave them as allowed direct uses in framework's allow-list.

*Goes to:* framework F1 step 8. *If not done:* framework runs the script as it is; the hand work is 11 lines.

### P4. The CMake reference build: the options framework copies

*Question.* framework builds with CMake and copies from `CMakeLists.txt`. Which options does the autotools
build have that the CMake one lacks?

1. **Coverage first** (framework needs its own before its F0): a coverage option, with the gcovr recipe of
   plan §4a.
2. Sanitizers: ASan and UBSan, `-DBZ_DEBUG` dropped with UBSan, the leak suppressions, the Python tests
   preloading the runtimes. Check the flags really are on the compile lines.
3. `-Werror` as an option.
4. Debug builds get `-DBZ_DEBUG` and no `-DNDEBUG` under conda's activation (the autotools fix T6.11; check
   what CMake does with conda's `CPPFLAGS`).
5. Stubs (`nanobind.stubgen` as a build step) and the docstring-name test.
6. `ci_local.sh cmake` builds and tests the sanitizer variant too. (Running it stays a manual choice in
   geocal and framework; here it is cheap.)

*Done when:* a short table "autotools has / CMake has" in `README.md` or `CLAUDE.md` is yes on both sides for
each row, or has a reason. *Goes to:* framework FT1 (coverage) and F0 step 4.
*If not done:* framework writes the options itself and offers them back.

### P5. The converter: make it run, test it, then framework's vocabulary

*Question.* What does `i_to_nanobind.py` do with framework's 302 `.i` files, and can its output be trusted?

*Result of a first try (the reviewer, 2026-11-12, output to a scratch directory).* It cannot be run today.
Over all files it dies with `ValueError: substring not found` (line 306). File by file, 292 of 302 parse; ten
raise: six on the `%define` path (line 306), four with `AttributeError` (line 406): `fp_common.i`,
`fp_shared_ptr.i`, `array_ad.i`, `sub_state_vector_array.i`, `state_mapping_interpolate.i`,
`array_with_unit.i`, `linear_interpolate.i`, `fp_logger.i`, `lua_callback.i`, `luabind_object.i`. With the 292
that parse, `finish()` fails with `KeyError: 'SubStateVectorArray'` (line 593). There is no dry-run mode.

1. **Make it survive.** A failure in one file is reported for that file and the run goes on; an unknown base
   class is reported, not fatal; a summary mode prints per file: converted, `HAND CONVERT` blocks by kind,
   **constructs dropped or converted without a mark** by kind, failures. Do this first and run it over
   framework (read-only there): that is the measurement framework's F5 step 0 needs.
2. **Tests.** Take the 22 `.i` files of `277b657` as input fixtures with the committed `*_nb.cc` style as
   expected output, and small fixtures one per feature. Include the cases the converter gets wrong silently
   today: `%rename` (framework has five real uses), and each `%python_attribute` form with a Python override
   of `_v_<name>` (the `_derived` forms lose the override; refractor-muses relies on that pattern).
3. Then the vocabulary, most frequent first (framework's counts): `%fp_shared_ptr` (about 570) and
   `%shared_ptr` (20), as a name option like the director-serialization macro; the `_derived` (29) and
   `_derived_nonconst` (3) attribute forms; explicit `template<> class X<T>` specializations; nested enums
   used across files; `%rename`; `%set_output`. Each with a fixture.
4. **No general `%define` expander.** Only three of framework's `%define`s are file-local
   (`%sub_state_virtual_func`, `%array_ad_template`, `%map_interpolate_template`); the first two are replaced
   by hand-written function templates (P6 item 2, P7 item 1). The converter marks those files `HAND CONVERT`
   as a whole and says why.
5. The generated RT interface `.i` files (about 7.5k lines, regular) as one fixture family: they must convert
   with no `HAND CONVERT` and no silent drop, since nobody will fix them by hand.

*Done when:* the summary over framework is recorded before and after, with hand work and silent drops both
counted, and what is left is listed by kind. *Goes to:* framework F5 steps 0, 2, 3.
*If not done:* framework's rehearsal starts with step 1 itself, and loses the early measurement.

### P6. Director shapes framework has and the skeleton doesn't

One sample class each, C++ test, binding, Python test with a subclass (override called from C++, exception
through C++, pickle, kept alive by C++), under ASan:

1. `Observer<T>` with `T` a `std::shared_ptr<X>` and a `std::vector<std::shared_ptr<X>>`. Read, not built:
   `CXX_PYTHON_RULES_NB_OVERRIDE_REF` casts `&(arg)` with `rv_policy::reference`, which is wrong for a
   `const std::shared_ptr<X>&`; plain `NB_OVERRIDE_NAME` is the likely answer there, and the opaque vector is
   the case that needs the macro. The test: does the Python override see the same object?
2. **A class template with virtuals as a director** (`SubStateVectorArray<T>`-like): one trampoline template
   and one binding function template, instantiated for two `T`, plus a class derived from an instance.
3. **A director deep in a virtual diamond**: a director class added under `VirtualDiamondExample`'s
   `Diamond` (framework's `ObservationSvImpBase`, `GenericStateImpBase`).
4. **A pure virtual property** (`%python_attribute_abstract`): the `_v_<name>` override, and the error a
   subclass gets when it doesn't override. Also a `_derived` property overridden from Python (P5 step 2).
5. **A virtual with several arguments where the Python override changes one in place**: an n-argument form of
   the override macro, and a test that C++ sees the change. framework's cases:
   `apply_effect(Spectrum& Spec, const ForwardModelSpectralGrid&)` (refractor-muses subclasses
   `RamanSiorisEffect`), `high_res_extension(int, DoubleWithUnit&)`, and
   `state_vector_name(const StateVector&, blitz::Array<std::string, 1>&)` (with P7 item 3).

*Goes to:* framework §6.4, F5 step 4. *If not done:* each shape is settled on its first framework class in
the rehearsal, without ASan-tested samples to copy.

### P7. Class-template families, auto-derivative arrays, string arrays

1. `ArrayAd<T, N>`-like: a small class template over rank bound from one function template with the Python
   names framework uses (`X_double_1` ... `X_double_4`), pickled, and returned from a method of another class.
2. A minimal `AutoDerivative`-like value type (a value and a gradient array) with its arithmetic operators
   bound by hand (framework's are in `%extend` and `%pythoncode`), and the decision framework's §6.5 asks for:
   a `blitz::Array<AD, N>` argument converted from a numpy object array, or refused in favor of the `ArrayAd`
   class. geocal has the same types (`ArrayAd`, `AutoDerivative`), so the answer serves both.
3. **`blitz::Array<std::string, N>`**: 13 uses in framework's `.i` files, most as a non-const in/out argument
   of a virtual (`state_vector_name_sub`). A list conversion, not a buffer: returned by value, taken by const
   reference, and the in/out case through an override (P6 item 5).

*Goes to:* framework §6.5 and its two open binding questions.

### P8. Python-side contracts downstream code relies on

Tests only, no new C++ beyond what P6 adds. Each pins behavior under nanobind that refractor-muses depends on
(framework §3.3). framework's FT6 contract suite is written earlier, against SWIG, and does not wait for this;
what this feeds is the nanobind column of that suite, F5 step 11's acceptance, and §6.7 and §6.9.

1. `class X(Base, metaclass=abc.ABCMeta)` raises `TypeError: metaclass conflict`: a test that expects it, so
   the behavior is pinned and a nanobind release that changes it is noticed.
2. A Python subclass of a director with a **Python mixin as a second base**, in both base orders: construct,
   override, `pickle` and `copy.deepcopy` while it holds C++ objects (with a `weak_ptr` among them, the case
   the second fix plan's F1.1 fixed), `__reduce__`/`__getstate__` defined by the subclass.
3. `None` for a `shared_ptr` argument whose C++ default is null, and the `TypeError` where it isn't allowed
   (`bad_argument_test.py` has part of this).
4. `isinstance` against a primary and a secondary base (the documented `False`). Keyword names are already
   tested (`nanobind_test.py`, `test_keyword_names`).

### P9. Checked column-major views (waits for framework F6)

New construction, not a check around something existing: `to_mdspan` gives `layout_stride` for everything
today. `fortran_view(A)` returns a `layout_left` `mdspan` over a Blitz array and throws unless the array is
contiguous and column-major; `fortran_copy(A)` makes a column-major temporary; an `extern "C"` callee takes a
pointer and extents, as `raster_sample` does for row-major. A `layout_right` twin (`c_view`) falls out of the
same code. Decide whether they belong in `blitz_mdspan.h` (shared) or in framework. Under `std::mdspan` there
is no `submdspan` in C++23 (P0).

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
| One ctest per Boost suite without the `disabled()` cases; per test case run directories in `GlobalFixture` | framework already has one ctest per suite (its three `disabled()` places are listed in its FT0), and `GlobalFixture` is not in the rules library, so framework copies geocal's finished version. Both are worth having in the skeleton's own builds some day, for the skeleton's sake | framework FT0; geocal's `lib/` |
| The RT interface generator and its templates | Another repository and framework's Fortran | framework Q19, at its F1 |
| GSL wrappers, HDF5, the Fortran drivers, `ArrayAd` itself | framework's code; the skeleton exercises none of these libraries | framework F6 |
| The configuration fixtures, golden corpus, timing and numerical baselines | framework's data | framework F0 |
| The VLIDORT package, the supplement's environment | Packaging | `refractor-build-supplement` |

## 6. Progress log

| Date | Step | Result |
|---|---|---|
| 2026-11-12 | Plan written | First version |
| 2026-11-12 | Independent review (a fresh session; read-only, with two trial runs) | Applied. **P2's premise was wrong:** framework's column-major classes already convert in their own `load`, so the skeleton's row-major load fits; P2 is now the sample of that convention plus two missing element types. **P5:** the converter aborts on framework's files and mis-converts `_derived` and `%rename` silently; a "make it survive" step and silent-drop counting added; no general `%define` expander. **P3:** dry run done (634 changes in 455 files, 11 lines of hand work); step reduced to script tests and one decision. **P4:** per-suite ctests and per-case directories moved to §5; coverage first. **P9:** `blitz_mdspan.h` has no `layout_left` view to build on. Added: n-argument in-place overrides (P6), string arrays (P7), the wider Blitz copy rule (P1), live files instead of `.sample` files, the order against framework's FT0, "if not done" lines |
