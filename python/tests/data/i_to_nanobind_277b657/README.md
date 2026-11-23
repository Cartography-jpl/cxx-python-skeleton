# Converter fixtures: the skeleton's SWIG files of 277b657

The 20 class `.i` files (and the headers they name) of the last SWIG commit
(`277b657`; `skeleton_common.i` and `skeleton_shared_ptr.i`, which only define
macros, are left out), and `expected/`: what `i_to_nanobind.py` wrote for them
on 2026-11-23 (`framework_prototype_plan.md` P5 step 2). The expected output is
the converter's own, reviewed once and frozen, not the live `lib/*_nb.cc`
(those were renamed and edited by hand since). `i_to_nanobind_test.py`
checks the converter still writes these files byte for byte; a deliberate
change of its output updates them (rerun with `--out-dir expected`).

    i_to_nanobind.py --namespace Skeleton --header-dir src --out-dir expected \
        $(ls src/*.i)
