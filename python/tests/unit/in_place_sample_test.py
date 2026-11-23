"""Python overrides that change an argument in place, and C++ sees the
change (lib/in_place_sample.h; framework's apply_effect,
high_res_extension and state_vector_name; framework_prototype_plan.md P6
item 5)."""

import numpy as np
import pytest

from skeleton import EffectLike


class MyEffect(EffectLike):
    def apply_effect(self, Spec, G):
        # Spec is the C++ object itself (a bound class, by reference).
        Spec.value = Spec.value + G.n

    def extend(self, N, Spec):
        Spec.value = -Spec.value * N

    def fill(self, A):
        # A converted array: the change is copied back into the C++ array.
        A[:] = np.arange(len(A))

    def add_names(self, Names):
        Names.append("py")
        Names.insert(0, "zero")


class SuperEffect(EffectLike):
    def apply_effect(self, Spec, G):
        Spec.value = 0.0

    def add_names(self, Names):
        # super() with the C++ implementation gives the changed list back;
        # change Names itself for C++ to see it.
        Names[:] = super().add_names(Names) + ["after"]


def test_pure_bound_reference():
    assert MyEffect().applied(1.5, 2) == 3.5


def test_several_arguments():
    assert MyEffect().extended(3, 2.0) == -6.0
    assert SuperEffect().extended(3, 2.0) == 6.0


def test_unbound_array():
    np.testing.assert_array_equal(MyEffect().filled(4), [0, 1, 2, 3])
    np.testing.assert_array_equal(SuperEffect().filled(2), [1, 1])


def test_unbound_list():
    assert MyEffect().names() == ["zero", "first", "py"]
    assert SuperEffect().names() == ["first", "cpp", "after"]


def test_pure_missing():
    class NoEffect(EffectLike):
        pass

    with pytest.raises(RuntimeError):
        NoEffect().applied(1.0, 1)


def test_wrong_type_back():
    """An override that leaves a value that can't convert back is a
    TypeError, not a crash."""

    class Bad(EffectLike):
        def apply_effect(self, Spec, G):
            pass

        def add_names(self, Names):
            Names.append(3)

    with pytest.raises((TypeError, RuntimeError)):
        Bad().names()


def test_class_scope_enum_elsewhere():
    """A class-scope enum (bound with its class in another file) as a
    parameter, a property and in a pickle (P6 item 6)."""
    import copy
    import pickle

    from skeleton import AccessHolder, OperatorEnumSample

    h = AccessHolder(OperatorEnumSample.WRITE)
    assert h.is_write()
    assert h.access == OperatorEnumSample.WRITE
    assert h.access == 1
    assert h.access is OperatorEnumSample.access_type.WRITE
    # An int is accepted for it, as SWIG did (is_arithmetic).
    assert AccessHolder(2).access == OperatorEnumSample.UPDATE
    for r in (pickle.loads(pickle.dumps(h)), copy.deepcopy(h)):
        assert r.access == OperatorEnumSample.WRITE
    with pytest.raises(TypeError):
        AccessHolder("WRITE")


def test_python_methods_on_bound_class():
    """Python methods attached to a bound class (P6 item 7,
    python/skeleton/spectrum_extension.py), and the stub shows them."""
    from pathlib import Path

    import skeleton_cxx
    from skeleton import SpectrumLike, SpectrumListSource, spectrum_names

    assert SpectrumLike("ab").upper_name() == "AB"
    src = SpectrumListSource()
    src.produce(["x", "y"])
    assert src.names == ["x", "y"]
    assert spectrum_names(src) == ["x", "y"]
    stub = Path(skeleton_cxx.__file__).with_name("_bindings.pyi")
    if not stub.exists():
        pytest.skip("no stub next to the module (build tree)")
    text = stub.read_text()
    assert "def upper_name(self) -> str: ..." in text
    assert "def names(self) -> list[str]: ..." in text


def test_string_arrays():
    """blitz::Array<std::string, N> (framework's state vector names, P7
    item 3): a nested tuple out, any nested sequence in, and an in/out
    argument of an override as a list python changes in place."""
    assert EffectLike.name_grid(2, 3) == (("00", "01", "02"), ("10", "11", "12"))
    assert EffectLike.joined(["a", "b"]) == "a,b"
    assert EffectLike.joined(("x",)) == "x"
    with pytest.raises(TypeError):
        EffectLike.joined([1, 2])

    class Names(EffectLike):
        def apply_effect(self, Spec, G):
            pass

        def state_vector_name(self, Names):
            assert isinstance(Names, list)
            for i in range(len(Names)):
                Names[i] = f"py{i}"

    class SuperNames(EffectLike):
        def apply_effect(self, Spec, G):
            pass

        def state_vector_name(self, Names):
            Names[:] = [n.upper() for n in super().state_vector_name(Names)]

    assert Names().state_names(3) == ("py0", "py1", "py2")
    assert SuperNames().state_names(2) == ("CPP0", "CPP1")
