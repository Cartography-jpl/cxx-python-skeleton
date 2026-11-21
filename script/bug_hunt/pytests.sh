#!/bin/bash
# Run the python tests against the ordinary build's package ($BH_BUILD/nb_pkg),
# as "make check" does, but in a changed environment and with their own
# temporary directory, so the build directory isn't touched (from geocal's
# Phase 10 kit).
#
#   pytests.sh NAME [pytest arguments]
#
# The environment comes from variables given to this script:
#   BH_ENV="TZ=Asia/Kolkata PYTHONDEVMODE=1"   extra environment for pytest
#   BH_LOCALE=de_DE      build that locale (UTF-8) in $BH_WORK/locale and have
#                        every python process call setlocale(LC_ALL) with it,
#                        as a program using the library might
#   BH_UNSET="HOME"      variables to remove
#   BH_TMP="dir name"    name of the temporary directory under $BH_WORK/py_NAME
#                        (to try a space or a non-ASCII character in the path)
#   BH_RUNDIR=DIR        directory to run from (default the scratch directory)
#   BH_JOBS=6            pytest-xdist processes
#   BH_RANDOM=SEED       the tests in random order (pytest-randomly, if there)
#   BH_TESTS=DIR         the tests to run (default the project's python/tests)
#   BH_EXTRA_PYTHONPATH  added to the path (the planted bugs: README.md)
# Results: $BH_WORK/py_NAME/pytest.xml and log.txt; prints the summary line.
#
# Examples (each found something in geocal):
#   BH_LOCALE=de_DE pytests.sh comma
#   BH_ENV="PYTHONDEVMODE=1 MALLOC_PERTURB_=165" pytests.sh devmode
#   BH_TMP="with space" pytests.sh space
#   BH_RUNDIR=/ pytests.sh readonly_cwd
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
name=$1; shift
out=$BH_WORK/py_$name
mkdir -p "$out"
tmp="$out/${BH_TMP:-tmp}"
pre=""
if [ -n "${BH_LOCALE:-}" ]; then
    mkdir -p "$BH_WORK/locale" "$out/site"
    [ -d "$BH_WORK/locale/$BH_LOCALE.UTF-8" ] || localedef -i "$BH_LOCALE" -f UTF-8 "$BH_WORK/locale/$BH_LOCALE.UTF-8" 2>/dev/null
    cat > "$out/site/sitecustomize.py" <<EOS
import locale
locale.setlocale(locale.LC_ALL, "$BH_LOCALE.UTF-8")
EOS
    pre="export LOCPATH=$BH_WORK/locale; PYTHONPATH=$out/site:\$PYTHONPATH;"
fi
for v in ${BH_UNSET:-}; do pre="$pre unset $v;"; done
rnd=""
[ -n "${BH_RANDOM:-}" ] && rnd="-p randomly --randomly-seed=$BH_RANDOM"
cd "$BH_BUILD" || exit 1
bh_clean pixi run --manifest-path "$BH_BUILD_ENV" bash -c "export PYTHONPATH=$BH_BUILD/nb_pkg${BH_EXTRA_PYTHONPATH:+:$BH_EXTRA_PYTHONPATH} LD_PRELOAD=$BH_BUILD/$BH_LIBRARY; $pre export PYTHONPATH; cd '${BH_RUNDIR:-$out}' && env ${BH_ENV:-} pytest -p no:cacheprovider -n ${BH_JOBS:-6} --basetemp='$tmp' --junitxml='$out/pytest.xml' -q $rnd \"\$@\" ${BH_TESTS:-$BH_REPO/python/tests}" bash "$@" > "$out/log.txt" 2>&1
tail -1 "$out/log.txt"
