"""The rules library behaviors from geocal's code quality follow-up step 2
(geocal claude_notes/rules_library_step2_design.md, section 1; taken here in
its S1): exception classes (1.1), None in a list (1.3), a member array
returned by value (1.4), a value hierarchy given to a python override (1.5,
with the review's W3), the _v_ check (1.6), extra_python_init.py (1.8) and
the version check (1.9). The keyword rule (1.2) is in nanobind_test.py and
i_to_nanobind_test.py."""

from __future__ import annotations

import builtins
import multiprocessing
import os
import pickle
import subprocess
import sys
from pathlib import Path
from typing import ClassVar

import numpy as np
import pytest

import skeleton
from skeleton import (
    CppException,
    ExceptionSample,
    FixedShape,
    IndexException,
    MemberArraySample,
    ShapeLike,
    SkeletonException,
    ValueA,
    ValueBase,
    ValueUser,
)

# ----------------------------------------------------------------------
# 1.1 Exception classes
# ----------------------------------------------------------------------


def test_cpp_throw_raises_its_class():
    with pytest.raises(SkeletonException) as e:
        ExceptionSample().throw_skeleton_exception("base")
    assert type(e.value) is SkeletonException
    assert isinstance(e.value, RuntimeError)
    assert isinstance(e.value.cpp_exception, CppException)
    # Two python bases
    with pytest.raises(IndexError) as e2:
        ExceptionSample().throw_index_exception("index")
    assert type(e2.value) is IndexException
    assert isinstance(e2.value, SkeletonException)
    assert str(e2.value) == "index"
    assert IndexException.__module__ == "skeleton_cxx._bindings"


def test_exception_pickles_as_its_class():
    with pytest.raises(IndexException) as e:
        ExceptionSample().throw_index_exception("index")
    e2 = pickle.loads(pickle.dumps(e.value))
    assert type(e2) is IndexException
    assert e2.cpp_exception.what() == "index"


def _raise_index(x):
    ExceptionSample().throw_index_exception("from a worker")


def test_exception_through_pool():
    with (
        multiprocessing.get_context("fork").Pool(2) as p,
        pytest.raises(IndexException, match="from a worker"),
    ):
        p.map(_raise_index, [1, 2])


class RaisesIndex(ExceptionSample):
    def __init__(self, exc):
        super().__init__()
        self.exc = exc

    def value(self):
        raise self.exc("python")


class MyIndexException(IndexException):
    pass


@pytest.mark.parametrize(
    "exc,caught",
    [
        (IndexException, True),
        # A python subclass becomes its registered class
        (MyIndexException, True),
        # The base isn't the derived C++ class
        (SkeletonException, False),
        (KeyError, False),
    ],
)
def test_python_override_raises_cpp_class(exc, caught):
    assert RaisesIndex(exc).value_throws_index_exception() is caught


def test_python_raised_back_to_python():
    # Raised in python, through C++ (a C++ IndexException) and back
    with pytest.raises(IndexException, match="python"):
        RaisesIndex(IndexException).value_rethrow_copy()
    # Anything else goes through unchanged
    with pytest.raises(KeyError):
        RaisesIndex(KeyError).value_rethrow_copy()


# ----------------------------------------------------------------------
# 1.3 None in a list
# ----------------------------------------------------------------------


def test_none_in_list():
    assert ValueUser.count_non_null([ValueA(1), ValueA(2)]) == 2
    with pytest.raises(TypeError):
        ValueUser.count_non_null([ValueA(1), None])
    # The argument declared .none() takes None in the list too
    assert ValueUser.count_non_null_allow_none([ValueA(1), None]) == 1


# ----------------------------------------------------------------------
# 1.4 A member array returned by value
# ----------------------------------------------------------------------


def test_member_array_by_value_is_a_copy():
    s = MemberArraySample()
    v = s.values()
    assert not np.shares_memory(v, s.values())
    s.scale(10)
    np.testing.assert_array_equal(v, [1, 2, 3])
    np.testing.assert_array_equal(s.values(), [10, 20, 30])
    # Still read only, as every by-value result
    assert not v.flags.writeable
    np.testing.assert_array_equal(s.doubled(), [20, 40, 60])


# ----------------------------------------------------------------------
# 1.5 A value hierarchy given to a python override (CR7, W3)
# ----------------------------------------------------------------------


class KeepsValues(ValueUser):
    def __init__(self):
        super().__init__()
        self.kept = []

    def use(self, v):
        self.kept.append(v)
        return v.value()


def test_override_keeps_copies():
    u = KeepsValues()
    assert u.call_three() == 6
    import gc

    gc.collect()
    _junk = [ValueA(-1) for _ in range(100)]
    assert [k.value() for k in u.kept] == [1, 2, 3]
    assert {type(k) for k in u.kept} == {ValueA}


class PyValue(ValueBase):
    def value(self):
        return 42.0


def test_override_gets_python_subclass_itself():
    # A python subclass object (a trampoline alias in the registry) is
    # passed by reference, not copied as its C++ base (W3).
    u = KeepsValues()
    p = PyValue()
    assert u.call_with(p) == 42.0
    assert u.kept[0] is p


# ----------------------------------------------------------------------
# 1.6 The _v_ check
# ----------------------------------------------------------------------


def test_defining_dispatched_name_raises():
    with pytest.raises(TypeError, match="_v_num_channels"):

        class Bad(ShapeLike):
            @property
            def num_channels(self):
                return 3

    class Good(ShapeLike):
        def _v_num_channels(self):
            return 3

    assert Good().num_channels == 3

    class Below(FixedShape):
        def _v_num_channels(self):
            return 5

    assert Below().num_channels == 5


# ----------------------------------------------------------------------
# 1.8 extra_python_init.py
# ----------------------------------------------------------------------


def test_extra_python_init_own_globals_once(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    os.mkdir("sub")
    Path("sub/extra_python_init.py").write_text(
        "import builtins\n"
        "SCALE = 3\n"
        "def scaled(x):\n"
        "    return SCALE * x\n"
        "builtins._step2_scaled = scaled\n"
        "builtins._step2_runs = getattr(builtins, '_step2_runs', 0) + 1\n"
    )
    skeleton.write_shelve("sub/t.xml", skeleton.GenericObjectA(5))
    try:
        skeleton.read_shelve("sub/t.xml")
        skeleton.read_shelve("sub/t.xml")
        assert builtins._step2_scaled(2) == 6
        assert builtins._step2_runs == 1
    finally:
        for n in ("_step2_scaled", "_step2_runs"):
            if hasattr(builtins, n):
                delattr(builtins, n)


# ----------------------------------------------------------------------
# 1.9 The version check
# ----------------------------------------------------------------------

REGISTRY_PREFIX = "__cxx_python_rules_nb_type_registry_"


def run(code: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, "-c", code],
        check=False,
        capture_output=True,
        text=True,
        timeout=300,
    )


def test_python_half_version_mismatch():
    r = run(
        "import importlib.util, sys, types\n"
        "spec = importlib.util.find_spec('skeleton_cxx')\n"
        "pkg = types.ModuleType('skeleton_cxx')\n"
        "pkg.__path__ = list(spec.submodule_search_locations)\n"
        "sys.modules['skeleton_cxx'] = pkg\n"
        "import skeleton_cxx._nanobind_support as s\n"
        "s.RULES_VERSION = -1\n"
        "import skeleton_cxx._bindings\n"
    )
    assert r.returncode != 0
    assert "ImportError" in r.stderr
    assert "version -1" in r.stderr


_CAPSULE = """
import builtins, ctypes
new = ctypes.pythonapi.PyCapsule_New
new.restype = ctypes.py_object
new.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p]
name = ctypes.create_string_buffer({name!r})
builtins.__dict__[{key!r}] = new(ctypes.addressof(name), name, None)
import skeleton_cxx._bindings
"""


@pytest.mark.parametrize(
    "key,name,expect",
    [
        (
            f"{REGISTRY_PREFIX}Skeleton__",
            b"cxx_python_rules_registry_layout_0_rules_0",
            "cxx_python_rules_registry_layout_0_rules_0",
        ),
        (f"{REGISTRY_PREFIX}v2_Skeleton__", b"old", "v2"),
    ],
)
def test_registry_of_another_version(key, name, expect):
    r = run(_CAPSULE.format(name=name, key=key))
    assert r.returncode != 0
    assert "ImportError" in r.stderr
    assert expect in r.stderr


def test_second_module_checks_registry_version():
    """A second module of the project checks the registry too (step 2 review
    F1: the check sat in the initializer of a static that is one symbol for
    the whole process, so only the first module ran it). Here the registry
    the main module made is replaced by one of another version before the
    second module is imported."""
    r = run(
        "import builtins, ctypes\n"
        "import skeleton_cxx._bindings\n"
        "new = ctypes.pythonapi.PyCapsule_New\n"
        "new.restype = ctypes.py_object\n"
        "new.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p]\n"
        "name = ctypes.create_string_buffer(b'cxx_python_rules_registry_layout_3_rules_1')\n"
        f"builtins.__dict__['{REGISTRY_PREFIX}Skeleton__'] = "
        "new(ctypes.addressof(name), name, None)\n"
        "import skeleton_cxx._skeleton_downstream\n"
    )
    assert r.returncode != 0
    assert "The type registry" in r.stderr
    assert "cxx_python_rules_registry_layout_3_rules_1" in r.stderr


# The _v_ hook continues from its own place in the MRO (step 2 review F2: it
# recursed forever when a python class in between had its own
# __init_subclass__).


def test_v_check_with_own_init_subclass():
    class Registering(ShapeLike):
        registered: ClassVar[list[type]] = []

        def __init_subclass__(cls, **kwargs):
            super().__init_subclass__(**kwargs)
            Registering.registered.append(cls)

    class Leaf(Registering):
        def _v_num_channels(self):
            return 2

    class Leaf2(Leaf):
        pass

    assert Registering.registered == [Leaf, Leaf2]
    with pytest.raises(TypeError, match="_v_num_channels"):

        class Bad(Registering):
            @property
            def num_channels(self):
                return 3


class _Mixin:
    seen: ClassVar[list[type]] = []

    def __init_subclass__(cls, **kwargs):
        super().__init_subclass__(**kwargs)
        _Mixin.seen.append(cls)


def test_v_check_mixin_before_and_after():
    class Before(_Mixin, ShapeLike):
        def _v_num_channels(self):
            return 1

    class After(ShapeLike, _Mixin):
        def _v_num_channels(self):
            return 1

    assert Before in _Mixin.seen and After in _Mixin.seen
    for bases in ((_Mixin, ShapeLike), (ShapeLike, _Mixin)):
        with pytest.raises(TypeError, match="_v_num_channels"):
            type("Bad", bases, {"num_channels": property(lambda self: 3)})


def test_v_check_keywords_pass_on():
    class Tagged(ShapeLike):
        def __init_subclass__(cls, tag="", **kwargs):
            super().__init_subclass__(**kwargs)
            cls.tag = tag

    class Leaf(Tagged, tag="x"):
        pass

    assert Leaf.tag == "x"
