#!/bin/bash
# Local CI: test a commit (or the staged changes) from a clean checkout, in
# several configurations, and print a pass/fail table. Run by hand when a run
# is wanted (claude_notes/local_ci.md has the reasons and the plan).
#
#   script/ci_local.sh [options] [config ...]
#
# Options:
#   --ref REF       the commit to test (default HEAD)
#   --staged        test the staged changes (git write-tree on top of HEAD)
#                   instead of a commit; untracked and unstaged changes are
#                   not included, which is the point: this is what would be
#                   committed
#   -j N            run N configurations at once (default 4)
#   --fresh-env     remove the cached pixi environments first
#   --no-update     don't run "pixi update" for environments without a lock
#   --status        post the result to GitHub as a commit status (context
#                   rifle-local); only works for commits that were pushed
#   --keep N        keep the N newest run directories (default 5)
#   --list          list the configurations and exit
#
# With no config names, every configuration except "distcheck" runs. A run:
#   1. git archive of the commit into $CI_HOME/runs/<date>-<sha>/src, with a
#      new git repository around it (so "git ls-files" works). Only tracked
#      files are there: a file missing from git or from a .am file is found.
#   2. one pixi environment per env/<name> (cached in $CI_HOME/envs and reused
#      while its pixi.toml and pixi.lock are unchanged).
#   3. each configuration in its own build directory, logs in <config>.log.
#   4. a table; exit status 0 only if every blocking configuration passed.
#      Configurations marked "canary" are reported but don't change the exit
#      status (a failure there is a finding: compiler or library news).
#
# The repository-specific parts (names, environments, commands) are in the
# "Configuration" section below; the rest is the same for geocal.
set -u

#=======================================================================
# Configuration. Paths are rifle's; check them if they need to change.
#=======================================================================

REPO_NAME=cxx-python-skeleton
GITHUB_REPO=Cartography/cxx-python-skeleton
GITHUB_HOST=github.jpl.nasa.gov
# Run directories and cached environments. $HOME/ci-runs is a symlink to a big
# disk (frenchpeas: /data2/smythdata/ci-runs; rifle: under /ssdata/smyth): they
# take 15-25 GB per repository. Set CI_HOME to put them elsewhere.
CI_HOME=${CI_HOME:-$HOME/ci-runs/$REPO_NAME}
# The repository to test: the one this script is in.
REPO=$(cd "$(dirname "$0")/.." && pwd)

# Configurations in the order they are listed and started.
ALL_CONFIGS="default style generated no-python no-serialization no-stdtrace minimums gcc16 newest asan clang clang16 cmake cmake-asan pip locale"
OPTIONAL_CONFIGS="distcheck"
CANARY_CONFIGS="newest"

# config -> pixi environment (a directory under env/)
config_env() {
  case $1 in
    minimums) echo gcc14 ;;
    gcc16) echo gcc16 ;;
    clang16) echo clang16 ;;
    newest) echo newest ;;
    asan | cmake-asan) echo asan ;;
    clang) echo clang ;;
    *) echo linux ;;
  esac
}

# config -> one line of description, for --list
config_doc() {
  case $1 in
    default) echo "configure, make, check, golden-check, install, installcheck" ;;
    style) echo "format-check, lint, ruff format, samples, engine names" ;;
    generated) echo "./bootstrap changes nothing (configure and Makefile.in are current)" ;;
    no-python) echo "--without-python-bindings: build, check" ;;
    no-serialization) echo "--without-boost-serialization: build, check" ;;
    no-stdtrace) echo "--without-std-stacktrace (Boost.Stacktrace fallback): build, check, golden-check" ;;
    minimums) echo "gcc 14, Boost 1.84, python 3.13: build, check, golden-check" ;;
    gcc16) echo "gcc 16, locked, md = std::mdspan: build, check, golden-check, and CMake" ;;
    newest) echo "canary: newest gcc, Boost, python: build, check, golden-check" ;;
    asan) echo "--enable-sanitizers: build, check, golden-check" ;;
    clang) echo "clang 22 with conda gcc's libstdc++: build, check, golden-check" ;;
    clang16) echo "clang 22 with gcc 16's libstdc++ (std::mdspan): build, check, golden-check, lint" ;;
    cmake) echo "the CMake reference build and ctest" ;;
    cmake-asan) echo "the CMake reference build with -DSKELETON_SANITIZERS=ON, Debug: build, ctest" ;;
    pip) echo "pip install of pyproject.toml (scikit-build-core) into an empty prefix: python tests, both consumers" ;;
    locale) echo "every test process in de_DE.UTF-8 (decimal comma): build, check, golden-check" ;;
    distcheck) echo "make distcheck (slow)" ;;
  esac
}

# config -> the commands, run with "bash -ec" inside the pixi environment in
# the configuration's build directory. $SRC is the source, $JOBS the make -j.
config_steps() {
  local flags="--enable-debug --enable-werror"
  case $1 in
    default)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags
make -j\$JOBS
make -j\$JOBS check
make golden-check
make install
make installcheck
EOF
      ;;
    style)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags
make -j\$JOBS
make format-check
make lint
ruff format --check \$SRC/python
python \$SRC/script/samples.py --check
python \$SRC/script/check_engine_names.py
python \$SRC/cxx_python_rules/nanobind/check_binding_names.py \$SRC/lib/*_nb.cc \$SRC/lib/*_nb.h \$SRC/cxx_python_rules/nanobind/*.cc
EOF
      ;;
    generated)
      # Not a build: regenerate in a copy of the source and compare.
      cat <<'EOF'
cp -a $SRC regen
cd regen
./bootstrap > ../bootstrap.log 2>&1
git status --porcelain > ../regen_changes.txt
cat ../regen_changes.txt
test ! -s ../regen_changes.txt
EOF
      ;;
    no-python)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags --without-python-bindings
make -j\$JOBS
make -j\$JOBS check
EOF
      ;;
    no-serialization)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags --without-boost-serialization
make -j\$JOBS
make -j\$JOBS check
EOF
      ;;
    no-stdtrace)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags --without-std-stacktrace
make -j\$JOBS
make -j\$JOBS check
make golden-check
EOF
      ;;
    gcc16)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags
grep -q '^#define CXX_PYTHON_RULES_STD_MDSPAN' lib/skeleton_config.h
make -j\$JOBS
make -j\$JOBS check
make golden-check
cmake -S \$SRC -B cmake -G Ninja -DCMAKE_PREFIX_PATH=\$CONDA_PREFIX -DSKELETON_WERROR=ON
cmake --build cmake -j \$JOBS
ctest --test-dir cmake --output-on-failure
EOF
      ;;
    minimums | newest)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags
make -j\$JOBS
make -j\$JOBS check
make golden-check
EOF
      ;;
    asan)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst $flags --enable-sanitizers
make -j\$JOBS
make -j\$JOBS check
make golden-check
EOF
      ;;
    clang | clang16)
      # As build-clang/configure_clang.sh in the scratch area: clang 22 with
      # the libstdc++ of the conda gcc, and a shim that sends Blitz's
      # clang header to its gnu one (conda's Blitz only has the gnu one).
      # CC and CXX are wrapper scripts, not commands with options: conda's
      # pkg-config wrapper breaks on a CC with spaces (and then also reads
      # the system's .pc files; geocal found this). PKG_CONFIG_LIBDIR keeps
      # pkg-config to the environment's own files.
      cat <<'EOF'
gccdir=$(ls -d "$CONDA_PREFIX"/lib/gcc/x86_64-conda-linux-gnu/* | tail -1)
tc="--gcc-install-dir=$gccdir --sysroot=$CONDA_PREFIX/x86_64-conda-linux-gnu/sysroot"
mkdir -p shim/blitz/llvm wrap
echo '#include <blitz/gnu/bzconfig.h>' > shim/blitz/llvm/bzconfig.h
printf '#!/bin/sh\nexec clang-22 %s "$@"\n' "$tc" > wrap/clang
printf '#!/bin/sh\nexec clang++-22 -Qunused-arguments %s "$@"\n' "$tc" > wrap/clang++
chmod +x wrap/clang wrap/clang++
export PKG_CONFIG_LIBDIR=$CONDA_PREFIX/lib/pkgconfig:$CONDA_PREFIX/share/pkgconfig
$SRC/configure --prefix=$PWD/inst --enable-werror \
  CC=$PWD/wrap/clang CXX=$PWD/wrap/clang++ \
  LDFLAGS="-Wl,-rpath,$CONDA_PREFIX/lib -L$CONDA_PREFIX/lib" CFLAGS="-g -O2" CXXFLAGS="-g -O2" \
  CPPFLAGS="-isystem $PWD/shim -isystem $CONDA_PREFIX/include"
make -j$JOBS
make -j$JOBS check
make golden-check
EOF
      # clang-tidy against gcc 16's libstdc++ too (framework's lint)
      if [ "$1" = clang16 ]; then echo "make lint"; fi
      ;;
    cmake)
      cat <<'EOF'
cmake -S $SRC -B . -G Ninja -DCMAKE_PREFIX_PATH=$CONDA_PREFIX -DSKELETON_WERROR=ON
cmake --build . -j $JOBS
ctest --output-on-failure
EOF
      ;;
    cmake-asan)
      cat <<'EOF'
cmake -S $SRC -B . -G Ninja -DCMAKE_PREFIX_PATH=$CONDA_PREFIX -DCMAKE_BUILD_TYPE=Debug \
  -DSKELETON_SANITIZERS=ON -DSKELETON_WERROR=ON
cmake --build . -j $JOBS
ctest --output-on-failure
EOF
      ;;
    pip)
      # The pip build (pyproject.toml, scikit-build-core) into an empty
      # prefix; then, with only that on PYTHONPATH (nothing of the build
      # tree): only the python packages are installed, no file holds the
      # build directory's path, the python tests pass, the CMake consumer
      # gets the SDK from "python -m skeleton --cmakedir", and a
      # scikit-build-core consumer finds it through the cmake.prefix entry
      # point. --ignore-installed: without it pip uninstalls a "skeleton"
      # from the environment (framework_prototype_plan.md P10).
      cat <<'EOF'
pipi() { pip install -q --no-deps --no-build-isolation --ignore-installed "$@"; }
pipi --prefix $PWD/inst -C build-dir=$PWD/build $SRC
site=$(python -c "import sysconfig; print(sysconfig.get_path('platlib', vars={'base': '$PWD/inst', 'platbase': '$PWD/inst'}))")
ls $site | tee installed.txt
test "$(grep -v '^skeleton-.*\.dist-info$' installed.txt | tr '\n' ' ')" = "skeleton skeleton_cxx skeleton_swig "
test -z "$(find inst -type f | grep -v "^inst/${site#$PWD/inst/}/")"
! grep -rl --binary-files=text "$PWD/build" inst
unset LD_LIBRARY_PATH
(cd $SRC/python && PYTHONPATH=$site pytest -q -n $JOBS -p no:cacheprovider --basetemp=$PWD/pytest_tmp tests)
PYTHONPATH=$site python -c "import skeleton; assert skeleton.__file__.startswith('$site')"
cmake -DWORK_DIR=$PWD/consumer -DSKELETON_SOURCE=$SRC/cmake/consumer_test -DPYTHON=python \
  -DPYTHON_ENV=PYTHONPATH=$site -DPREFIX_PATH=$CONDA_PREFIX -P $SRC/cmake/consumer_test/run.cmake
cp -a $SRC/cmake/consumer_skbuild consumer_skbuild
PYTHONPATH=$site pipi --prefix $PWD/inst2 -C build-dir=$PWD/build2 ./consumer_skbuild
site2=${site/\/inst\//\/inst2\/}
PYTHONPATH=$site:$site2 python -c "import skeleton, skeleton_consumer; assert skeleton_consumer.roundtrip(5) == 5"
EOF
      ;;
    locale)
      # A locale with a decimal comma in every test process, as a program
      # using the library might set it: the C++ tests set it from
      # SKELETON_TEST_LOCALE (lib/test_all.cc: setlocale and the C++
      # global locale), each python process from a sitecustomize
      # (setlocale; python leaves the C++ global locale alone). The system's
      # locale if it has one, else one built here with localedef (which
      # needs the system's charmap sources: rifle's RHEL 8 has the locale
      # but not the sources). Checked before the tests run: localedef can
      # fail after making an empty directory.
      cat <<'EOF'
$SRC/configure --prefix=$PWD/inst --enable-debug --enable-werror
mkdir -p locale/site
check_locale='import locale; locale.setlocale(locale.LC_ALL, "de_DE.UTF-8")'
if ! python -c "$check_locale" 2> /dev/null; then
  localedef -i de_DE -f UTF-8 locale/de_DE.UTF-8 || true
  export LOCPATH=$PWD/locale
fi
python -c "$check_locale"
printf 'import locale\nlocale.setlocale(locale.LC_ALL, "de_DE.UTF-8")\n' > locale/site/sitecustomize.py
export SKELETON_TEST_LOCALE=de_DE.UTF-8
export PYTHONPATH=$PWD/locale/site${PYTHONPATH:+:$PYTHONPATH}
make -j$JOBS
make -j$JOBS check
make golden-check
EOF
      ;;
    distcheck)
      cat <<EOF
\$SRC/configure --prefix=\$PWD/inst
make -j\$JOBS distcheck
EOF
      ;;
  esac
}

#=======================================================================
# The rest is the same in geocal.
#=======================================================================

ref=HEAD
staged=
parallel=4
fresh_env=
do_update=1
post_status=
keep=5
configs=()

usage() { sed -n '2,/^set -u/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
  case $1 in
    --ref) ref=$2; shift 2 ;;
    --staged) staged=1; shift ;;
    -j) parallel=$2; shift 2 ;;
    --fresh-env) fresh_env=1; shift ;;
    --no-update) do_update=; shift ;;
    --status) post_status=1; shift ;;
    --keep) keep=$2; shift 2 ;;
    --list)
      for c in $ALL_CONFIGS $OPTIONAL_CONFIGS; do
        printf '%-18s env/%-8s %s\n' "$c" "$(config_env "$c")" "$(config_doc "$c")"
      done
      exit 0 ;;
    -h | --help) usage; exit 0 ;;
    -*) echo "ci_local.sh: unknown option $1" >&2; usage >&2; exit 2 ;;
    *) configs+=("$1"); shift ;;
  esac
done
[ ${#configs[@]} -eq 0 ] && read -r -a configs <<< "$ALL_CONFIGS"
for c in "${configs[@]}"; do
  case " $ALL_CONFIGS $OPTIONAL_CONFIGS " in
    *" $c "*) ;;
    *) echo "ci_local.sh: unknown configuration $c (see --list)" >&2; exit 2 ;;
  esac
done

is_canary() { case " $CANARY_CONFIGS " in *" $1 "*) return 0 ;; esac; return 1; }

# An active pixi or conda environment (CONDA_PREFIX) would leak into every
# configuration through PATH: its programs are found ahead of the CI env's
# (e.g. another build's installed scripts, which then can't import the
# package). Drop its bin directory and its variables.
if [ -n "${CONDA_PREFIX:-}" ]; then
  PATH=$(printf '%s' "$PATH" | tr ':' '\n' | grep -vxF "$CONDA_PREFIX/bin" | paste -sd:)
  export PATH
  unset CONDA_PREFIX CONDA_DEFAULT_ENV PIXI_PROJECT_ROOT PIXI_PROJECT_MANIFEST PIXI_ENVIRONMENT_NAME PIXI_IN_SHELL
fi

# --- the commit to test ------------------------------------------------
cd "$REPO" || exit 2
if [ -n "$staged" ]; then
  tree=$(git write-tree) || exit 2
  sha=$(git commit-tree "$tree" -p HEAD -m "ci_local: staged changes") || exit 2
  label="staged-$(git rev-parse --short HEAD)"
else
  sha=$(git rev-parse --verify "$ref^{commit}") || exit 2
  label=$(git rev-parse --short "$sha")
fi
stamp=$(date +%Y%m%d-%H%M%S)
run=$CI_HOME/runs/$stamp-$label
mkdir -p "$run" "$CI_HOME/envs" || exit 2
echo "ci_local: testing ${staged:+the staged changes on }$label in $run"

# --- 1. clean source ---------------------------------------------------
mkdir "$run/src"
git archive "$sha" | tar -x -C "$run/src" || exit 2
(
  cd "$run/src" && git init -q && git add -A &&
    git -c user.name=ci -c user.email=ci@localhost commit -q -m "ci snapshot of $sha"
) || exit 2

# Timestamps: git archive gives every file the commit time, so make can't tell
# which generated file is newer than its inputs and may run autoreconf. Make
# the generated files newer than everything else, in dependency order.
t0=$(date +%s)
find "$run/src" -path "$run/src/.git" -prune -o -exec touch -h -d "@$((t0 - 100))" {} +
touch -d "@$((t0 - 80))" "$run/src/aclocal.m4" 2> /dev/null
touch -d "@$((t0 - 70))" "$run/src/configure" 2> /dev/null
find "$run/src" -path "$run/src/.git" -prune -o \( -name Makefile.in -o -name '*.h.in' \) \
  -exec touch -d "@$((t0 - 60))" {} +

# --- 2. environments ---------------------------------------------------
# One directory per env/<name>: the manifest and lock of this commit, and
# the .pixi environment. Reinstalled when either file changed.
prepare_env() {
  local name=$1 dir=$CI_HOME/envs/$1 src=$run/src/env/$1
  [ -n "$fresh_env" ] && rm -rf "$dir"
  mkdir -p "$dir"
  local want have
  want=$(cat "$src/pixi.toml" "$src/pixi.lock" 2> /dev/null | sha256sum | cut -d' ' -f1)
  have=$(cat "$dir/.hash" 2> /dev/null)
  if [ "$want" != "$have" ]; then
    rm -rf "$dir/.pixi" "$dir/pixi.lock"
    cp "$src/pixi.toml" "$dir/"
    [ -f "$src/pixi.lock" ] && cp "$src/pixi.lock" "$dir/"
    echo "$want" > "$dir/.hash"
  fi
  if [ -f "$src/pixi.lock" ]; then
    # --locked: a manifest changed without its lock file is an error
    pixi install --locked --manifest-path "$dir/pixi.toml" > "$run/env-$name.log" 2>&1
    return
  fi
  # No lock file in git: the canary, which is meant to move. The one in $dir is
  # from an earlier run, so update it every time.
  if [ -n "$do_update" ]; then
    pixi update --manifest-path "$dir/pixi.toml" > "$run/env-$name.log" 2>&1 || return 1
  fi
  pixi install --manifest-path "$dir/pixi.toml" >> "$run/env-$name.log" 2>&1
}

declare -A env_failed env_done
for c in "${configs[@]}"; do
  e=$(config_env "$c")
  if [ -z "${env_done[$e]:-}" ]; then
    env_done[$e]=1
    echo "ci_local: environment $e"
    prepare_env "$e" || env_failed[$e]=1
  fi
done

# --- 3. run the configurations -----------------------------------------
cpus=$(nproc)
jobs=$((cpus / parallel))
[ $jobs -lt 2 ] && jobs=2

run_config() {
  local c=$1 e dir start rc
  e=$(config_env "$c")
  dir=$run/$c
  mkdir -p "$dir"
  start=$(date +%s)
  if [ -n "${env_failed[$e]:-}" ]; then
    echo "environment $e failed, see $run/env-$e.log" > "$run/$c.log"
    rc=1
  else
    # Each configuration has its own copy of the source (they would
    # otherwise share generated files and python caches), and builds in
    # $dir/build.
    cp -a "$run/src" "$dir/src" && mkdir -p "$dir/build"
    config_steps "$c" > "$dir/steps.sh"
    (cd "$dir/build" && SRC=$dir/src JOBS=$jobs pixi run --manifest-path "$CI_HOME/envs/$e/pixi.toml" \
      bash -ec "$(cat ../steps.sh)") > "$run/$c.log" 2>&1
    rc=$?
  fi
  echo "$rc $(($(date +%s) - start))" > "$run/$c.result"
}

running=0
for c in "${configs[@]}"; do
  while [ $running -ge "$parallel" ]; do
    wait -n
    running=$((running - 1))
  done
  echo "ci_local: start $c"
  run_config "$c" &
  running=$((running + 1))
done
wait

# --- 4. the table ------------------------------------------------------
status=0
table=$(printf '%-20s %-10s %-8s %s\n' configuration result time log)
for c in "${configs[@]}"; do
  rc=missing secs=0 # if the configuration was killed before it wrote its result
  read -r rc secs < "$run/$c.result"
  if [ "$rc" = 0 ]; then
    res=ok
  elif is_canary "$c"; then
    res="FAILED (canary)"
  else
    res=FAILED
    status=1
  fi
  log=
  [ "$rc" != 0 ] && log="$run/$c.log"
  table+=$'\n'$(printf '%-20s %-10s %-8s %s' "$c" "$res" "${secs}s" "$log")
done
{
  echo
  echo "ci_local: $label${staged:+ (staged)}  $(date)"
  echo "$table"
} | tee "$run/summary.txt"
[ $status = 0 ] && echo "ci_local: all blocking configurations passed" || echo "ci_local: FAILED"

# --- 5. optional commit status, and cleanup of old runs ----------------
if [ -n "$post_status" ] && [ -z "$staged" ]; then
  state=success
  [ $status != 0 ] && state=failure
  GH_HOST=$GITHUB_HOST gh api "repos/$GITHUB_REPO/statuses/$sha" -f state=$state \
    -f context=rifle-local -f "description=ci_local.sh: ${configs[*]}" > /dev/null ||
    echo "ci_local: couldn't post the commit status (is $label pushed?)" >&2
fi
# shellcheck disable=SC2012
ls -1dt "$CI_HOME"/runs/* 2> /dev/null | tail -n +$((keep + 1)) | xargs -r -d '\n' rm -rf
exit $status
