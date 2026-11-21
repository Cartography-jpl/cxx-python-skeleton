# The patterns in lib/binding_patterns_sample.h: enums in a class, a method
# with another name in python, operators, a class template with two
# parameters. These are what SWIG gave python for them.
import pytest
from skeleton import (
    ArrayOfObjectSample,
    OperatorEnumSample,
    PairSample_double_int,
    PairSample_string_double,
    TwoPrintableSample,
)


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


def test_std_array_of_objects():
    # numpy can't hold the objects: a tuple out, any sequence in.
    a = ArrayOfObjectSample.make3(1.0)
    assert isinstance(a, tuple)
    assert [v.value() for v in a] == [1.0, 2.0, 3.0]
    assert ArrayOfObjectSample.sum3(a) == 6.0
    assert ArrayOfObjectSample.sum3([OperatorEnumSample(1.0)] * 3) == 3.0
    with pytest.raises(TypeError):
        ArrayOfObjectSample.sum3([OperatorEnumSample(1.0)] * 2)
    with pytest.raises(TypeError):
        ArrayOfObjectSample.sum3([1.0, 2.0, 3.0])


def test_blitz_array_of_objects():
    a = ArrayOfObjectSample.make2d(2, 3)
    assert isinstance(a, tuple) and len(a) == 2 and len(a[0]) == 3
    assert [[v.value() for v in r] for r in a] == [[0, 1, 2], [10, 11, 12]]
    assert ArrayOfObjectSample.sum2d(a) == 36 * 1000 + 2
    # Lists work too; rows of different lengths don't.
    assert ArrayOfObjectSample.sum2d([[OperatorEnumSample(1.0)]]) == 1001
    with pytest.raises(TypeError):
        ArrayOfObjectSample.sum2d(
            [[OperatorEnumSample(1.0)], [OperatorEnumSample(1.0)] * 2]
        )


def test_complex_blitz_array():
    import numpy as np

    a = ArrayOfObjectSample.complex_array()
    assert a.dtype == np.complex128
    assert list(a) == [1 + 2j, 3 - 1j]
    assert ArrayOfObjectSample.complex_sum(np.array([1 + 1j, 2j])) == 1 + 3j


def test_two_printable_bases():
    t = TwoPrintableSample(2.5)
    assert str(t) == "TwoPrintableSample(2.5)"
    assert t.print_to_string() == str(t)
    assert t.value() == 2.5


@pytest.mark.parametrize("args", [(-1, 1), (1, -1)])
def test_make2d_negative_size(args):
    """Blitz would try an allocation of a negative size (an abort under
    AddressSanitizer). Found by script/bug_hunt."""
    with pytest.raises(RuntimeError, match="range"):
        ArrayOfObjectSample.make2d(*args)
