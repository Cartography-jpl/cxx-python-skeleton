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
    inst = cls()
    for i in lst:
        inst.append(i)  # type: ignore[attr-defined]
    return inst


# Python subclasses of C++ classes inside a boost archive. The archive has
# the C++ part, plus a pickle of the python class and __dict__ (the
# "python_object" field). The form is a pickle of the object with its
# "this" set to None, i.e. copyreg._reconstructor(cls, object, None) plus
# the __dict__ as state: what the earlier SWIG bindings wrote into
# archives, so archives written by them can still be read.


class _DirectorState:
    def __init__(self, cls: type, state: dict[str, Any]) -> None:
        self.cls = cls
        self.state = state

    def __reduce__(self) -> Any:
        return (copyreg._reconstructor, (self.cls, object, None), self.state)  # type: ignore[attr-defined]


class _Placeholder:
    def __init__(self, cls: type) -> None:
        self.cls = cls
        self.state: dict[str, Any] = {}

    def __setstate__(self, state: dict[str, Any]) -> None:
        self.state = state


def _reconstructor(cls: type, base: type, state: Any) -> _Placeholder:
    return _Placeholder(cls)


class _Unpickler(pickle.Unpickler):
    def find_class(self, module: str, name: str) -> Any:
        if (module, name) == ("copyreg", "_reconstructor"):
            return _reconstructor
        return super().find_class(module, name)


def director_dumps(obj: Any) -> bytes:
    # The class's own __getstate__ if it has one (as pickle would use it),
    # else the __dict__ (the form the SWIG bindings wrote).
    getstate = getattr(type(obj), "__getstate__", None)
    if getstate is not None and getstate is not object.__getstate__:
        state = obj.__getstate__()
    else:
        state = dict(getattr(obj, "__dict__", {}))
    return pickle.dumps(_DirectorState(type(obj), state))


def director_loads(data: bytes) -> tuple[type, Any]:
    p = _Unpickler(io.BytesIO(data)).load()
    state = p.state
    if state is None or isinstance(state, dict):
        state = dict(state or {})
        # Archives written by the SWIG bindings have this entry, always None
        state.pop("this", None)
    return p.cls, state


def director_set_state(inst: Any, state: Any) -> None:
    """Restore the python state of a python subclass object read from an
    archive: the class's own __setstate__ if it has one, else update
    __dict__."""
    setstate = getattr(type(inst), "__setstate__", None)
    if setstate is not None:
        inst.__setstate__(state)
    else:
        inst.__dict__.update(state)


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
