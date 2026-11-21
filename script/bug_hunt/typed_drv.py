"""Run the typed degenerate-argument probe (typed_one.py) over the bound classes.

Usage:  py.sh python typed_drv.py [class ...]         the ordinary build
        asan.sh python typed_drv.py --asan [class ...]  the sanitizer build
        asan.sh env BH_DROP_ROOT=1 python typed_drv.py --asan
            the same on objects whose parent object is gone (factory.py): a
            crash that the plain run doesn't have is an object that points
            into its parent with nothing keeping the parent alive

One process per class. When a call crashes (or a sanitizer reports), the
call is put on the skip list and the class is run again, so one run lists
every crashing call of a class. Prints one line per class: "ok", or "FAIL"
(or "SLOW": a call ran over its time limit) with the call. The error text
of each failure is in $BH_WORK/typed[_asan]/<class>.err.

The sanitizer run uses small integers only (a huge size is an allocation
failure there, not a defect) and longer time limits.
"""

import concurrent.futures as cf
import importlib
import inspect
import os
import shutil
import subprocess
import sys
import tempfile

b = importlib.import_module(os.environ.get("BH_BINDINGS", "skeleton_cxx._bindings"))

R = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[1:]
ASAN = "--asan" in args
args = [a for a in args if a != "--asan"]
names = args or sorted(
    n
    for n in dir(b)
    if inspect.isclass(getattr(b, n)) and getattr(b, n).__module__ == b.__name__
)
OUT = os.path.join(
    os.environ.get("BH_WORK", "."),
    ("typed_asan" if ASAN else "typed")
    + ("_alone" if os.environ.get("BH_DROP_ROOT") == "1" else ""),
)
os.makedirs(OUT, exist_ok=True)
EXTRA = {"FUZZ_SMALL": "1", "FUZZ_ALARM": "90"} if ASAN else {}
TIMEOUT = 900 if ASAN else 300
JOBS = int(os.environ.get("BH_JOBS", "8" if ASAN else "3"))


def report(err):
    """The part of a crashed process's stderr that says what happened: the
    sanitizer's report and its first frames, or else the end of the text
    without faulthandler's list of extension modules."""
    err = err.split("Extension modules:")[0]
    for mark in ("ERROR: AddressSanitizer", "runtime error:", "ERROR: LeakSanitizer"):
        i = err.find(mark)
        if i >= 0:
            lines = err[max(0, err.rfind("\n", 0, i)) :].splitlines()
            keep = [
                ln[:300]
                for ln in lines
                if "nanobind" not in ln and "site-packages" not in ln
            ]
            return "\n".join(keep[:14])
    return err[-800:]


def run1(n, skip):
    d = tempfile.mkdtemp(prefix="tz_", dir=OUT)
    try:
        p = subprocess.run(
            [sys.executable, R + "/typed_one.py", n, d],
            capture_output=True,
            text=True,
            timeout=TIMEOUT,
            check=False,
            env=dict(
                os.environ,
                OMP_NUM_THREADS="1",
                OPENBLAS_NUM_THREADS="1",
                FUZZ_SKIP="|".join(skip),
                **EXTRA,
            ),
        )
        rc, out, err = p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired as e:
        o = e.stdout or b""
        rc, out, err = (
            "TIMEOUT",
            o.decode(errors="replace") if isinstance(o, bytes) else o,
            "",
        )
    shutil.rmtree(d, ignore_errors=True)
    lines = [
        l for l in out.splitlines() if l.startswith(("CALL", "INST", "DONE", "NCALL"))
    ]
    inst = next((l for l in lines if l.startswith("INST")), "INST ?")
    nc = next((l for l in lines if l.startswith("NCALL")), "")
    last = lines[-1] if lines else ""
    return n, rc, inst, last, report(err), nc


def run(n):
    skip = []
    res = []
    for _ in range(400):
        r = run1(n, skip)
        res.append(r)
        if (r[1] == 0 and r[3] == "DONE") or not r[3].startswith("CALL "):
            break
        skip.append(r[3][5:])
    return n, res


with cf.ThreadPoolExecutor(JOBS) as ex:
    for fut in cf.as_completed([ex.submit(run, n) for n in names]):
        n, res = fut.result()
        for _, rc, inst, last, err, nc in res:
            if rc == 0 and last == "DONE":
                print("ok", n, inst, nc, flush=True)
            else:
                print(
                    "SLOW" if rc == -14 else "FAIL", n, rc, inst, "|", last, flush=True
                )
                with open(os.path.join(OUT, n + ".err"), "a") as fh:
                    fh.write(last + "\n" + err + "\n=====\n")
