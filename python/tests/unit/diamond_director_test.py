"""A director deep in a virtual diamond (DiamondDirector in
lib/virtual_diamond_example.h; framework's ObservationSvImpBase;
framework_prototype_plan.md P6 item 3)."""

import copy
import gc
import pickle

import numpy as np
import pytest

from skeleton import DiamondDirector, GenericObjectMap, VirtualDiamondExample


class MyDiamond(DiamondDirector):
    def weight(self):
        return 2.0

    def root_name(self):
        return "py " + super().root_name()

    def nested_name(self):
        return "py nested"

    def _v_parameter(self, *args):
        if args:
            return super()._v_parameter(*args)
        return super()._v_parameter() * 10


class Plain(DiamondDirector):
    def weight(self):
        return 1.0


def test_overrides_through_the_virtual_bases():
    d = MyDiamond("d", 1.0, 2.0)
    # C++ takes it as each virtual base (the type registry) and calls the
    # overrides.
    assert VirtualDiamondExample.root_name(d) == "py Diamond d"
    assert VirtualDiamondExample.nested_name(d) == "py nested"
    assert VirtualDiamondExample.parameter_sum(d) == 30.0
    assert d.weighted_sum() == 60.0
    np.testing.assert_array_equal(d.parameter, [10.0, 20.0])
    d.parameter = np.array([3.0, 4.0])
    assert VirtualDiamondExample.parameter_sum(d) == 70.0


def test_not_overridden_is_cpp():
    d = Plain("p", 1.0, 1.0)
    assert VirtualDiamondExample.root_name(d) == "Diamond p"
    assert d.weighted_sum() == 2.0


def test_abstract():
    with pytest.raises(TypeError, match="abstract"):
        DiamondDirector("x", 0.0, 0.0)


def test_pickle_and_kept_alive():
    d = MyDiamond("k", 1.0, 2.0)
    for r in (pickle.loads(pickle.dumps(d)), copy.deepcopy(d)):
        assert type(r) is MyDiamond
        assert VirtualDiamondExample.root_name(r) == "py Diamond k"
        assert r.weighted_sum() == 60.0
    m = GenericObjectMap()
    m["d"] = MyDiamond("m", 1.0, 1.0)
    gc.collect()
    assert m["d"].weighted_sum() == 40.0
