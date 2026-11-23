"""Where the C++ SDK is: the headers, libskeleton and the CMake package, in
the python package skeleton_cxx next to the extension module (the pip and
CMake builds install them there; framework_prototype_plan.md P10). The
pybind11 and nanobind idiom: a downstream CMake build gets skeleton_DIR from
``python -m skeleton --cmakedir`` or ``get_cmake_dir()``.

A build without the SDK (a pip build with only the ``python`` component, or
the autotools build, which installs to a prefix) raises a RuntimeError
saying so."""

from __future__ import annotations

import importlib.util
from pathlib import Path


def _package_dir() -> Path:
    # Found without importing skeleton_cxx, so no extension module is loaded.
    spec = importlib.util.find_spec("skeleton_cxx")
    if spec is None or not spec.submodule_search_locations:
        raise RuntimeError("The python package skeleton_cxx isn't installed")
    return Path(next(iter(spec.submodule_search_locations)))


def _sdk_path(rel: str, check: str, what: str) -> Path:
    d = _package_dir() / rel
    if not (d / check).exists():
        raise RuntimeError(
            f"No skeleton {what} in this install ({d / check} not found): "
            "it was built without the C++ SDK (SKELETON_INSTALL_SDK=OFF, or only "
            "the python component), or by the autotools build, which installs "
            "it under its prefix instead"
        )
    return d


def get_cmake_dir() -> Path:
    """The directory with skeletonConfig.cmake, for skeleton_DIR."""
    return _sdk_path("lib/cmake/skeleton", "skeletonConfig.cmake", "CMake package")


def get_include() -> Path:
    """The include directory (#include "generic_object.h" needs
    <this>/skeleton on the include path, which the CMake package adds)."""
    return _sdk_path("include", "skeleton/skeleton_config.h", "C++ headers")


def get_library_dir() -> Path:
    """The directory with libskeleton.so."""
    return _sdk_path("lib", "libskeleton.so", "library")
