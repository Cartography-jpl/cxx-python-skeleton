"""Python side of the nanobind rules (cxx_python_rules/nanobind/cxx_python_rules_nb.h).

Installed as <package>._nanobind_support next to the extension module. The
functions here are what pickles refer to, so keep their names."""

import contextlib
import copyreg
import importlib
import importlib.abc
import importlib.machinery
import io
import os
import pickle
import sys
import types
from collections.abc import Iterator
from typing import Any

# The rules library's version (cxx_python_rules/nanobind/
# cxx_python_rules_version.h): an extension module compiled with another
# fails to import (init_statics). Bump both together.
RULES_VERSION = 2

# _bindings is imported inside the functions that use it, not here: the
# extension module imports this module while it is being initialized
# (init_statics in cxx_python_rules_nb.h), before _bindings can be
# imported.


def _new_from_serialization(data: bytes | bytearray) -> Any:
    from . import _bindings

    # Some pickles the SWIG bindings wrote have the archive as a bytearray.
    return _bindings.serialize_read_binary_generic_string(bytes(data))


def _new_from_serialization_dir(directory: str, data: bytes | bytearray) -> Any:
    from . import _bindings

    # Relative file names in the archive are relative to directory (the
    # directory the object was pickled in), through the archive base
    # directory rather than by changing the current directory.
    return _bindings.serialize_read_binary_generic_string(bytes(data), directory)


@contextlib.contextmanager
def archive_base_directory_scope(
    directory: str | os.PathLike[str],
) -> Iterator[None]:
    """Set the archive base directory (serialize_function.h) for this thread
    inside the with block: relative file names in archives loaded there,
    including pickles, are relative to directory."""
    from . import _bindings

    prev = _bindings.set_archive_base_directory(os.fspath(directory))
    try:
        yield
    finally:
        _bindings.set_archive_base_directory(prev)


@contextlib.contextmanager
def archive_write_directory_scope(
    directory: str | os.PathLike[str],
) -> Iterator[None]:
    """Set the archive write directory (serialize_function.h) for this
    thread inside the with block: relative file names pickled there are
    written relative to directory, as in a .xml or .bin archive written in
    it (for a file that holds pickles, e.g. a jsonpickle .json file)."""
    from . import _bindings

    prev = _bindings.set_archive_write_directory(os.fspath(directory))
    try:
        yield
    finally:
        _bindings.set_archive_write_directory(prev)


def _new_from_init(cls: type, version: int, *args: Any) -> Any:
    """For use with pickle, covers the common case where we just store the
    arguments needed to create an object."""
    if cls.pickle_format_version() != version:  # type: ignore[attr-defined]
        raise RuntimeError(
            f"Class is expecting a pickled object with version number "
            f"{cls.pickle_format_version()}, but we found {version}"  # type: ignore[attr-defined]
        )
    return cls(*args)


def _new_vector(cls: type, version: int, lst: list[Any]) -> Any:
    """Create a vector from a list."""
    if cls.pickle_format_version() != version:  # type: ignore[attr-defined]
        raise RuntimeError(
            f"Class is expecting a pickled object with version number "
            f"{cls.pickle_format_version()}, but we found {version}"  # type: ignore[attr-defined]
        )
    # pickle_vector's _from_list also takes None for a null pointer
    if hasattr(cls, "_from_list"):
        return cls._from_list(lst)
    inst = cls()
    for i in lst:
        inst.append(i)  # type: ignore[attr-defined]
    return inst


# Python subclasses of C++ classes inside a boost archive. The archive has
# the C++ part, plus a pickle of the python class and its state (the
# "python_object" field). The form is a pickle of the object with its
# "this" set to None, i.e. copyreg._reconstructor(cls, object, None) plus
# the __dict__ as state: what the earlier SWIG bindings wrote into
# archives, so archives written by them can still be read. A class with its
# own __getstate__ has what that returns as the state instead, and the
# third argument of _reconstructor says so (_GETSTATE_FORM; pickle's own
# copyreg._reconstructor ignores it when the base is object). Reading calls
# __setstate__ only for that form: an archive in the __dict__ form (every
# archive written before 2026-12-12) updates the __dict__ even if the class
# has a __setstate__, which may expect other keys (it may be the
# __setstate__ for the state of the class's __reduce__, not its __dict__).

_GETSTATE_FORM = "cxx_python_rules.getstate"


class _DirectorState:
    def __init__(self, cls: type, state: Any, getstate_form: bool = False) -> None:
        self.cls = cls
        self.state = state
        self.getstate_form = getstate_form

    def __reduce__(self) -> Any:
        return (
            copyreg._reconstructor,  # type: ignore[attr-defined]
            (self.cls, object, _GETSTATE_FORM if self.getstate_form else None),
            self.state,
        )


class _Placeholder:
    def __init__(self, cls: type, form: Any) -> None:
        self.cls = cls
        self.getstate_form = form == _GETSTATE_FORM
        self.state: Any = {}

    def __setstate__(self, state: Any) -> None:
        self.state = state


def _reconstructor(cls: type, base: type, form: Any) -> _Placeholder:
    return _Placeholder(cls, form)


class _Unpickler(pickle.Unpickler):
    def find_class(self, module: str, name: str) -> Any:
        if (module, name) == ("copyreg", "_reconstructor"):
            return _reconstructor
        return super().find_class(module, name)


class _GetState:
    """The state of a python subclass object in the __getstate__ form, as
    director_loads returns it (for director_set_state)."""

    def __init__(self, state: Any) -> None:
        self.state = state


def director_dumps(obj: Any) -> bytes:
    # The class's own __getstate__ if it has one (as pickle would use it),
    # else the __dict__ (the form the SWIG bindings wrote).
    getstate = getattr(type(obj), "__getstate__", None)
    if getstate is not None and getstate is not object.__getstate__:
        return pickle.dumps(_DirectorState(type(obj), obj.__getstate__(), True))
    state = dict(getattr(obj, "__dict__", {}))
    return pickle.dumps(_DirectorState(type(obj), state))


def director_loads(data: bytes) -> tuple[type, Any]:
    """The class and state of a python subclass object in an archive. The
    state is a dict (the __dict__ form) or a _GetState."""
    p = _Unpickler(io.BytesIO(data)).load()
    if p.getstate_form:
        return p.cls, _GetState(p.state)
    state = dict(p.state or {})
    # Archives written by the SWIG bindings have this entry, always None
    state.pop("this", None)
    return p.cls, state


def director_set_state(inst: Any, state: Any) -> None:
    """Restore the python state of a python subclass object read from an
    archive: a __getstate__ form goes to the class's __setstate__ (or, as
    pickle does without one, into __dict__ if it is a dict); a __dict__ form
    updates __dict__."""
    if isinstance(state, _GetState):
        setstate = getattr(inst, "__setstate__", None)
        if setstate is not None:
            setstate(state.state)
        elif isinstance(state.state, dict):
            inst.__dict__.update(state.state)
        elif state.state is not None:
            raise TypeError(
                f"{type(inst).__name__} has no __setstate__ for the state its "
                "__getstate__ wrote"
            )
    else:
        inst.__dict__.update(state)


# A virtual property of a bound class that a python subclass can override is
# dispatched through a _v_NAME method (the trampoline overrides _v_NAME, and
# the property NAME calls self._v_NAME()). A subclass that defines NAME
# instead is never called by C++, silently. add_subclass_check makes that a
# TypeError when the class is made (geocal code quality review DR33,
# framework's). A class that defines both, or whose python base already
# defines _v_NAME, is fine.


def _v_init_subclass_check(cls: type) -> None:
    for name in cls.__dict__:
        if name.startswith(("_v_", "__")):
            continue
        vname = "_v_" + name
        if vname in cls.__dict__:
            continue
        for b in cls.__mro__[1:]:
            if vname in b.__dict__:
                # A bound class (register_type marks it) dispatches it; a
                # python class in between already overrides _v_NAME.
                if "_cxx_generic_object" in b.__dict__:
                    raise TypeError(
                        f"{cls.__name__} defines {name}, but {b.__name__} "
                        f"calls {vname} from C++: define {vname}, not {name} "
                        "(the property calls it)"
                    )
                break


# nanobind makes an object of a class bound with nb::new_ in __new__, from the
# arguments the python subclass was called with, and the bound __init__ does
# nothing. So a python subclass that passes its own values to
# super().__init__(...) silently got an object made from other arguments, or
# one that was never made. A TypeError when the class is made instead.


def _new_init_subclass_check(cls: type) -> None:
    init_class = None
    for b in cls.__mro__:
        if "_cxx_generic_object" in b.__dict__ or "__new__" in b.__dict__:
            # The first class with a __new__ makes the object. A python one
            # passes the arguments on itself. nb_func is what nb::new_ gives;
            # a class with a bound __init__ has a plain __new__.
            if (
                init_class is not None
                and type(b.__dict__.get("__new__")).__name__ == "nb_func"
            ):
                raise TypeError(
                    f"{init_class.__name__} defines __init__, but {b.__name__} "
                    "makes its C++ object in __new__, and "
                    f"{b.__name__}.__init__ ignores its arguments. Define "
                    "__new__(cls, ...) that returns super().__new__(cls, "
                    f"<arguments of {b.__name__}>) as well, or write a "
                    f"function that returns a {b.__name__}"
                )
            return
        if init_class is None and "__init__" in b.__dict__:
            init_class = b


def add_subclass_check(cls: type) -> None:
    """Called by register_type and register_value_type: give a bound class
    the __init_subclass__ that runs the checks above. Only the first bound
    class in a hierarchy gets it (its bound and python subclasses inherit
    it). The hook is a
    closure over that class, so it continues with super(cls, sub): looking
    up "the next hook" from the new class's MRO instead recursed forever
    when a python class in between has its own __init_subclass__ (step 2
    review F2)."""
    if any("_cxx_subclass_check" in b.__dict__ for b in cls.__mro__[1:]):
        return

    def init_subclass(sub: type, **kwargs: Any) -> None:
        _v_init_subclass_check(sub)
        _new_init_subclass_check(sub)
        super(cls, sub).__init_subclass__(**kwargs)  # type: ignore[misc]

    cls._cxx_subclass_check = True  # type: ignore[attr-defined]
    cls.__init_subclass__ = classmethod(init_subclass)  # type: ignore[assignment]


# Pickles written with the SWIG bindings, including .json and .db shelves of
# C++ objects, name the SWIG module the class was in:
# <package>_swig.<module>._new_from_serialization(data), and the same for
# _new_from_serialization_dir, _new_from_init (with the class,
# <package>_swig.<module>.Class) and _new_vector. The data is the same Boost
# archive as now. install_swig_names makes those names importable again, so
# pickle.load and jsonpickle find them: a stub package <package>_swig calls
# it. Only for reading old files; new pickles name this module.

_SWIG_PICKLE_FUNCTIONS = (
    "_new_from_serialization",
    "_new_from_serialization_dir",
    "_new_from_init",
    "_new_vector",
)


class _SwigNamesFinder(importlib.abc.MetaPathFinder, importlib.abc.Loader):
    """Makes <old>.<anything> a module whose names are the pickle functions
    above and the names of the package new (the bindings' classes)."""

    def __init__(self, old: str, new: str) -> None:
        self.old = old
        self.new = new

    def find_spec(
        self,
        fullname: str,
        path: Any = None,
        target: types.ModuleType | None = None,
    ) -> importlib.machinery.ModuleSpec | None:
        if fullname.startswith(self.old + "."):
            return importlib.machinery.ModuleSpec(fullname, self)
        return None

    def create_module(self, spec: importlib.machinery.ModuleSpec) -> types.ModuleType:
        m = types.ModuleType(spec.name)
        m.__getattr__ = self.lookup  # type: ignore[method-assign]
        return m

    def exec_module(self, module: types.ModuleType) -> None:
        pass

    def lookup(self, name: str) -> Any:
        if name in _SWIG_PICKLE_FUNCTIONS:
            return globals()[name]
        if name.startswith("__"):
            raise AttributeError(name)
        try:
            return getattr(importlib.import_module(self.new), name)
        except AttributeError:
            raise AttributeError(
                f"{name} was in the SWIG bindings ({self.old}), and {self.new} "
                "has no such name"
            ) from None


def install_swig_names(old: str, new: str) -> None:
    """Make the module names of the SWIG bindings (old, e.g. "skeleton_swig")
    resolve onto the package new (e.g. "skeleton_cxx"), for loading pickles
    the SWIG bindings wrote. Call once, from the stub package old."""
    if not any(isinstance(f, _SwigNamesFinder) and f.old == old for f in sys.meta_path):
        sys.meta_path.append(_SwigNamesFinder(old, new))
