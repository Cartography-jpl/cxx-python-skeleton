"""python -m skeleton --cmakedir | --includedir | --libdir: print where the
C++ SDK is (skeleton/sdk.py)."""

import argparse
import sys

from skeleton.sdk import get_cmake_dir, get_include, get_library_dir


def main() -> None:
    parser = argparse.ArgumentParser(prog="python -m skeleton")
    g = parser.add_mutually_exclusive_group(required=True)
    g.add_argument(
        "--cmakedir", action="store_true", help="The CMake package directory"
    )
    g.add_argument("--includedir", action="store_true", help="The include directory")
    g.add_argument(
        "--libdir", action="store_true", help="The directory with libskeleton.so"
    )
    args = parser.parse_args()
    f = (
        get_cmake_dir
        if args.cmakedir
        else get_include
        if args.includedir
        else get_library_dir
    )
    try:
        print(f())
    except RuntimeError as e:
        print(e, file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
