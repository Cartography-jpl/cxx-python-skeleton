#!/bin/bash
# Run a command (usually python) with the package of the ordinary build
# ($BH_BUILD/nb_pkg, which "make check" puts together), in a clean
# environment. The current directory is $BH_CD, or the scratch directory.
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$BH_BUILD" || exit 1
bh_clean pixi run --manifest-path "$BH_BUILD_ENV" bash -c "export PYTHONPATH=$BH_BUILD/nb_pkg${BH_EXTRA_PYTHONPATH:+:$BH_EXTRA_PYTHONPATH} LD_PRELOAD=$BH_BUILD/$BH_LIBRARY; cd \"\${BH_CD:-$BH_WORK/work}\"; \"\$@\"" bash "$@"
