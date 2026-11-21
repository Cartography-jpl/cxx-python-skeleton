"""The casters every project inherits, given every kind of array and value
(P11 step 3). Specific to the skeleton's samples (ArrayTypemapSample's
echo_* functions, ArraySample's std::array); a project copying the kit
points it at functions of its own of the same shape.

Usage: py.sh python $PWD/caster_probe.py      (and under asan.sh)

For each echo_<type>_<rank> function and each input: the result must be
what numpy.asarray(input, dtype) gives (same values, same shape), or the
call must raise TypeError or ValueError; it must never crash, and never
give other values. Float or complex input to an integer or bool function
must raise (a silent truncation was geocal's finding). Prints one line per
problem and a count; a crash ends the process (the last "TRY" line names
the call).
"""

import importlib
import os
import sys
import warnings

import numpy as np

warnings.simplefilter("ignore")
b = importlib.import_module(os.environ.get("BH_PY_PACKAGE", "skeleton"))

TYPES = {
    "double": np.float64,
    "float": np.float32,
    "int": np.int32,
    "uint": np.uint32,
    "bool": np.bool_,
    "short": np.int16,
    "ushort": np.uint16,
    "char": np.int8,
    "uchar": np.uint8,
}


def inputs(rank):
    """(label, value) of the inputs for a function of this rank."""
    shape = (3, 4, 2)[:rank]
    base = np.arange(int(np.prod(shape)), dtype=np.float64).reshape(shape) + 1
    r = []
    for dt in (
        np.float64,
        np.float32,
        np.int64,
        np.int32,
        np.int16,
        np.uint8,
        np.bool_,
        np.complex128,
    ):
        r.append((f"{np.dtype(dt).name}", base.astype(dt)))
    r += [
        ("empty", np.zeros((0,) * rank)),
        ("zero size last axis", np.zeros(shape[:-1] + (0,))),
        ("negative stride", base[::-1]),
        (
            "non-contiguous",
            np.arange(2 * base.size).reshape((2 * shape[0],) + shape[1:])[::2] + 1.0,
        ),
        ("fortran order", np.asfortranarray(base)),
        ("read only", _read_only(base)),
        ("0-d", np.array(5.0)),
        ("one rank too many", base[..., None]),
        (
            "broadcast, zero strides",
            np.broadcast_to(np.ones((1,) * rank), (1000,) * rank),
        ),
        ("list", base.tolist()),
        ("ragged list", [[1, 2], [3]] if rank >= 2 else [[1], 2]),
        ("strings", np.array(["a"] * base.size).reshape(shape)),
        ("objects", np.array([object()] * base.size, dtype=object).reshape(shape)),
        ("nan", np.full(shape, np.nan)),
        ("None", None),
    ]
    return r


def _read_only(a):
    a = a.copy()
    a.flags.writeable = False
    return a


problems = []


def problem(msg):
    problems.append(msg)
    print("PROBLEM", msg, flush=True)


def check_echo(name, f, dtype, rank):
    for label, x in inputs(rank):
        print("TRY", name, label, flush=True)
        try:
            r = f(x)
        except (TypeError, ValueError):
            r = None
        except RuntimeError as e:
            problem(f"{name}({label}): RuntimeError {e}")
            continue
        try:
            want = np.asarray(x, dtype=dtype) if x is not None else None
        except (TypeError, ValueError, OverflowError):
            want = None
        kind = (
            np.asarray(x).dtype.kind if x is not None and label != "ragged list" else ""
        )
        lossy = np.dtype(dtype).kind in "iub" and kind in "fc"
        if r is None:
            continue
        if lossy:
            problem(
                f"{name}({label}): {kind} to {np.dtype(dtype).name} converted (truncates)"
            )
        elif want is None:
            problem(f"{name}({label}): accepted, numpy doesn't convert it")
        elif r.shape != want.shape or not np.array_equal(r, want, equal_nan=True):
            problem(f"{name}({label}): gave {r!r:.80}, numpy gives {want!r:.80}")


t = b.ArrayTypemapSample()
for fname in sorted(dir(t)):
    if not fname.startswith("echo_") or fname == "echo_vector":
        continue
    tname, rank = fname[5:].rsplit("_", 1)
    check_echo(fname, getattr(t, fname), TYPES[tname], int(rank))

# Indexing with indices from python
print("TRY element", flush=True)
for i, j in ((0, 0), (2, 3), (3, 0), (0, 4), (-1, 0), (2**31 - 1, 0)):
    try:
        t.element(np.ones((3, 4)), i, j)
        if not (0 <= i < 3 and 0 <= j < 4):
            problem(f"element({i}, {j}) of a 3x4 array: no error")
    except (RuntimeError, IndexError, ValueError):
        if 0 <= i < 3 and 0 <= j < 4:
            problem(f"element({i}, {j}) of a 3x4 array: an error")

# std::array: the setter takes anything numpy converts to 3 numbers
a = b.ArraySample()
for label, v in (
    ("list", [1, 2, 3]),
    ("too short", [1, 2]),
    ("too long", [1, 2, 3, 4]),
    ("2-d", [[1, 2, 3]]),
    ("strings", ["a", "b", "c"]),
    ("None", None),
    ("nan", [np.nan] * 3),
):
    print("TRY position_", label, flush=True)
    try:
        a.position_ = v
        if label not in ("list", "nan"):
            problem(f"position_ = {label}: accepted, now {a.position_}")
    except (TypeError, ValueError):
        if label in ("list", "nan"):
            problem(f"position_ = {label}: refused")

# Returned arrays: read only unless C++ gave a non-const reference
print("TRY returned read only", flush=True)
r = t.echo_double_2(np.ones((2, 2)))
try:
    r[0, 0] = 5
    if r.flags.writeable:
        pass  # a copy python owns: writable is fine
except ValueError:
    pass
p = a.position()
try:
    p[0] = 5
    problem("std::array result is writable")
except ValueError:
    pass

# An override returning the wrong type, raising, or keeping its argument
print("TRY overrides", flush=True)


class Wrong(b.DirectorExample):
    def func(self, v):
        return "x"


class Raises(b.DirectorExample):
    def func(self, v):
        raise KeyError("from the override")


u = b.DirectorExampleUser()
for cls, want in ((Wrong, TypeError), (Raises, KeyError)):
    u.set_value(cls(1, "o"))
    try:
        u.apply_func(1)
        problem(f"{cls.__name__}: no error")
    except want:
        pass
    except Exception as e:
        problem(f"{cls.__name__}: {type(e).__name__} {e}")

print(f"DONE {len(problems)} problems", flush=True)
sys.exit(1 if problems else 0)
