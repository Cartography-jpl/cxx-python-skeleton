#!/bin/bash
# Run the C++ test suites under a harder condition, each top-level suite of
# the test program in its own process and directory, outside the build
# directory (from geocal's Phase 10 kit).
#
#   cxx_suites.sh MODE [suite ...]
#
# MODE: plain     as make check runs them (to see the harness itself works)
#       valgrind  memcheck: use of uninitialized values, invalid reads
#       vgleak    valgrind's leak check only: memory definitely lost
#       fptrap    floating point traps on (fptrap.c): SIGFPE where a NaN is made
#       random    the test cases of each suite in random order (BH_SEED, default 1)
#       leak      the sanitizer's leak check, in the sanitizer build
# The build is $BH_BUILD ($BH_ASAN_BUILD for leak), with its test program
# up to date ("make check" builds it). BH_JOBS: processes (default 6).
# Results: $BH_WORK/cxx_MODE/<suite>.log, and a line per suite on stdout:
# ok, or FAIL with the exit status (139 = SIGSEGV, 136 = SIGFPE, 134 = abort).
# valgrind can't run a test that provokes std::bad_alloc (it can't throw from
# a failed new): the valgrind modes set SKELETON_TEST_NO_BAD_ALLOC, which the
# skeleton's tests read (test_can_provoke_bad_alloc); a project's own name
# for it goes here.
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
mode=$1; shift
build=$BH_BUILD; envfile=$BH_BUILD_ENV
[ "$mode" = leak ] && { build=$BH_ASAN_BUILD; envfile=$BH_ASAN_ENV; }
out=$BH_WORK/cxx_$mode${BH_TAG:+_$BH_TAG}
mkdir -p "$out"
cd "$build" || exit 1
if [ $# -gt 0 ]; then
    suites="$*"
else
    # The top-level suites: the lines of --list_content that aren't indented.
    suites=$(bh_clean pixi run --manifest-path "$envfile" "./$BH_TEST_PROGRAM" --list_content 2>&1 |
             sed -n 's/^\([A-Za-z_][A-Za-z0-9_]*\)\*\{0,1\}$/\1/p')
fi
pre=""; args=""; envs=""
case $mode in
    plain) ;;
    valgrind)
        envs="SKELETON_TEST_NO_BAD_ALLOC=1"
        pre="valgrind -q --num-callers=50 --error-exitcode=99 --track-origins=yes --max-stackframe=5000000 --suppressions=$BH_REPO/config/valgrind.suppressions" ;;
    vgleak)
        envs="SKELETON_TEST_NO_BAD_ALLOC=1"
        pre="valgrind -q --num-callers=50 --error-exitcode=99 --leak-check=full --show-leak-kinds=definite --errors-for-leak-kinds=definite --undef-value-errors=no --max-stackframe=5000000 --suppressions=$BH_REPO/config/valgrind.suppressions" ;;
    fptrap)
        bh_clean pixi run --manifest-path "$envfile" bash -c "\$CC -shared -fPIC -O2 -o $BH_WORK/fptrap.so $BH_DIR/fptrap.c -lm -ldl" || exit 1
        envs="LD_PRELOAD=$BH_WORK/fptrap.so BH_FPTRAP=${BH_FPTRAP:-izo}" ;;
    random) args="--random=${BH_SEED:-1}" ;;
    leak)
        envs="ASAN_OPTIONS=detect_leaks=1:fast_unwind_on_malloc=0 LSAN_OPTIONS=suppressions=$BH_REPO/script/lsan.supp UBSAN_OPTIONS=print_stacktrace=1:suppressions=$BH_REPO/script/ubsan.supp" ;;
    *) echo "unknown mode $mode"; exit 1 ;;
esac
cat > "$out/one.sh" <<EOS
#!/bin/bash
s=\$1
d=$out/run/\$s
mkdir -p \$d && cd \$d || exit 1
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
env $envs $pre $build/$BH_TEST_PROGRAM --run_test=\$s $args > $out/\$s.log 2>&1
rc=\$?
if [ \$rc -eq 0 ]; then echo "ok \$s"; else echo "FAIL \$s \$rc"; fi
EOS
chmod +x "$out/one.sh"
echo $suites | tr ' ' '\n' | bh_clean pixi run --manifest-path "$envfile" /usr/bin/xargs -P "${BH_JOBS:-6}" -n 1 "$out/one.sh"
