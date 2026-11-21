# Sourced by the scripts here. Everything that names this project is in this
# file: a project that copies the kit changes this file (and factory_table.py)
# and nothing else. Each value can be set in the environment instead.

BH_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
BH_REPO=$(cd "$BH_DIR/../.." && pwd)

# The python package of the extension module, its bindings module, and the
# pure python package.
: "${BH_CXX_PACKAGE:=skeleton_cxx}"
: "${BH_BINDINGS:=$BH_CXX_PACKAGE._bindings}"
: "${BH_PY_PACKAGE:=skeleton}"
# The C++ test program (Boost.Test) and the library, relative to a build
# directory.
: "${BH_TEST_PROGRAM:=skeleton_test_all}"
: "${BH_LIBRARY:=.libs/libskeleton.so}"
# Test data the probes may read (and must leave unchanged).
: "${BH_TEST_DATA:=$BH_REPO/unit_test_data}"

# The directory that holds the build directories, and the two used here:
# an ordinary build and a sanitizer build (configure --enable-sanitizers),
# each with "make check" run once (it puts the python package together in
# nb_pkg). Each build runs in a pixi environment, given by its manifest.
: "${BH_BUILD_ROOT:=$(cd "$BH_REPO/.." && pwd)/cxx-python-skeleton-build}"
: "${BH_BUILD:=$BH_BUILD_ROOT/build}"
: "${BH_BUILD_ENV:=$BH_BUILD/pixi.toml}"
: "${BH_ASAN_BUILD:=$BH_BUILD_ROOT/build-asan}"
: "${BH_ASAN_ENV:=$BH_BUILD_ROOT/build-rpath/pixi.toml}"
# An old release, for cmp.py and api_compare (empty: there is none; the
# skeleton has no release before its nanobind bindings).
: "${BH_OLD_PYTHONPATH:=}"
: "${BH_OLD_ENV:=}"

# Scratch files and results go here, never into the source tree.
: "${BH_WORK:=$BH_BUILD_ROOT/bug_hunt}"

export BH_DIR BH_REPO BH_CXX_PACKAGE BH_BINDINGS BH_PY_PACKAGE BH_TEST_PROGRAM \
  BH_LIBRARY BH_TEST_DATA BH_BUILD_ROOT BH_BUILD BH_BUILD_ENV BH_ASAN_BUILD \
  BH_ASAN_ENV BH_OLD_PYTHONPATH BH_OLD_ENV BH_WORK
mkdir -p "$BH_WORK/work"
# A clean environment, so the calling shell's pixi environment doesn't leak
# into another one. The BH_ variables are passed on the command line: env -i
# drops everything else (a lesson from geocal: a tool configured through a
# variable silently lost it).
bh_clean() {
  local v keep=()
  for v in $(compgen -v BH_); do keep+=("$v=${!v}"); done
  env -i HOME="$HOME" USER="$USER" TERM=dumb PATH="$HOME/.pixi/bin:/usr/bin:/bin" \
    "${keep[@]}" "$@"
}
