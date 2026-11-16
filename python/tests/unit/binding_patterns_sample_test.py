# The patterns in lib/binding_patterns_sample.h: enums in a class, a method
# with another name in python, operators, a class template with two
# parameters. These are what SWIG gave python for them.
import pytest

from skeleton import OperatorEnumSample, PairSample_double_int, PairSample_string_double


def test_enums():
    v = OperatorEnumSample(1.0, OperatorEnumSample.WRITE)
    assert v.access() == OperatorEnumSample.WRITE
    assert OperatorEnumSample(1.0).access() == OperatorEnumSample.READ
    # The values are ints, as they were with SWIG.
    assert OperatorEnumSample.WRITE == 1
    assert OperatorEnumSample(1.0, 2).access() == OperatorEnumSample.UPDATE
    assert isinstance(
        OperatorEnumSample.access_type.UPDATE, OperatorEnumSample.access_type
    )
    # The anonymous enum: int constants.
    assert OperatorEnumSample.CLOUDY == 2
    assert type(OperatorEnumSample.CLOUDY) is int


def test_renamed_method():
    v = OperatorEnumSample(1.0)
    v.append(2.0)
    assert v.value() == 3.0
    assert not hasattr(v, "push_back")


def test_operators():
    a, b = OperatorEnumSample(1.0), OperatorEnumSample(2.0)
    assert a < b
    assert not b < a
    assert a == OperatorEnumSample(1.0)
    assert a != b
    # Another type: NotImplemented, so == is False rather than an error.
    assert a != 1.0
    with pytest.raises(TypeError):
        _ = a < 1.0
    assert (-a).value() == -1.0
    assert a(3.0) == 3.0
    # += changes the object and keeps it.
    c = a
    a += b
    assert a is c
    assert c.value() == 3.0
    a += 1.0
    assert c.value() == 4.0


def test_two_parameter_template():
    p = PairSample_double_int(1.5, 2)
    assert p.first() == 1.5
    assert p.second() == 2
    assert str(p) == "PairSample(1.5, 2)"
    q = PairSample_string_double("x", 2.5)
    assert q.first() == "x"
    assert q.second() == 2.5
