# SYNOPSIS
#
#   AC_NANOBIND([required])
#
# DESCRIPTION
#
#   Find nanobind (https://nanobind.readthedocs.io) through the configured
#   python (run AFIDS_PYTHON or AC_PYTHON_DEVEL first). nanobind has no
#   library to link to; an extension module compiles its source
#   (nb_combined.cpp) once, see cxx_python_rules/nanobind/nanobind.am. Sets
#
#     NANOBIND_CPPFLAGS  -isystem for nanobind's include directory and
#                        its bundled robin_map
#     NANOBIND_SRCDIR    directory with nb_combined.cpp
#     NANOBIND_VERSION
#
#   and the conditional HAVE_NANOBIND. With "required", it is an error if
#   nanobind can't be imported.
#
#   --with-python-stable-abi=DIR compiles nanobind and the extension module
#   for python's stable ABI (abi3): against the python headers found in DIR
#   (a python prefix, such as a conda/pixi environment of the oldest python
#   to support, or its include/pythonX.Y directory), with Py_LIMITED_API set
#   to that version, so the module imports in that python and every newer one.
#   (Compiled against newer headers, it fails to import in older pythons.)
#   Sets
#
#     NB_PYTHON_CPPFLAGS    the python flags for nanobind and the module:
#                           PYTHON_CPPFLAGS, or the stable ABI ones
#     NB_STABLE_ABI_PYTAG   the oldest python as a wheel tag (cp313), or empty
#
#   and the conditional NB_STABLE_ABI.

AC_DEFUN([AC_NANOBIND],
[
AC_MSG_CHECKING([for nanobind])
have_nanobind=no
NANOBIND_CPPFLAGS=""
NANOBIND_SRCDIR=""
NANOBIND_VERSION=""
if test -n "$PYTHON"; then
  nb_inc=`$PYTHON -c "import nanobind; print(nanobind.include_dir())" 2>/dev/null`
  nb_src=`$PYTHON -c "import nanobind; print(nanobind.source_dir())" 2>/dev/null`
  NANOBIND_VERSION=`$PYTHON -c "import nanobind; print(nanobind.__version__)" 2>/dev/null`
  if test -n "$nb_inc" -a -f "$nb_src/nb_combined.cpp"; then
    have_nanobind=yes
    NANOBIND_CPPFLAGS="-isystem $nb_inc -isystem $nb_src/../ext/robin_map/include"
    NANOBIND_SRCDIR="$nb_src"
  fi
fi
AC_MSG_RESULT([$have_nanobind $NANOBIND_VERSION])
if test "$have_nanobind" != "yes" -a "$1" = "required"; then
  AC_MSG_ERROR([nanobind is required (pip or conda install nanobind for $PYTHON)])
fi
AC_ARG_WITH([python-stable-abi],
  [AS_HELP_STRING([--with-python-stable-abi=DIR],
    [compile the nanobind module for python's stable ABI (abi3), against the python headers in DIR (the oldest python to support)])],
  [], [with_python_stable_abi=no])
NB_PYTHON_CPPFLAGS='$(PYTHON_CPPFLAGS)'
NB_STABLE_ABI_PYTAG=""
if test "$with_python_stable_abi" != "no"; then
  AC_MSG_CHECKING([for the python headers of the stable ABI])
  nb_abi_inc=""
  for d in "$with_python_stable_abi" "$with_python_stable_abi"/include/python3.* "$with_python_stable_abi"/.pixi/envs/default/include/python3.*; do
    if test -f "$d/Python.h" -a -f "$d/patchlevel.h"; then
      nb_abi_inc=$d
      break
    fi
  done
  if test -z "$nb_abi_inc"; then
    AC_MSG_ERROR([no Python.h found in $with_python_stable_abi (give a python prefix or its include/pythonX.Y)])
  fi
  # (No literal "#" here: it starts an m4 comment, which m4 doesn't expand.)
  nb_abi_major=`awk '$[]2 == "PY_MAJOR_VERSION" {print $[]3}' "$nb_abi_inc/patchlevel.h"`
  nb_abi_minor=`awk '$[]2 == "PY_MINOR_VERSION" {print $[]3}' "$nb_abi_inc/patchlevel.h"`
  if test -z "$nb_abi_major" -o -z "$nb_abi_minor"; then
    AC_MSG_ERROR([can't read the python version from $nb_abi_inc/patchlevel.h])
  fi
  if test "$nb_abi_major" -ne 3 -o "$nb_abi_minor" -lt 12; then
    AC_MSG_ERROR([nanobind's stable ABI needs python 3.12 or later, $nb_abi_inc is $nb_abi_major.$nb_abi_minor])
  fi
  nb_abi_hex=`printf '0x%02X%02X0000' "$nb_abi_major" "$nb_abi_minor"`
  NB_PYTHON_CPPFLAGS="-I$nb_abi_inc -DPy_LIMITED_API=$nb_abi_hex"
  NB_STABLE_ABI_PYTAG="cp$nb_abi_major$nb_abi_minor"
  AC_MSG_RESULT([$nb_abi_inc, python $nb_abi_major.$nb_abi_minor])
fi
AC_SUBST([NB_PYTHON_CPPFLAGS])
AC_SUBST([NB_STABLE_ABI_PYTAG])
AM_CONDITIONAL([NB_STABLE_ABI], [test -n "$NB_STABLE_ABI_PYTAG"])
AC_SUBST([NANOBIND_CPPFLAGS])
AC_SUBST([NANOBIND_SRCDIR])
AC_SUBST([NANOBIND_VERSION])
AM_CONDITIONAL([HAVE_NANOBIND], [test "$have_nanobind" = "yes"])
])
