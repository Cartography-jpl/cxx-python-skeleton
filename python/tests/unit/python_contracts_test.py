"""Python-side behavior downstream code (refractor-muses) relies on, pinned
under nanobind (framework_prototype_plan.md P8; framework's §3.3 and its
FT6 contract suite, whose nanobind column this feeds)."""

import abc
import copy
import gc
import pickle

import pytest

from skeleton import (
    CameraLike,
    DirectorExample,
    DirectorExampleNested,
    DirectorExampleUser,
    DirectorExampleWeakPtr,
    GenericObjectMap,
    MultiBaseExample,
    SimpleCameraLike,
    WithParameterLike,
)


def test_abcmeta_metaclass_conflict():
    """class X(Base, metaclass=abc.ABCMeta) fails: nanobind classes have
    the metaclass nb_type. Decided in framework: remove ABCMeta downstream.
    If a nanobind release changes this, this test says so."""
    with pytest.raises(TypeError, match="metaclass conflict"):

        class Bad(DirectorExample, metaclass=abc.ABCMeta):
            pass

    # An abc mixin without its metaclass works.
    class Mixin:
        @abc.abstractmethod
        def extra(self): ...

    class Fine(DirectorExample, Mixin):
        def extra(self):
            return 1

    assert Fine(1, "f").extra() == 1


class Helper:
    """A python mixin with state, a method and its own pickling hooks
    left to the subclass."""

    def helper_value(self):
        return 100 + self.func(0)


class MixinFirst(Helper, DirectorExample):
    def __init__(self, v, name, other=None):
        DirectorExample.__init__(self, v, name)
        self.other = other
        self.weak = DirectorExampleWeakPtr(other) if other is not None else None
        self.note = "first"

    def func(self, v):
        return super().func(v) + 1


class MixinSecond(DirectorExample, Helper):
    def __init__(self, v, name, other=None):
        super().__init__(v, name)
        self.other = other
        self.weak = DirectorExampleWeakPtr(other) if other is not None else None
        self.note = "second"

    def func(self, v):
        return super().func(v) + 2


class WithReduce(DirectorExample, Helper):
    """A subclass that defines __getstate__ / __setstate__ itself, as
    refractor-muses' observation classes do. The director serialization
    used to ignore them (it wrote and restored __dict__); now it calls
    them, as pickle does for a python class."""

    def __init__(self, v, name):
        super().__init__(v, name)
        self.cache = {"big": list(range(5))}

    def __getstate__(self):
        d = dict(self.__dict__)
        d.pop("cache")
        return d

    def __setstate__(self, d):
        self.__dict__.update(d)
        self.cache = {"rebuilt": True}


@pytest.mark.parametrize("cls,extra", [(MixinFirst, 1), (MixinSecond, 2)])
def test_mixin_both_orders(cls, extra):
    other = DirectorExample(7, "other")
    m = GenericObjectMap()
    m["other"] = other  # C++ owns it, so the weak_ptr survives the copy
    obj = cls(5, "obj", other)
    m["obj"] = obj
    m["weak"] = DirectorExampleWeakPtr(other)
    # The override, from C++ too (DirectorExampleNested calls func).
    assert obj.func(1) == 6 + extra
    assert obj.helper_value() == 100 + 5 + extra
    u = DirectorExampleUser()
    u.set_value(obj)
    assert u.apply_func(1) == 6 + extra
    for r in (pickle.loads(pickle.dumps(m)), copy.deepcopy(m)):
        o = r["obj"]
        assert type(o) is cls
        assert o.func(1) == 6 + extra
        assert o.note == obj.note
        assert o.helper_value() == 100 + 5 + extra
        assert o.other.func(0) == 7
        # A weak_ptr in the archive after the python subclass object (whose
        # __dict__ is a nested pickle) keeps its target (the second fix
        # plan's F1.1).
        assert r["weak"].a() is not None
        assert r["weak"].a().func(0) == 7


@pytest.mark.xfail(strict=True, reason="known limitation (DirectorNotes.md)")
def test_weak_ptr_inside_python_dict():
    """A C++ object in a python subclass's __dict__ is pickled as a
    separate archive, so a weak_ptr there to an object of the outer
    archive comes back null (cxx_python_rules/lib/DirectorNotes.md, "Known
    limitation"). Pinned: if it starts to work, this test says so."""
    other = DirectorExample(7, "other")
    m = GenericObjectMap()
    m["other"] = other
    m["obj"] = MixinFirst(5, "obj", other)
    r = pickle.loads(pickle.dumps(m))
    assert r["obj"].weak.a() is not None


def test_subclass_getstate():
    w = WithReduce(3, "w")
    for r in (pickle.loads(pickle.dumps(w)), copy.deepcopy(w)):
        assert type(r) is WithReduce
        assert r.func(1) == 4
        assert r.cache == {"rebuilt": True}


def test_none_for_null_default():
    """None for a shared_ptr whose C++ allows null (.none()); TypeError
    where it doesn't."""
    n = DirectorExampleNested(1, "n", None)
    assert n.obj is None
    w = DirectorExampleWeakPtr(None)
    assert w.a() is None
    with pytest.raises(TypeError):
        MultiBaseExample.number_band(None)


def test_isinstance_secondary_base():
    """isinstance with the nanobind base is True; with a secondary or
    virtual C++ base it is False (documented,
    cxx_python_rules/nanobind/README.md), though C++ accepts the object
    for a parameter of that type."""
    c = SimpleCameraLike(10, 3)
    assert isinstance(c, CameraLike)
    assert not isinstance(c, WithParameterLike)
    assert MultiBaseExample.parameter_sum(c) == c.parameter_sum()


def test_kept_alive_by_cpp_only():
    m = GenericObjectMap()
    m["x"] = MixinSecond(1, "x")
    gc.collect()
    assert type(m["x"]) is MixinSecond
    assert m["x"].note == "second"
