#!/usr/bin/env python
"""Fail if class code names Boost.Serialization directly.

    script/check_engine_names.py [--root DIR] [--dirs D1,D2] [--allow FILE]...

Class code reaches the serialization library through the project's macros
(SKELETON_SERIALIZABLE, SKELETON_BASE_OBJECT_NVP, SKELETON_NVP_, ...), so a
change of engine, or of how serialize() bodies are written, is a change to
one layer. This script lists every use of boost::serialization,
boost::archive, BOOST_SERIALIZATION_ or BOOST_CLASS_ in the .h and .cc files
under the directories (comments don't count) outside ALLOWED, the engine
layer, and exits non-zero if there are any. The .sample files are copies of
files checked here and are skipped.

ALLOWED below is the skeleton's list, one line of reason each. geocal and
framework copy the script with their own table, or pass --allow (a path
relative to --root, or just a file name, repeatable) and --dirs.
"""

import argparse
import re
import sys
from pathlib import Path

# File name (or path relative to the root) -> why it names Boost.
ALLOWED = {
    "generic_object.h": "defines the SKELETON_SERIALIZABLE* and EXPORT macros",
    "skeleton_serialize_support.h": "defines SKELETON_NVP, SKELETON_IMPLEMENT and the other macros for .cc files",
    "observer_serialize_support.h": "the Observer/Observable serialization macro (engine layer for observers)",
    "blitz_array_serialize_support.h": "the Blitz array serializers",
    "blitz_array_serialize_support.cc": "the Blitz array serializers",
    "serialize_function.cc": "reads and writes the archives (the polymorphic archive types)",
    "serialize_shared_ptr.h": "fork of Boost's shared_ptr serialization (director objects)",
    "weak_ptr_serialize_support.h": "the weak_ptr two-pass rule",
    "cxx_python_rules_nb.h": "python subclass objects in archives (director serialization)",
    "blitz_array_serialize_support_test.cc": "test that reads and writes archives directly",
    "golden_archive_test.cc": "test that reads archives directly",
    "array_sample_test.cc": "test that reads and writes archives directly (an object loaded in place)",
    "golden_archive_generator.cc": "writes the golden archives directly",
    "value_type.h": "the value types' archive stand-in, tracking and load check (engine layer for value types)",
    "value_type_sample_test.cc": "test that writes archives directly (a value type's bytes against its GenericObject twin's)",
}

PATTERN = re.compile(
    r"boost::serialization|boost::archive|BOOST_SERIALIZATION_|BOOST_CLASS_"
)
SUFFIXES = {".h", ".cc"}


def strip_comments(text):
    """The text with // and /* */ comments blanked (line structure kept)."""

    def blank(m):
        return re.sub(r"[^\n]", " ", m.group(0))

    text = re.sub(r"/\*.*?\*/", blank, text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", blank, text)


def check(root, dirs, allowed):
    bad = []
    for d in dirs:
        for f in sorted((root / d).rglob("*")):
            if f.suffix not in SUFFIXES or not f.is_file():
                continue
            if f.name in allowed or str(f.relative_to(root)) in allowed:
                continue
            for i, line in enumerate(strip_comments(f.read_text()).splitlines(), 1):
                m = PATTERN.search(line)
                if m:
                    bad.append(f"{f.relative_to(root)}:{i}: {m.group(0)}")
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument(
        "--root",
        default=str(Path(__file__).resolve().parent.parent),
        help="the repository (default: the one this script is in)",
    )
    ap.add_argument(
        "--dirs",
        default="lib,cxx_python_rules",
        help="comma separated, relative to root",
    )
    ap.add_argument(
        "--allow",
        action="append",
        default=[],
        help="allowed file (replaces the table at the top of the script when given)",
    )
    args = ap.parse_args()
    allowed = set(args.allow) if args.allow else set(ALLOWED)
    bad = check(Path(args.root), args.dirs.split(","), allowed)
    if bad:
        print("Class code names the serialization engine directly; use the macros")
        print("(or, for engine code, add the file to ALLOWED with a reason):")
        print("\n".join(bad))
        return 1
    print("check_engine_names: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
