"""A class template with virtual functions as a director, and a director
class derived from an instance (lib/sub_state_sample.h; framework's
SubStateVectorArray<T> and its *ImpBase classes; framework_prototype_plan.md
P6 item 2)."""

import copy
import gc
import pickle

import pytest

from skeleton import (
    CorrectionLike,
    PressureImpBaseLike,
    PressureLike,
    SubStateLike_CorrectionLike,
    SubStateLike_PressureLike,
    corrected,
    correction_state_names,
    pressure_state_names,
    surface_pressure_of,
)


class MyPressure(PressureImpBaseLike):
    """Overrides its own pure virtual function and one of the template's."""

    def calc_surface_pressure(self):
        return sum(self.coefficient)

    def state_name(self, I):
        return f"p{I}"


class PlainPressure(PressureImpBaseLike):
    """Overrides only its own pure virtual function: the template's virtual
    functions are the C++ ones."""

    def calc_surface_pressure(self):
        return 2.0


class SuperPressure(PressureImpBaseLike):
    """An override that calls the C++ implementation through super()."""

    def calc_surface_pressure(self):
        return 1.0

    def state_name(self, I):
        return "super " + super().state_name(I)

    def sub_state_size(self):
        return super().sub_state_size() + 1


class MyCorrection(SubStateLike_CorrectionLike):
    """A python subclass of the template instance itself."""

    def apply_correction(self, V):
        return V * self.coefficient[0]

    def state_name(self, I):
        return f"scale{I}"


class DirectPressure(SubStateLike_PressureLike):
    """A python subclass of the other instance, which PressureImpBaseLike
    also derives from."""

    def surface_pressure(self):
        return 10.0 * self.coefficient[0]


class RaisingPressure(PressureImpBaseLike):
    def calc_surface_pressure(self):
        raise RuntimeError("no pressure")


def test_derived_director_overrides_from_cpp():
    p = MyPressure([1.0, 2.0])
    # C++ calls the python overrides through the base classes.
    assert surface_pressure_of(p) == 300.0
    assert pressure_state_names(p) == "p0, p1"
    assert p.state_names() == "p0, p1"
    assert isinstance(p, SubStateLike_PressureLike)
    assert isinstance(p, PressureLike)


def test_template_virtuals_not_overridden():
    p = PlainPressure([1.0, 2.0, 3.0])
    assert surface_pressure_of(p) == 200.0
    assert pressure_state_names(p) == "Coefficient 0, Coefficient 1, Coefficient 2"
    assert p.sub_state_size() == 3
    p.update_sub_state([5.0])
    assert p.coefficient == [5.0]


def test_super_calls_cpp_once():
    """super() from an override reaches the C++ implementation (through
    the trampoline_tag check), not the override again."""
    p = SuperPressure([1.0, 2.0])
    assert p.state_name(1) == "super Coefficient 1"
    assert p.sub_state_size() == 3
    assert pressure_state_names(p) == (
        "super Coefficient 0, super Coefficient 1, super Coefficient 2"
    )


def test_template_instance_director():
    c = MyCorrection([3.0])
    assert corrected(c, 2.0) == 6.0
    assert correction_state_names(c) == "scale0"
    assert isinstance(c, CorrectionLike)
    p = DirectPressure([4.0, 5.0])
    assert surface_pressure_of(p) == 40.0
    assert pressure_state_names(p) == "Coefficient 0, Coefficient 1"
    assert isinstance(p, PressureLike)
    assert not isinstance(p, PressureImpBaseLike)


def test_abstract_classes_not_constructible():
    for cls in (
        PressureImpBaseLike,
        SubStateLike_CorrectionLike,
        SubStateLike_PressureLike,
    ):
        with pytest.raises(TypeError, match="abstract"):
            cls()


def test_pure_override_missing():
    class NoCalc(PressureImpBaseLike):
        pass

    with pytest.raises(RuntimeError):
        surface_pressure_of(NoCalc())


def test_exception_through_cpp():
    with pytest.raises(RuntimeError, match="no pressure"):
        surface_pressure_of(RaisingPressure())


@pytest.mark.parametrize(
    "obj", [MyPressure([1.0, 2.0]), MyCorrection([3.0]), DirectPressure([4.0])]
)
def test_pickle_and_deepcopy(obj):
    for r in (pickle.loads(pickle.dumps(obj)), copy.deepcopy(obj)):
        assert type(r) is type(obj)
        assert r.coefficient == obj.coefficient
        if isinstance(r, MyPressure):
            assert surface_pressure_of(r) == 300.0
            assert pressure_state_names(r) == "p0, p1"
        elif isinstance(r, DirectPressure):
            assert surface_pressure_of(r) == 40.0
        else:
            assert corrected(r, 2.0) == 6.0


def test_kept_alive_by_cpp():
    """C++ holding the object keeps the python object (and its overrides)
    alive."""
    from skeleton import GenericObjectMap

    m = GenericObjectMap()
    m["p"] = MyPressure([4.0])
    gc.collect()
    p = m["p"]
    assert type(p) is MyPressure
    assert surface_pressure_of(p) == 400.0
