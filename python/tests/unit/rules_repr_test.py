"""The rules library's printable __repr__, value_equality, unpackable and
finish_module (cxx_python_rules_nb.h), as the samples bind them
(lib/value_type_sample_nb.cc, lib/skeleton_nb_module.cc)."""

from __future__ import annotations

import os
import subprocess
import sys

import pytest
import skeleton_cxx._bindings as bindings

from skeleton import (
    GenericObjectA,
    ToyFragile,
    ToyNamedQuantity,
    ToyQuantity,
    ToyValue,
)

# ----------------------------------------------------------------------
# printable: __repr__
# ----------------------------------------------------------------------


def test_printable_repr_adds_the_class_name():
    # "<Name: str()>"
    assert str(GenericObjectA(1)) == "A"
    assert repr(GenericObjectA(1)) == "<GenericObjectA: A>"


def test_printable_repr_does_not_repeat_the_name():
    # str() starts with "ToyQuantity:"
    assert str(ToyQuantity(3)) == "ToyQuantity: 3"
    assert repr(ToyQuantity(3)) == "<ToyQuantity: 3>"


def test_printable_repr_python_subclass_name():
    class MyQuantity(ToyQuantity):
        pass

    assert repr(MyQuantity(3)) == "<MyQuantity: ToyQuantity: 3>"


def test_printable_repr_str_raises():
    """An object whose str() raises gets python's default repr."""

    class BadStr(GenericObjectA):
        def __str__(self):
            raise RuntimeError("no str")

    assert "BadStr object at 0x" in repr(BadStr(1))


def test_printable_repr_def_follows_own_str():
    """printable_repr_def: a class with its own __str__."""
    f = ToyFragile(3)
    assert str(f) == "n = 3"
    assert repr(f) == "<ToyFragile: n = 3>"


# ----------------------------------------------------------------------
# value_equality
# ----------------------------------------------------------------------


def test_value_equality():
    a = ToyValue(1, 2)
    assert a == ToyValue(1, 2)
    assert (a != ToyValue(1, 2)) is False
    assert a != ToyValue(1, 3)
    assert (a == ToyValue(1, 3)) is False
    # Another type is unequal, not an error
    assert a != 5
    assert a != "ToyValue"
    assert (a == None) is False


def test_value_equality_is_unhashable():
    with pytest.raises(TypeError, match="unhashable"):
        hash(ToyValue(1, 2))
    with pytest.raises(TypeError, match="unhashable"):
        {ToyValue(1, 2): 1}


# ----------------------------------------------------------------------
# unpackable
# ----------------------------------------------------------------------


def test_unpackable_len_and_iter():
    v = ToyValue(1.5, 2.5)
    assert len(v) == 2
    line, sample = v
    assert (line, sample) == (1.5, 2.5)
    assert list(v) == [1.5, 2.5]
    # str() is unchanged
    assert str(v) == "ToyValue: (1.5, 2.5)"


def test_unpackable_has_no_getitem():
    """On purpose: numpy would take it as a sequence of sequences."""
    with pytest.raises(TypeError):
        ToyValue(1, 2)[0]  # type: ignore[index]


def test_unpackable_repr():
    assert repr(ToyValue(1, 2)) == "<ToyValue: (1.0, 2.0)>"


def test_unpackable_extra_text():
    """The three argument form: text for what the components don't show."""
    q = ToyNamedQuantity(9, "nine")
    assert repr(q) == "<ToyNamedQuantity: (9.0,), name='nine'>"
    assert list(q) == [9.0]
    assert repr(ToyNamedQuantity(9, "ten")) != repr(q)


# ----------------------------------------------------------------------
# finish_module
# ----------------------------------------------------------------------


def test_finish_module_all():
    names = bindings.__all__
    assert "ToyValue" in names
    assert "GenericObjectA" in names
    assert not [n for n in names if n.startswith("_")]
    assert "_leak_warnings_default" not in names


_LEAK_SCRIPT = """
from skeleton import DirectorExample, DirectorExampleUser

class Sub(DirectorExample):
    def desc(self):
        return "sub"

# A python object held by a C++ one, alive at exit
u = DirectorExampleUser()
u.set_value(Sub(1, "s"))
"""


def _leak_run(value: str | None) -> str:
    env = dict(os.environ)
    env["PYTHONPATH"] = os.pathsep.join(sys.path)
    env.pop("CXX_PYTHON_RULES_LEAK_WARNINGS", None)
    if value is not None:
        env["CXX_PYTHON_RULES_LEAK_WARNINGS"] = value
    r = subprocess.run(
        [sys.executable, "-c", _LEAK_SCRIPT],
        capture_output=True,
        text=True,
        env=env,
        check=True,
        timeout=120,
    )
    return r.stderr


def test_finish_module_leak_report():
    """nanobind's report of objects alive at exit is off in a release
    build, on in a debug build; CXX_PYTHON_RULES_LEAK_WARNINGS=1 or 0 says
    which."""
    default = bindings._leak_warnings_default
    assert ("nanobind: leaked" in _leak_run(None)) == default
    assert "nanobind: leaked" in _leak_run("1")
    assert "nanobind: leaked" not in _leak_run("0")
