# A bug-finding kit

Probes that find bugs the tests don't: crashes on degenerate arguments, objects
that outlive what they point into, uninitialized memory, locale and environment
assumptions. Taken from geocal's Phase 10 (`../geocal-repo/script/bug_hunt`,
plan `claude_notes/bug_finding_plan.md` there), made independent of the project
(`framework_prototype_plan.md` P11). Nothing here is installed or run by `make
check`. The tools read the library; they never change it.

Results and scratch files go to `$BH_WORK` (default
`../cxx-python-skeleton-build/bug_hunt`), never into the source tree. After a
run, `git status` must show the test data unchanged.

## For a project that copies it

Change `env.sh` (package and module names, the test program, the build
directories and their pixi environments, an old release if there is one) and
`factory_table.py` (how to make objects of the classes that have no default
constructor). Nothing else names the project. Then build and run the planted
bugs (below): each tool must report its bug before its silence means anything.

## Running things

| Script | Runs the command with |
|---|---|
| `py.sh CMD...` | the ordinary build's package (`$BH_BUILD/nb_pkg`, which `make check` puts together) |
| `asan.sh CMD...` | the sanitizer build's package (`$BH_ASAN_BUILD`, configure `--enable-sanitizers`, `make check` run); a report aborts the process |

Both start from a clean environment (the calling shell's pixi environment
doesn't leak in; the `BH_*` variables are passed on) and run in
`$BH_WORK/work`, or `$BH_CD`. Give a script by its full path:

    ./py.sh python $PWD/factory.py --list

## What is here

| File | What |
|---|---|
| `env.sh` | Everything that names the project |
| `factory.py`, `factory_table.py` | Real objects of the bound classes: from the golden archives, the table, default constructors, and what those give through properties and methods without arguments. `factory.py --list` shows where each class's objects come from and **which classes have none** (the probes skip those: say so in a report). `BH_DROP_ROOT=1` returns an object taken from another after that other is dropped |
| `typed_drv.py`, `typed_one.py` | The degenerate argument probe: every constructor, method and setter called with arguments of the types its signature names, one argument at a time made degenerate (0, -1, a huge number, NaN, infinity, empty and wrong-rank arrays, empty and long strings, `None`, default constructed objects). One process per class; a crashing call is put on a skip list and the class run again, so one run lists every crashing call. `--asan` (under `asan.sh`): small integers only (a huge size there is an allocation failure, not a defect). With `BH_DROP_ROOT=1` under `asan.sh`: use after free of an object whose owner python dropped |
| `misc_one.py` | Per class: hash, new attributes, weak references, copy, deepcopy, `==`, `bool`, subclassing |
| `cxx_suites.sh MODE` | Each top-level C++ test suite in its own process and directory: `valgrind` (memcheck), `vgleak`, `fptrap` (floating point traps, `fptrap.c`), `random` (order), `plain`, `leak` (the sanitizer build's leak check) |
| `pytests.sh NAME` | The python tests in a changed environment: `BH_LOCALE` (a decimal comma locale in every process), `BH_ENV` (`TZ`, `PYTHONDEVMODE=1`, `MALLOC_PERTURB_`), `BH_UNSET`, `BH_TMP` (a space in the temporary path), `BH_RUNDIR` (a read-only current directory), `BH_RANDOM` |
| `expected_changes.py [BASE]` | The test hunks since a commit where an expected number, a check or a skip/xfail mark changed: each to be read against its recorded reason |
| `extra_warnings.py [FLAG...]` | Compiles the library again with warning flags the build doesn't use, object to `/dev/null`, from the compile database (`make lint` writes it) |
| `cmp.py FILE` | Small programs run under this build and an old release, side by side. **Untested here** (the skeleton has no old release) |
| `planted/` | The planted bugs (below) |
| `findings/` | One small program per finding of the skeleton's own run |

For the API before and after a change, use `script/api_snapshot.py` (geocal's
`api_dump.py` and `api_compare.py` do the same against an old release).

## Testing the kit: the planted bugs

`planted/planted.h` has one bug per tool, in classes built only into a test
module `_bh_planted` and a test program `planted_test` (`planted/build.sh
[plain|asan]`, into `$BH_WORK/planted/<build>`), never into the library. Each
run below must report its bug (results of 2026-11-21 in brackets):

    W=$BH_WORK   # ../cxx-python-skeleton-build/bug_hunt
    planted/build.sh plain; planted/build.sh asan
    # typed probe: Unchecked.at without an index check   [FAIL Unchecked -11 at 1000000, 2**31-1, -2**31]
    BH_EXTRA_PYTHONPATH=$W/planted/build BH_BINDINGS=_bh_planted ./py.sh python $PWD/typed_drv.py
    # owner dropped, under ASan: RefHolder keeps a reference to its Owner
    #   [without BH_DROP_ROOT: ok; with it: FAIL RefHolder -6, heap-use-after-free in RefHolder::value]
    BH_EXTRA_PYTHONPATH=$W/planted/build-asan BH_BINDINGS=_bh_planted BH_DROP_ROOT=1 ./asan.sh python $PWD/typed_drv.py --asan RefHolder
    # memcheck: Uninit writes a member it never set   [FAIL planted 99, "Conditional jump ... uninitialised"]
    BH_BUILD=$W/planted/build BH_BUILD_ENV=$BH_BUILD_ROOT/build/pixi.toml BH_TEST_PROGRAM=planted_test BH_TAG=planted ./cxx_suites.sh valgrind
    # decimal comma: Formatted.text uses snprintf   [C: 1 passed; de_DE: 1 failed, '1,5' == '1.5']
    BH_LOCALE=de_DE BH_JOBS=1 BH_TESTS=$PWD/planted BH_EXTRA_PYTHONPATH=$W/planted/build ./pytests.sh planted_de

## Lessons from running it (geocal)

* A timeout must kill the process group, not a wrapper script around python
  (three probes ran at 100% CPU for hours in geocal); `cmp.py` does.
* A clean environment drops the variables a tool is configured with: pass them
  on the command line (`bh_clean` in `env.sh` passes the `BH_*` ones).
* Don't edit a script while it runs (bash reads it again as it goes; the
  skeleton's first run broke this rule too, and its C++ results were rerun).
* valgrind's leak suppressions that name a test case need `--num-callers=50`
  (the default 12 frames stop inside Boost).
* Probes must leave the test data unchanged (`git status` after each run).
* valgrind can't run a test that provokes `std::bad_alloc`, and neither can
  AddressSanitizer (it stops at the allocation).
* A probe's factory that skips classes it can't build reports "clean" for
  them: read `factory.py --list`.

## What the kit needs from a project

For framework (and any project copying it), what to have before running it:

* **An instance factory.** The probes are only as good as the objects they get.
  geocal had test data and pickles for 357 classes; the skeleton gets most of
  its classes from default constructors, the golden archives and a table of 30
  lines. A class with no object is a class not probed.
* **A sanitizer build python can load** (the runtimes preloaded; see `asan.sh`),
  with `make check` run so its package is put together.
* **An old release installed beside the new one**, for `cmp.py` and an API
  comparison, if the project has one.
* **For framework:** a time limit per class (its forward models are slow;
  `FUZZ_ALARM` and `typed_drv.py`'s timeout are per call and per class), and a
  list of the arguments that reach Fortran, where a degenerate value stops the
  process instead of raising: skip those calls (`FUZZ_SKIP`) and check the
  arguments in C++ instead.
