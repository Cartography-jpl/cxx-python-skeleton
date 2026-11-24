# Prototypes for framework (plan)

**Date:** 2026-11-12, revised twice the same day after two independent reviews (§6); P10 added 2026-11-16 and revised 2026-11-17; P11 added 2026-11-20. **Status (2026-11-23, rifle):** done
except P9, which waits for framework's F6. P0 to P8, P10, P11 and the 300-file measurement are done and
committed on `modernize` (`88e8789` to `81a0fd0`; commits allowed for this plan by the maintainer); each step's
"Done" paragraph has its results, §6 the log, `implementation_plan.md` §0 the rows for geocal and framework.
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
| **Blitz arrays share data when copy-constructed and copy elements when assigned**, so geocal keeps `ArrayAd` and `AutoDerivative` without defaulted moves | The same classes are the core of framework. Probes by framework's reviewers (gcc 16.2) showed more: **any** class with a Blitz member and memberwise copies, with or without moves, breaks `std::swap` and `std::sort`; only a user-written deep copy is safe. **`ArrayAd` is not one:** its copy constructor shares the arrays, in framework and in geocal, and swapping two fails the same way. `AutoDerivative` deep-copies and is safe. The skeleton has no test that pins this. P1 |
| The first debug build with Blitz bounds checks, and the sanitizer build, each found library bugs; the hand-configured ASan build of the skeleton had not used ASan at all | framework copies its build options from the CMake reference build, which has neither option. P4 |
| The Blitz serialization fix was taken as the skeleton has it: a loaded array is always row-major | **Fits framework too** (corrected by the review): its classes with column-major members load into an empty array and convert in their own `load`. What is missing is a sample of that convention and two element types. P2 |
| Naming a suite in `--run_test` also runs its `disabled()` cases; per test case run directories found four tests that read another test's files | framework already has one ctest per suite and takes the directory change from geocal directly. Useful to the skeleton's own CMake build, not a framework prototype: §5 |
| `modernize-make-shared` doesn't see `boost::shared_ptr`; geocal moved the conversion to after the pointer script | No skeleton work; framework's plan is corrected |

## 3. What the skeleton has today, against framework's list

Checked 2026-11-12 by reading the tree, and checked again by the reviewer.

| framework §11 item | In the skeleton today | Step |
|---|---|---|
| 1. Converter support for framework's macros | `i_to_nanobind.py` knows `%python_attribute` and its `_with_set_virtual`, `_abstract`, `_nonconst`, `2` and `_std_array` forms, `%base_import`, `%python_export`, `%pickle_*`, `%feature("director")`, one director-serialization macro name (an option). **What it gets wrong without a mark:** a `_derived` attribute becomes a plain property, with a `_v_<name>` override in the trampoline only when a base declares the same name `_abstract`, and then as a *pure* override (a Python subclass that doesn't override fails instead of getting the C++ implementation); `%rename` is dropped; a non-const reference to an unbound type in a director virtual gets a plain override; a `%pythoncode %{ ... %}` or `%init %{ ... %}` block is stripped and what follows can be swallowed (a class lost in `array_ad_with_unit.i`). **What it marks `HAND CONVERT`:** `%fp_shared_ptr`, `%shared_ptr`, enums (enumerators dropped), `%feature("notabstract")`, a virtual with more than one argument or a pure one taking a bound reference. **There is no test of the converter** (the `.i` files it was run on were deleted in S6.6; `277b657` has all 22), and **it aborts on framework's files** (P5) | P5 |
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
| (new) Director virtuals with several arguments, or pure, one argument changed in place | `CXX_PYTHON_RULES_NB_OVERRIDE_REF` takes exactly one argument and ends in a call to the base implementation, so it has no pure form; the converter writes `HAND CONVERT` for both | P6 |
| (new) Enums | No `enum` in any `lib/*.h`, no `nb::enum_` anywhere. framework has 14 in 13 `.i` files, nearly all class-scoped, used from Python as class constants (`rf.AbscoAer.THROW_ERROR_IF_NOT_ON_WN_GRID`) | P6 |
| (new) Python methods added to a bound class | No convention. framework has 18 in-class `%pythoncode` blocks (`fp_time.i`, `generic_object_map.i`, `double_with_unit.i`, ...) | P6 |

## 4. The steps

**Order, against framework's** (FT0, FT, F0, F1, ..., the F5 rehearsal):

1. First, if framework hasn't started FT0 yet: P4's coverage and sanitizer options. framework adds both in
   its pre-FT slice and takes them from here only if they exist by then.
2. As early as possible, because it is a measurement others wait for: **P5 step 1**, which makes the converter
   run on framework's files at all.
3. Before framework's F0: P2 (which defines the value-and-gradient type P7 later binds), P0, the rest of P4.
4. Before framework's F1: P1, P3.
5. Before framework's F5 rehearsal: the rest of P5, P6, P7, the 300-file measurement. P6 item 2 comes before
   P5 step 4, which converts to it. P8 before F5's acceptance.
6. P9 waits for framework's F6.
7. P10 (the pip build, with the SDK inside the package) before framework's F5 step 6a. The CMake package
   and consumer test that framework's F1 step 9a copies are already here, so nothing of P10 is needed
   before framework's F1.
8. P11 (the bug-finding kit) after the sync from geocal (`implementation_plan.md` §0, 2026-11-20, item 1),
   and before framework plans its own bug-finding phase. It waits for nothing in framework.

Nothing here is required by framework's FT0.

### P0. The shared rules with gcc 16: `std::mdspan`, clang

*Question.* framework's `md` is `std::mdspan`, and its lint and clang builds run against libstdc++ 16. Nobody
has built the rules that way.

1. `cxx_python_rules_mdspan.h`: include `<version>` first (`__cpp_lib_mdspan` is defined only after it or
   `<mdspan>`), then use `<mdspan>` and `namespace md = std;` when the macro is defined,
   Kokkos otherwise, with one macro to force Kokkos (a project on gcc 16 that still wants `submdspan` in C++23).
   Record the choice in the installed configuration header, so a consumer compiled with another `-std` gets
   the same `md` as the library.
2. Build and test with gcc 16 both ways, in a **locked** gcc 16 environment (a new `env/gcc16`): `env/newest`
   is the unlocked canary whose failures are "a finding, not a broken tree", so it can't hold a "done when". List every place the two differ; the known one is
   `md::submdspan`. Decide what `raster_sample.cc` does under `std` (slice through Blitz and take the view, or
   a small `layout_stride` helper in `blitz_mdspan.h`), since framework's Tier B code will copy it.
3. A clang 22 build and `make lint` against gcc 16's libstdc++ in C++23 mode (an `env/clang16`, or a switch on
   the existing configuration). If clang 22 can't parse it, find the version that can.
4. Reword `CLAUDE.md`'s "no `std::mdspan`: use `Skeleton::md`" to match.

*Done when:* `minimums` (gcc 14, Kokkos) and the locked gcc 16 configuration (`std`) both pass with the same header, and the
clang result is written down. *Goes to:* framework F0 step 5 (the "check clang first" item) and §7.1.
*If not done:* framework tries clang on one of its own files first, as its plan already says.

**Done 2026-11-23 (rifle).**
* `cxx_python_rules_mdspan.h`: `md = std` when `CXX_PYTHON_RULES_STD_MDSPAN` is defined, else Kokkos. The
  macro is decided by configure (a compile test: `<version>`, `__cpp_lib_mdspan`, `<mdspan>`, an `m[1, 2]`)
  or CMake (the same test; `SKELETON_STD_MDSPAN`), and written into the installed `skeleton_config.h`, so a
  consumer compiled with other flags gets the library's `md`; a consumer whose compiler lacks it gets an
  `#error` that says so. Forcing Kokkos: `--without-std-mdspan`, `-DSKELETON_STD_MDSPAN=OFF`. The
  installed CMake package looks for the Kokkos headers only when the library used them. The Kokkos
  package isn't needed with `std::mdspan`.
* gcc 16.2 facts: `__cpp_lib_mdspan` is `202207L` in C++23 (`202406L` in C++26); `__cpp_lib_submdspan` is
  defined only in C++26 (`202603L`).
* **The only difference** in the skeleton's code was `md::submdspan` (`raster_sample.cc`, `read_with_pad`).
  Decided: slice with Blitz and take the view (`to_mdspan(res(Range, Range))`), which works with both and
  needs no helper; the header comment says to use only what both have (no `submdspan`, no `md::dims`).
  framework's Tier B code copies that.
* New locked environments `env/gcc16` (gcc 16.2, Boost 1.92, python 3.15, nanobind 3.1, numpy 2.5) and
  `env/clang16` (the same plus clang 22.1.8). New `ci_local.sh` configurations `gcc16` (autotools with a check
  that `std::mdspan` was chosen, then the CMake build) and `clang16` (clang 22 against gcc 16's
  libstdc++, and `make lint`).
* Results, all with `-Werror`: gcc 16 `std::mdspan` (autotools and CMake), gcc 16 `--without-std-mdspan`,
  gcc 14 (minimums, Kokkos), gcc 15 (default, Kokkos), and **clang 22 against libstdc++ 16 in C++23 mode,
  including clang-tidy (`make lint`)**: build, C++ tests, 377 python tests and `golden-check` pass in each.
  So clang 22 parses gcc 16's `<mdspan>`; framework's F0 step 5 "check clang first" has its answer.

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
3. **A test that pins the Blitz copy rule**, four classes with a `blitz::Array` member: memberwise copy and
   move (rule of zero); defaulted copy with no moves; an `ArrayAd`-like class whose copy constructor shares
   the array and whose assignment copies elements; and a user-written deep copy (`AutoDerivative`-like).
   `std::swap` two objects of each and `std::sort` a vector of three: the first three end with duplicated
   values, the fourth is correct. Write the result in `cxx_python_rules/README.md`: a class with a Blitz
   member can be swapped, sorted or erased by value only if it has a deep copy; a class with a deep copy
   never gets defaulted moves; `ArrayAd` is not a deep-copy class.
4. Smaller: `[[maybe_unused]]` on the `version` parameter of `serialize` in the samples (geocal's choice for
   unused parameters; framework has an `UNUSED()` macro in 303 files and can then follow either).

*Done when:* the diff of the two `.clang-tidy` files is only comments, paths and the SWIG-held checks, or each
remaining difference has its reason in both; the two macros are in the live files with a sample each, or the
reason they aren't is written down; the copy-rule test passes and the README has the rule. *Goes to:* framework F1 step 5.
*If not done:* framework starts from the skeleton's list with geocal's settings (its §0, tenth round).

**Done 2026-11-23 (rifle).** geocal's `.clang-tidy` had moved on since the plan (its Phase 6 and review
pass 1 added checks; the three Phase-6-held checks are on in both now). Compared with geocal `6661ab195`:
* Taken from geocal, the reason holds anywhere: `cppcoreguidelines-prefer-member-initializer` off,
  `performance-enum-size` off, `AllowMissingMoveFunctions` (the Blitz copy rule), `modernize-use-starts-ends-with`,
  `modernize-use-std-numbers` (with `DiffThreshold 1e-10`), `modernize-use-emplace`,
  `modernize-min-max-use-initializer-list`, `modernize-use-scoped-lock`, `readability-container-size-empty`,
  `readability-redundant-*` without `access-specifiers` and `member-init` (the latter removes the base
  initializer gcc's `-Wextra` asks for in a copy constructor, which `AutoDerivativeLike` has). The skeleton
  was clean for all of them already.
* Kept on here, with the reason why geocal has them off written in the file (geocal-specific):
  `bugprone-integer-division`, `-throwing-static-initialization`, `-empty-catch`; and geocal's two
  options that name its classes (`CheckedSwapFunctions`, `AllowedTypes '^Time$'`). The skeleton keeps its
  `ExcludeHeaderFilterRegex`. So the remaining differences each have a reason in the skeleton's file;
  geocal's file can point to it.
* The two macros: `SKELETON_BASE_OBJECT(BASE)` and `SKELETON_EXPORT_IMPLEMENT(NAME)` in
  `skeleton_serialize_support.h` (so in `serialize_support.h.sample`); sample `TemplateSample<T, N>` (a class
  template derived from `GenericObjectA`, geocal's `HdfOrbit` pattern) with golden `template_sample` and a
  test that reads it as itself and as its base.
* The copy rule: `lib/blitz_copy_rule_test.cc`, four shapes, each `std::swap`ped and `std::ranges::sort`ed:
  rule of zero, defaulted copy without moves, and an `ArrayAd`-like class (memberwise copy constructor,
  element-copying assignment, as framework's `array_ad.h`) all end with duplicated values;
  `AutoDerivativeLike` (deep copy) is correct, also for `erase`. The rule is in `cxx_python_rules/README.md`,
  "Blitz arrays as members: the copy rule".
* `[[maybe_unused]] const unsigned int version` in the sample sources (`generic_object.cc`,
  `generic_object_map.cc`, `blitz_array_serialize_support.cc`) and the new code.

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

1. Serialize `ColumnMajorSample` the way framework's classes do it: Boost constructs it empty and `load`
   converts to column-major. Its public constructor has default arguments today (a 2x3 column-major member),
   and Python uses `ColumnMajorSample()`: keep that, and give serialization a private default constructor
   (or `load_construct_data`) that leaves the member empty. This is the sample of the convention.
2. Tests: save column-major and load, compared element by element and by passing `dataFirst()` to an
   `extern "C"` function that reads the buffer in Fortran order; a load into an object that already holds a
   column-major array (the case the skeleton's `load` gets right and framework's old code scrambles); a
   class that forgets the conversion, to show what the mistake looks like; a golden entry for the sample;
   the existing golden files unchanged.
3. **Element types framework serializes and the type list rejects:** `blitz::Array<char, N>` and an array of
   a class type (`blitz::Array<AutoDerivative<double>, N>` there).
   * Mechanically it is one `X(T, R)` line each: `save` and `load` go through
     `boost::serialization::make_array`, which serializes element by element for the polymorphic archives
     used here, as `std::string` arrays already do. framework's own code uses the same call and the same
     shape names, so the archive format matches.
   * **The work is the extension point.** The type list is in a live file that `samples.py` turns into the
     sample geocal and framework copy, so a skeleton-only class in `SKELETON_BLITZ_SERIALIZE_TYPES` would
     land in their samples with its include. Add a second, project-owned list (empty in the sample) that
     the `.cc` instantiates after including the project's element headers. `char` goes in the shared list.
   * **Define the class type here, once:** a minimal value-and-gradient type (a `double` and a
     `blitz::Array<double, 1>`, deep copy, serializable), in its own header. P7 adds its bindings and
     arithmetic; the golden entry made here then doesn't change.
   * A test that an archive in framework's current form for both types loads (write it with the old
     per-rank code's element names, or keep one small archive made by framework's build as test data).
4. Note in the header comment what framework's old code did with a reversed target (`A.data()` after `resize`
   points at the logical first element, so the raw read ran out of bounds; read from the Blitz source, not
   run), since a session porting the fix will meet the old code.

*Done when:* the sample, the project-owned list, the two element types and their golden entries are in, the
framework-form archive loads, and geocal's archives are byte for byte unchanged. *Goes to:* framework F0 step 9 (the Blitz serialization row).
*If not done:* framework adds the two element types to its own copy of the file and offers them back.

**Done 2026-11-23 (rifle).**
* `ColumnMajorSample` is serialized (`SKELETON_SERIALIZABLE_SPLIT`, `save`/`load` in `array_sample.cc`;
  `load` converts the member to column-major with the class's own setter). Its public constructor lost its
  default arguments (`ColumnMajorSample(int Rows, int Cols)`), so the private `ColumnMajorSample() = default`
  that Boost uses leaves the member empty; Python's `ColumnMajorSample()` still gives 2 x 3 (the binding's
  defaults). Pickled from Python too.
* The project-owned list: `lib/skeleton_blitz_serialize_types.h` (not a sample; a project writes its own or
  has none), included by `blitz_array_serialize_support.h` through `__has_include`, so the samples need no
  edit in geocal: `SKELETON_BLITZ_SERIALIZE_PROJECT_TYPES(X)` (classes only declared) and
  `SKELETON_BLITZ_SERIALIZE_PROJECT_INCLUDE`, the header the `.cc` includes to instantiate them.
* `char` (ranks 1 to 5, as framework) in the shared list; `AutoDerivativeLike`
  (`lib/auto_derivative_like.{h,cc}`: a `double` and a `blitz::Array<double, 1>`, deep copy, no moves,
  `GenericObject`, exported, framework's member names `val`/`grad`) in the project list, ranks 1 to 5.
* Tests: `column_major_sample/serialize` (XML and binary, layout, values, an `extern "C"` reader of
  `dataFirst()` in Fortran order, and a load into an object that holds a 2 x 2 column-major array, by value
  in place); `column_major_sample/forgotten_conversion` (what the mistake looks like: right through
  `operator()`, wrong order for Fortran); `blitz_array_serialize_support/project_types` (ranks 1 to 5, deep
  copies); `blitz_array_serialize_support/framework_form`: framework's per-rank code (ranks 1 and 2, copied
  as the `serialize()` of a wrapper with the same class information) writes **byte for byte** the archive
  this code writes, XML and binary, for `char` and `AutoDerivativeLike`, row- and column-major, and it loads.
  Golden: `blitz_char_array_{1..5}d`, `blitz_auto_derivative_like_array_{1..5}d`, `column_major_sample`
  (with `rewrite_identical`); no existing golden file changed (`make golden-check`). Python:
  `test_pickle_keeps_column_major`.
* Note: an element of an exported class type is tracked (`object_id` per element), as framework's exported
  `AutoDerivative<double>` is; the same in both codes.
* Item 4 (what the old code did with a reversed target) is in the comment of `load` in
  `blitz_array_serialize_support.cc`; `cxx_python_rules/README.md` "Writing a serialized class" has the
  convention and the project list.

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

*Done when:* the script's tests run in `make check`, and the decision is a row in `implementation_plan.md`
§13. *Goes to:* framework F1 step 8. *If not done:* framework runs the script as it is; the hand work is 11
lines.

**Done 2026-11-23 (rifle).** Decision 24 (`implementation_plan.md` §13): class templates register a base
with `register_serialized_base<Derived, Base>()`, a function template in the serialize support header (a
macro argument can't hold `ArrayAd<T, D>`'s comma), and `SKELETON_BASE_OBJECT` is variadic. The script
now also handles the friend line before, between or after the declarations (the shape geocal did by hand),
`boost::serialization::base_object<X>(*this)` (to `*_BASE_OBJECT`, commas included) and
`void_cast_register<D, B>()` (to `register_serialized_base`); a `*_BASE_OBJECT_NVP` of a type with a comma is
left and listed (its name isn't an XML element name, so the archive's name has to be decided).
`TemplateSample` uses `register_serialized_base` (golden unchanged). Tests:
`python/tests/unit/serialize_macros_test.py` (16, in `make check`), one per shape, the shapes left alone, the
definitions masked, and the skeleton's `lib/` with nothing left to convert. Over framework (dry run, `150ba1ab6`):
**644 changes in 462 files**, 152 lines left in the support files, and one class:
`state_mapping_basis_matrix.h:56` has a constructor between its friend line and `serialize` (one line by hand).

### P4. The CMake reference build: the options framework copies

*Question.* framework builds with CMake and copies from `CMakeLists.txt`. Which options does the autotools
build have that the CMake one lacks?

1. **Coverage and sanitizers first** (framework adds both before its FT):
   * a coverage option. The autotools build has none (plan §4a's recipe sets `CXXFLAGS` by hand), so this
     row of the table below reads "recipe only" on that side; the option is a few lines, and framework's
     `coverage.sh` comes from geocal;
   * a sanitizer option: ASan and UBSan, `-DBZ_DEBUG` dropped with UBSan, the leak suppressions, the Python
     tests preloading the runtimes. Check the flags really are on the compile lines.
2. `-Werror` as an option.
3. Debug builds get `-DBZ_DEBUG` and no `-DNDEBUG` under conda's activation (the autotools fix T6.11; check
   what CMake does with conda's `CPPFLAGS`).
4. Stubs (`nanobind.stubgen` as a build step) and the docstring-name test.
5. A **`cmake-asan`** configuration in `ci_local.sh`, on `env/asan`: sanitizer builds need conda's compiler
   activation (`CLAUDE.md`), and the existing `cmake` configuration runs in `env/linux`. (Running it stays a
   manual choice in geocal and framework; here it is cheap.)

*Done when:* a short table "autotools has / CMake has" in `README.md` or `CLAUDE.md` is yes on both sides for
each row, or has a reason. *Goes to:* framework FT0 and FT1 (coverage, sanitizers) and F0 step 4.
*If not done:* framework writes the options itself and offers them back.

**Item 1 done 2026-11-23 (rifle), with items 2, 3 and 5:**
* `-DSKELETON_SANITIZERS=ON` (or a list, e.g. `address`): `-fsanitize=... -fno-omit-frame-pointer` on every
  target (`add_compile_options`/`add_link_options`, so nanobind's library too), a link check, no `-DBZ_DEBUG`
  with `undefined`, the test environments of `common.am` (`UBSAN_OPTIONS`, `LSAN_OPTIONS` with
  `script/lsan.supp`, `ASAN_OPTIONS`), and the python test preloads `libasan`/`libubsan` (found with
  `$CXX -print-file-name`). Difference from autotools: CMake links the shared library with the compiler
  driver, so `libskeleton.so` has `libasan.so` as `NEEDED` (libtool's `-nostdlib` leaves it out); the
  consumer test therefore builds its program with the same flags (`run.cmake`'s `SANITIZER_FLAGS`), or the
  runtime wouldn't come first. Checked on the compile lines; Debug build in `env/asan`: 3/3 ctests pass
  (C++ 17 s, python 31 s).
* `-DSKELETON_COVERAGE=ON` and the target `coverage` (the same `gcovr` filters as `make coverage`), and
  configure's new `--enable-coverage` for the autotools side (the recipe is still in `skeleton.am`'s
  comment). Both give the same numbers: lines 92.4% (2475 of 2679), functions 91.6%, branches 52.4%;
  python 94%. Build sizes 452 MB (CMake) and 885 MB (autotools, with install).
* `-DSKELETON_WERROR=ON` (item 2), used by both `ci_local.sh` CMake configurations.
* **Item 3 found a real bug:** conda-forge's `blitz.pc` has `-DNDEBUG -D_FORTIFY_SOURCE=2 -O2` in its
  `Cflags`, and `pkg_check_modules(... IMPORTED_TARGET)` put them at the **end of every compile line**, so a
  CMake Debug build had `assert()` off and `-O2`. (autotools filtered these in `config/m4/ac_blitz.m4`
  already; CMake reads `CXXFLAGS` but not conda's `CPPFLAGS`, so `-DNDEBUG` came only from Blitz.) Fixed:
  `INTERFACE_COMPILE_OPTIONS` of `PkgConfig::BLITZ` filtered in `CMakeLists.txt` and in the installed
  `skeletonConfig.cmake`. Debug also gets `-DBZ_DEBUG` (not with UBSan) and `-Og` when conda's `CXXFLAGS`
  have an `-O` (CMake's Debug adds only `-g`). **framework: check its own Blitz and Debug flags**; its plan's
  F0 step 4 says to.
* Item 5: `ci_local.sh` configuration `cmake-asan` (Debug, sanitizers, `-Werror`, on `env/asan`).

**Item 4 and the table done 2026-11-23.** CMake target `stubs` (in `all`): `nanobind.stubgen` then
`stub_postprocess.py`, into the build tree's `skeleton_cxx/`; the same file as autotools' (`diff` empty), and
`mypy` uses it. The docstring-name test: `doc()` records each name it was asked for that doxygen doesn't know
(`doxy2nanobind.py` now also writes the names it knows without documentation), and
`nanobind_test.py::test_docstring_names` checks the module's `_docstring_missing()` is empty and its table
isn't (a build without doxygen fails it, as framework's F5 step 7 wants). **It found two real gaps:** the
rules library's functions (`serialize_write` and ten more) were named `CXX_PYTHON_RULES_NAMESPACE::...` by
doxygen, which doesn't expand the macro (now `PREDEFINED` from the project's `NB_NAMESPACE`, a new
`nanobind.am` variable); and the CMake build didn't give doxygen the rules library's headers at all. Both
fixed; the docstrings themselves are unchanged (353 entries; those functions have one group comment, so no
text). The table "autotools has / CMake has" is in `README.md`; every row is yes on both sides or says why
not. **P4 is done.**

### P5. The converter: make it run, test it, then framework's vocabulary

*Question.* What does `i_to_nanobind.py` do with framework's 302 `.i` files, and can its output be trusted?

*Result of two tries (the reviewers, 2026-11-12, output to scratch directories).* It cannot be run today.
Over all files it dies with `ValueError: substring not found` (line 306). File by file, 292 of 302 don't
raise and ten do:

* `fp_common.i`, `fp_shared_ptr.i`: the `%define`/`%enddef` path (line 306). The skeleton's own
  `skeleton_common.i` and `skeleton_shared_ptr.i` of `277b657` fail the same way.
* `lua_callback.i`, `luabind_object.i`, `array_with_unit.i`, `fp_logger.i`: line 381 strips every `%{...%}`
  block before scanning, which leaves a bare `%pythoncode` or `%init` with no `;` (line 306).
* `array_ad.i`, `state_mapping_interpolate.i` (`template<> class X<..>`), `sub_state_vector_array.i`,
  `linear_interpolate.i` (two-parameter templates): class heads the regex at line 401 can't match
  (`AttributeError`, line 406).

"292 don't raise" overstates what parses: the same stripping silently loses text in files that don't raise
(the class in `array_ad_with_unit.i`; the Python code and a `%nodefaultctor` in `output.i`; `%pythoncode %{`
has 10 uses in 6 files). With those 292, `finish()` fails with `KeyError: 'SubStateVectorArray'` (line 593):
a `%template` of a class template it never parsed. There is no dry-run mode.

1. **Make it survive.** A failure in one file is reported for that file and the run goes on; files that only
   define macros are recognized and skipped; `%directive %{ ... %}` blocks are kept with their directive;
   class heads with several template parameters and `template<>` parse; a `%template` of an unknown class
   template is reported, not fatal. A summary mode prints per file: converted, `HAND CONVERT` blocks by
   kind, **constructs dropped, swallowed or converted wrongly without a mark** by kind (§3 row 1 lists the
   known ones), failures. Do this first and run it over framework (read-only there, output to a scratch
   directory): that is the measurement framework's F5 step 0 needs.
2. **Tests.** The 20 class `.i` files of `277b657` are the input fixtures (the two macro-definition files are
   excluded). **The expected output is the converter's own output on them, reviewed once and frozen**, not
   the live `lib/*_nb.cc`: those have been renamed and hand-edited since (a trial gave 1,436 diff lines
   against 1,229 live lines). Add a compile-only check of the frozen output if it is cheap. Then small
   fixtures, one per feature, including the cases the converter gets wrong silently today: `%rename`
   (framework has five real uses); a `_derived` attribute with and without an `_abstract` declaration in a
   base, each with a Python subclass that overrides `_v_<name>` and one that doesn't; a non-const reference
   to an unbound type in a director virtual.
3. Then the vocabulary, most frequent first (framework's counts, definitions and comments excluded):
   `%fp_shared_ptr` (about 570) and `%shared_ptr` (20), as a name option like the director-serialization
   macro; `%nodefaultctor` (55); `%feature("notabstract")` (about 33); the `_derived` (29) and
   `_derived_nonconst` (2) attribute forms; class-scope enums (14, to P6 item 6's convention);
   `%pythoncode %{ ... %}` (to P6 item 7's convention); `%rename` (5). Each with a fixture. Not worth
   doing: `template<>` specializations and `%set_output`, which occur only inside files that are
   hand-converted anyway.
4. **No general `%define` expander, and one specific rule.** `%array_ad_template` and
   `%map_interpolate_template` are used only in the files that define them (4 uses each); those files are
   marked `HAND CONVERT` as a whole, and P7 item 1 is what they are converted to. **`%sub_state_virtual_func`
   is not file-local:** it is defined in `sub_state_vector_array.i` and used in 13 other files, the
   `*ImpBase` director bases among them (`pressure_imp_base.i`, `temperature_imp_base.i`,
   `absorber_vmr_imp_base.i`, `observation_sv_imp_base.i`, `generic_state.i`,
   `radiative_transfer_imp_base.i`, ...). Today each use becomes one `HAND CONVERT` comment and the
   trampoline loses the 11 virtuals the macro declares. Rule: a `%sub_state_virtual_func(T)` inside a class
   converts to a call of P6 item 2's binding function template plus its trampoline piece, by the names P6
   item 2 fixes. So P6 item 2 comes first.
5. **The generated RT interface `.i` files are no longer the converter's job** (framework, 2026-11-19; its
   plan §0, §6.6 and F5 step 2a). framework keeps its generator, brings it into its own repository and
   has it write the nanobind bindings for these classes directly, in a table form: one line per field,
   expanded by a C++ template or macro kept beside the rules library. So the eight files (6.1k lines of
   `.i`: LIDORT, VLIDORT, Spurr, 2stream, first order) are left out of the converter's run and of its
   summary, and no fixture from that family is needed here. *What may come here instead:* the expansion
   template, if framework's F5 rehearsal shows it belongs in the shared rules. A sample would need no
   Fortran: a C struct with a scalar, an `int` field read as `bool`, a column-major array seen as a
   zero-copy view, and a nested struct, bound from a field table. Not planned until framework asks.

*Done when:* the summary over framework is recorded before and after, with hand work and silent drops both
counted, and what is left is listed by kind. *Goes to:* framework F5 steps 0, 2, 3.
*If not done:* framework's rehearsal starts with step 1 itself, and loses the early measurement.

**Not started, by decision** (maintainer, 2026-11-16): no framework work, this step included, starts
until geocal is finished.

**State on 2026-11-16** (from framework's second sync with geocal; converter at `11b4d01`, after the work
done for geocal's Phase 6). Run over framework's 302 `.i` files into a scratch directory, with
`--namespace FullPhysics --director-serialization-macro fp_director_serialization`:

* It stops reading one file, `lib/Implementation/fp_logger.i` (`statements`: `ValueError: substring not
  found`; the file defines a class inside a `%{ %}` block and has `#if` lines in it). Each of the other 301
  reads on its own.
* With that file left out, it reads all 301 and stops while writing, after 34 modules:
  `class_def`, `AttributeError: 'ClassInfo' object has no attribute 'nb_base'` (a class whose bases were
  never resolved).

So step 1 below ("make it run") is still the first thing to do, and it is smaller than it was: two stops,
not a general abort. What the geocal work already added that this plan lists as to do: enums, `%rename`,
`%define` expansion, `#if`/`#ifdef`, `%pythoncode %{ %}`, `%feature("notabstract")`, operators, public data
members, several-parameter templates, `.none()` for null defaults, and
`CXX_PYTHON_RULES_NB_OVERRIDE_REFS`/`_PURE_REFS` (P6's several-argument overrides). Check each item of P5
and P6 against the tree before starting it. geocal went from 604 `HAND CONVERT` marks to 77 in two commits;
framework's count can't be taken until the two stops are fixed.

**Step 1 done 2026-11-23 (rifle).** `i_to_nanobind.py` now reports a file it can't read or write (standard
error, exit status 1) and converts the others; `--summary FILE` (`-` for standard output) and `--dry-run`. Fixes
for what stopped it or lost text silently on framework's files:
* `%{ %}` blocks are taken out before the preprocessing and the statement scan, with their directive. A bare
  `%init` after its block had been removed stopped the run (`fp_logger.i`). `%init`, `%inline`, python
  blocks (`%pythonbegin`) and a block with code other than preprocessor lines (a helper class) are
  `HAND CONVERT`; `%typemap(...) decl %{ %}` keeps its code.
* `%feature("pythonprepend") X::f %{ ... %}` has no `;`: the class after it was taken into the
  statement and **lost without a mark** (`StateMappingAtIndexes`). Now `HAND CONVERT`, and a check that
  every class declared in a file was read (else `HAND CONVERT`, "the converter didn't read it").
* A class declared in two `.i` files stopped the writing (`nb_base`); now both are written, and marked.
* `%template (name) ...` with a space (4 vectors were `HAND CONVERT`), `%warnfilter(n) X;` (dropped).

Tests: 8 in `i_to_nanobind_test.py` (50 pass). No change on the skeleton's 20 `.i` files of `277b657`;
on geocal's 227 (`102c14ed6^`) the only changes are two new, correct `HAND CONVERT` marks.

**Measurement over framework** (`develop_2_0` at `150ba1ab6`, 294 files: the 302 less the eight generated RT
interface files, P5 item 5; `--namespace FullPhysics --director-serialization-macro
fp_director_serialization`, every `lib/*/` as a header directory, 28 s). Before: stops reading the first
file. After: **294 converted, 0 failures, 99 `HAND CONVERT`, 91 known problems not marked:**

| `HAND CONVERT` kind | n | | Not marked (known wrong or incomplete) | n |
|---|---|---|---|---|
| `%pythoncode` | 41 | | director virtual with a non-const `blitz::Array<std::string, 1>&` | 33 |
| `%extend` | 33 | | `%python_attribute_derived` | 29 |
| name bound twice | 9 | | director virtual with a non-const `std::ostream&` (`print`) | 19 |
| `%{ %}` code | 4 | | same, `blitz::Array<double, 1>&` / `<double, 2>&` | 2 / 2 |
| other declaration (members of function type, an out-of-class static) | 3 | | `%python_attribute_derived_nonconst` | 2 |
| `%typemap` | 3 | | same, `std::shared_ptr<NamedSpectrum>&` / its vector (P6 item 1) | 2 / 2 |
| `%init`, `%feature` with code | 2, 2 | | | |
| `%pythonbegin`, `%template` of `blitz::Array<AutoDerivative<double>, 1>` (P7) | 1, 1 | | | |

The "not marked" counts are per override in a trampoline (a base's virtual counts once per director
class that inherits it). The summary file is `cxx-python-skeleton-build/p5_framework_summary_after.txt` on
rifle. Next for P5: step 2 (frozen-output tests) and step 3 (`_derived` first, then the director
in/out arguments with P6 item 5).

**Steps 2 to 4 done 2026-11-23; P5 is done.**
* Step 2: `python/tests/data/i_to_nanobind_277b657/` holds the 20 class `.i` files of `277b657` with their
  headers and the converter's output on them (reviewed: the same as the run before step 1's changes),
  frozen; `test_frozen_output_277b657` checks it byte for byte. The small fixtures are the 52 tests of
  `i_to_nanobind_test.py`, `%rename` and the in/out and `_derived` shapes among them. No compile check of
  the frozen output: it would need the 277b657 headers built, not cheap.
* Step 3: `_derived` now writes what P6 item 4 settled: `_v_NAME` (with dispatch where the class has a
  trampoline) and a property calling it, and a trampoline override that is pure only where the *nearest*
  declaration is `_abstract`. A non-const reference to an unbound type in a director virtual gets
  `CXX_PYTHON_RULES_NB_OVERRIDE_INOUT` (P6 item 5). The rest of the vocabulary (`%fp_shared_ptr`/`%shared_ptr`
  as any `*shared_ptr` macro, `%nodefaultctor`, `%feature("notabstract")`, class-scope enums, `%rename`,
  `%pythoncode %{ %}`) was already done for geocal (see "State on 2026-11-16"); `%pythoncode` stays
  `HAND CONVERT` by P6 item 7's decision (the methods move to the package's python).
* Step 4: `%sub_state_virtual_func` needs no rule of its own: the `%define` expansion added for geocal puts its
  virtual functions into each `*ImpBase` class, so each trampoline overrides them and each class rebinds
  them with its own dispatch. That is P6 item 2's shape (the derived director's trampoline has the template's
  overrides) written out per class instead of shared; correct, just longer.
* Framework, after: **294 converted, 99 `HAND CONVERT`, 19 known problems not marked** (from 91): what is left
  unmarked is `print(std::ostream&)` in director classes (19 overrides; python overrides `desc()` instead,
  as the skeleton's classes do). Summary: `cxx-python-skeleton-build/p5_framework_summary_step3.txt`.

### P6. Director shapes framework has and the skeleton doesn't

One sample class each, C++ test, binding, Python test with a subclass (override called from C++, exception
through C++, pickle, kept alive by C++), under ASan:

1. `Observer<T>` with `T` a `std::shared_ptr<X>` and a `std::vector<std::shared_ptr<X>>`. Read, not built:
   `CXX_PYTHON_RULES_NB_OVERRIDE_REF` casts `&(arg)` with `rv_policy::reference`, which is wrong for a
   `const std::shared_ptr<X>&`; plain `NB_OVERRIDE_NAME` is the likely answer there, and the opaque vector is
   the case that needs the macro. The test: does the Python override see the same object?
2. **A class template with virtuals as a director** (`SubStateVectorArray<T>`-like): one binding function
   template, instantiated for two `T`. **The case that matters is a director class derived from an
   instance** (13 of framework's uses, against one direct `SubStateVectorArray<InstrumentCorrection>`
   director): its trampoline must reuse the template's overrides, and `NB_TRAMPOLINE(Base)` has to sit in a
   class deriving from the bound class, so the reuse is a CRTP mix-in or a macro. Make that the sample and
   the test, and fix the names P5 step 4 converts to.
3. **A director deep in a virtual diamond**: a director class added under `VirtualDiamondExample`'s
   `Diamond` (framework's `ObservationSvImpBase`, `GenericStateImpBase`).
4. **Virtual properties.** A pure one (`%python_attribute_abstract`): the `_v_<name>` override, and the
   error a subclass gets when it doesn't override. A `_derived` one, in both cases the converter meets:
   the base declares it abstract (a Python subclass of the derived class that doesn't override must get the
   C++ implementation, not a pure-virtual failure), and no base declares it.
5. **A virtual whose Python override changes an argument in place**, in the three forms framework has: one
   bound-reference argument but pure; several arguments; a non-const reference to an unbound type. The
   override macro needs a pure form and an n-argument form; test that C++ sees the change. framework's
   cases: `apply_effect(Spectrum& Spec, const ForwardModelSpectralGrid&)` (pure; refractor-muses subclasses
   `RamanSiorisEffect`, by framework's plan §3.3), `high_res_extension(int, DoubleWithUnit&)` (pure), and
   `state_vector_name(const StateVector&, blitz::Array<std::string, 1>&)` (with P7 item 3).
6. **A class-scope enum**: `nb::enum_` with `is_arithmetic`, the values reachable as `Class.VALUE` as SWIG
   gives them, comparison with an `int`, pickling of an object that holds one, and use as a parameter type
   by a class bound in another file.
7. **Python methods added to a bound class**: one convention for what `%pythoncode` inside a class did
   (methods attached in the package's Python after import, or written in C++), with a sample and a test
   that the stubs show them.

*Done when:* each item has its sample, C++ test, binding and Python test, passing under the sanitizer build;
the two new macro forms are in `cxx_python_rules_nb.h` and its README.

**Item 2 done 2026-11-23 (rifle).** `lib/sub_state_sample.{h,cc}`: `SubStateLike<Base>` (a class template with
three virtual functions and a state, framework's `SubStateVectorArray<T>`), instances over two interfaces
(`PressureLike`, `CorrectionLike`), and `PressureImpBaseLike : SubStateLike<PressureLike>` (a director derived
from an instance, framework's `PressureImpBase`). The pattern (`lib/sub_state_sample_nb.cc`):
* the template's overrides are a trampoline class template on the bound class,
  `PySubStateLikeOverrides<B> : B, cxx_python_rules_nb::trampoline_tag` with `NB_TRAMPOLINE(B)` inside it;
  each instance's trampoline and the derived director's (`PyPressureImpBaseLike :
  PySubStateLikeOverrides<PressureImpBaseLike>`) derive from it and add their own overrides (`NBBase` and
  `nb_trampoline` are inherited; nanobind 3.1's trampoline has no slot count, so nothing to add up);
* the template's methods are bound once, by `bind_sub_state_like<Base, Py>()`; their super() dispatch checks
  `dynamic_cast<const trampoline_tag*>` (new in `cxx_python_rules_nb.h`), so it is right for *any*
  trampoline, the derived class's too: a check for the instance's own trampoline type would miss a python
  subclass of `PressureImpBaseLike` and recurse;
* the constructors of the template are public (a trampoline inherits constructors with their access);
  the classes are abstract, so `abstract_init`;
* serialization: `SKELETON_SERIALIZE_INSTANTIATE(...)` (new, variadic: `SKELETON_IMPLEMENT` without the
  export) and `SKELETON_EXPORT_IMPLEMENT` for each instance, export keys with a GUID each, and
  `CXX_PYTHON_RULES_NB_DIRECTOR_SERIALIZATION` for both trampolines.
Tests: `sub_state_sample_test.cc`; `python/tests/unit/sub_state_sample_test.py` (10: overrides called from C++
through each base, the template's C++ implementation when not overridden, super() once, a subclass of the
instance itself, abstract classes not constructible, a missing pure override, an exception through C++,
pickle and deepcopy of both, kept alive by C++). Passes in the default build and the CMake ASan+UBSan build.
P5 step 4 converts `%sub_state_virtual_func` to this.

**Item 1 done 2026-11-23.** `lib/spectrum_observer_sample.{h,cc}`: `SpectrumSource :
Observable<std::shared_ptr<SpectrumLike>>` and `SpectrumListSource : Observable<std::vector<...>>` (framework's
forward models and `RadiativeTransferFixedStokesCoefficient`). **Finding:** the skeleton's `Observable<T>` had a
private constructor with `friend T` ("only T derives from Observable<T>"), so framework's
`Observable<shared_ptr<NamedSpectrum>>` couldn't be derived from at all. Now `observable_value_type<T>` (true
for a `std::shared_ptr` or `std::vector` T) makes that constructor protected, with constrained overloads; the
CRTP rule stays for every other T. `SKELETON_EXPORT_OBSERVER_KEY2(ALIAS, TYPE...)` gives the typedefs and keys
for a T that isn't a name (then `SKELETON_OBSERVER_SERIALIZE(ALIAS)` as before). `observer_nb.h`'s
`PyObserver<T>` passes a `std::shared_ptr` T with `NB_OVERRIDE_NAME` (the plan's guess was right:
`CXX_PYTHON_RULES_NB_OVERRIDE_REF` casts `&arg`, a pointer to a `shared_ptr`, which isn't a bound type), and an
opaque vector by reference. Tests (`spectrum_observer_sample_test.py`, 7; a C++ one): the override gets the
very objects C++ holds (`is`), a dropped observer stops being notified, `add_observer_and_keep_reference`, an
exception through C++, pickling the sources. Not done: pickling a *python* observer subclass (no sample
observer has director serialization here; framework's observers are C++).

**Item 3 done 2026-11-23.** `DiamondDirector : Diamond` (`virtual_diamond_example.h`), with
`PyDiamondDirector` overriding functions of the virtual bases (`root_name`, `nested_name`, `parameter` through
`_v_parameter`) and its own pure `weight`. C++ calls them through each virtual base (the type registry converts
the python object); `Diamond`'s bindings call the virtual functions directly, so the director rebinds them
with `trampoline_tag` dispatch, or a subclass's `super()` would recurse. `Diamond()` became protected for the
director's serialization. Tests: `diamond_director_test.py` (4, pickle and kept alive included).

**Items 4 to 7 done 2026-11-23; P6 is done.**
* Item 4: `lib/virtual_property_sample.{h,cc,_nb.cc}`: `ShapeLike::num_channels` pure (`_abstract`),
  `FixedShape` implementing it below (`_derived` with an abstract base), `SizedLike::size` (`_derived` alone).
  The binding pattern (README "Writing bindings"): the property calls `self._v_NAME()`, the trampoline
  overrides by `_v_NAME`, each implementing class binds `_v_NAME` with `trampoline_tag` dispatch. Tests: a
  subclass of `FixedShape` that doesn't override gets 3, not a pure-virtual error (the converter's current
  silent bug); a pure one not overridden raises; super(); an exception through C++; pickle; kept alive.
* Item 5: `lib/in_place_sample.{h,cc,_nb.cc}`, `EffectLike`: `apply_effect(SpectrumValue&, const GridLike&)`
  pure (`_PURE_REFS`), `extend(int, SpectrumValue&)` (`_REFS`), and the two forms with an unbound type,
  `fill(blitz::Array<double, 1>&)` and `add_names(std::vector<std::string>&)`, with the new
  **`CXX_PYTHON_RULES_NB_OVERRIDE_INOUT` / `_PURE_INOUT`**: converted to python and back after the
  override (`call_override_inout`, `assign_back` resizes a blitz array). C++ sees every change;
  a value that can't convert back raises. `blitz::Array<std::string, 1>&` waits for its caster (P7 item 3).
* Item 6: the enums were done for geocal (`binding_patterns_sample.h`); added `AccessHolder`, serialized and
  bound in another file than the enum: parameter, property, `int` accepted, `TypeError` for a string, pickle.
* Item 7: decided: methods written in python, attached after import in a module of the package
  (`python/skeleton/spectrum_extension.py`, geocal's `*_extension.py`); C++ only for code that needs C++. The
  stub shows them (test runs on the installed package).
All of P6 passes in the default build, `make installcheck` and the CMake ASan+UBSan build.

*Goes to:* framework §6.4, F5 steps 2 and 4. *If not done:* each shape is settled on its first framework class
in the rehearsal, without ASan-tested samples to copy.

### P7. Class-template families, auto-derivative arrays, string arrays

1. `ArrayAd<T, N>`-like: a small class template over rank bound from one function template with the Python
   names framework uses (`X_double_1` ... `X_double_4`), pickled, and returned from a method of another class.
2. P2's value-and-gradient type, with its arithmetic operators bound by hand (framework's are in `%extend`
   and `%pythoncode`), and a `blitz::Array<AD, N>` argument converted from a numpy object array. framework
   records what SWIG does today in its FT3(g) and matches it; what the skeleton can show is whether the
   object-array conversion is feasible under nanobind and what it costs, so framework knows whether
   "match SWIG" is affordable or the answer has to be "pass an `ArrayAd`". geocal has the same types.
3. **`blitz::Array<std::string, N>`**: 13 uses in framework's `.i` files, most as a non-const in/out argument
   of a virtual (`state_vector_name_sub`). A list conversion, not a buffer: returned by value, taken by const
   reference, and the in/out case through an override (P6 item 5).

*Done when:* the three samples and their tests pass, and the cost of the object-array conversion is written
down. *Goes to:* framework §6.5, and the first question under "Bindings" in its §12 (how
`blitz::Array<AutoDerivative<double>, N>` and `blitz::Array<std::string, N>` cross into Python).
*If not done:* framework decides both on its own FT3(g) record, in the rehearsal.

**Done 2026-11-23 (rifle).**
* The skeleton already had a caster for a `blitz::Array` of anything numpy can't hold (a nested tuple out,
  any nested sequence in; `binding_patterns_sample`), so items 2 and 3 were mostly tests and the in/out case.
* Item 1: `lib/array_ad_sample.{h,cc,_nb.cc}`: `ArrayAdLike<T, D>` (a value array and its jacobian),
  `bind_array_ad_like<D>()` for `ArrayAdLike_double_1` ... `_4`, pickled (export keys by alias; a macro
  argument can't hold the comma), returned from `ArrayAdUser::ramp`/`grid` as the right python type.
* Item 2: `AutoDerivativeLike` bound with `+`, `-`, `*` against itself and floats on both sides (the chain
  rule for the gradient), `==`, unhashable, pickled. `blitz::Array<AutoDerivativeLike, 1>` goes to python as
  a tuple and comes from a list, a tuple or a numpy object array. **Cost** (debug build, `-ggdb`, no
  optimization; rifle): about 7 us per element to python and 2.5 us per element from python (10 000 elements:
  70 ms and 25 ms), against 1.5 ms for an `ArrayAdLike` of the same size with its two arrays as numpy views.
  So "match SWIG" (an object array) is affordable for small arrays and arguments; for anything sized like a
  spectrum, pass an `ArrayAd`.
* Item 3: `blitz::Array<std::string, N>`: returned by value (nested tuple), taken by const reference (any
  nested sequence; a list of ints is a `TypeError`), and as the in/out argument of an override
  (`EffectLike::state_vector_name(blitz::Array<std::string, 1>&)`, framework's `state_vector_name_sub`):
  `CXX_PYTHON_RULES_NB_OVERRIDE_INOUT` gives such an array to python as nested **lists**, so the override
  can change it in place, and converts it back. Tests in `in_place_sample_test.py`, `array_ad_sample_test.py`.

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

*Done when:* the four tests are in `python/tests/unit` and pass. *If not done:* framework writes them as the
nanobind column of its FT6 suite during F5.

**Done 2026-11-23 (rifle).** `python/tests/unit/python_contracts_test.py`: (1) `metaclass=abc.ABCMeta` on a
subclass raises `TypeError: metaclass conflict` (an `abc` mixin without the metaclass works); (2) a director
subclass with a python mixin in both base orders: construct, override (also called from C++), pickle and
deepcopy while holding C++ objects, a `weak_ptr` after it in the same archive keeps its target (F1.1); (3)
`None` where C++ allows null, `TypeError` where not; (4) `isinstance` with a secondary base is `False`
while C++ accepts the object. **Finding fixed:** a subclass's own `__getstate__`/`__setstate__` were ignored
by the director serialization (it wrote and restored `__dict__`); now used, as pickle does
(`_nanobind_support.director_dumps`/`director_set_state`; old archives still load; DirectorNotes.md).
**Pinned, not fixed:** a `weak_ptr` inside the subclass's `__dict__` to an object of the outer archive comes
back null (the documented limitation: the `__dict__` is a separate archive); a strict `xfail`.
**Also found (CMake):** the python files from `cxx_python_rules/` were copied with `file(COPY)` at configure
time only, so an edited `_nanobind_support.py` stayed stale in CMake builds; a fork-pool worker then failed to
unpickle and `multiprocessing.Pool` hung (it never returns a task whose worker died reading it). Now
`configure_file(... COPYONLY)`, which reconfigures on a change. Framework copies python files the same way:
check it.

### P9. Checked column-major views (waits for framework F6)

New construction, not a check around something existing: `to_mdspan` gives `layout_stride` for everything
today. `fortran_view(A)` returns a `layout_left` `mdspan` over a Blitz array and throws unless the array is
contiguous and column-major; `fortran_copy(A)` makes a column-major temporary; an `extern "C"` callee takes a
pointer and extents, as `raster_sample` does for row-major. A `layout_right` twin (`c_view`) falls out of the
same code. Decide whether they belong in `blitz_mdspan.h` (shared) or in framework. Under `std::mdspan` there
is no `submdspan` in C++23 (P0).

*Done when:* both helpers have tests (contiguous, strided, wrong order, the temporary), and where they live
is a decision row. *If not done:* framework writes them in its own tree in F6 and offers them back.

### P10. A pip-built package with the C++ SDK inside it

Added 2026-11-16, revised 2026-11-17. framework decided on 2026-11-16 to be delivered as a Python package
with a C++ back end: `pip install .` builds and installs everything through `scikit-build-core` driving
CMake, with the library inside the package. On 2026-11-17 it decided two more things (framework plan §0 and
§16, steps F1 9a, F5 6a and F7):

* **The C++ SDK (headers, CMake package) goes inside the Python package too**, as pyarrow and torch do, on
  by default. So there is **one install layout**, and the two-layout switch this step first planned is gone.
  A downstream CMake build finds the SDK through a helper in the package and a `cmake.prefix` entry point.
* **A self-contained wheel is a second target** of the same build, without the SDK. Its repair step is
  framework's own work (below); what it needs from here is only that the SDK can be left out.

*What is here already.* The CMake build installs the library, its headers (`FILE_SET HEADERS`) and a CMake
package (`skeleton::skeleton`) into a prefix, and ctest runs `cmake/consumer_test` against that install.
framework copies the package repair and the consumer test from that (its F1 step 9a). Missing: the CMake
build doesn't install the Python module at all ("framework packages its python its own way", top of
`CMakeLists.txt`), and `python/pyproject.toml` is pure Python on setuptools, with the extension installed by
autotools.

*Question.* Does one layout, everything under the package directory, work for the pip build, a plain CMake
install and a downstream C++ consumer, and what do the details look like? Three of the mechanisms below
were written into framework's plan from memory and are **to be checked against scikit-build-core's
documentation before anything is built**: the `install.components` setting, the `cmake.prefix` entry
point, and where `SKBUILD` puts the install root.

1. **A pip build of the CMake reference build.** A second `pyproject.toml` for this (the autotools build and
   `python/pyproject.toml` stay as they are; say where it lives, since pip wants it at the source root),
   with `build-backend = "scikit_build_core.build"`, the version read from `project()` in `CMakeLists.txt`,
   and `scikit-build-core` added to `env/linux`. `pip install --no-deps --no-build-isolation .` into an
   empty prefix gives `skeleton/` and `skeleton_cxx/`, and nothing outside them.
2. **The one layout.** Under the package that holds the extension (`skeleton_cxx/` here,
   `refractor/framework/` in framework): the module, `lib/libskeleton.so`, `include/skeleton/` and
   `lib/cmake/skeleton/`. The module's install RPATH is `$ORIGIN/lib`. One CMake variable holds the package
   directory relative to the install root: the package name under pip (`SKBUILD`, the root is
   site-packages), the environment's site-packages path under a plain `cmake --install`. Check with
   `readelf -d` that nothing holds a build-directory path, that the exported targets file has only paths
   relative to itself, and that the package still imports **and the consumer test still passes** after
   the installed directory is moved. The existing prefix install is replaced by this, not kept beside it:
   say in the log what the autotools build, which installs to a prefix, does about it (nothing, most
   likely: it is the other build system).
3. **The SDK as a component.** Two install components, `python` (all that runs) and `sdk` (the header and
   CMake-package rules), with an option that turns the SDK off. A pip build with only the `python`
   component (`install.components`) installs no header and no CMake file, and the Python tests pass on it.
4. **Discovery, three ways, the first two built and tested:**
   * `python -m skeleton --cmakedir`, and `get_cmake_dir()`, `get_include()` and `get_library_dir()` in
     the package (the pybind11 and nanobind idiom), each with a clear error when the SDK was left out.
     `cmake/consumer_test` gets `skeleton_DIR` from the helper; its `run.cmake` no longer makes its own
     prefix install.
   * A `cmake.prefix` entry point in `pyproject.toml` naming the package. A second, very small consumer
     that is itself built with scikit-build-core does `find_package(skeleton)` with no hint.
   * A stub `skeletonConfig.cmake` in `<env>/lib/cmake/skeleton` that redirects into the package, so plain
     CMake needs no hint in a conda environment. **Not built**: write down only whether the wheel's data
     scheme could install it and how the stub would find site-packages. framework leaves it until someone
     asks (its F8).
5. **What a consumer's link looks like.** The consumer program runs from its build tree (CMake's build
   RPATH). Record what an *installed* consumer library needs: its own RPATH to `skeleton_cxx/lib`, or
   `import skeleton` first so `libskeleton.so` is already loaded. Try the second with a small extension
   module that links `skeleton::skeleton`, since that is how a downstream binding of framework would be
   used.
6. **The Python install from a plain CMake install.** `cmake --install` installs the same files into the
   environment's site-packages (the form framework's daily `ninja install` uses), with a `dist-info` so
   `pip uninstall` works and pip sees the package as installed, or record why that isn't worth it. Try the
   conda recipe's two candidate forms and say which is simpler: `cmake --install` of everything from the
   build directory that ran the C++ tests, or `pip install .` reusing that directory (`build-dir` in
   `[tool.scikit-build]`).
7. **Data in the package.** One small data file installed inside the package and found through
   `importlib.resources`, with an environment variable as an override: the pattern of framework's F1 step 13.
8. **Rebuild cost.** Time a second `pip install .` with a fixed `build-dir` after touching one source file.
9. A `ci_local.sh` configuration that does the pip install into an empty prefix and runs the Python tests
   and both consumers against it with no `PYTHONPATH` or `LD_LIBRARY_PATH` to the build tree.

*Not in this step:* the wheel's repair (`auditwheel`, `patchelf`, the `libstdc++` rename, manylinux tags),
PyPI. Decided 2026-11-17 with the maintainer: the hard parts of framework's wheel are its own (the
gfortran, HDF5, OpenBLAS and LIDORT closure, gcc 16's `libstdc++`), the skeleton has none of them, and the
one real unknown was already tried on framework's build (its assessment §8.1). A skeleton wheel would prove
the easy case only. framework does it in its F7.

*Done when:* items 1 to 5 and 9 pass in `ci_local.sh`; items 6 and 8 are a paragraph of results in
`README.md` or `CLAUDE.md`; the choice between the recipe forms and the answers to the three "from memory"
checks are decision rows.
*Goes to:* framework F5 step 6a, its §16.3 and §16.4, and the supplement's recipe (framework §8). geocal,
if it ever wants this shape.
*If not done:* framework works the layout and the discovery out in F5 on a tree with a ten-minute build.

**Done 2026-11-23 (rifle).** The three mechanisms were checked first, against scikit-build-core 1.1.2's source
(decision 25 in `implementation_plan.md`): all three exist as framework's plan has them, with details it
didn't have: the `cmake.prefix` value is a *module*, which scikit-build-core imports (loading the extension);
it only helps projects scikit-build-core builds; and site-packages is on the prefix path anyway, which with
CMake's `<name>*` rule already finds `skeleton_cxx/lib/cmake/skeleton` (not framework's deeper
`refractor/framework/`).
1. `pyproject.toml` at the top of the source tree (pip wants it there; `python/pyproject.toml` stays for
   autotools); version from `project()` (regex provider, `[[tool.dynamic-metadata]]`); `build.targets` the
   modules and the stub, not the C++ tests. `scikit-build-core` added to `env/linux`. Into an empty prefix:
   `skeleton/`, `skeleton_cxx/`, `skeleton_swig/` and the dist-info, nothing else. **Found:** `pip install
   --prefix` without `--ignore-installed` uninstalled the environment's own `skeleton` (the scratch env's old
   autotools install), as `python.am` already knew.
2. One layout, `SKELETON_PACKAGE_DIR` (`skeleton_cxx` under `SKBUILD`, else `<site-packages relative to the
   prefix>/skeleton_cxx`, from `sysconfig`; computed each configure, not cached, so a reused build directory
   can't keep the other one). Module RPATH `$ORIGIN/lib`; `readelf`: `$ORIGIN/lib` then conda's
   `$CONDA_PREFIX/lib` (from conda's `LDFLAGS`), no build-directory path in any installed file; the
   exported targets use `${_IMPORT_PREFIX}` only (site-packages under pip, the prefix under a plain install).
   The package imports, the python tests pass and the consumer passes after `skeleton*/` is copied to another
   directory. The `libskeleton.so` loaded is the package's even with an old one in the environment's `lib/`
   (it comes first in the RPATH). The old prefix install (`lib/`, `include/skeleton`, `lib/cmake`) is gone;
   the autotools build is unchanged (it is the prefix-layout build).
3. Components `python` and `sdk`, `-DSKELETON_INSTALL_SDK=OFF`. `-C install.components=python`: no header, no
   CMake file; 446 python tests pass; `--cmakedir`/`--includedir` exit 1 with the reason, `--libdir` works.
4. `python -m skeleton --cmakedir|--includedir|--libdir`, `skeleton.get_cmake_dir()`, `get_include()`,
   `get_library_dir()` (`skeleton/sdk.py`; finds `skeleton_cxx` with `find_spec`, without importing it).
   `cmake/consumer_test/run.cmake` takes `skeleton_DIR` from the helper, no prefix install of its own; under
   ctest it runs against the build tree's package, which now has a build-tree CMake package
   (`export(EXPORT)` into `python/skeleton_cxx/lib/cmake/skeleton`). The `cmake.prefix` entry point
   (`skeleton = "skeleton_cxx"`), and `cmake/consumer_skbuild`, a nanobind module built by scikit-build-core
   with `search.site-packages = false`, so the entry point is the only way it finds the SDK; it does. The
   `<env>/lib/cmake/skeleton` stub is not built: a wheel's `data` scheme (`${SKBUILD_DATA_DIR}/lib/cmake/...`)
   could install it to `<prefix>/lib/cmake/skeleton`, and the stub would find site-packages from its own
   location (`../../python3.X/site-packages`, the version written in at build time); framework's F8.
5. A consumer *program* links with CMake's build RPATH to `skeleton_cxx/lib` (`readelf`). The consumer
   *module* (no RPATH of its own to the package): alone, it loaded the scratch env's stale
   `$CONDA_PREFIX/lib/libskeleton.so` through conda's RPATH and failed with an undefined symbol (in a clean
   env: "not found"); after `import skeleton` it works, the library being loaded by soname already. So a
   downstream binding imports framework first (the natural order anyway), or sets
   `INSTALL_RPATH` to the package's `lib/`. Its RPATH also starts with an empty entry (`:$CONDA_PREFIX/lib`,
   the current directory to the loader), from CMake's empty install RPATH plus conda's flag; worth a look in
   framework's recipe.
6. A plain `cmake --install --prefix $CONDA_PREFIX` installs the same files into site-packages plus
   `skeleton-0.10.dist-info` (`cmake/write_dist_info.cmake.in`: RECORD from the install manifest, no hashes);
   `pip show skeleton` sees it, `pip uninstall skeleton` removes exactly it. The recipe's two forms: decision
   26, `cmake --install` from the tested build (reusing the build for `pip install` reconfigured it as Release
   with `SKBUILD` and rebuilt everything).
7. `skeleton/data/sample.txt`, `skeleton.data_path()` (`importlib.resources`, `$SKELETON_DATA_DIR`), in
   all three installs (setuptools `package-data` for autotools); `python/tests/unit/sdk_test.py`.
8. Second `pip install` with a fixed `build-dir`: 6.5 s with no change, 6.9 s after touching a library `.cc`,
   7.6 s after a binding `.cc`; the first, 34 s. The fixed cost is the configure check and the wheel.
   `install.strip` is on by default: a debug pip install needs `-C install.strip=false`.
9. `ci_local.sh` configuration `pip`: the pip install into an empty prefix, the checks of items 1 and 2, the
   python tests and both consumers with `PYTHONPATH` the prefix only and no `LD_LIBRARY_PATH`.

Results of items 6 and 8 are in `CLAUDE.md` ("Build system"). **Also found, P8 time:** the CMake build
copied the rules' python files only at configure time (see P8).

### P11. A bug-finding kit, run on the skeleton first

**Done 2026-11-21:** the kit is `script/bug_hunt/` (README with the planted bug results and "What the kit
needs from a project", item 4 below); the run and its findings are `bug_hunt_findings_2026-11-21.md` (seven
findings, all fixed with tests; two in the rules library, the `Range` binding and, through the factory, a
nanobind base at a non-zero offset in a sample). `cmp.py` is carried untested (no old release); the API
comparison is `script/api_snapshot.py`.

Added 2026-11-20, from geocal's Phase 10 (`../geocal-repo/claude_notes/bug_finding_plan.md`, results in
`bug_hunt_findings.md`, tools in `../geocal-repo/script/bug_hunt/` with a `README.md`). The maintainer
(2026-11-19): finding and fixing bugs was one of the most valuable parts of geocal's modernization, and
framework's plan is to get its own bug-finding phase (geocal plan §11.1, last row). It has none yet.

*Question.* Which of geocal's probes are independent of the project, so framework (and a new project) can
copy them from here, and what do they find in the rules library itself?

*What geocal has.* All of it reads geocal's paths from one `env.sh`; the rest is close to generic:

| Tool | What it does | What it found in geocal |
|---|---|---|
| `factory.py`, `typed_one.py`, `typed_drv.py` | The typed probe: an instance of every bound class (from the test data, by unpickling, or built from other instances), every method called with degenerate arguments of the right type (0, -1, a huge number, NaN, empty and wrong-shape arrays, empty strings, `None`), one class per process, in the ordinary and the sanitizer build. `BH_DROP_ROOT=1` drops the object each instance came from before calling | Crashes and out of bounds reads from unchecked arguments; objects read after their owner was dropped |
| `cmp.py`, `findings/` | Small programs run under the old and the new release, results side by side; one kept per finding and rerun after each fix | Which findings are regressions, and that a fix holds |
| `api_dump.py`, `api_compare.py` | Every class, method and signature, old against new | A method that could no longer be called; a lost overload |
| `expected_changes.py` | The test expectations that changed since a tag (numbers, removed checks, skip and xfail marks, message text) | Each change read against its recorded reason |
| `pytests.sh` | The python tests in changed environments: a decimal-comma locale, a read-only current directory, `PYTHONDEVMODE`, `MALLOC_PERTURB_`, a time zone, a temporary directory with a space in its name, random order by seed | Locale bugs; a temporary directory made in the current directory; errors that can't be pickled |
| `cxx_suites.sh` | Each C++ suite under valgrind memcheck, the leak check, floating point traps, random order | Uninitialized members that reach an archive; a NaN velocity |
| `extra_warnings.py` | The library compiled again with warning flags the build doesn't use, from the compile database | Little. `-fanalyzer` gives only false positives on nanobind code (`bind_vector`, the accessors): don't spend time on it |

1. **Copy the kit to `script/bug_hunt/` with the project's names in one file** (the build directories, the
   package name, the old release if there is one, the test data). The skeleton has no old release: `cmp.py`
   and `api_compare.py` compare against the last SWIG commit's build (`277b657`) if that still builds in
   a current environment, or are carried untested and marked so.
2. **Test each tool on a bug it must find** (geocal's rule 5: a first orphan probe "passed" because it
   couldn't detect the bug it was written for). Small classes built only into the test module, not
   samples a project would copy: a holder of a C++ reference to another object, a method that indexes
   without a check, a member left uninitialized that is serialized, a number formatted with `snprintf`.
   The typed probe, the dropped-owner run, memcheck and the locale run each have to report theirs.
3. **Run it on the skeleton.** The targets are the casters and the rules, which every project inherits:
   `blitz_array.h` and `std_array.h` with empty, zero-size, negative-stride, non-contiguous, wrong-dtype,
   read-only and very large arrays; `std::vector` and `shared_ptr` arguments with `None`; every trampoline
   with an override that returns the wrong type, raises, or deletes its argument; `serialize_function.cc`
   with missing, empty, truncated and wrong-kind archives; pickles across `fork` and `spawn`. Record what
   is found here, in a findings file like geocal's, and fix it with a test.
4. **What the kit needs from a project**, written down for framework: an instance factory (in geocal,
   test data and pickles gave instances of 357 classes); a sanitizer build python can load; an old release
   installed beside the new one. For framework also: how long a class may run (its forward models are
   slow), and which arguments reach Fortran, where a degenerate value stops the process, not raises.

*Lessons from running it, to keep with the kit:* a timeout has to kill the process group, not the wrapper
script (three probes ran at 100% CPU for hours in geocal before this was fixed); a clean environment drops
the variables a tool is configured with, so pass them on the command line; don't edit a script while it
runs (bash reads it again); probes must leave the test data unchanged (`git status` after each run);
valgrind can't run a test that provokes `std::bad_alloc`.

*Done when:* the kit is in `script/bug_hunt/` with its README, every tool has reported its planted bug,
the skeleton's own run is recorded with its findings fixed or listed, and item 4 is a paragraph framework
can plan from. *Goes to:* framework's bug-finding phase when its plan gets one; refractor-muses can use
the python-only part (`pytests.sh`, `expected_changes.py`, `api_dump.py`). *If not done:* framework copies
the kit from geocal and replaces the paths itself, without the planted-bug tests.

*A pattern for reading files, from geocal (2026-11-21, batch 2 of its Phase 10 fixes), for framework's
readers:* `read_count` (a count read from a file is rejected if negative, and the error names the field)
and `check_characters_left` (before allocating an array of the size a count implies, check that the input
has that many characters left). geocal's `lib/GeoCalCore/Support/tre_support.h`. The skeleton's `MemoryRasterSample`
finding (P11 findings file, 3) is the same class of bug from python arguments instead of a file.

### Also worth doing once: the size of 300 binding files

Not a pattern but a measurement the skeleton makes cheaply: generate about 300 small synthetic classes and
their binding files (a script, not committed), build the module, and record build time (serial and parallel),
module size, import time and stub generation time, with and without `NB_STATIC` (a CMake argument, so in
the CMake build). framework's §6.8 says
"measure the build time before and after"; this gives the "after" early enough to change the design (one
module or several object libraries). It is a lower bound: framework's classes are larger (about 1,170
attributes and 570 shared-pointer types over 300 files). *If not done:* framework measures in its rehearsal.

**Measured 2026-11-23 (rifle, 40 cores, gcc 15.3, nanobind 3.1, `-O2` Release, CMake + Ninja).** 300
generated classes, each a `Printable` with a director trampoline (one virtual), two constructors, two
properties, seven methods (a Blitz array each way, a `std::vector`, a static factory) in the skeleton's binding
style (`docs`, `register_type`, `register_alias`, super() dispatch), one binding file each, one module, linked to
the installed `skeleton` package. Generator: `cxx-python-skeleton-build/bench300/gen.py` (not committed).

| | `NB_STATIC` (nanobind's default since 2.0) | `NB_SHARED` |
|---|---|---|
| Build, `-j30` (wall) | 70 s | 70 s |
| Build, serial (sum of the 316 compile and link steps) | 2016 s (6.7 s per binding file) | 2013 s |
| Module size | 7.1 MB | 7.3 MB + 0.2 MB `libnanobind.so` |
| `import` | 136 ms | 131 ms |
| `nanobind.stubgen` | 0.3 s | 0.3 s |

So one module of 300 binding files builds in about a minute on a large machine and half an hour serially;
nanobind's library linkage doesn't matter; import and stub time are small. framework's classes are bigger (about
4 bindings per class here against framework's average of 4 attributes plus methods), so take this as a lower
bound per file. Splitting into several object libraries would only help an incremental build, which already
recompiles one file per changed binding; nothing here argues for more than one module.

## 5. Not for the skeleton

| Item | Why not here | Where |
|---|---|---|
| luabind with `std::shared_ptr` holders and `enable_shared_from_this` on a virtual base (framework §11 item 11) | Needs Lua and luabind, which the skeleton doesn't have and shouldn't gain; it is a twenty-line standalone program | framework's Lua compile-check environment (its F0 step 2), before its F4 step 4 |
| One ctest per Boost suite without the `disabled()` cases; per test case run directories in `GlobalFixture` | framework already has one ctest per suite (its three `disabled()` places are listed in its FT0), and `GlobalFixture` is not in the rules library, so framework copies geocal's finished version. Both are worth having in the skeleton's own builds some day, for the skeleton's sake | framework FT0; geocal's `lib/` |
| The RT interface generator and its templates | framework's own tool, working on framework's Fortran. Decided there on 2026-11-19: it is kept, moves into framework's repository (`script/rt_interface_generation/`, a subtree merge), is ported to `fparser.two`, and writes the nanobind bindings for the RT interface classes itself (P5 item 5) | framework F1 step 2a, F4 step 1b, F5 step 2a, F6; its §6.6 |
| GSL wrappers, HDF5, the Fortran drivers, `ArrayAd` itself | framework's code; the skeleton exercises none of these libraries | framework F6 |
| The configuration fixtures, golden corpus, timing and numerical baselines | framework's data | framework F0 |
| The VLIDORT package, the supplement's environment | Packaging | `refractor-build-supplement` |

## 6. Progress log

| Date | Step | Result |
|---|---|---|
| 2026-11-12 | Plan written | First version |
| 2026-11-16 | Converter tried on framework's files again (framework plan §13.5) | Still stops: reading `fp_logger.i`, then writing after 34 of 301 modules (`nb_base`). Recorded under P5; several P5 and P6 items are already done by the work for geocal |
| 2026-11-16 | P10 added, from framework's session | framework will be a pip-built Python package (scikit-build-core over CMake) with an optional C++ SDK. The SDK install and its consumer test are already in this repository's CMake build; P10 adds the pip build, the two-layout switch, the SDK as a component and data in the package. No wheel work |
| 2026-11-17 | P10 revised, from framework's session | framework now puts the C++ SDK inside the Python package (one layout, no layout switch) and adds a self-contained wheel as a second target. P10 follows: the one layout, the SDK as a component that can be left out, discovery by a helper and a `cmake.prefix` entry point with two consumers, a consumer's link. Three scikit-build-core mechanisms were written from memory and are checked first. The wheel's repair stays out, by decision: it is framework's own work |
| 2026-11-19 | RT interface generator decided, from framework's session | framework keeps and repairs its generator (was its Q19, open). The generated RT interface `.i` files leave the converter's load (P5 item 5 rewritten); §5's row updated. A table-form binding sample is a possible later item here, only if framework asks |
| 2026-11-20 | P11 added, from geocal's Phase 10 session | A bug-finding kit: geocal's probes made project independent, each tested on a planted bug, and run on the skeleton's casters and rules first. With it, in `implementation_plan.md` §0: the sync of the rules library from geocal (eight files differ), a decimal-comma locale configuration, and two checks (a name bound twice in a class, a `load` that throws). Nothing built |
| 2026-11-23 | Started on rifle (maintainer: the "geocal first" hold was about frenchpeas's load, not an order; commits allowed for this plan; do the plan in its order) | Fresh autotools and CMake builds in `cxx-python-skeleton-build/{auto,cmake}` pass (368 python tests) |
| 2026-11-23 | P4 item 1 (with 2, 3, 5) | CMake `SKELETON_SANITIZERS`, `SKELETON_COVERAGE` + `coverage` target, `SKELETON_WERROR`; configure `--enable-coverage`; `ci_local.sh` `cmake-asan`. Found: `blitz.pc`'s `-DNDEBUG -O2` on every CMake compile line (Debug had asserts off); fixed. Coverage numbers equal on both build systems |
| 2026-11-23 | P10 | pip build (`pyproject.toml`, scikit-build-core 1.1.2) and plain CMake install give one layout, SDK inside `skeleton_cxx/` as a component; helper, `cmake.prefix` entry point, two consumers, dist-info, package data; `ci_local.sh pip`. The three "from memory" mechanisms hold (decision 25); recipe form decision 26. Found: `pip --prefix` uninstalls the env's copy; a downstream module needs `import skeleton` first |
| 2026-11-23 | P8 | The four contract tests; found and fixed: `__getstate__`/`__setstate__` of a python subclass were ignored by director serialization |
| 2026-11-23 | 300-file measurement | 300 binding files: 70 s at -j30, 34 min serial, 7 MB, import 0.13 s, stubgen 0.3 s; NB_STATIC and NB_SHARED the same |
| 2026-11-23 | P7 | `ArrayAdLike` family over the rank, `AutoDerivativeLike` with arithmetic, object arrays (cost: 7 and 2.5 us per element in a debug build), string arrays incl. in/out as lists. P7 done |
| 2026-11-23 | P5 steps 2 to 4 | Frozen-output fixtures (277b657), `_derived` and in/out overrides in the converter; framework's unmarked problems 91 to 19 (all `ostream&` in `print`). P5 done |
| 2026-11-23 | P6 items 4 to 7 | Virtual properties (pure, derived below pure, derived alone), in-place arguments (new `CXX_PYTHON_RULES_NB_OVERRIDE_INOUT`), an enum used from another file and pickled, python methods on a bound class. P6 done |
| 2026-11-23 | P6 items 1, 3 | Observers of a `shared_ptr` and a vector (found: `Observable<T>` couldn't be derived from for such a T; fixed with `observable_value_type`), a director deep in the virtual diamond |
| 2026-11-23 | P6 item 2 | A class-template director and a director derived from an instance: trampoline class template on the bound class, `trampoline_tag` for super() dispatch, `SKELETON_SERIALIZE_INSTANTIATE`; tests incl. pickle, under ASan |
| 2026-11-23 | P3 | `serialize_macros.py`: 16 tests, more shapes, `register_serialized_base` for templates (decision 24); framework dry run 644 changes in 462 files, one line left for a person |
| 2026-11-23 | P1 | `.clang-tidy` brought together with geocal's (differences each with a reason), `SKELETON_BASE_OBJECT` and `SKELETON_EXPORT_IMPLEMENT` with `TemplateSample`, the Blitz copy-rule test and README rule, `[[maybe_unused]]` version parameters |
| 2026-11-23 | P4 items 4 and table | CMake stubs (identical to autotools'), the docstring-name test (found the rules library's functions under a macro name in doxygen, and CMake's doxygen input missing the rules headers; fixed), the parity table in `README.md`. P4 done |
| 2026-11-23 | P0 | `md` is `std::mdspan` with gcc 16 (configure/CMake decide, recorded in `skeleton_config.h`), Kokkos otherwise; `submdspan` replaced by a Blitz slice; `env/gcc16`, `env/clang16` and their `ci_local.sh` configurations. Passes with gcc 14, 15, 16 (both ways) and clang 22 on libstdc++ 16 with lint |
| 2026-11-23 | P2 | `ColumnMajorSample` serialized (converts in `load`), project-owned element list (`skeleton_blitz_serialize_types.h`), `char` and `AutoDerivativeLike` element types; framework's archive form is byte for byte the same; 22 new golden files, none changed |
| 2026-11-23 | P5 step 1 | Converter runs over all 294 framework files: 99 `HAND CONVERT`, 91 known problems not marked (table under P5); one class had been lost silently. `--summary`, `--dry-run`, per-file failures |
| 2026-11-12 | Independent review (a fresh session; read-only, with two trial runs) | Applied. **P2's premise was wrong:** framework's column-major classes already convert in their own `load`, so the skeleton's row-major load fits; P2 is now the sample of that convention plus two missing element types. **P5:** the converter aborts on framework's files and mis-converts `_derived` and `%rename` silently; a "make it survive" step and silent-drop counting added; no general `%define` expander. **P3:** dry run done (634 changes in 455 files, 11 lines of hand work); step reduced to script tests and one decision. **P4:** per-suite ctests and per-case directories moved to §5; coverage first. **P9:** `blitz_mdspan.h` has no `layout_left` view to build on. Added: n-argument in-place overrides (P6), string arrays (P7), the wider Blitz copy rule (P1), live files instead of `.sample` files, the order against framework's FT0, "if not done" lines |
| 2026-11-12 | Second independent review (read-only; both dry runs rerun, the converter tried on the 22 `.i` files of `277b657`) | Applied. The first review's corrections held. **P5:** `%sub_state_virtual_func` is used in 13 files beyond its own and gets a specific rule; the test oracle is the converter's own frozen output, not the live bindings; the failure causes corrected (stripped `%{...%}` blocks, template class heads); more silent mis-conversions listed; two vocabulary items dropped, three added. **P2:** the element types are one line each, the work is a project-owned type list; the value-and-gradient type is defined in P2. **P6:** the derived-director case, pure and several-argument in-place overrides, enums, Python methods on a bound class. **P1:** `ArrayAd` is not a deep-copy class. **P0:** `<version>`, a locked gcc 16 environment. **P4:** a `cmake-asan` configuration; sanitizers first as well, since framework's maintainer moved its sanitizer option before FT. "Done when" and "if not done" lines completed |
