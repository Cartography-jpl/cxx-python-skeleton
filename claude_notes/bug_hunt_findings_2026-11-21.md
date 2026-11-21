# The skeleton's own bug hunt (P11), 2026-11-21

`framework_prototype_plan.md` P11 and `implementation_plan.md` §0 (2026-11-20, item 2). The kit is
`script/bug_hunt/` (README there); this file records what its runs found in the skeleton. Each finding has a
fix and a test unless it says otherwise. "Applies to geocal" means the same code or pattern is in geocal's
copy (told to `geocal-repo-8a`).

## Testing the kit first

Each tool was run on its planted bug (`script/bug_hunt/planted/`, built only into a test module and a test
program) before its silence on the skeleton was trusted. All four reported theirs: the typed probe
(`Unchecked.at`, SIGSEGV at 1000000 and ±2³¹), the dropped-owner run under ASan (`RefHolder`: ok with the
owner kept, heap-use-after-free with it dropped), memcheck (`Uninit`, "conditional jump depends on
uninitialised value"), the decimal comma run (`Formatted.text`: passes in C, `'1,5' == '1.5'` in de_DE). The
first dropped-owner trial reported the bug in both modes: the factory let the parent go out of scope in the
ordinary mode too, so the ordinary mode now keeps parents (`_parents` in `factory.py`).

## Findings

| # | What | Found by | Fix | Test | Applies to geocal |
|---|---|---|---|---|---|
| 1 | **`CameraLike` declared `Observable<CameraLike>` as its nanobind base, which isn't at offset 0** (`Printable<CameraLike>`, which has a vtable pointer, comes first). nanobind assumes offset 0, so every `Observable` method reached through the base ran on a wrong pointer: `number_observer` and `clear_observers` segfaulted (also on objects read from the golden archive). The README's rule says this; the skeleton's hand-written sample broke it | the factory (calling methods without arguments to find child objects) | No nanobind base; the `Observable` methods bound on `CameraLike` through `bind_observable_methods` (`lib/observer_nb.h`); `cxx_bases` lists `ObservableCameraLike` | `multi_base_example_test.py::test_observable_methods`, `test_isinstance` | The pattern: geocal's `Camera` does it right (`cxx_bases`); worth a grep of its hand-written `nb::class_<X, Base>` |
| 2 | **`blitz::Range` binding** (`cxx_python_rules_nb.cc`, the rules library): `Range().length()` aborted (Blitz asserts on an open range; garbage without `BZ_DEBUG`); `Range(1, 5, 0)` and other invalid ranges passed Blitz's checks only as assertions, and a stride of 0 then divided by zero in `length` in any build | the factory, then the typed probe | Constructors with checks (`ValueError`); `length` raises for an open range | `cxx_python_rules_sample_test.py::test_range_invalid`, `test_range_open_length` | Yes (the rules library) |
| 3 | **`MemoryRasterSample(-1, 1)`** was accepted (Blitz takes a negative extent), and the fill then wrote outside the allocation: the heap was corrupted and python crashed later, in the garbage collector at exit. `CalcRasterSample` took negative sizes too; `BufferRasterSample` threw only by luck (`std::vector` length error) | the typed probe (a crash after `DONE`; narrowed by skipping calls, then gdb) | `range_min_check` in the three constructors | `raster_sample_test.py::test_negative_constructor_size` | The pattern (geocal's `MemoryRasterImage` was its finding 23's cousin: sizes from input reaching an allocation) |
| 4 | **`ArrayTypemapSample.set_value`, `set_value_copy`, `split`** index `A(0, 0)` of the argument without a check: an abort in a `BZ_DEBUG` build for an empty array, a bad write otherwise. The skeleton's own rule ("arguments from python are untrusted: check indices") | the typed probe | `check_not_empty` | `array_typemap_sample_test.py::test_empty_array_index` | No (sample code) |
| 5 | **`CxxPythonRulesSample.optional_range_size(Range())`**: the open range's length, as in 2, in sample C++ | the typed probe | An open range throws | `cxx_python_rules_sample_test.py::test_optional_range_size_open` | No |
| 6 | **`ArrayOfObjectSample.make2d(-1, 1)`**: Blitz tries an allocation of a negative size (`std::bad_array_new_length` in a plain build, an abort under ASan) | the typed probe under ASan | `range_min_check` | `binding_patterns_sample_test.py::test_make2d_negative_size` | No |
| 7 | `lib/test_all.sh`'s `valgrind=1` mode named `config/valgrind.suppressions`, which didn't exist (valgrind stops on a missing suppressions file) | porting `cxx_suites.sh` | The file, empty, with a comment; in `EXTRA_DIST` | — | Check geocal's |

Not findings: `MemoryRasterSample` and `BufferRasterSample` with 2³¹ - 1 lines run past the probe's 20 s alarm
(an 8 GB allocation, then a fill); a size that large is the caller's choice.

Also fixed, from the runs: a test left two files open (`ResourceWarning` under `PYTHONDEVMODE`); the
C++ test that provokes `std::bad_alloc` can't run under valgrind either, so the skip is now at run time
(`test_can_provoke_bad_alloc`, `SKELETON_TEST_NO_BAD_ALLOC`, set by the valgrind modes); the accepted
Boost leak (`lsan.supp`) has valgrind suppressions, which need `--num-callers=50` to see the test case's
frame.

Not findings: nanobind's "leaked instances" at exit after a python override raised in module-level code
(the caught exception's traceback holds the module frame; reference counts over ten calls are unchanged,
and nothing is reported inside a function); 2³¹ iterations of `ThreadExample.run` running past the alarm.

## Runs

All on 2026-11-21, after the fixes above (commits `180f2fd` and the kit's commit), in `build` (gcc 15,
`--enable-debug`) and `build-asan`. Results in `../cxx-python-skeleton-build/bug_hunt/`.

| Run | Result |
|---|---|
| `factory.py --list` | Objects for 50 of 59 bound classes; none for the 9 abstract or static-only ones (`ArrayOfObjectSample`, `CameraLike`, `GenericObject`, `NestedLike`, `ObservableCameraLike`, `ObservableObservableExample`, `RasterSample`, `RootLike`, `WithParameterLike`), whose methods are probed through derived classes |
| typed probe, plain | Clean, apart from findings 3 to 5 (fixed); only SLOW: sizes of 2³¹ |
| typed probe, ASan | Finding 6 (fixed) |
| typed probe, ASan, owners dropped | Nothing beyond the ASan run: no object needs a parent it doesn't keep |
| `caster_probe.py`, plain and ASan | 0 problems: 9 element types × empty, zero-size, negative-stride, non-contiguous, Fortran order, read-only, 0-d, wrong rank, zero-stride broadcast, ragged lists, strings, objects, NaN, `None`; indices; the `std::array` setter; returned arrays read only; overrides that return the wrong type or raise |
| `misc_one.py` | Every class takes new attributes and weak references |
| `cxx_suites.sh` valgrind, vgleak, fptrap, random, leak | Clean (after the bad_alloc skip and the suppressions) |
| `pytests.sh`: decimal comma locale; `PYTHONDEVMODE=1 MALLOC_PERTURB_=165 TZ=Asia/Kolkata`; a temporary path with a space and `ü`; a read-only current directory; no `HOME` | All pass (366); the devmode run's two `ResourceWarning`s fixed |
| Pickles across `fork`, `spawn`, `forkserver` | Pass (`rules_behavior_test.py::test_objects_through_pool`, new) |
| `git status unit_test_data` | Unchanged |
