# Behavior specific to the nanobind bindings (phase S6 of
# claude_notes/implementation_plan.md): the weak_ptr matrix (S6.1 item 4),
# docstrings from doxygen (S6.5), identity.
import gc

import pytest

from skeleton import (
    DirectorExample,
    DirectorExampleUser,
    DirectorExampleWeakPtr,
    GenericObjectA,
    GenericObjectC,
    GenericObjectMap,
    SimpleCameraLike,
)


class PyDirector(DirectorExample):
    def func(self, v):
        return 2 * v


def make(creator):
    if creator == "cpp":
        # Created by C++ (read from an archive, inside a map)
        m = GenericObjectMap()
        m["a"] = GenericObjectA(1)
        import pickle

        return pickle.loads(pickle.dumps(m)).a
    if creator == "python":
        return GenericObjectA(1)
    raise ValueError(creator)


# Expected-result matrix for a weak_ptr (GenericObjectC holds a weak_ptr to a
# GenericObjectA) set from python: (creator, a C++ owner exists) -> valid.
@pytest.mark.parametrize(
    ("creator", "cpp_owner", "valid"),
    [
        ("cpp", True, True),
        ("cpp", False, True),  # the python object holds the C++ shared_ptr
        ("python", True, True),
        # nb::new_ + make_shared: a python constructed plain class has a C++
        # control block, held by the python object.
        ("python", False, True),
    ],
)
def test_weak_ptr_matrix_plain(creator, cpp_owner, valid):
    a = make(creator)
    owner = None
    if cpp_owner:
        owner = GenericObjectMap()
        owner["a"] = a
    c = GenericObjectC(a)
    assert (c.a is not None) == valid
    if valid:
        assert c.a is a
    del owner


# Director classes (nb::init, so python subclasses work) and python
# subclasses: only valid while a C++ shared_ptr also owns the object.
@pytest.mark.parametrize("cls", [DirectorExample, PyDirector])
@pytest.mark.parametrize("cpp_owner", [True, False])
def test_weak_ptr_matrix_director(cls, cpp_owner):
    d = cls(1, "d")
    owner = None
    if cpp_owner:
        owner = DirectorExampleUser()
        owner.set_value(d)
    w = DirectorExampleWeakPtr(d)
    assert w.expired() == (not cpp_owner)
    if cpp_owner:
        assert w.a() is d
    del owner
    gc.collect()
    assert w.expired()


def test_director_kept_alive_by_cpp():
    """C++ keeps a python subclass object alive after python drops it."""
    u = DirectorExampleUser()
    u.set_value(PyDirector(0, "p"))
    gc.collect()
    assert u.apply_func(5) == 10
    assert type(u.value()) is PyDirector


def test_docstrings():
    """help() text comes from the doxygen comments in the C++ headers."""
    assert "Like geocal's Camera" in SimpleCameraLike.__mro__[1].__doc__
    assert "Sum of the parameters" in SimpleCameraLike.parameter_sum.__doc__
    assert (
        "Twice the observed value" in __import__("skeleton").CacheExample.value.__doc__
    )


# Bound classes that aren't GenericObjects, so aren't in the type registry.
_NOT_GENERIC_OBJECT = {
    "Range",
    "rational_int",
    "DirectorPureExample",
    "ArrayOfObjectSample",
    # Copyable plain class, not a value (value_type_sample.h); the value
    # types are registered (register_value_type). check_value_types.py
    # (value_type_sample_test.py) is the general form of this list.
    "ToyHandle",
}


def test_every_class_registered():
    """Every bound GenericObject class calls register_type (code review fix
    plan R6.6). Without it, a shared_ptr to it returned from C++ comes back
    as the wrong python type, and it can't be passed for a parameter typed as
    a secondary or virtual base. GenericObject is a virtual base, never a
    nanobind base, so the classes can't be found with issubclass; check all
    of them except the known non-GenericObject ones."""
    import inspect

    import skeleton_cxx._bindings as b
    import skeleton_cxx._skeleton_downstream as d

    missing = []
    for mod in (b, d):
        for name, cls in inspect.getmembers(mod, inspect.isclass):
            if name.startswith("Vector_") or name in _NOT_GENERIC_OBJECT:
                continue
            # The python exception classes (exception_class) aren't bound
            # C++ classes
            if issubclass(cls, BaseException):
                continue
            if cls.__module__ != mod.__name__:
                continue
            if not b._is_registered(cls):
                missing.append(f"{mod.__name__}.{name}")
    assert missing == []


def test_keyword_names():
    """Keyword argument names are the C++ parameter names in lower snake
    case (code review fix plan R6.3; some used to be generator leftovers like
    arg0. Lower case since geocal's code quality follow-up step 2: the rule is
    cxx_python_rules/nanobind/keyword_names.py)."""
    import numpy as np

    from skeleton import ArrayTypemapSample, DirectorExample, DirectorExampleWeakPtr

    d = DirectorExample(value_to_add=2, name="kw")
    assert d.func(v=1) == 3
    # (A weak_ptr to an object only python owns expires at once, see
    # DirectorNotes.md, so only the keywords are checked here.)
    w = DirectorExampleWeakPtr(v=d)
    w.a(v=None)
    assert w.expired()
    a = np.zeros((2, 2))
    ArrayTypemapSample().set_value_copy(a=a, v=5.0)
    assert a[0, 0] == 0
    # The C++ spelling is not a keyword
    with pytest.raises(TypeError):
        ArrayTypemapSample().set_value_copy(A=a, V=5.0)


def test_type_registry_key():
    """The type registry is per project: its key in builtins has the
    namespace in it, so another project's registry (of another C++ type)
    is never used."""
    import builtins

    import skeleton_cxx._bindings  # noqa: F401

    keys = [k for k in vars(builtins) if k.startswith("__cxx_python_rules_nb_type")]
    # No version in the key since geocal's step 2: the versions are in
    # the capsule's name (a module of another version fails to import).
    assert "__cxx_python_rules_nb_type_registry_Skeleton__" in keys


def test_serialization_names(tmp_path):
    """The in-memory functions are named ..._string (review 2026-11-07
    section 4.5); the old names, which also meant "file" for other argument
    types, are gone. File names can be str or pathlib.Path."""
    import skeleton_cxx._bindings as b

    assert not hasattr(b, "serialize_read_binary")
    a = GenericObjectA(4)
    data = b.serialize_write_binary_string(a)
    assert isinstance(data, bytes)
    assert b.serialize_read_binary_generic_string(data).v == 4
    assert b.serialize_read_binary_generic_string(data, str(tmp_path)).v == 4
    # serialize_write_binary is only the file version now.
    with pytest.raises(TypeError):
        b.serialize_write_binary(a)
    b.serialize_write_binary(tmp_path / "a.bin", a)
    assert b.serialize_read_binary_generic(tmp_path / "a.bin").v == 4
    b.serialize_write(tmp_path / "a.xml", a)
    assert b.serialize_read_generic(str(tmp_path / "a.xml")).v == 4


def test_docstring_names():
    """Every name a binding asks the docstring table for is in it
    (doc("f") of a renamed or misspelled member silently gives an empty
    docstring), and the table isn't empty (a build without doxygen gives
    no docstrings at all, without an error). framework's plan F5 step 7."""
    import skeleton_cxx._bindings as b

    assert b._docstring_count() > 0, "no docstrings: built without doxygen?"
    assert b._docstring_missing() == []
