"""Python subclasses of the bound classes that define __init__. A class bound
with nb::new_ makes its C++ object in __new__, from the arguments the subclass
was called with, and ignores those given to super().__init__(...). That is a
TypeError at the class statement (geocal final review 2026-12, E1 and E2)."""

import pickle

import pytest

from skeleton import ArraySample, DirectorExample


def test_init_of_new_class_raises():
    with pytest.raises(TypeError, match="Bad defines __init__, but ArraySample"):

        class Bad(ArraySample):
            def __init__(self):
                super().__init__(2, 3)


def test_new_is_fine():
    class Good(ArraySample):
        def __new__(cls, name):
            return super().__new__(cls)

        def __init__(self, name):
            self.name = name

    assert Good("a").name == "a"


def test_no_init_is_fine():
    class Good(ArraySample):
        pass

    assert isinstance(Good(), ArraySample)


class _NoSuperInit(DirectorExample):
    def __init__(self):
        pass


def test_object_never_made():
    """A subclass that forgets super().__init__() aborted python (the stack
    overflowed) when its object was saved or passed to C++."""
    with pytest.raises(TypeError, match=r"super\(\).__init__\(\)"):
        pickle.dumps(_NoSuperInit())
