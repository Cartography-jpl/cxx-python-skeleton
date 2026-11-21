#!/bin/bash
# Run a command with the package of the sanitizer build ($BH_ASAN_BUILD,
# AddressSanitizer and UndefinedBehaviorSanitizer). A report aborts the
# process. Leaks aren't checked (python doesn't free everything at exit).
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
A=$BH_ASAN_BUILD
pre=$(sed -n 's/^SKELETON_SANITIZER_PRELOAD = *//p' "$A/Makefile")
cd "$A" || exit 1
bh_clean pixi run --manifest-path "$BH_ASAN_ENV" bash -c "export PYTHONPATH=$A/nb_pkg${BH_EXTRA_PYTHONPATH:+:$BH_EXTRA_PYTHONPATH} UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1:suppressions=$BH_REPO/script/ubsan.supp ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 LD_PRELOAD='$pre $A/$BH_LIBRARY' NOLIMIT=1; cd \"\${BH_CD:-$BH_WORK/work}\"; \"\$@\"" bash "$@"
