"""Virtual properties overridden from python through _v_<name>: pure,
implemented below a pure one, and implemented with no base declaring them
(lib/virtual_property_sample.h; framework's %python_attribute_abstract and
%python_attribute_derived; framework_prototype_plan.md P6 item 4)."""

import copy
import gc
import pickle

import pytest

from skeleton import FixedShape, GenericObjectMap, ShapeLike, SizedLike


class Four(ShapeLike):
    def _v_num_channels(self):
        return 4


class Missing(ShapeLike):
    pass


class InheritsFixed(FixedShape):
    """Doesn't override: the C++ implementation, not a pure virtual error."""


class MoreFixed(FixedShape):
    def _v_num_channels(self):
        return super()._v_num_channels() + 10


class BigSize(SizedLike):
    def _v_size(self):
        return 2 * super()._v_size()


class Raising(SizedLike):
    def _v_size(self):
        raise ValueError("no size")


def test_pure_overridden():
    s = Four()
    assert s.num_channels == 4
    assert s.twice_channels() == 8


def test_pure_not_overridden():
    s = Missing()
    with pytest.raises(RuntimeError):
        s.twice_channels()
    with pytest.raises(RuntimeError):
        s.num_channels


def test_derived_below_abstract():
    assert FixedShape().num_channels == 3
    s = InheritsFixed()
    assert s.num_channels == 3
    assert s.twice_channels() == 6
    m = MoreFixed()
    assert m.num_channels == 13
    assert m.twice_channels() == 26


def test_derived_alone():
    assert SizedLike().size == 1.5
    b = BigSize()
    assert b.size == 3.0
    assert b.twice_size() == 6.0


def test_exception_through_cpp():
    with pytest.raises(ValueError, match="no size"):
        Raising().twice_size()


@pytest.mark.parametrize("obj", [MoreFixed(), BigSize()])
def test_pickle_and_kept_alive(obj):
    for r in (pickle.loads(pickle.dumps(obj)), copy.deepcopy(obj)):
        assert type(r) is type(obj)
    m = GenericObjectMap()
    m["x"] = type(obj)()
    gc.collect()
    assert type(m["x"]) is type(obj)
    if isinstance(obj, MoreFixed):
        assert m["x"].twice_channels() == 26
    else:
        assert m["x"].twice_size() == 6.0
