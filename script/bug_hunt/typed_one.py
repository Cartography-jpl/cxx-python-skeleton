# Typed degenerate-argument probe of one bound class (from geocal's Phase 10
# kit; run by typed_drv.py). The module comes from BH_BINDINGS (env.sh).
# Each method, constructor and static function is called with arguments of
# the types its nanobind signature names: first all "ordinary" values, then
# one argument at a time replaced by a degenerate value (0, -1, huge, NaN,
# empty array, a default constructed object, ...). The object is a real one
# (from factory.py), made again for each method. Prints the call
# before making it, so the last line before a crash names it.
import faulthandler
import inspect
import itertools
import os
import resource
import signal
import sys
import warnings

warnings.simplefilter("ignore")
faulthandler.enable()
if not os.environ.get("NOLIMIT"):
    resource.setrlimit(resource.RLIMIT_AS, (16 << 30, 16 << 30))
import importlib

import numpy as np

b = importlib.import_module(os.environ.get("BH_BINDINGS", "skeleton_cxx._bindings"))
BPREFIX = b.__name__ + "."

R = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, R)
import factory

name, work = sys.argv[1:3]
cls = getattr(b, name)
SKIP = {x for x in os.environ.get("FUZZ_SKIP", "").split("|") if x}
os.chdir(work)
BaseExc = BaseException


def bases(c):
    r = set()
    for k in c.__mro__:
        r.add(k.__name__)
        for x in getattr(k, "_cxx_bases", ()):
            r.add(x)
            if hasattr(b, x):
                r |= bases(getattr(b, x))
    return r


_real = {}


def real(n):
    """A real object of class n (exactly), or None."""
    if n not in _real:
        r = factory.instances(n, 1)
        _real[n] = r[0][1] if r else None
    return _real[n]


def fresh(n):
    _real.pop(n, None)
    return real(n)


ALLCLS = sorted(n for n in dir(b) if inspect.isclass(getattr(b, n)))
_bases = {n: bases(getattr(b, n)) for n in ALLCLS}
_by = {}
DEG = {}


def objs_of(tn):
    """(ordinary, [degenerate...]) objects usable for a parameter of class tn."""
    if tn not in _by:
        good = None
        deg = []
        cands = [n for n in ALLCLS if tn in _bases[n]]
        cands.sort(key=lambda n: (n != tn, n))
        for n in cands:
            if good is None:
                o = real(n)
                if o is not None:
                    good = o
            if len(deg) < 2:
                try:
                    deg.append(getattr(b, n)())
                except BaseExc:
                    pass
            if good is not None and len(deg) >= 2:
                break
        if good is None and deg:
            good = deg[0]
        _by[tn] = (good, deg)
    return _by[tn]


ARR = {
    1: lambda: np.ones(3),
    2: lambda: np.ones((3, 3)),
    3: lambda: np.ones((3, 3, 3)),
    4: lambda: np.ones((2, 2, 2, 2)),
}


def arr_deg(rank):
    return [
        np.zeros((0,) * rank),
        np.full((3,) * rank, np.nan),
        np.ones((1,) * rank),
        np.full((2,) + (5,) * (rank - 1), 1e300),
        np.full((3,) * rank, -1.0),
    ]


def values(t):
    """(list of ordinary alternatives, list of degenerate values) for annotation t."""
    t = t.strip()
    opt = False
    if t.endswith("| None"):
        t = t[:-6].strip()
        opt = True
    if t == "int":
        r = (
            [1],
            [0, -1, 5, 1000]
            if os.environ.get("FUZZ_SMALL")
            else [0, -1, 5, 1000000, 2**31 - 1, -(2**31)],
        )
    elif t == "float":
        r = ([1.0], [0.0, -1.0, float("nan"), float("inf"), 1e300, 1e-300])
    elif t == "bool":
        r = ([True], [False])
    elif t == "str":
        r = (["x"], ["", "no_such_dir/no_such_file.img", "y" * 3000])
    elif "ArrayLike" in t or "NDArray" in t or "ndarray" in t:
        r = (
            [ARR[1](), ARR[2](), ARR[3](), ARR[4]()],
            None,
        )  # degenerates by rank, later
    elif t.startswith("collections.abc.Sequence[float]"):
        r = ([[1.0, 2.0, 3.0]], [[], [float("nan")], [1.0] * 1000])
    elif t.startswith("collections.abc.Sequence[int]"):
        r = ([[1, 2, 3]], [[], [-1], [0] * 1000])
    elif t.startswith("collections.abc.Sequence[str]"):
        r = ([["x", "y"]], [[], [""]])
    elif t.startswith("collections.abc.Sequence[bool]"):
        r = ([[True, False, True]], [[], [True] * 100])
    elif t.startswith(BPREFIX):
        tn = t[len(BPREFIX) :]
        if "." in tn:  # an enum nested in a class
            try:
                e = eval("b." + tn)
                mem = [
                    getattr(e, m)
                    for m in dir(e)
                    if not m.startswith("_") and isinstance(getattr(e, m), e)
                ]
                r = (mem[:1] or [0], mem[1:3])
            except BaseExc:
                r = ([0], [])
        elif hasattr(b, tn) and inspect.isclass(getattr(b, tn)):
            good, deg = objs_of(tn)
            r = ([good], [d for d in deg if d is not good])
            for d in r[1]:
                DEG[id(d)] = d
        else:
            r = ([None], [])
    else:
        r = ([None, 1, "x", (1, 2)], [])
    if opt and r[1] is not None:
        r = (r[0], r[1] + [None])
    return r


def split_sig(s):
    body = s[s.index("(") + 1 : s.rindex(")")]
    depth = 0
    cur = ""
    parts = []
    for ch in body:
        if ch in "[(":
            depth += 1
        if ch in "])":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        parts.append(cur)
    ts = []
    for p in parts:
        p = p.strip()
        if p in ("self", "/", "*") or p.startswith("*"):
            continue
        if ":" not in p:
            continue
        ts.append(p.split(":", 1)[1].rsplit(" = ", 1)[0].strip())
    return ts


def short(v):
    if isinstance(v, np.ndarray):
        return "arr{}{}".format(
            v.shape, "nan" if v.size and np.isnan(v.flat[0]) else ""
        )
    if isinstance(v, (int, float, bool, str, type(None), list)):
        return repr(v)[:24]
    return type(v).__name__ + ("@default" if id(v) in DEG else "@")


ncall = 0
ALARM = int(os.environ.get("FUZZ_ALARM", "20"))


def call(desc, f, args):
    global ncall
    key = desc + " " + ",".join(short(a) for a in args)
    if key in SKIP:
        return "skip"
    print("CALL", key, flush=True)
    ncall += 1
    signal.alarm(ALARM)
    try:
        f(*args)
        signal.alarm(0)
        return "ok"
    except TypeError:
        signal.alarm(0)
        return "type"
    except BaseExc as e:
        signal.alarm(0)
        if isinstance(e, (KeyboardInterrupt, SystemExit)):
            raise
        return "exc"


def probe(desc, getf, sigs):
    for si, s in enumerate(sigs):
        try:
            ts = split_sig(s[0])
        except BaseExc:
            continue
        vs = [values(t) for t in ts]
        d = f"{desc}#{si}"
        # ordinary call: choose among alternatives (array ranks) the first not a TypeError
        base = None
        combos = itertools.islice(itertools.product(*[v[0] for v in vs]), 64)
        for c in combos:
            f = getf()
            if f is None:
                return
            r = call(d, f, list(c))
            if r != "type":
                base = list(c)
                break
        if base is None:
            base = [v[0][0] for v in vs]
        for i, v in enumerate(vs):
            deg = v[1]
            if deg is None:
                deg = arr_deg(base[i].ndim)
            for x in deg:
                f = getf()
                if f is None:
                    return
                a = list(base)
                a[i] = x
                call(d, f, a)


SKIPN = {
    "__new__",
    "__del__",
    "__class__",
    "__init_subclass__",
    "__subclasshook__",
    "__reduce__",
    "__reduce_ex__",
    "__getstate__",
    "__setstate__",
    "__dir__",
    "__sizeof__",
    "__format__",
    "__getattribute__",
    "__setattr__",
    "__delattr__",
    "__doc__",
    "__module__",
    "__dict__",
    "__weakref__",
}
sigs = getattr(inspect.getattr_static(cls, "__init__", None), "__nb_signature__", None)
if sigs:
    probe(name + ".__init__", lambda: cls, sigs)
inst = fresh(name)
print("INST", 0 if inst is None else 1, flush=True)
for mname in sorted(cls.__dict__):
    if mname in SKIPN or mname == "__init__":
        continue
    raw = inspect.getattr_static(cls, mname)
    tn = type(raw).__name__
    if tn == "nb_func" or isinstance(raw, staticmethod):
        f0 = getattr(cls, mname)
        sigs = getattr(f0, "__nb_signature__", None)
        if sigs:
            probe(name + "." + mname + "[static]", lambda f0=f0: f0, sigs)
    elif tn == "nb_method":
        if inst is None:
            continue
        sigs = getattr(raw, "__nb_signature__", None)
        if not sigs:
            continue
        o = fresh(name)
        probe(
            name + "." + mname,
            lambda o=o, mname=mname: getattr(o, mname) if o is not None else None,
            sigs,
        )
    elif isinstance(raw, property):
        if inst is None or raw.fset is None:
            continue
        sigs = getattr(raw.fset, "__nb_signature__", None)
        if not sigs:
            continue
        o = fresh(name)

        def setter(v, o=o, mname=mname):
            setattr(o, mname, v)
            str(o)

        probe(
            name + "." + mname + "[set]",
            lambda o=o, setter=setter: setter if o is not None else None,
            sigs,
        )
print("NCALL", ncall, flush=True)
print("DONE", flush=True)
