"""Class-template families and arrays of the value and gradient type
(lib/array_ad_sample.h; framework's ArrayAd<T, D> and
blitz::Array<AutoDerivative<double>, N>; framework_prototype_plan.md P7
items 1 and 2)."""

import copy
import pickle
import time

import numpy as np
import pytest

import skeleton
from skeleton import ArrayAdLike_double_1, ArrayAdUser, AutoDerivativeLike


def test_family_names():
    for d in (1, 2, 3, 4):
        cls = getattr(skeleton, f"ArrayAdLike_double_{d}")
        a = cls(np.zeros((2,) * d), 3)
        assert a.value.shape == (2,) * d
        assert a.jacobian.shape == (2,) * d + (3,)
        assert a.number_variable == 3


def test_returned_and_pickled():
    a = ArrayAdUser.ramp(4, 2)
    assert type(a) is ArrayAdLike_double_1
    np.testing.assert_array_equal(a.value, [0, 1, 2, 3])
    np.testing.assert_array_equal(a.jacobian, [[1, 0], [0, 1], [1, 0], [0, 1]])
    e = a[1]
    assert e.value == 1.0
    np.testing.assert_array_equal(e.gradient, [0, 1])
    g = ArrayAdUser.grid(2, 3, 1)
    assert type(g).__name__ == "ArrayAdLike_double_2"
    for r in (pickle.loads(pickle.dumps(a)), copy.deepcopy(a)):
        assert type(r) is ArrayAdLike_double_1
        np.testing.assert_array_equal(r.jacobian, a.jacobian)


def test_auto_derivative_arithmetic():
    x = AutoDerivativeLike(2.0, np.array([1.0, 0.0]))
    y = AutoDerivativeLike(3.0, np.array([0.0, 1.0]))
    z = x * y + 1.0
    assert z.value == 7.0
    np.testing.assert_array_equal(z.gradient, [3.0, 2.0])
    w = 2.0 * x - y
    assert w.value == 1.0
    np.testing.assert_array_equal(w.gradient, [2.0, -1.0])
    assert (1.0 + x).value == 3.0
    # A float on either side of a subtraction.
    a = x - 0.5
    assert a.value == 1.5
    np.testing.assert_array_equal(a.gradient, [1.0, 0.0])
    b = 5.0 - y
    assert b.value == 2.0
    np.testing.assert_array_equal(b.gradient, [0.0, -1.0])
    assert x == AutoDerivativeLike(2.0, np.array([1.0, 0.0]))
    with pytest.raises(TypeError):
        hash(x)
    r = pickle.loads(pickle.dumps(z))
    assert r == z


def test_array_of_auto_derivative():
    """blitz::Array<AutoDerivativeLike, 1>: a tuple out; a list, a tuple
    or a numpy object array in."""
    a = ArrayAdUser.make(3)
    assert isinstance(a, tuple) and len(a) == 3
    assert [v.value for v in a] == [0.0, 1.0, 2.0]
    s = ArrayAdUser.sum(a)
    assert s.value == 3.0
    np.testing.assert_array_equal(s.gradient, [3.0, -3.0])
    assert ArrayAdUser.sum(list(a)).value == 3.0
    assert ArrayAdUser.sum(np.array(a, dtype=object)).value == 3.0
    with pytest.raises(TypeError):
        ArrayAdUser.sum([1.0, 2.0])


def test_object_array_cost():
    """What the object-array conversion costs, against passing the
    ArrayAd-like object (one numpy view each way). Written down in
    framework_prototype_plan.md P7; only a loose bound is checked."""
    n = 10000
    t0 = time.perf_counter()
    a = ArrayAdUser.make(n)
    t1 = time.perf_counter()
    ArrayAdUser.sum(a)
    t2 = time.perf_counter()
    r = ArrayAdUser.ramp(n, 2)
    _ = r.value, r.jacobian
    t3 = time.perf_counter()
    print(
        f"\n{n} elements: object array to python {1e6 * (t1 - t0) / n:.2f} us/element, "
        f"from python {1e6 * (t2 - t1) / n:.2f} us/element; "
        f"ArrayAdLike with its arrays {1e3 * (t3 - t2):.3f} ms in all"
    )
    assert t2 - t0 < 5.0
