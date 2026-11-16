"""Write the files in this directory: pickles and shelves in the form the
SWIG bindings wrote them (skeleton before 277b657's successor removed SWIG).
Run once (2026-11-16); don't regenerate (see ../README.md).

A SWIG-era pickle of a C++ object is
    <module>._new_from_serialization(<binary Boost archive>)
with <module> the SWIG module of the class's .i file, e.g.
skeleton_swig.generic_object_sample (swig_rules/include/swig_pickle.i at
277b657; geocal's golden cxx_*.db and .json shelves, written by its SWIG
bindings, have the same form). The archives are the golden .bin files next
to this directory, written by the SWIG-era code at phase S0. The pickles use
protocol 4 and the .db table SQLiteShelf's schema, as geocal's do.

    python make_swig_era.py
"""

import base64
import json
import pickle
import sqlite3
import sys
import types
from pathlib import Path

HERE = Path(__file__).resolve().parent
GOLDEN = HERE.parent


def swig_pickle(
    module: str, archive: str, func: str = "_new_from_serialization", extra: tuple = ()
) -> bytes:
    """Pickle bytes calling skeleton_swig.<module>.<func>(*extra, data)."""
    data = (GOLDEN / archive).read_bytes()
    name = f"skeleton_swig.{module}"
    m = types.ModuleType(name)

    def f(*args):
        raise RuntimeError("only for writing the pickle")

    f.__module__, f.__name__, f.__qualname__ = name, func, func
    setattr(m, func, f)

    class Obj:
        def __reduce__(self):
            return (f, (*extra, data))

    sys.modules["skeleton_swig"] = types.ModuleType("skeleton_swig")
    sys.modules[name] = m
    try:
        return pickle.dumps(Obj(), protocol=4)
    finally:
        del sys.modules[name], sys.modules["skeleton_swig"]


def swig_json(module: str, archive: str) -> str:
    """What jsonpickle.encode(obj, keys=True) wrote for a SWIG object."""
    data = (GOLDEN / archive).read_bytes()
    return json.dumps(
        {
            "py/reduce": [
                {"py/function": f"skeleton_swig.{module}._new_from_serialization"},
                {"py/tuple": [{"py/b64": base64.b64encode(data).decode()}]},
            ]
        },
        indent=4,
    )


def main() -> None:
    (HERE / "generic_object_map.json").write_text(
        swig_json("generic_object_map", "generic_object_map.bin") + "\n"
    )
    (HERE / "director_example.json").write_text(
        swig_json("director_example", "director_example.bin") + "\n"
    )
    (HERE / "simple_camera_like.pkl").write_bytes(
        swig_pickle("multi_base_example", "simple_camera_like.bin")
    )
    (HERE / "generic_object_a_dir.pkl").write_bytes(
        swig_pickle(
            "file_reference_sample",
            "generic_object_a.bin",
            "_new_from_serialization_dir",
            ("/nonexistent/dir/the/pickle/was/written/in",),
        )
    )
    db = HERE / "generic_object_sample.db"
    db.unlink(missing_ok=True)
    con = sqlite3.connect(db)
    con.execute(
        "CREATE TABLE Shelf (Key TEXT PRIMARY KEY NOT NULL, Value BLOB, "
        "Updated datetime)"
    )
    for key, archive in (("a", "generic_object_a.bin"), ("b", "generic_object_b.bin")):
        con.execute(
            "INSERT INTO Shelf VALUES (?, ?, '2026-11-16 00:00:00.000')",
            (key, swig_pickle("generic_object_sample", archive)),
        )
    con.commit()
    con.close()


if __name__ == "__main__":
    main()
