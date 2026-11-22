# Rules library sync with geocal, 2026-11-21

`implementation_plan.md` §0, 2026-11-20, items 1 and 4. Read only in geocal; this is what geocal takes back.
geocal's sessions: `geocal-repo-8a` owns the geocal plan and its §11.2 table (and does the copy back);
`geocal-repo-a6` is the Phase 10 finder.

## geocal → skeleton (done)

From geocal `67c3acef9` (`cxx_python_rules/` unchanged since `4d8f69aa1`). Every line the skeleton had that
geocal didn't was a line geocal had rewritten, so geocal's copies were supersets and were copied whole:

* `nanobind/blitz_array.h`: no float or complex to integer/`bool` array conversion; `to_numpy` keeps `self`
  alive only for a view of memory blitz doesn't own.
* `nanobind/std_array.h`: returned arrays are read only.
* `nanobind/cxx_python_rules_nb.h`: `exception_pickle`, `cxx_bases`, `abstract_init`, `unhashable`,
  `override_result` with nanobind's `NB_OVERRIDE_NAME`/`NB_OVERRIDE_PURE_NAME` redefined.
* `nanobind/type_registry.h`: `_cxx_generic_object` for the stubs.
* `nanobind/nanobind.am`, `nanobind/stub_postprocess.py` (new here): the stub post-processing.
* `nanobind/i_to_nanobind.py`: writes `nb::is_weak_referenceable()` with `nb::dynamic_attr()`.
* `nanobind/README.md`.

**Not copied:** `lib/serialize_function.cc`. geocal's differs only by its `DirChange` ("GEOCAL ONLY,
TEMPORARY"), which the skeleton doesn't want.

The skeleton's bindings were brought to the same rules: `dynamic_attr` and `is_weak_referenceable` on every
class without a nanobind base and on every `bind_vector`, `abstract_init` for `DirectorPureExample` and
`CalcRasterSample`, `exception_pickle` for `Exception`, `unhashable` for `OperatorEnumSample` and the
vectors, `cxx_bases` for the multi-base samples, `NB_STUB_*` in `lib/lib.am`. Tests:
`python/tests/unit/rules_behavior_test.py`, `stub_postprocess_test.py`, and changes in
`array_typemap_sample_test.py`, `array_sample_test.py`, `director_example_test.py`, `i_to_nanobind_test.py`.

## skeleton → geocal (to copy back)

Each with its test here. In order of importance:

1. **`director_load` (review pass 2 §3.13), `nanobind/cxx_python_rules_nb.h`.** geocal's suggested fix
   ("construct before taking ownership") doesn't work: nanobind's trampoline constructor looks the python
   object up by address (`trampoline_new`, a fatal `check` if absent), so it must exist first. Now: the
   python object is made with `nb::inst_reference` (not owning D), then D is constructed, then `__dict__`
   restored and the `pending_director` entry made; on a failure in those, `D->~Tramp()` and rethrow,
   leaving the memory to Boost; only then `nb::inst_set_state(inst, true, true)` gives python ownership.
   The old order let nanobind free memory Boost allocated when the state restore threw: harmless with
   Boost 1.84 to 1.92 (they leak it), a double free with Boost's development branch, whose
   `load_object_ptr` frees the storage of an object whose construction failed.
2. **Unclaimed `pending_director` entries** (the second half of §3.13). New in `lib/director_hook.h`/`.cc`:
   `director_read_end_hook()` and `DirectorReadScope` (a per-thread read depth); `serialize_function.cc`'s
   `read<IArchive>` has a `DirectorReadScope`; `cxx_python_rules_nb.cc` sets the hook
   (`director_read_end_func`, drops the entries left when the outermost read ends; python owns them, so
   they are freed) and binds `_pending_director_count` for tests. Nothing in the library calls Boost's
   `delete_created_pointers`, so dropping them can't double free. For geocal's `serialize_function.cc`:
   add the one `DirectorReadScope` line to its `read<IArchive>` by hand (keep its `DirChange`). A
   director object loaded through a raw pointer (not a `shared_ptr`) is never claimed and would now be
   freed at the end of the read: not supported, and geocal has none that I know of (check).
   Tests: `director_example_test.py::test_read_fails_after_python_object`, `test_read_state_restore_fails`,
   `test_pickle_python_subclass_leaves_nothing_pending`.
3. **`Range` and `rational_int`** (`nanobind/cxx_python_rules_nb.cc`, `bind_common_types`) had neither
   `dynamic_attr` nor `is_weak_referenceable`: found by
   `rules_behavior_test.py::test_every_class_weak_referenceable_with_attributes`, which checks every
   bound class. geocal's `misc_one.py` comparison didn't cover the rules library's own classes.
4. **`stub_postprocess.py`:** `_annotation` wrote an evaluated annotation by its `__name__`, so
   `list[float]` became `list` (only a module with `from __future__ import annotations`, whose annotations
   are strings, was right); an undefined `Callable` (an annotation only); two closures over loop variables
   (ruff B023), and a nested function named `types` that shadowed the module. Formatted with `ruff
   format` (the skeleton's rule), so the diff is larger than the change. Test:
   `stub_postprocess_test.py` (the stub made again from the module: C++ bases, a python added member,
   vectors as sequences, a `_v_` property).
5. **`check_binding_names.py`** (new, `nanobind/`) and `names_bound_twice` in `i_to_nanobind.py` (a
   `HAND CONVERT` mark), with `nanobind.am`'s `EXTRA_DIST` and a README rule. Tests:
   `check_binding_names_test.py`, `i_to_nanobind_test.py::test_name_bound_twice`. geocal can run it from its
   CI script over `lib/**/*_nb.cc`; today it reports the two below.
6. **A comment:** `cxx_bases` in `cxx_python_rules_nb.h` named `stub_cxx_bases.py`; it is
   `stub_postprocess.py`.

Outside `cxx_python_rules/`, for geocal to check against its own files:

* `Exception::operator<<` as a free function: geocal has it (the other direction, done here).
* The C++ test reading an XML archive as binary (`read_errors_name_the_file` here) can't run under
  AddressSanitizer: ASan stops the process at the huge allocation instead of throwing `std::bad_alloc`
  (`allocator_may_return_null=1` doesn't change that for the throwing `operator new`; tried). The skeleton
  leaves that one check out with `SKELETON_TEST_HAS_ASAN` (`lib/unit_test_support.h`). If geocal's tests
  provoke `std::bad_alloc` (finding 23's RSM grid), the same applies.
* Boost's leak of an object whose load fails (finding 19, D7 there) is accepted here by test name in
  `script/lsan.supp` (`read_errors_name_the_file`, `load_throws`; the C++ test
  `serialize_function/load_throws` is finding 19's case with `FileReferenceSample`).

## The decimal comma locale configuration (item 3), for geocal

The same bug is in geocal's `serialize_function.cc` (identical there apart from `DirChange`): Boost's XML
archive formats and parses numbers with the stream's locale, which is the C++ global locale. A C++ program
that calls `std::locale::global` with a decimal comma locale writes archives with `1,5` and can't read
archives written elsewhere (all the skeleton's XML golden archives failed with "input stream error"). Python
programs aren't affected (python's `setlocale` changes only the C locale). The fix, in `write<OArchive>` and
`read<IArchive>`: `Os.imbue(std::locale::classic())` / `Is.imbue(...)` before the archive is made; geocal
should copy it, and check its code that makes Boost archives directly (the skeleton had that only in the
golden archive test and generator). Also `Exception::append` now imbues the classic locale (geocal's
`geocal_exception.h` has the same `std::ostringstream`). The CI configuration is `locale` in
`script/ci_local.sh` (`SKELETON_TEST_LOCALE` read in `lib/test_all.cc`).

## A second name bound twice in geocal (found 2026-11-21)

`cxx_python_rules/nanobind/check_binding_names.py` (new here, run by `script/check_all.sh`; item 4's first
check) over geocal's `lib/**/*_nb.cc` at `67c3acef9` finds finding 21 (`material_detect_nb.cc`,
`material_raster_image`) and one more: **`camera_nb.cc`, `Camera.number_band`**, bound at line 222 as the
director dispatch method and at line 253 as a `def_prop_ro`, which replaces it. geocal's python code uses
the property (`mb.number_band == 1`), so the property is the API. Likely consequence, not tried: a python
subclass of `Camera` that doesn't override `number_band`, when C++ calls `number_band()` through the
trampoline, finds the property where nanobind looks for a bound function, takes it as an override and calls
the `int` it returns (`TypeError`). The skeleton's pattern for a virtual property is the `_v_` methods with a
`def_prop_rw` that calls them (nanobind README, "A virtual property"). For geocal's session to check and fix.

## From geocal's batches 2, 2b and 2c (2026-11-21), taken here

`geocal-repo-8a` reported four lessons (FYI, nothing asked back). What the skeleton did:

1. **`check_binding_names.py` missed chained bindings** (`c.def(...).def(...)`, or a chain on the
   `nb::class_` expression): its pattern needed a receiver word before each `.def`. A chained binding now
   has the receiver of its chain (`check_binding_names_test.py::test_chained`). Still not seen, now said in
   the docstring and the nanobind README: names bound in helper functions. Over geocal's 43 binding files
   at the time it still finds nothing. **For geocal: copy `check_binding_names.py` on the next sync.**
   The cross-class case is geocal's test, taken here as
   `rules_behavior_test.py::test_no_attribute_hides_a_base_attribute_of_another_kind` (nanobind keeps a
   method as `nb_method` and a static method as `nb_func` in the class dict; the test tells them apart by
   that). Nothing found in the skeleton; checked to report a property hiding a method.
2. **Finding 30, `.cc` files in the docstring input:** `lib/lib.am` adds the library's `.cc` files to
   `NB_DOXYGEN_INPUT` (geocal's form), `CMakeLists.txt` adds `LIB_SRC` to doxygen's input and to the stamp's
   dependencies, and `nanobind.am`'s comment and the nanobind README say so. Four more documented names in
   the skeleton (`Exception::capture`, three `IostreamSample` methods) and one longer docstring (the
   serialization functions' notes, from `serialize_function.cc`).
3. **A `///` comment followed by `namespace {`:** none in the skeleton; the README's docstring rule now
   says to put the anonymous namespace above the comment.
4. **`read_count` and `check_characters_left`** (geocal's `tre_support.h`): recorded for framework under
   P11 in `framework_prototype_plan.md`.

## What's left different

After the copy back, `diff -r` of the two `cxx_python_rules/` should show only geocal's `DirChange` in
`lib/serialize_function.cc`.
