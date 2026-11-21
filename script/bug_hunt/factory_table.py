"""The project's part of factory.py: how to make objects of its classes.

BUILD maps a class name to [(label, function making an object)]. Classes
with a default constructor need no entry (factory.py tries that), nor
classes that come out of the golden archives or are properties of other
objects. Give more than one entry where a class has modes that behave
differently (an empty object, a view of another object, ...). The functions
run in a scratch directory; copy test files there with cp().
"""

import os
import shutil

import numpy as np
import skeleton as s

U = os.environ.get("BH_TEST_DATA", "")


def cp(f):
    """Copy a test data file to the current directory; return its name."""
    shutil.copy(os.path.join(U, f), ".")
    return os.path.basename(f)


def text_file(name="f.txt", text="contents\n"):
    with open(name, "w") as fh:
        fh.write(text)
    return name


def memory_raster(nline=4, nsamp=5):
    return s.MemoryRasterSample(
        np.arange(nline * nsamp).reshape(nline, nsamp).astype(np.int32)
    )


class _Calc(s.CalcRasterSample):
    """A python subclass of the abstract class, for its methods."""

    def __init__(self, nline=4, nsamp=5):
        super().__init__(nline, nsamp)

    def calc(self, lstart, sstart):
        self.data[:] = lstart + sstart


class _Pure(s.DirectorPureExample):
    def combine(self, v, other):
        return v + other.value_to_add()


BUILD = {
    "BufferRasterSample": [("3x4", lambda: s.BufferRasterSample(3, 4))],
    "CacheExample": [
        ("of a default observable", lambda: s.CacheExample(s.ObservableExample()))
    ],
    "CalcRasterSample": [("python subclass 4x5", _Calc)],
    "Diamond": [("d", lambda: s.Diamond("d", 1.0, 2.0))],
    "DirectorExample": [("plain", lambda: s.DirectorExample(1, "a"))],
    "DirectorPureExample": [("python subclass", _Pure)],
    "DirectorExampleNested": [
        (
            "nested",
            lambda: s.DirectorExampleNested(1, "n", s.DirectorExample(2, "inner")),
        ),
        ("no inner", lambda: s.DirectorExampleNested(1, "n", None)),
    ],
    "DirectorExampleWeakPtr": [
        (
            "to an object C++ owns",
            lambda: s.DirectorExampleWeakPtr(s.DirectorExample(1, "w")),
        ),
        ("empty", lambda: s.DirectorExampleWeakPtr(None)),
    ],
    "Exception": [("message", lambda: s.Exception("a message"))],
    "FileReferenceSample": [
        ("a file", lambda: s.FileReferenceSample(os.path.abspath(text_file())))
    ],
    "GenericObjectA": [("1", lambda: s.GenericObjectA(1))],
    "GenericObjectB": [
        ("of an A", lambda: s.GenericObjectB(s.GenericObjectA(1))),
        ("empty", lambda: s.GenericObjectB(None)),
    ],
    "GenericObjectB2": [("of an A", lambda: s.GenericObjectB2(s.GenericObjectA(1)))],
    "GenericObjectC": [
        ("of an A", lambda: s.GenericObjectC(s.GenericObjectA(1))),
        ("empty", lambda: s.GenericObjectC(None)),
    ],
    "MemoryRasterSample": [
        ("4x5 ramp", memory_raster),
        ("1x1", lambda: memory_raster(1, 1)),
        ("filled", lambda: s.MemoryRasterSample(3, 3, 7)),
    ],
    "MultiBaseExample": [
        ("with a camera", lambda: s.MultiBaseExample(s.SimpleCameraLike(1.0, 2))),
        ("no camera", lambda: s.MultiBaseExample(None)),
    ],
    "PairSample_double_int": [("1.5, 2", lambda: s.PairSample_double_int(1.5, 2))],
    "PairSample_string_double": [
        ("x, 2.5", lambda: s.PairSample_string_double("x", 2.5))
    ],
    "SimpleCameraLike": [("2 bands", lambda: s.SimpleCameraLike(1.0, 2))],
    "SubRasterSample": [
        ("of a 4x5", lambda: s.SubRasterSample(memory_raster(), 1, 1, 2, 3))
    ],
    "TwoPrintableSample": [("2.5", lambda: s.TwoPrintableSample(2.5))],
    "VirtualDiamondExample": [
        ("with a diamond", lambda: s.VirtualDiamondExample(s.Diamond("d", 1.0, 2.0))),
        ("empty", lambda: s.VirtualDiamondExample(None)),
    ],
    "rational_int": [("3/4", lambda: s.rational_int(3, 4))],
}

# Files in the test data that end in .xml and aren't archives of one object
# (factory.py reads every golden/*.xml it can as an object).
NOT_ARCHIVE = ()
