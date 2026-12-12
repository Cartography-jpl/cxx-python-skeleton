"""Behavior the rules library gives every bound class, taken from geocal's
review pass 2, its re-review and its Phase 10 (fix plan 1). Each test is
one geocal found a bug for; see claude_notes/implementation_plan.md §0
(2026-11-20, item 1)."""

import gc
import inspect
import multiprocessing
import pickle
import weakref

import pytest

from skeleton import (
    ArraySample,
    CalcRasterSample,
    DirectorExample,
    DirectorExampleUser,
    DirectorPureExample,
    ExceptionSample,
    OperatorEnumSample,
    Vector_DirectorExample,
    Vector_Vector_int,
)


def bound_classes():
    import skeleton_cxx._bindings as b

    return [
        cls
        for name, cls in inspect.getmembers(b, inspect.isclass)
        if cls.__module__ == b.__name__ and not issubclass(cls, BaseException)
    ]


# --- weak references and new attributes, as with SWIG ---


def test_every_class_weak_referenceable_with_attributes():
    """Every bound class (a class without a nanobind base gets
    nb::dynamic_attr() and nb::is_weak_referenceable(), derived classes
    inherit them). geocal had neither on any class after its move to
    nanobind: weakref.ref raised TypeError for all of them."""
    import enum

    missing = [
        cls.__name__
        for cls in bound_classes()
        if not issubclass(cls, enum.Enum)
        and (cls.__weakrefoffset__ == 0 or cls.__dictoffset__ == 0)
    ]
    assert missing == []


@pytest.mark.parametrize(
    "make",
    [
        ArraySample,
        OperatorEnumSample,
        Vector_Vector_int,
        lambda: DirectorExample(1, "a"),
    ],
    ids=["ArraySample", "OperatorEnumSample", "Vector_Vector_int", "DirectorExample"],
)
def test_weak_reference_and_attribute(make):
    o = make()
    r = weakref.ref(o)
    assert r() is o
    o.note = 1
    assert o.note == 1


# --- value equality means no hash ---


@pytest.mark.parametrize(
    "make",
    [OperatorEnumSample, Vector_Vector_int, Vector_DirectorExample],
    ids=["OperatorEnumSample", "Vector_Vector_int", "Vector_DirectorExample"],
)
def test_value_equal_classes_unhashable(make):
    """A class whose == compares values and whose objects change has no
    hash (python's rule, which nanobind doesn't apply): two equal objects
    would be two dictionary keys."""
    with pytest.raises(TypeError):
        hash(make())


def test_identity_classes_hashable():
    a = ArraySample()
    assert hash(a) == hash(a)


# --- abstract classes with a trampoline ---


@pytest.mark.parametrize(
    "cls,args",
    [(DirectorPureExample, ()), (CalcRasterSample, (2, 3))],
    ids=["DirectorPureExample", "CalcRasterSample"],
)
def test_abstract_class_not_constructible(cls, args):
    """nb::init constructs the trampoline for the class itself too, so an
    abstract class was constructible and its pure virtual function failed
    later. abstract_init makes it a TypeError."""
    with pytest.raises(TypeError, match="abstract"):
        cls(*args)


@pytest.mark.parametrize(
    "cls,args",
    [(DirectorPureExample, ()), (CalcRasterSample, (2, 3))],
    ids=["DirectorPureExample", "CalcRasterSample"],
)
def test_abstract_class_subclass_constructible(cls, args):
    def init(self):
        cls.__init__(self, *args)

    sub = type("Sub", (cls,), {"__init__": init})
    assert isinstance(sub(), cls)


# --- an override that returns the wrong type names itself ---


class WrongFunc(DirectorExample):
    def func(self, v):
        return "not an int"


class WrongCombine(DirectorPureExample):
    def combine(self, v, other):
        return "not an int"


def test_override_wrong_type_names_it():
    """nanobind's cast gives only "std::bad_cast"; override_result names
    the override and what it returned."""
    u = DirectorExampleUser()
    u.set_value(WrongFunc(1, "w"))
    with pytest.raises(TypeError, match="python override of func returned str"):
        u.apply_func(1)


def test_pure_override_with_reference_wrong_type_names_it():
    with pytest.raises(TypeError, match="python override of combine returned str"):
        WrongCombine().call_combine(2, DirectorExample(1, "o"))


# --- a returned array keeps its object alive only if it is a view ---


def test_returned_view_keeps_object_alive():
    """An array over memory blitz doesn't own (here a std::array member)
    must not outlive the object. Returned by value, it is a copy since
    geocal's step 2 (BA8: a by-value result whose memory isn't its own is
    copied; it was a view that kept the object alive), so it neither refers
    to the object nor keeps it, and its values stay right."""
    a = ArraySample()
    a.position_ = [4, 5, 6]
    v = a.position_view()
    r = weakref.ref(a)
    del a
    gc.collect()
    assert r() is None
    assert v.tolist() == [4, 5, 6]


def test_returned_copy_does_not_keep_object_alive():
    """An array with its own memory doesn't keep the object (in geocal,
    dropping a raster then closes its file)."""
    a = ArraySample()
    m = a.matrix
    r = weakref.ref(a)
    del a
    gc.collect()
    assert r() is None
    assert m.shape == (2, 3)


# --- a library error can be pickled ---


def library_error() -> BaseException:
    try:
        ExceptionSample().throw_skeleton_exception("library error for test")
    except RuntimeError as e:
        return e
    raise AssertionError("did not raise")


def test_library_error_pickles():
    """The python exception carries the C++ one as cpp_exception, which
    needs a __reduce__ (exception_pickle) to be pickled. geocal Phase 10
    finding 12."""
    e = library_error()
    assert hasattr(e, "cpp_exception")
    e2 = pickle.loads(pickle.dumps(e))
    # SkeletonException (a RuntimeError) since geocal's step 2
    assert type(e2) is type(e)
    assert isinstance(e2, RuntimeError)
    assert str(e2) == str(e)
    assert e2.cpp_exception.what() == e.cpp_exception.what()


def _read_missing(x):
    ExceptionSample().throw_skeleton_exception("library error for test")


@pytest.mark.parametrize("method", ["fork", "spawn"])
def test_library_error_through_pool(method):
    """multiprocessing pickles a worker's exception to send it to the
    parent: without exception_pickle the parent got MaybeEncodingError,
    with the message lost."""
    with (
        multiprocessing.get_context(method).Pool(2) as p,
        pytest.raises(RuntimeError, match="library error for test"),
    ):
        p.map(_read_missing, [1, 2])


# --- objects across processes (P11) ---


class DirectorForPool(DirectorExample):
    def __init__(self, v, name):
        super().__init__(v, name)
        self.note = "pool"


def _describe(o):
    if isinstance(o, DirectorForPool):
        return (type(o).__name__, o.func(1), o.note)
    return (type(o).__name__, o.position_.tolist())


@pytest.mark.parametrize("method", ["fork", "spawn", "forkserver"])
def test_objects_through_pool(method):
    """Bound objects and python subclasses of them pickle to a worker
    process and back (the boost archive inside the pickle)."""
    a = ArraySample()
    a.position_ = [4, 5, 6]
    d = DirectorForPool(3, "x")
    with multiprocessing.get_context(method).Pool(2) as p:
        res = p.map(_describe, [a, d])
    assert res == [("ArraySample", [4.0, 5.0, 6.0]), ("DirectorForPool", 4, "pool")]


# --- names hidden across classes ---


def _attribute_kind(v):
    if isinstance(v, property) or type(v).__name__ == "getset_descriptor":
        return "property"
    if isinstance(v, type):
        return "class"
    # nanobind: nb_method for a method, nb_func for a static method
    if isinstance(v, (staticmethod, classmethod)) or type(v).__name__ == "nb_func":
        return "static method"
    if callable(v):
        return "method"
    return "value"


def test_no_attribute_hides_a_base_attribute_of_another_kind():
    """A derived class binding a name its base binds as another kind (a
    property hiding a method, or the reverse) makes the base's one
    unreachable on derived objects. check_binding_names.py sees only one
    class; this walks the module (from geocal's batch 2)."""
    found = []
    for cls in bound_classes():
        for name, v in vars(cls).items():
            if name.startswith("__"):
                continue
            for base in cls.__mro__[1:]:
                if name in vars(base):
                    k, kb = _attribute_kind(v), _attribute_kind(vars(base)[name])
                    if k != kb:
                        found.append(
                            f"{cls.__name__}.{name} ({k}) hides "
                            f"{base.__name__}.{name} ({kb})"
                        )
                    break
    assert found == []
