"""Run small programs with this build and with an old release and show how
each ends (from geocal's Phase 10 kit).

Usage: py.sh python $PWD/cmp.py FILE
FILE holds programs separated by lines "#--"; the first line of each is a
comment with its title. Each runs in its own process, after
"import numpy as np; from <BH_PY_PACKAGE> import *", with U set to the test
data directory and 16 GB of address space. The old release is BH_OLD_ENV (a
pixi manifest) with BH_OLD_PYTHONPATH (env.sh); without one, only this
build's column is shown. UNTESTED in the skeleton: it has no old release
(its SWIG bindings are gone); kept for projects that have one.
A program prints what is to be compared on lines starting "OUT ".
Prints per program: title | new: result | old: result, where the result is
"ok" and the OUT text, the last line of the error, CRASH or TIMEOUT.
"""

import os
import pathlib
import signal
import subprocess
import sys

R = os.path.dirname(os.path.abspath(__file__))
W = os.path.join(os.environ.get("BH_WORK", "."), "cmp")
os.makedirs(W, exist_ok=True)
U = os.environ.get("BH_TEST_DATA", "") + "/"
PKG = os.environ.get("BH_PY_PACKAGE", "skeleton")
OLD_ENV = os.environ.get("BH_OLD_ENV", "")
OLD_PYTHONPATH = os.environ.get("BH_OLD_PYTHONPATH", "")
pre = (
    "import resource\nresource.setrlimit(resource.RLIMIT_AS, (16 << 30, 16 << 30))\n"
    f"import numpy as np\nfrom {PKG} import *\nU = {U!r}\n"
)
snips = pathlib.Path(sys.argv[1]).read_text().split("\n#--\n")


def end(cmd, env=None):
    # The command is a wrapper script (pixi run, bash) around python. Killing
    # only the wrapper on a timeout leaves the python running, so each command
    # gets its own process group and the whole group is killed.
    with subprocess.Popen(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        cwd=W,
        env=env,
        start_new_session=True,
    ) as p:
        try:
            sout, serr = p.communicate(timeout=int(os.environ.get("BH_TIMEOUT", "300")))
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.communicate()
            return "TIMEOUT"
    if p.returncode == 0:
        out = [l for l in sout.splitlines() if l.startswith("OUT")]
        return "ok " + " ".join(o[4:] for o in out)[:110]
    if p.returncode < 0 or p.returncode > 128:
        return f"CRASH ({p.returncode})"
    err = [
        l
        for l in serr.splitlines()
        if l
        and not l.startswith((" ", "Traceback", "WARN", "nanobind", "See http"))
        and "RDRND" not in l
        and "CPU random" not in l
    ]
    return (err[-1] if err else f"exit {p.returncode}")[:110]


for s in snips:
    s = s.strip()
    if not s:
        continue
    title = s.splitlines()[0].lstrip("# ")
    code = pre + s
    a = end([sys.executable, "-c", code])
    if OLD_ENV:
        cmd = ["env", "-i", "HOME=" + os.environ.get("HOME", ""), "PATH=/usr/bin:/bin"]
        cmd += ["pixi", "run", "--manifest-path", OLD_ENV]
        cmd += ["env", "PYTHONPATH=" + OLD_PYTHONPATH, "python", "-c", code]
        b = end(cmd)
    else:
        b = "(no old release)"
    print(f"{title[:52]:<52} | new: {a:<60} | old: {b}", flush=True)
