"""The C++ SDK helpers (skeleton/sdk.py, python -m skeleton) and package data
(skeleton/package_data.py); framework_prototype_plan.md P10."""

import subprocess
import sys

import pytest

import skeleton
from skeleton import (
    DATA_DIR_ENV,
    data_path,
    get_cmake_dir,
    get_include,
    get_library_dir,
)


def _sdk_or_skip(f):
    """The autotools build and a build without the SDK raise; that is what
    they should do, so the test checks the message there."""
    try:
        return f()
    except RuntimeError as e:
        assert "No skeleton" in str(e) and "SDK" in str(e)
        pytest.skip(f"no SDK in this install: {e}")


def test_cmake_dir():
    d = _sdk_or_skip(get_cmake_dir)
    assert (d / "skeletonConfig.cmake").exists()
    assert (d / "skeletonConfigVersion.cmake").exists()


def test_include():
    d = _sdk_or_skip(get_include)
    assert (d / "skeleton" / "generic_object.h").exists()


def test_library_dir():
    d = _sdk_or_skip(get_library_dir)
    assert (d / "libskeleton.so").exists()


def test_main():
    r = subprocess.run(
        [sys.executable, "-m", "skeleton", "--cmakedir"],
        capture_output=True,
        text=True,
        check=False,
    )
    try:
        expect = str(get_cmake_dir())
    except RuntimeError:
        assert r.returncode == 1 and "No skeleton" in r.stderr
        return
    assert r.returncode == 0 and r.stdout.strip() == expect


def test_data_path(monkeypatch, tmp_path):
    monkeypatch.delenv(DATA_DIR_ENV, raising=False)
    p = data_path("sample.txt")
    assert "sample_value = 42" in p.read_text()
    assert p.parent.parent.samefile(skeleton.__path__[0])
    (tmp_path / "sample.txt").write_text("sample_value = 1\n")
    monkeypatch.setenv(DATA_DIR_ENV, str(tmp_path))
    assert data_path("sample.txt").read_text() == "sample_value = 1\n"
    with pytest.raises(FileNotFoundError):
        data_path("no_such_file.txt")
