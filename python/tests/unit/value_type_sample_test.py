"""Value types that aren't GenericObject classes (cxx_python_rules/lib/
value_type.h, lib/value_type_sample.h): python gets a copy whenever one
crosses from C++ (geocal Phase 10 finding 112, code quality review NB2),
they pickle and go into shelves and a GenericObjectMap as the
GenericObject class of their name did, and the sweep check
(check_value_types.py) finds every bound class classified."""

from __future__ import annotations

import pickle
import subprocess
import sys
from pathlib import Path

import pytest

from skeleton import (
    GenericObjectMap,
    ToyArrayDouble,
    ToyFragile,
    ToyGenericArray,
    ToyHandle,
    ToyHolder,
    ToyNamedGenericArray,
    ToyNamedQuantity,
    ToyQuantity,
    ToyRuleHolder,
    ToyShared,
    ToyValue,
    read_shelve,
    serialize_read_generic_string,
    serialize_write_string,
    write_shelve,
)


def test_property_is_a_copy():
    """finding 112: a value read before a set doesn't change with it, and
    changing it doesn't reach the holder."""
    h = ToyHolder()
    v = h.value
    assert v == ToyValue(1, 2)
    h.value = ToyValue(10, 20)
    assert v == ToyValue(1, 2)
    v.line = 100
    assert h.value == ToyValue(10, 20)
    vs = h.values
    vs[0].line = 100
    assert h.values[0] == ToyValue(3, 4)


def test_override_gets_a_copy():
    """NB2: C++ calls use() with a temporary it changes between calls; a
    python override that keeps its argument keeps a copy."""

    class Keep(ToyHolder):
        def __init__(self) -> None:
            super().__init__()
            self.seen: list[ToyValue] = []

        def use(self, v: ToyValue) -> float:
            self.seen.append(v)
            return 2 * v.line

    k = Keep()
    assert k.call_use_twice() == 2 * 1 + 2 * 10
    assert [s.line for s in k.seen] == [1, 10]
    assert ToyHolder().call_use_twice() == 11


def test_hierarchy_copied_as_dynamic_type():
    q = ToyHolder().quantity
    assert type(q) is ToyNamedQuantity
    assert q.name == "nine"
    assert str(q) == "ToyNamedQuantity: nine 9"
    assert isinstance(q, ToyQuantity)


def test_copy_rule_deep():
    """A Blitz member: the copy rule copies the array, for a const
    reference (the property) and for a result by value (whose copy
    constructor shares the member's memory)."""
    h = ToyHolder()
    a = h.array
    b = h.array_by_value()
    h.scale_array(2)
    assert h.array.sum() == 6
    assert a.sum() == 3
    assert b.sum() == 3
    a.scale(10)
    assert h.array.sum() == 6


def test_not_value_is_the_object():
    """The two kinds of "not a value": python gets the object."""
    h = ToyHolder()
    s = h.shared
    h.scale_shared(2)
    assert s.sum() == 6
    hd = h.handle
    hd.increment()
    assert h.handle.count() == 1
    assert isinstance(s, ToyShared)
    assert isinstance(hd, ToyHandle)


def test_shared_ptr_member_is_shared():
    """A value held through a shared_ptr comes to python as that object
    (as it did when the class was a GenericObject), not a copy."""
    h = ToyHolder()
    p = h.value_ptr
    p.line = 70
    assert h.value_ptr.line == 70


def test_print():
    assert str(ToyValue(1, 2)) == "ToyValue: (1, 2)"
    assert ToyValue(1, 2).print_to_string() == "ToyValue: (1, 2)"
    assert str(ToyArrayDouble(2, 1.5)) == "ToyArray: 2 values, sum 3"


@pytest.mark.parametrize(
    "v",
    [
        ToyValue(1, 2),
        ToyQuantity(3),
        ToyNamedQuantity(4, "four"),
    ],
    ids=str,
)
def test_pickle(v):
    r = pickle.loads(pickle.dumps(v))
    assert type(r) is type(v)
    assert str(r) == str(v)
    # In a list and a dict: each value is its own small archive
    rl = pickle.loads(pickle.dumps([v, {"a": v}]))
    assert str(rl[0]) == str(v)
    assert str(rl[1]["a"]) == str(v)


def test_pickle_array():
    a = ToyArrayDouble(3, 2.0)
    r = pickle.loads(pickle.dumps(a))
    assert r.sum() == 6
    assert list(r.data) == [2.0, 2.0, 2.0]


def test_archive_format_is_the_generic_object_one():
    """A bare value written as the top object is a record with the class
    name, as when it was a GenericObject class: old archives load, and
    the new ones are the same bytes (the C++ test
    value_type_sample/stand_in_reads_old_bare_value compares them with a
    GenericObject twin)."""
    d = serialize_write_string(ToyValue(3, 4))
    assert b'class_name="Skeleton::ToyValue"' in d
    r = serialize_read_generic_string(d)
    assert type(r) is ToyValue
    assert r == ToyValue(3, 4)


def test_old_bare_value_archive():
    """An archive written when ToyValue was a GenericObject class (the
    record the C++ GenericObject twin writes, under ToyValue's name)."""
    # The archive version in the header is Boost's, so take it from a new
    # archive.
    header = serialize_write_string(ToyValue()).split(b"\n")[2]
    old = (
        b'<?xml version="1.0" encoding="UTF-8" standalone="yes" ?>\n'
        b"<!DOCTYPE boost_serialization>\n" + header + b"\n"
        b'<geocal_object class_id="0" tracking_level="0" version="1">\n'
        b'\t<px class_id="2" class_name="Skeleton::ToyValue" '
        b'tracking_level="1" version="0" object_id="_0">\n'
        b"\t\t<line>3.00000000000000000e+00</line>\n"
        b"\t\t<sample>4.00000000000000000e+00</sample>\n"
        b"\t</px>\n"
        b"</geocal_object>\n"
        b"</boost_serialization>\n\n"
    )
    r = serialize_read_generic_string(old)
    assert type(r) is ToyValue
    assert r == ToyValue(3, 4)


def test_shelve_and_map(tmp_path):
    write_shelve(tmp_path / "v.xml", ToyValue(5, 6))
    assert read_shelve(tmp_path / "v.xml") == ToyValue(5, 6)
    m = GenericObjectMap()
    m["v"] = ToyNamedQuantity(1, "one")
    m["h"] = ToyHolder()
    write_shelve(tmp_path / "m.bin", m)
    r = read_shelve(tmp_path / "m.bin")
    assert type(r["v"]) is ToyNamedQuantity
    assert r["v"].name == "one"
    assert r["h"].value == ToyValue(1, 2)


def test_holder_pickle():
    h = ToyHolder()
    h.value = ToyValue(11, 12)
    r = pickle.loads(pickle.dumps(h))
    assert r.value == ToyValue(11, 12)
    assert r.value_ptr.line == 7
    assert r.quantity.name == "nine"


def test_stub_marker():
    assert ToyValue.__dict__.get("_cxx_value_type") is True
    assert "_cxx_value_type" not in ToyHolder.__dict__


_CHECKER = (
    Path(__file__).resolve().parents[3]
    / "cxx_python_rules"
    / "nanobind"
    / "check_value_types.py"
)
# The skeleton's classes bound with nothing more, each with its reason.
_ALLOW = Path(__file__).resolve().parent / "check_value_types.allow"


@pytest.mark.skipif(not _CHECKER.exists(), reason="no source tree")
def test_sweep():
    """Every bound class of the module is classified."""
    r = subprocess.run(
        [
            sys.executable,
            str(_CHECKER),
            "--allow-file",
            str(_ALLOW),
            "skeleton_cxx._bindings",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    assert r.returncode == 0, r.stdout + r.stderr
    assert "value: 4" in r.stdout


@pytest.mark.skipif(not _CHECKER.exists(), reason="no source tree")
def test_sweep_fails_on_unmarked(tmp_path):
    """Without the allow list, the plain classes the skeleton binds with
    nothing more are reported (a check that can fail)."""
    r = subprocess.run(
        [sys.executable, str(_CHECKER), "skeleton_cxx._bindings"],
        capture_output=True,
        text=True,
        check=False,
    )
    assert r.returncode == 1
    assert "neither a GenericObject" in r.stdout
    r = subprocess.run(
        [
            sys.executable,
            str(_CHECKER),
            "--allow-file",
            str(_ALLOW),
            "--allow",
            "NoSuchClass",
            "skeleton_cxx._bindings",
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    assert r.returncode == 1
    assert "--allow NoSuchClass: not a bound class" in r.stdout


def test_rule_copies_the_dynamic_type():
    """A ToyNamedGenericArray returned as a const ToyGenericArray& (a
    GenericObject class with a copy rule): python gets a deep copy made by
    the derived class's rule, as the derived class, not a slice."""
    h = ToyRuleHolder()
    a = h.generic_array
    assert type(a) is ToyNamedGenericArray
    assert a.name == "three"
    h.scale_generic_array(2)
    assert a.sum() == 3
    assert h.generic_array.sum() == 6


def test_rule_override_args():
    """A python override taking the abstract base (a value hierarchy: the
    type registry's copy, which uses the copy rule) or the concrete base
    (the caster): a deep copy of the dynamic type, which the C++ caller's
    later change doesn't reach."""

    class Keeper(ToyRuleHolder):
        def __init__(self):
            super().__init__()
            self.base_args = []
            self.generic_args = []

        def use_array_base(self, a):
            self.base_args.append(a)
            return a.sum()

        def use_generic_array(self, a):
            self.generic_args.append(a)
            return a.sum()

    k = Keeper()
    assert k.call_use_arrays() == 3 + 3 + 6 + 6
    for args in (k.base_args, k.generic_args):
        assert [type(a) for a in args] == [ToyNamedGenericArray] * 2
        assert [a.sum() for a in args] == [3, 6]
        assert args[0].name == "temporary"
    assert isinstance(k.generic_args[0], ToyGenericArray)


def test_rule_error_kept():
    """A copy rule that throws: python gets its message, not nanobind's
    "Unable to convert function return value"."""
    h = ToyRuleHolder()
    assert h.fragile.n == 5
    assert type(h.fragile) is ToyFragile
    h.refuse_copy(True)
    with pytest.raises(RuntimeError, match="the copy rule refused to copy 5"):
        _ = h.fragile


def _load_checker():
    import importlib.util

    spec = importlib.util.spec_from_file_location("check_value_types", _CHECKER)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def test_copy_rule_is_recorded():
    """register_type and register_value_type record whether a value class
    has a copy rule (_cxx_copy_rule); a class that isn't a value has none
    recorded."""
    assert ToyGenericArray.__dict__["_cxx_copy_rule"] is True
    assert ToyNamedGenericArray.__dict__["_cxx_copy_rule"] is True
    assert ToyArrayDouble.__dict__["_cxx_copy_rule"] is True
    assert ToyValue.__dict__["_cxx_copy_rule"] is False
    assert ToyQuantity.__dict__["_cxx_copy_rule"] is False
    assert "_cxx_copy_rule" not in ToyHandle.__dict__


@pytest.mark.skipif(not _CHECKER.exists(), reason="no source tree")
def test_sweep_copy_rules_in_a_hierarchy():
    """A value class with a rule needs a rule on its value class bases, and
    the reverse. The sample hierarchy (ToyGenericArray, ToyNamedGenericArray)
    has a rule on both, so the sweep passes (test_sweep); here the check is
    given fake classes, one hierarchy of each kind of hole, and fails."""
    import types

    chk = _load_checker()

    # nanobind's metaclass is named nb_type_<ABI>
    meta = type("nb_type_fake", (type,), {})

    def make(name, base, rule):
        ns = {"__module__": "fake_mod"}
        if rule is not None:
            ns["_cxx_copy_rule"] = rule
        return meta(name, (base,) if base else (), ns)

    for base_rule, derived_rule, word in (
        (False, True, "has a copy rule but its value class base"),
        (True, False, "has no copy rule but its value class base"),
    ):
        mod = types.ModuleType("fake_mod")
        mod.B = make("B", None, base_rule)
        mod.D = make("D", mod.B, derived_rule)
        problems = chk.check_copy_rules([mod])
        assert len(problems) == 1, problems
        assert "fake_mod.D" in problems[0]
        assert word in problems[0]
    # Agreement is no problem, and neither is a class without a record
    # (an abstract base) between two that agree.
    mod = types.ModuleType("fake_mod")
    mod.B = make("B", None, True)
    mod.M = make("M", mod.B, None)
    mod.D = make("D", mod.M, True)
    assert chk.check_copy_rules([mod]) == []
    # The hole through a base nanobind can't have (_cxx_bases, by name)
    mod = types.ModuleType("fake_mod")
    mod.B = make("B", None, True)
    mod.D = make("D", None, False)
    mod.D._cxx_bases = ("B",)
    problems = chk.check_copy_rules([mod])
    assert len(problems) == 1 and "fake_mod.D" in problems[0]
