"""Tests of script/serialize_macros.py (framework_prototype_plan.md P3), one
per shape it rewrites, the shapes geocal converted by hand, and what it
must leave alone."""

from __future__ import annotations

import importlib.util
import sys
from pathlib import Path

import pytest

_SCRIPT = Path(__file__).resolve().parents[3] / "script" / "serialize_macros.py"
if not _SCRIPT.exists():
    pytest.skip("no source tree (serialize_macros.py)", allow_module_level=True)
_spec = importlib.util.spec_from_file_location("serialize_macros", _SCRIPT)
assert _spec is not None and _spec.loader is not None
sm = importlib.util.module_from_spec(_spec)
sys.modules["serialize_macros"] = sm
_spec.loader.exec_module(sm)

FRIEND = "  friend class boost::serialization::access;\n"
SER = "  template<class Archive>\n  void serialize(Archive& ar, const unsigned int version);\n"
SAVE = "  template<class Archive>\n  void save(Archive& ar, const unsigned int version) const;\n"
LOAD = (
    "  template<class Archive>\n  void load(Archive& ar, const unsigned int version);\n"
)
SPLIT = "  BOOST_SERIALIZATION_SPLIT_MEMBER();\n"


def conv(text: str) -> tuple[str, int]:
    return sm.convert(text, "FP")


def test_serialize_only():
    assert conv("private:\n" + FRIEND + SER) == ("private:\n  FP_SERIALIZABLE();\n", 1)


def test_split():
    assert conv(FRIEND + SAVE + LOAD + SPLIT) == ("  FP_SERIALIZABLE_SPLIT();\n", 1)


def test_with_split():
    assert conv(FRIEND + SER + SAVE + LOAD) == ("  FP_SERIALIZABLE_WITH_SPLIT();\n", 1)


@pytest.mark.parametrize(
    "lines",
    [
        SER + FRIEND,
        SAVE + FRIEND + LOAD + SPLIT,
        SAVE + LOAD + SPLIT + FRIEND,
        LOAD + SAVE + FRIEND + SPLIT,
    ],
)
def test_friend_between_or_after(lines):
    """A friend line between or after the declarations (geocal did these by
    hand)."""
    out, n = conv(lines)
    assert n == 1
    assert out.strip() in ("FP_SERIALIZABLE();", "FP_SERIALIZABLE_SPLIT();")


def test_prefix_split_member_line():
    assert conv(FRIEND + SAVE + LOAD + "  FP_SPLIT_MEMBER();\n")[0] == (
        "  FP_SERIALIZABLE_SPLIT();\n"
    )


def test_other_shapes_left_alone():
    """Save without load, two friend lines: left for a person."""
    for text in (FRIEND + SAVE, FRIEND + SER + FRIEND, FRIEND + SER + SER):
        assert conv(text) == (text, 0)


def test_base_object_nvp():
    t = "  ar & BOOST_SERIALIZATION_BASE_OBJECT_NVP(Pressure);\n"
    assert conv(t) == ("  ar & FP_BASE_OBJECT_NVP(Pressure);\n", 1)


def test_base_object_nvp_with_comma_left_alone():
    """A base with a comma: its name isn't an XML element name, so the
    archive must name it some other way (a person decides)."""
    t = "  ar & BOOST_SERIALIZATION_BASE_OBJECT_NVP(ArrayAd<double, 1>);\n"
    assert conv(t) == (t, 0)


def test_base_object():
    t = (
        '  ar & FP_NVP2("OrbitArray", '
        "boost::serialization::base_object<OrbitArray<Eci, TimeAcs> >(*this));\n"
    )
    assert conv(t) == (
        '  ar & FP_NVP2("OrbitArray", FP_BASE_OBJECT(OrbitArray<Eci, TimeAcs>));\n',
        1,
    )


def test_split_member():
    t = "  boost::serialization::split_member(ar, *this, version);\n"
    assert conv(t) == ("  FP_SPLIT_SAVE_LOAD(ar, version);\n", 1)


def test_void_cast_register():
    """framework's class templates (array_ad.cc, linear_interpolate.cc): the
    types have commas, which a macro argument can't."""
    t = (
        "  boost::serialization::void_cast_register<Return1Point<TX, TY>,\n"
        "\t\t\t\t\t   InterpolatePoint<TX, TY> >();\n"
    )
    assert conv(t) == (
        "  register_serialized_base<Return1Point<TX, TY>, InterpolatePoint<TX, TY>>();\n",
        1,
    )


def test_macro_definitions_left_alone():
    """The definitions of the macros and of register_serialized_base name
    Boost on purpose."""
    t = (
        "#define FP_SERIALIZABLE()                     \\\n"
        "  friend class boost::serialization::access;  \\\n"
        "  template<class Archive>                     \\\n"
        "  void serialize(Archive& ar, const unsigned int version)\n"
        "#define FP_BASE_OBJECT(...) boost::serialization::base_object<__VA_ARGS__>(*this)\n"
        "template<class Derived, class Base> void register_serialized_base()\n"
        "{\n"
        "  boost::serialization::void_cast_register<Derived, Base>();\n"
        "}\n"
    )
    assert conv(t) == (t, 0)


def test_skeleton_tree_is_converted():
    """The skeleton's own lib/ has nothing left to convert (and the
    support headers are left alone)."""
    lib = _SCRIPT.parents[1] / "lib"
    for f in sm.source_files([lib]):
        assert sm.convert(f.read_text(), "SKELETON")[1] == 0, f
