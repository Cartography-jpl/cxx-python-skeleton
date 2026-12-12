from __future__ import annotations

import contextlib
import os
import pickle
import runpy
import sqlite3
import threading
import warnings
from collections.abc import Iterator, KeysView

# The Shelve package is a very useful way to easily implement persistence.
# But it has the disadvantage that depending on the system we are on different
# databases will be available (e.g., not every system has berkely db).
# Also the Shelve package is apparently deprecated in future version of python.
# I spent some time googling, and several places recommended using sqlite3
# to implement this. In addition to being available (we check this at as
# part of the configure script) it is also faster.
#
# This class gives a Shelve like interface to sqlite.
#
# In addition, we give and xml and json interface also
#
# Deprecated (2026-11-09): the sqlite shelve (SQLiteShelf, and the
# "file_name:key" form of read_shelve, write_shelve and shelve_time_after).
# The .xml and .bin files are what is used now; the sqlite code is kept for
# old code that may still depend on it, gives a FutureWarning (which
# python always shows, unlike a DeprecationWarning), and is to be removed. It is not being fixed (see its known problems in the
# SQLiteShelf docstring).
from collections.abc import MutableMapping
from pathlib import Path
from typing import Any

from skeleton_cxx import (
    archive_base_directory_scope,
    serialize_read_binary_generic,
    serialize_read_generic,
    serialize_write,
    serialize_write_binary,
)

# Allow jsonpickle to be used, if available.
try:
    import jsonpickle

    have_jsonpickle = True
    jsonpickle.set_encoder_options(
        "json", sort_keys=True, indent=4, separators=(",", ": ")
    )
except ImportError:
    have_jsonpickle = False


def to_db_type(value: Any) -> Any:
    """If value's type is supported natively in SQLite, return value.
    Otherwise, return a pickled representation."""
    if value is None or isinstance(value, (int, float, bytes, str)):
        return value
    else:
        return bytes(pickle.dumps(value))


def from_db_type(value: Any) -> Any:
    """Converts a value from the database to a Python object."""
    if isinstance(value, bytes):
        return pickle.loads(value)
    return value


_SQLITE_DEPRECATED = (
    "The sqlite shelve (SQLiteShelf, and file names of the form "
    '"file_name:key") is deprecated and will be removed. Use a .xml or .bin '
    "file with read_shelve and write_shelve."
)


# The extra_python_init.py files run in this process: (path, modification
# time). A file runs once, with its own globals (runpy.run_path), not with
# exec in the frame of read_shelve on every read, where a function it
# defined couldn't see the file's other top-level names (geocal code
# quality review PY23). Running it at all is this sample's default; a
# project may make it opt-in (framework does, its DR36): the file is code
# from beside the data.
_extra_python_init_run: set[tuple[str, int]] = set()
_extra_python_init_lock = threading.RLock()


def _run_extra_python_init(init: Path) -> None:
    key = (str(init.resolve()), init.stat().st_mtime_ns)
    with _extra_python_init_lock:
        if key in _extra_python_init_run:
            return
        runpy.run_path(str(init), run_name="extra_python_init")
        _extra_python_init_run.add(key)


def read_shelve(f: str | os.PathLike[str]) -> Any:
    """This handles reading a value from a shelve file. Shelves can hold
    pickles, and loading a pickle can run arbitrary code: read only
    shelves you trust. The string f should
    be of the form file_name.xml, file_name.xml.gz,
    file_name.bin, file_name.bin.gz or file_name.json. The form
    file_name:key (a sqlite shelve; we
    open the given file, and read the value for the given key) is
    deprecated and gives a FutureWarning.

    A problem with the python shelve/pickle files is that it can't
    communicate directly with a C++ program, and also the files aren't
    human readable or portable.  So we also support xml files, we key
    off of the file name and if it is something like "foo.xml" we read
    that rather than a shelve file. "foo.bin" is the binary version of
    of the serialized data.

    We also support files with the extension "foo.json" as json pickle
    files. This doesn't have any additional functionality over the
    sqlite python, but it does make for more human readable files that
    are sometimes preferable. We use jsonpickle for reading these
    files.

    Note that it can be useful to execute python code before using
    a shelve file, e.g., we are using python modules not already
    included in AFIDS. If the special key "_extra_python_init" is
    found, we execute the code found there. This can do things like
    import modules. For xml, bin and json files, we look for the file
    "extra_python_init.py" found in the same directory, and run it (with
    its own globals) once per file and modification time in a process.

    Because we often use relative names for files, relative file names in
    the objects read are relative to the directory of the database file:
    the current directory is changed to it while the file is read, and
    changed back afterwards. This covers any code that opens a file while
    loading (C++ or python). It is also the archive base directory (cxx_python_rules
    serialize_function.h) for code that uses resolve_archive_path, which
    doesn't depend on the current directory. Changing the current directory
    affects every thread, so don't read shelves while other threads use
    relative file names. "extra_python_init.py" and "_extra_python_init" run
    in the database file's directory too.

    """
    fname = os.path.abspath(str(f).split(":")[0])
    dirn = os.path.dirname(fname)
    f2, ext = os.path.splitext(f)
    if ext != ".gz":
        f2 = str(f)
    extra_init = Path(dirn, "extra_python_init.py")
    with _shelve_directory(dirn):
        if os.path.splitext(f2)[1] == ".xml":
            if extra_init.exists():
                _run_extra_python_init(extra_init)
            return serialize_read_generic(fname)
        if os.path.splitext(f2)[1] == ".bin":
            if extra_init.exists():
                _run_extra_python_init(extra_init)
            return serialize_read_binary_generic(fname)
        if os.path.splitext(f)[1] == ".json":
            if extra_init.exists():
                _run_extra_python_init(extra_init)
            if have_jsonpickle:
                return jsonpickle.decode(Path(fname).read_text(), keys=True)
            raise RuntimeError(
                "Use of .json file requires jsonpickle package to be installed"
            )
        t = SQLiteShelf(fname, "r", _stacklevel=3)
        if "_extra_python_init" in list(t.keys()):
            # Its own globals, as for extra_python_init.py
            exec(t["_extra_python_init"], {"__name__": "extra_python_init"})  # noqa: S102
        key = str(f).split(":")[1]
        return t[key]


@contextlib.contextmanager
def _shelve_directory(dirn: str) -> Iterator[None]:
    """Make dirn the current directory and the archive base directory
    inside the with block, and restore both at the end (also on error)."""
    curdir = os.getcwd()
    os.chdir(dirn)
    try:
        with archive_base_directory_scope(dirn):
            yield
    finally:
        os.chdir(curdir)


def shelve_time_after(f1: str | os.PathLike[str], f2: str | os.PathLike[str]) -> bool:
    """Compare the update time on 2 shelve objects, return if f1 update time
    >= f2 update time. Note that either f1 or f2 can be files, in which case
    we use the file modify time instead.
    It is ok if f1 doesn't exist, in that case always return False.
    The shelve form (file_name:key) is deprecated, see SQLiteShelf."""
    if ":" in str(f1):
        fname, key = str(f1).split(":")
        t = SQLiteShelf(fname, "r", _stacklevel=3)
        if key in t:
            f1time = t.update_time_unix(key)
        else:
            return False
    else:
        if os.path.exists(f1):
            f1time = os.path.getmtime(f1)
        else:
            return False
    if ":" in str(f2):
        fname, key = str(f2).split(":")
        t = SQLiteShelf(fname, "r", _stacklevel=3)
        f2time = t.update_time_unix(key)
    else:
        f2time = os.path.getmtime(f2)
    return f1time >= f2time


def write_shelve(f: str | os.PathLike[str], val: Any) -> None:
    """This handles writing a value to a shelve file, possibly creating the
    file is it doesn't exist. The string f should be of the form
    file_name.xml or file_name.bin (see below). The form
    file_name:key (a sqlite shelve: we open/create the given file and write
    the value for the given key) is deprecated and gives a
    FutureWarning.

    A problem with the shelve files is that it can't communicate directly
    with a C++ program, and also the files aren't human readable or portable.
    So we also support xml and bin files, we key off of the file name and if it
    is something like "foo.xml" we write that rather than a shelve file. You
    can add a ".gz" to use gzip compression on the file.
    """
    # Strip off any compression part, when determining file type
    f2, ext = os.path.splitext(str(f))
    if ext != ".gz":
        f2 = str(f)
    if os.path.splitext(f2)[1] == ".xml":
        serialize_write(str(f), val)
        return
    if os.path.splitext(f2)[1] == ".bin":
        serialize_write_binary(str(f), val)
        return
    if os.path.splitext(str(f))[1] == ".json":
        if have_jsonpickle:
            with open(f, "w") as fh:
                fh.write(jsonpickle.encode(val, keys=True))
            return
        else:
            raise RuntimeError(
                "Use of .json file requires jsonpickle package to be installed"
            )
    fname, key = str(f).split(":")
    d = SQLiteShelf(fname, _stacklevel=3)
    d[key] = val
    d.close()


class SQLiteShelf(MutableMapping):
    """Shelf implementation using an SQLite3 database.

    Deprecated: use a .xml or .bin file with read_shelve and write_shelve.
    Making one gives a FutureWarning. The class is kept for old code
    and is to be removed, so its known problems are not being fixed:
    opening a file that doesn't exist with mode "r" creates it; "r" only
    stops writes made through this class; len() and iteration (so also
    items() and values()) raise RuntimeError; a file name with a ":" in it
    can't be used with read_shelve and write_shelve."""

    def __init__(
        self, filename: str, mode: str = "r+", *, _stacklevel: int = 2
    ) -> None:
        """Open an existing file, or create a new one if it doesn't exist.
        The mode can be "r+" for read/write or "r" for read only.
        """
        # _stacklevel is for the functions in this module, so the warning
        # names the line of their caller.
        warnings.warn(_SQLITE_DEPRECATED, FutureWarning, stacklevel=_stacklevel)
        self._database: None | sqlite3.Connection = sqlite3.connect(filename)
        self._database.execute(
            "CREATE TABLE IF NOT EXISTS Shelf "
            "(Key TEXT PRIMARY KEY NOT NULL, Value BLOB, Updated datetime)"
        )
        self._open = True
        self._read_only = mode == "r"

    def __del__(self) -> None:
        self.close()

    def __getitem__(self, key: str) -> Any:
        assert self._database is not None
        row = self._database.execute(
            "SELECT Value FROM Shelf WHERE Key=?", [key]
        ).fetchone()
        if row:
            return from_db_type(row[0])
        else:
            raise KeyError(key)

    def update_time(self, key: str) -> Any:
        """Return updated time as a string."""
        assert self._database is not None
        row = self._database.execute(
            "SELECT Updated FROM Shelf WHERE Key=?", [key]
        ).fetchone()
        if row:
            return from_db_type(row[0])
        else:
            raise KeyError(key)

    def update_time_julian(self, key: str) -> Any:
        """Return updated time as Julian day, including fraction"""
        assert self._database is not None
        row = self._database.execute(
            "SELECT julianday(Updated) FROM Shelf WHERE Key=?", [key]
        ).fetchone()
        if row:
            return from_db_type(row[0])
        else:
            raise KeyError(key)

    def update_time_unix(self, key: str) -> Any:
        """Return updated time as unix time, including fraction"""
        # Unix epoch in Julian days is 2440587.5
        return (self.update_time_julian(key) - 2440587.5) * 86400.0

    def touch(self, key: str) -> None:
        """Change the updated time to now (like the unix command "touch")"""
        if self._read_only:
            raise RuntimeError("Attempt to write to read only shelve.")
        assert self._database is not None
        self._database.execute(
            "UPDATE Shelf SET Updated=strftime('%Y-%m-%d %H:%M:%f', 'now') WHERE Key=?",
            [key],
        )

    def __setitem__(self, key: str, value: Any) -> None:
        if self._read_only:
            raise RuntimeError("Attempt to write to read only shelve.")
        assert self._database is not None
        self._database.execute(
            "INSERT OR REPLACE INTO Shelf VALUES (?, ?, strftime('%Y-%m-%d %H:%M:%f', 'now'))",
            [key, to_db_type(value)],
        )

    def __delitem__(self, key: str) -> None:
        if self._read_only:
            raise RuntimeError("Attempt to delete from read only shelve.")
        assert self._database is not None
        self._database.execute("DELETE FROM Shelf WHERE Key=?", [key])

    def keys(self) -> KeysView[Any]:
        """Return a list of keys in the shelf."""
        assert self._database is not None
        return KeysView(
            {row[0] for row in self._database.execute("SELECT Key FROM Shelf")}
        )

    def close(self) -> None:
        """Commit changes and close the file."""
        if self._database is not None:
            self._database.commit()
            self._database.close()
            self._database = None

    # Required by MutableMapping (not implemented).
    def __len__(self) -> int:
        raise RuntimeError("Not implemented yet")

    def __iter__(self) -> Iterator[Any]:
        raise RuntimeError("Not implemented yet")


__all__ = [
    "SQLiteShelf",
    "have_jsonpickle",
    "read_shelve",
    "shelve_time_after",
    "write_shelve",
]
