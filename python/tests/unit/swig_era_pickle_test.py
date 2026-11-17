# Pickles and .json/.db shelves written by the SWIG bindings
# (unit_test_data/golden/swig_era, see make_swig_era.py there) still load:
# they name skeleton_swig.<module>._new_from_serialization, which the stub
# package skeleton_swig resolves onto skeleton_cxx (geocal plan, Phase 6
# "Pickles and shelves").
import pickle
import subprocess
import sys
from pathlib import Path

import pytest

from skeleton import (
    DirectorExample,
    GenericObjectA,
    GenericObjectB,
    GenericObjectMap,
    SimpleCameraLike,
)
from skeleton.cxx_shelve import have_jsonpickle, read_shelve

swig_era = (
    Path(__file__).resolve().parents[3] / "unit_test_data" / "golden" / "swig_era"
)


@pytest.mark.skipif(not have_jsonpickle, reason="needs jsonpickle")
def test_json_shelve():
    m = read_shelve(swig_era / "generic_object_map.json")
    assert isinstance(m, GenericObjectMap)
    assert sorted(m.keys()) == ["a", "b", "b2", "c"]
    m.a.v = 5
    assert m.b.a.v == 5
    e1 = read_shelve(swig_era / "director_example.json")
    assert isinstance(e1, DirectorExample)
    assert e1.func(10) == 15


def test_db_shelve():
    with pytest.warns(FutureWarning):
        a = read_shelve(f"{swig_era / 'generic_object_sample.db'}:a")
    assert isinstance(a, GenericObjectA)
    assert a.v == 7
    with pytest.warns(FutureWarning):
        b = read_shelve(f"{swig_era / 'generic_object_sample.db'}:b")
    assert isinstance(b, GenericObjectB)
    assert b.a.v == 7


def test_plain_pickle():
    with open(swig_era / "simple_camera_like.pkl", "rb") as fh:
        c = pickle.load(fh)
    assert isinstance(c, SimpleCameraLike)
    # _new_from_serialization_dir, with a directory that is long gone (the
    # object has no relative file names, so it isn't used).
    with open(swig_era / "generic_object_a_dir.pkl", "rb") as fh:
        a = pickle.load(fh)
    assert isinstance(a, GenericObjectA)
    assert a.v == 7


def test_new_pickle_names_new_module():
    # A pickle written now names skeleton_cxx, not the old package.
    data = pickle.dumps(GenericObjectA(3))
    assert b"skeleton_swig" not in data
    assert b"skeleton_cxx" in data


def test_old_name_errors():
    import skeleton_swig.some_module as old

    assert old.GenericObjectA is GenericObjectA
    with pytest.raises(AttributeError, match="no such name"):
        old.NotAClass  # noqa: B018


def test_fresh_process():
    # pickle.load imports skeleton_swig itself: nothing else imported.
    code = (
        "import pickle, sys; "
        f"o = pickle.load(open({str(swig_era / 'simple_camera_like.pkl')!r}, 'rb')); "
        "print(type(o).__name__)"
    )
    r = subprocess.run(
        [sys.executable, "-c", code], capture_output=True, text=True, check=True
    )
    assert r.stdout.strip() == "SimpleCameraLike"


def test_bytearray_archive():
    """Some pickles the SWIG bindings wrote (geocal's rsm_polynomial and
    image_to_image test data) have the archive as a bytearray rather than
    bytes."""
    import skeleton_swig.generic_object_sample as old

    a = GenericObjectA(4)
    data = pickle.dumps(a)
    reduce_args = a.__reduce__()[1]
    a2 = old._new_from_serialization(bytearray(reduce_args[0]))
    assert isinstance(a2, GenericObjectA)
    assert a2.v == 4
    assert pickle.loads(data).v == 4
