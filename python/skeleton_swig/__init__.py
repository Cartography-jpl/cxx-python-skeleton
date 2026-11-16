"""The names of the SWIG bindings, for loading old pickles.

Before nanobind the bindings were the package skeleton_swig, and a pickle of
a C++ object (also inside a .json or .db shelve) names a function of the
module its class was in, e.g. skeleton_swig.generic_object_sample.
_new_from_serialization. This package makes skeleton_swig.<module>.<name>
resolve onto skeleton_cxx, so those files still load (geocal plan, Phase 6
"Pickles and shelves"). Nothing else should import it. New pickles name
skeleton_cxx."""

from skeleton_cxx._nanobind_support import install_swig_names

install_swig_names("skeleton_swig", "skeleton_cxx")


def __getattr__(name: str) -> object:
    # A name at the top of the old package (from skeleton_swig import X).
    import skeleton_cxx

    return getattr(skeleton_cxx, name)
