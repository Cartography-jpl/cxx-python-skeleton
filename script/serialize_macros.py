#!/usr/bin/env python
# ruff: noqa: UP031 (percent formatting keeps the regular expressions free of doubled braces)
"""Replace Boost.Serialization names in class code with the project's macros.

    script/serialize_macros.py [--dry-run] --prefix SKELETON PATH...

PATH can be files or directories (searched recursively); the C++ files
(.h .hh .hpp .cc .cpp .cxx and the same with .sample or .in appended) are
changed. --prefix is the macro prefix of the project (SKELETON, GEOCAL, FP).

Rewritten:
  the "friend class boost::serialization::access;" line with the
  serialize / save / load declarations that follow it (and a
  BOOST_SERIALIZATION_SPLIT_MEMBER() or <PREFIX>_SPLIT_MEMBER() line):
    serialize only                  -> <PREFIX>_SERIALIZABLE();
    save, load and the split line   -> <PREFIX>_SERIALIZABLE_SPLIT();
    serialize, save and load        -> <PREFIX>_SERIALIZABLE_WITH_SPLIT();
  BOOST_SERIALIZATION_BASE_OBJECT_NVP(X) -> <PREFIX>_BASE_OBJECT_NVP(X)
  boost::serialization::split_member(ar, *this, version)
                                         -> <PREFIX>_SPLIT_SAVE_LOAD(ar, version)

Anything else that names boost::serialization (a friend line followed by
declarations in another shape, base_object, make_nvp used directly, ...)
is left alone and listed at the end, for a person to look at. The macros
have to exist first (lib/generic_object.h and lib/skeleton_serialize_support.h
here, the .sample files for other projects). Written for the skeleton, to be
reused for geocal and framework. Prints one line per changed file and a
summary; --dry-run changes nothing.
"""

import argparse
import re
import sys
from pathlib import Path

SUFFIXES = {".h", ".hh", ".hpp", ".cc", ".cpp", ".cxx"}

FRIEND = r"[ \t]*friend\s+class\s+boost::serialization::access;[ \t]*\n"


def decl(name, const=False):
    c = r"\s+const" if const else ""
    return (
        r"[ \t]*template\s*<\s*class\s+Archive\s*>\s*"
        r"void\s+%s\s*\(\s*Archive\s*&\s*\w*\s*,\s*const\s+unsigned\s+int\s*\w*\s*\)%s\s*;[ \t]*\n"
        % (name, c)
    )


def split_line(prefix):
    return (
        r"[ \t]*(?:BOOST_SERIALIZATION_SPLIT_MEMBER|%s_SPLIT_MEMBER)\(\)\s*;[ \t]*\n"
        % prefix
    )


def block_re(prefix):
    return re.compile(
        r"(?P<indent>[ \t]*)friend\s+class\s+boost::serialization::access;[ \t]*\n"
        r"(?P<ser>%s)?(?P<save>%s)?(?P<load>%s)?(?P<split>%s)?"
        % (
            decl("serialize"),
            decl("save", const=True),
            decl("load"),
            split_line(prefix),
        )
    )


def convert(text, prefix):
    """Return (new text, number of replacements). The definitions of the
    macros this script writes (#define <PREFIX>_SERIALIZABLE and so on, with
    continuation lines) are left alone, since they contain the Boost names
    on purpose."""
    count = 0
    masked = []

    def mask(m):
        masked.append(m.group(0))
        return "\0%d\0" % (len(masked) - 1)

    text = re.sub(
        r"^[ \t]*#[ \t]*define[ \t]+%s_(?:SERIALIZABLE\w*|BASE_OBJECT_NVP|SPLIT_SAVE_LOAD|SPLIT_MEMBER)\b"
        r"(?:[^\n]*\\\n)*[^\n]*" % prefix,
        mask,
        text,
        flags=re.MULTILINE,
    )
    block = block_re(prefix)

    def repl(m):
        nonlocal count
        ser, save, load, split = (m.group(k) for k in ("ser", "save", "load", "split"))
        if ser and not save and not load and not split:
            name = "SERIALIZABLE"
        elif not ser and save and load and split:
            name = "SERIALIZABLE_SPLIT"
        elif ser and save and load and not split:
            name = "SERIALIZABLE_WITH_SPLIT"
        else:
            return m.group(0)
        count += 1
        return "%s%s_%s();\n" % (m.group("indent"), prefix, name)

    text = block.sub(repl, text)
    text, n = re.subn(
        r"\bBOOST_SERIALIZATION_BASE_OBJECT_NVP\s*\(",
        prefix + "_BASE_OBJECT_NVP(",
        text,
    )
    count += n
    text, n = re.subn(
        r"\bboost::serialization::split_member\s*\(\s*(\w+)\s*,\s*\*this\s*,\s*(\w+)\s*\)",
        r"%s_SPLIT_SAVE_LOAD(\1, \2)" % prefix,
        text,
    )
    count += n
    text = re.sub("\0(\\d+)\0", lambda m: masked[int(m.group(1))], text)
    return text, count


LEFT = re.compile(r"boost::serialization::\w+|BOOST_SERIALIZATION_\w+")


def source_files(paths):
    for p in map(Path, paths):
        files = [p] if p.is_file() else sorted(p.rglob("*"))
        for f in files:
            if not f.is_file():
                continue
            name = f.name
            for ext in (".sample", ".in"):
                name = name.removesuffix(ext)
            if Path(name).suffix in SUFFIXES:
                yield f


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument(
        "--prefix", required=True, help="macro prefix: SKELETON, GEOCAL, FP"
    )
    ap.add_argument("paths", nargs="+")
    args = ap.parse_args()
    changed = total = 0
    left = []
    for f in source_files(args.paths):
        text = f.read_text()
        new, n = convert(text, args.prefix)
        if n:
            changed += 1
            total += n
            print(f"{f}: {n} change(s)")
            if not args.dry_run:
                f.write_text(new)
        for i, line in enumerate(new.splitlines(), 1):
            code = line.split("//")[0]
            for m in LEFT.finditer(code):
                left.append(f"{f}:{i}: {m.group(0)}")
    print(
        f"{total} change(s) in {changed} file(s)"
        + (" (dry run)" if args.dry_run else "")
    )
    if left:
        print("Left alone, for a person to look at:")
        print("\n".join(left))
    return 0


if __name__ == "__main__":
    sys.exit(main())
