"""Real objects of the bound classes, for the probes (from geocal's Phase 10
kit). Nothing here names the project: the module names come from env.sh
(BH_BINDINGS, BH_PY_PACKAGE) and the objects from factory_table.py.

An object comes from one of four places:
* an archive: every golden/*.xml in the test data that reads as an object;
* factory_table.BUILD: constructor calls, more than one where a class has
  modes;
* a default constructor;
* another object: what one of the above gives through a property or a
  method without arguments (a raster's full raster, a camera of a
  container), one level deep.

instances(name) returns [(label, object), ...] of objects whose class is
exactly that class. Each call makes new objects, so a probe may change
them. Run in a scratch directory: a class may write files.

BH_DROP_ROOT=1: an object that came from another object is returned after
that other object is dropped and the garbage collected. A crash then that
the ordinary run doesn't have is an object that points into its parent
with nothing keeping the parent alive (geocal findings 1 and 2).

factory.py --list prints, for each bound class, how many objects it has
and from where, and the classes with none (a probe skips those: say so).
"""

import builtins
import gc
import glob
import importlib
import inspect
import os
import sys

BaseExc = builtins.BaseException
b = importlib.import_module(os.environ.get("BH_BINDINGS", "skeleton_cxx._bindings"))
importlib.import_module(os.environ.get("BH_PY_PACKAGE", "skeleton"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import factory_table  # noqa: E402

U = os.environ.get("BH_TEST_DATA", "")
DROP_ROOT = os.environ.get("BH_DROP_ROOT") == "1"


def bound_classes():
    """{name: class} of the classes the bindings module defines."""
    return {
        n: c
        for n, c in vars(b).items()
        if inspect.isclass(c)
        and c.__module__ == b.__name__
        and not issubclass(c, BaseException)
        and not n.startswith("_")
    }


def read_archive(f):
    return b.serialize_read_generic(f)


def roots():
    """[(label, class name or None, function)]: the objects that don't come
    from another object (the class of an archive is known once read)."""
    r = []
    for f in sorted(glob.glob(os.path.join(U, "golden", "*.xml"))):
        if os.path.basename(f) not in factory_table.NOT_ARCHIVE:
            r.append(
                ("archive:" + os.path.relpath(f, U), None, lambda f=f: read_archive(f))
            )
    for n, lst in sorted(factory_table.BUILD.items()):
        for lab, fn in lst:
            r.append((f"build:{n}:{lab}", n, fn))
    for n, c in sorted(bound_classes().items()):
        r.append((f"default:{n}", n, c))
    return r


def class_name(o):
    """The bound class o counts as: its own, or for a python subclass
    defined in factory_table.py (how an abstract class gets an object), the
    bound class it derives from."""
    t = type(o)
    if t.__module__ == "factory_table":
        t = next((c for c in t.__mro__ if c.__module__ == b.__name__), t)
    return t.__name__


def children(o):
    """[(name, value)]: the bound objects o gives through a property or a
    method without arguments."""
    res = []
    cls = type(o)
    for name in dir(cls):
        if name.startswith("_"):
            continue
        raw = inspect.getattr_static(cls, name, None)
        try:
            if isinstance(raw, property):
                v = getattr(o, name)
            elif type(raw).__name__ == "nb_method":
                sigs = getattr(raw, "__nb_signature__", ())
                if not any(s[0].split("(", 1)[1].startswith("self)") for s in sigs):
                    continue
                v = getattr(o, name)()
            else:
                continue
        except BaseExc:
            continue
        if type(v).__module__ == b.__name__:
            res.append((name, v))
    return res


_index = None


def index():
    """{class name: [(root label, child name or None)]}, found once."""
    global _index
    if _index is None:
        _index = {}
        for lab, _, fn in roots():
            try:
                o = fn()
            except BaseExc:
                continue
            _index.setdefault(class_name(o), []).append((lab, None))
            for cname, v in children(o):
                _index.setdefault(class_name(v), []).append((lab, cname))
            del o
    return _index


# The objects children came from, kept alive (except with BH_DROP_ROOT=1),
# so a crash only in the BH_DROP_ROOT run is an object that needs its
# parent and doesn't keep it.
_parents = []


def _make(lab, cname):
    fn = next(f for l2, _, f in roots() if l2 == lab)
    o = fn()
    if cname is None:
        return o
    v = dict(children(o))[cname]
    if DROP_ROOT:
        del o
        gc.collect()
    else:
        _parents.append(o)
    return v


def instances(name, n=None):
    """[(label, object)] of class exactly name (or a python subclass of it
    from factory_table.py); at most n of them."""
    res = []
    for lab, cname in index().get(name, []):
        if n is not None and len(res) >= n:
            break
        try:
            o = _make(lab, cname)
        except BaseExc:
            continue
        if class_name(o) == name:
            res.append((lab + ("" if cname is None else "." + cname), o))
    return res


def instance(name):
    r = instances(name, 1)
    return r[0][1] if r else None


if __name__ == "__main__" and "--list" in sys.argv:
    idx = index()
    none = []
    for n in sorted(bound_classes()):
        src = idx.get(n, [])
        if src:
            print(
                f"{n}: {len(src)} ({', '.join(sorted({lab.split(':')[0] + ('.child' if c else '') for lab, c in src}))})"
            )
        else:
            none.append(n)
    print("no object:", " ".join(none) or "(none)")
