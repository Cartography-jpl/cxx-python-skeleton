"""Tests of cxx_python_rules/nanobind/stub_postprocess.py, which finishes the
stub nanobind.stubgen writes (from geocal's Phase 6). The stub is made
again here from the module under test, into a temporary directory."""

from __future__ import annotations

import os
import re
import subprocess
import sys
from pathlib import Path

import pytest

_POSTPROCESS = (
    Path(__file__).resolve().parents[3]
    / "cxx_python_rules"
    / "nanobind"
    / "stub_postprocess.py"
)
if not _POSTPROCESS.exists():
    pytest.skip("no source tree (stub_postprocess.py)", allow_module_level=True)

# A python module that adds a method to a bound class, as a project's
# python package does.
_ADDS = '''
import skeleton_cxx

def _scaled_position(self, scale: float = 2.0) -> list[float]:
    """position_ times scale."""
    return [scale * x for x in self.position_]

skeleton_cxx.ArraySample.scaled_position = _scaled_position
'''


@pytest.fixture(scope="module")
def stub(tmp_path_factory) -> str:
    d = tmp_path_factory.mktemp("stub")
    (d / "stub_adds_for_test.py").write_text(_ADDS)
    env = dict(os.environ)
    env["PYTHONPATH"] = os.pathsep.join([str(d), *sys.path])
    out = d / "_bindings.pyi"
    subprocess.run(
        [sys.executable, "-m", "nanobind.stubgen", "-m", "skeleton_cxx._bindings"]
        + ["-o", str(out), "-q", "-P"],
        check=True,
        env=env,
        cwd=d,
    )
    subprocess.run(
        [sys.executable, str(_POSTPROCESS), "skeleton_cxx._bindings", str(out)]
        + ["skeleton", "stub_adds_for_test"],
        check=True,
        env=env,
        cwd=d,
    )
    return out.read_text()


def class_line(stub: str, name: str) -> str:
    m = re.search(rf"^class {name}\b.*$", stub, re.MULTILINE)
    assert m is not None, name
    return m.group(0)


@pytest.mark.parametrize(
    "name,bases",
    [
        ("CameraLike", ["WithParameterLike"]),
        ("NestedLike", ["WithParameterLike"]),
        ("Diamond", ["RootLike", "NestedLike"]),
        ("TwoPrintableSample", ["OperatorEnumSample", "PairSample_double_int"]),
        ("GenericObjectA", ["GenericObject"]),
    ],
)
def test_cxx_bases(stub, name, bases):
    """The C++ bases nanobind doesn't have (cxx_python_rules_nb::cxx_bases,
    and GenericObject from register_type) are bases in the stub."""
    line = class_line(stub, name)
    for b in bases:
        assert re.search(rf"[(, ]{b}[,)]", line), line


def test_python_added_member(stub):
    """A method python code adds to a bound class is in the stub, with its
    signature (defaults are "...", as in any stub). The annotations here
    are evaluated (no "from __future__ import annotations"): list[float]
    keeps its type argument."""
    assert "def scaled_position(self, scale: float = ...) -> list[float]: ..." in stub


def test_vector_argument_takes_sequence(stub):
    assert "Vector_DirectorExample | Sequence[DirectorExample]" in stub


def test_virtual_property_typed(stub):
    """A property that dispatches through _v_NAME (so a python subclass can
    override it) gets _v_NAME's types, not object (since geocal's step 2
    from nb::sig in the binding, as geocal does, not from
    stub_postprocess.py)."""
    i = stub.index("class CxxPythonRulesSample")
    body = stub[i : stub.index("\nclass ", i + 1)]
    m = re.search(r"def weight\(self(?:, /)?\) -> (\w+)", body)
    assert m is not None and m.group(1) == "float", body
