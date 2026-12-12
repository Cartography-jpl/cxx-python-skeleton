#!/bin/bash
# Run the whole check list over one or more configured build directories:
#
#   script/check_all.sh [-j N] DIR[@MANIFEST] ...
#
# For each DIR: build, "make check" (both failing on any compiler warning),
# "make golden-check". Then, once, in the first DIR: "make format-check" and
# "make lint" (make lint reads the compile commands of a gcc build, so put
# a gcc build first); "script/samples.py --check" (the .sample files
# match their live files); and "script/check_engine_names.py" (class code
# doesn't name Boost.Serialization); and
# "cxx_python_rules/nanobind/check_binding_names.py" (no name bound twice
# in one class of the bindings), "check_keyword_names.py" and
# "check_trampolines.py". Prints a summary table, and exits non-zero if anything
# failed. Logs are in each DIR, check_all_<step>.log. The warning check
# only sees what is compiled in this run: for a full check, start from a
# clean build ("make clean" first).
#
# DIR@MANIFEST runs make in DIR through "pixi run --manifest-path MANIFEST"
# (for build directories that each have their own pixi environment); a
# plain DIR runs make in the current environment.
#
# build-gcc14 is the minimums build (gcc 14, Boost 1.84, python 3.13) and
# build-newest is the canary (newest gcc and Boost from conda-forge, unpinned
# except python): a failure in the canary is a finding to look at and record
# (the compiler, Boost, Blitz or nanobind may have changed), not a broken
# tree. Update its environment (pixi update) before each run.
set -u
jobs=16
if [ "${1:-}" = "-j" ]; then
  jobs=$2
  shift 2
fi
if [ $# -eq 0 ]; then
  sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
  exit 2
fi

status=0
summary=()

# run_step DIR MANIFEST STEP make-args...: run one make step, log it,
# record the result.
run_step() {
  local dir=$1 manifest=$2 step=$3
  shift 3
  local log="$dir/check_all_$step.log" result
  if [ -n "$manifest" ]; then
    (cd "$dir" && pixi run --manifest-path "$manifest" make "$@") > "$log" 2>&1
  else
    (cd "$dir" && make "$@") > "$log" 2>&1
  fi
  local rc=$?
  if [ $rc -ne 0 ]; then
    result="FAILED (see $log)"
    status=1
  else
    result="ok"
  fi
  # Count warnings in the check step too: the test programs are only
  # compiled by "make check".
  if { [ "$step" = build ] || [ "$step" = check ]; } && [ $rc -eq 0 ]; then
    local nwarn
    nwarn=$(grep -c 'warning:' "$log")
    if [ "$nwarn" -ne 0 ]; then
      result="FAILED: $nwarn warnings (see $log)"
      status=1
    fi
  fi
  if [ "$step" = check ] && [ "$result" = ok ]; then
    local py
    py=$(grep -E '[0-9]+ passed' "$log" | tail -1)
    [ -n "$py" ] && result="ok ($py)"
  fi
  summary+=("$(printf '%-40s %-14s %s' "$(basename "$dir")" "$step" "$result")")
}

first=
for arg in "$@"; do
  dir=${arg%%@*}
  manifest=
  [ "$dir" != "$arg" ] && manifest=$(realpath "${arg#*@}")
  dir=$(realpath "$dir")
  [ -z "$first" ] && first="$dir@$manifest"
  run_step "$dir" "$manifest" build -j "$jobs"
  run_step "$dir" "$manifest" check check
  run_step "$dir" "$manifest" golden golden-check
done
dir=${first%%@*}
manifest=${first#*@}
run_step "$dir" "$manifest" format format-check
run_step "$dir" "$manifest" lint lint

# The samples don't depend on a build directory.
srcdir=$(cd "$(dirname "$0")/.." && pwd)
log="$dir/check_all_samples.log"
if (cd "$dir" && if [ -n "$manifest" ]; then
      pixi run --manifest-path "$manifest" python "$srcdir/script/samples.py" --check
    else
      python3 "$srcdir/script/samples.py" --check
    fi) > "$log" 2>&1; then
  result=ok
else
  result="FAILED (see $log)"
  status=1
fi
summary+=("$(printf '%-40s %-14s %s' "(source)" samples "$result")")

# Class code names the serialization engine only through the macros.
log="$dir/check_all_engine_names.log"
if python3 "$srcdir/script/check_engine_names.py" > "$log" 2>&1; then
  result=ok
else
  result="FAILED (see $log)"
  status=1
fi
summary+=("$(printf '%-40s %-14s %s' "(source)" engine_names "$result")")

# No name bound twice in one class (a later binding replaces the earlier
# one without an error).
log="$dir/check_all_binding_names.log"
if python3 "$srcdir/cxx_python_rules/nanobind/check_binding_names.py" \
  "$srcdir"/lib/*_nb.cc "$srcdir"/lib/*_nb.h \
  "$srcdir"/cxx_python_rules/nanobind/*.cc > "$log" 2>&1; then
  result=ok
else
  result="FAILED (see $log)"
  status=1
fi
summary+=("$(printf '%-40s %-14s %s' "(source)" binding_names "$result")")

# The keyword names follow the rule (lower snake case,
# cxx_python_rules/nanobind/keyword_names.py; geocal's step 2).
log="$dir/check_all_keyword_names.log"
if python3 "$srcdir/cxx_python_rules/nanobind/check_keyword_names.py" \
  --min-names 200 "$srcdir"/lib/*_nb.cc "$srcdir"/lib/*_nb.h \
  "$srcdir"/cxx_python_rules/nanobind/*.cc > "$log" 2>&1; then
  result=ok
else
  result="FAILED (see $log)"
  status=1
fi
summary+=("$(printf '%-40s %-14s %s' "(source)" keyword_names "$result")")

# A trampoline's by-value parameter of a class type is const, so
# override_arg copies it (geocal's step 2, CR7).
log="$dir/check_all_trampolines.log"
if python3 "$srcdir/cxx_python_rules/nanobind/check_trampolines.py" \
  "$srcdir"/lib/*_nb.cc "$srcdir"/lib/*_nb.h > "$log" 2>&1; then
  result=ok
else
  result="FAILED (see $log)"
  status=1
fi
summary+=("$(printf '%-40s %-14s %s' "(source)" trampolines "$result")")

echo
printf '%-40s %-14s %s\n' "build directory" "step" "result"
printf '%s\n' "${summary[@]}"
exit $status
