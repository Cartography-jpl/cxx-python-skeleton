"""Data files installed in the package (skeleton/data/), found through
importlib.resources, with an environment variable to use another directory:
the pattern of framework's input data (its F1 step 13;
framework_prototype_plan.md P10 item 7)."""

from __future__ import annotations

import importlib.resources
import os
from pathlib import Path

DATA_DIR_ENV = "SKELETON_DATA_DIR"


def data_path(name: str) -> Path:
    """The path of the data file name: in $SKELETON_DATA_DIR if that is set,
    else in the installed package. A file installed in the package is a real
    file (pip and CMake install directories, not zips)."""
    d = os.environ.get(DATA_DIR_ENV)
    p = (
        Path(d) / name
        if d
        else Path(str(importlib.resources.files("skeleton") / "data" / name))
    )
    if not p.exists():
        raise FileNotFoundError(f"skeleton data file {name} not found ({p})")
    return p
