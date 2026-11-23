#=================================================================
# A few things that are common to all our configure files.

AC_DEFUN([SKELETON_COMMON],[
AC_REQUIRE([AC_CONFIG_AUX_DIR_DEFAULT])
# Hoisted: AM_INIT_AUTOMAKE below expands it, and LT_INIT requires it
# (else autoconf warns "AC_PROG_AWK was expanded before it was required").
AC_REQUIRE([AC_PROG_AWK])
 AC_REQUIRE([AC_PROG_CC])
# For some bizarre reason, this doesn't fail if there isn't a C++ compiler.
# This seems to be a bug, which had some discussion on the forums a while back
# (see http://lists.gnu.org/archive/html/bug-autoconf/2010-05/msg00001.html),
# but apparently hasn't been fixed. We work around this by checking if
# the CXX program is actually on the system.
AC_REQUIRE([AC_PROG_CXX])
# First check for CXX directly, in case the file path was given
if test -f "$CXX" && test -x "$CXX"; then
    HAVE_CXX=yes
else
   # Then check on path
   AC_CHECK_PROG(HAVE_CXX, $CXX, yes, no)
fi
if test "$HAVE_CXX" = "no"; then
   AC_MSG_ERROR([Could not find a c++ compiler]);
fi

# We need to have csh to run things like vicarb
#AC_CHECK_PROG(HAVE_CSH, csh, yes, no)
#if test "$HAVE_CSH" = "no"; then
#   AC_MSG_ERROR([Could not find csh, which is required for programs such as vicar]);
#fi

# We use a few GNU make specific things, so make sure we have gnu make
AX_CHECK_GNU_MAKE()
if test "$_cv_gnu_make_command" = "" ; then
   AC_MSG_ERROR([Could not find a gnu version of make]);
fi

AC_COPYRIGHT(
[Copyright 2019, California Institute of Technology. 
ALL RIGHTS RESERVED. U.S. Government Sponsorship acknowledged.])
# The obscure looking tar-pax here sets automake to allow file names longer
# than 99 characters to be included in the dist tar. See
# http://noisebleed.blogetery.com/2010/02/27/tar-file-name-is-too-long-max-99/#howtofixit
AM_INIT_AUTOMAKE([tar-pax])
AM_MAINTAINER_MODE
LT_INIT
# Don't need these yet
AC_PROG_CXX
# AC_PROG_LN_S
# AC_COPY_DIR

AC_PREFIX_DEFAULT([`pwd`/install])
AC_PROG_CC

AM_PROG_CC_C_O
AC_ENABLE_DEBUG
# Warnings for debug builds (the development builds). conda's
# DEBUG_CXXFLAGS already has -Wall -Wextra; this covers the other cases
# and adds -Wdeprecated. Third party headers are -isystem, so their
# warnings don't show.
if test "x$enable_debug" = "xyes" && test "x$GXX" = "xyes"; then
  CXXFLAGS="$CXXFLAGS -Wall -Wextra -Wdeprecated"
fi

#=================================================================
# Require C++23 (gcc >= 14, the minimum compiler tested). Use -std=c++23,
# not gnu++23: nothing here needs the GNU extensions, and the strict mode
# catches nonportable code. nanobind needs at least C++17. Library
# features newer than gcc 14 (range formatting, gcc 15) aren't used;
# std::mdspan (gcc 16) only through md, below.
#=================================================================

AX_CXX_COMPILE_STDCXX([23], [noext], [mandatory])

#=================================================================
# md (cxx_python_rules_mdspan.h) is std::mdspan if the compiler has it
# in this mode (gcc 16), else the Kokkos mdspan package.
# --without-std-mdspan takes Kokkos anyway. The choice is recorded in the
# installed skeleton_config.h (CXX_PYTHON_RULES_STD_MDSPAN), so programs
# built against the library use the same md.
#=================================================================

AC_ARG_WITH([std-mdspan],
  [AS_HELP_STRING([--without-std-mdspan],
    [use the Kokkos mdspan package for md even where the standard library has std::mdspan])],
  [], [with_std_mdspan=check])
skeleton_std_mdspan=no
if test "x$with_std_mdspan" != "xno"; then
  AC_LANG_PUSH([C++])
  AC_MSG_CHECKING([for std::mdspan])
  AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[#include <version>
#ifndef __cpp_lib_mdspan
#error no std::mdspan
#endif
#include <mdspan>
#include <cstddef>]],
    [[int a[6] = {}; std::mdspan<int, std::dextents<std::size_t, 2>> m(a, 2, 3); return m[1, 2];]])],
    [skeleton_std_mdspan=yes])
  AC_MSG_RESULT([$skeleton_std_mdspan])
  AC_LANG_POP([C++])
  if test "x$with_std_mdspan" = "xyes" && test "x$skeleton_std_mdspan" = "xno"; then
    AC_MSG_ERROR([--with-std-mdspan, but $CXX has no std::mdspan])
  fi
fi
if test "x$skeleton_std_mdspan" = "xyes"; then
  skeleton_no_std_mdspan=
  skeleton_mdspan="std::mdspan"
else
  skeleton_no_std_mdspan="// "
  skeleton_mdspan="Kokkos mdspan"
fi
# Comments out CXX_PYTHON_RULES_STD_MDSPAN in lib/skeleton_config.h.
AC_SUBST([skeleton_no_std_mdspan])

#=================================================================
# std::stacktrace, used by Exception::stacktrace(). Try to link a
# program that uses it, first with nothing extra and then with
# -lstdc++exp (gcc 14 and later have it there). If one links, define
# SKELETON_HAVE_STD_STACKTRACE (private skeleton_build_config.h) and
# substitute the library as STACKTRACE_LIBS. Otherwise (libc++, so macOS
# for now) the code uses Boost.Stacktrace, which has addresses and
# exported names but no file and line. --without-std-stacktrace forces
# that, so it can be built and tested on linux.
#
# libstdc++exp.a is static and exports its __glibcxx_backtrace_*
# functions from whatever links it; two libraries built by different gcc
# versions and loaded into one python would then share the first copy.
# -Wl,--exclude-libs,libstdc++exp.a stops the export, when the linker
# accepts it.
#=================================================================

AC_ARG_WITH([std-stacktrace],
  [AS_HELP_STRING([--without-std-stacktrace],
    [use Boost.Stacktrace for Exception::stacktrace() even if std::stacktrace works])],
  [], [with_std_stacktrace=yes])
skeleton_stacktrace=Boost.Stacktrace
STACKTRACE_LIBS=
if test "x$with_std_stacktrace" != xno; then
  AC_LANG_PUSH([C++])
  skeleton_save_LIBS=$LIBS
  AC_MSG_CHECKING([for std::stacktrace])
  skeleton_stacktrace_found=no
  for skeleton_lib in "" "-lstdc++exp"; do
    LIBS="$skeleton_save_LIBS $skeleton_lib"
    AC_LINK_IFELSE([AC_LANG_PROGRAM([[#include <stacktrace>
#include <string>]], [[return std::to_string(std::stacktrace::current()).empty();]])],
      [skeleton_stacktrace_found=yes; STACKTRACE_LIBS=$skeleton_lib; break])
  done
  AC_MSG_RESULT([$skeleton_stacktrace_found${STACKTRACE_LIBS:+ (with $STACKTRACE_LIBS)}])
  if test "x$skeleton_stacktrace_found" = xyes; then
    skeleton_stacktrace=std::stacktrace
    AC_DEFINE([SKELETON_HAVE_STD_STACKTRACE], [1],
      [Define to 1 if Exception::stacktrace() uses std::stacktrace])
    if test "x$STACKTRACE_LIBS" = "x-lstdc++exp"; then
      AC_MSG_CHECKING([whether the linker accepts --exclude-libs for libstdc++exp.a])
      LIBS="$skeleton_save_LIBS $STACKTRACE_LIBS -Wl,--exclude-libs,libstdc++exp.a"
      AC_LINK_IFELSE([AC_LANG_PROGRAM([[#include <stacktrace>
#include <string>]], [[return std::to_string(std::stacktrace::current()).empty();]])],
        [AC_MSG_RESULT([yes])
         STACKTRACE_LIBS="$STACKTRACE_LIBS -Wl,--exclude-libs,libstdc++exp.a"],
        [AC_MSG_RESULT([no])])
    fi
  fi
  LIBS=$skeleton_save_LIBS
  AC_LANG_POP([C++])
fi
AC_SUBST([STACKTRACE_LIBS])

#=================================================================
# C++ Threading requires pthread sometimes
#=================================================================

AX_PTHREAD()
CXXFLAGS="$CXXFLAGS $PTHREAD_CFLAGS"

#=================================================================
# Test if we are using GCC compiler. Some flags get set in the 
# Makefile that should only be set for GCC.
#=================================================================

AM_CONDITIONAL([HAVE_GCC], [test "$GCC" = yes])

#=================================================================
# Warnings for the project's own code (AM_CXXFLAGS in common.am: the
# library, its tests and the python bindings; nanobind's own source has
# its own flags in nanobind.am, and third-party headers are -isystem).
# Each flag is only used if the compiler takes it. The code is clean with
# all of them (gcc 14, gcc 15, clang 22).
# --enable-werror makes warnings errors; it is off by default, so a new
# compiler's new warnings don't break builds for users.
#=================================================================

AC_LANG_PUSH([C++])
SKELETON_WARN_CXXFLAGS=""
# -Wduplicated-cond, -Wduplicated-branches and -Wlogical-op are gcc only
# (the check below drops them for clang).
# -Wextra-semi is left out: the X(...); style of using the Boost
# serialization macros (SKELETON_EXPORT_KEY(Foo);) gives a warning per use.
# -Wnull-dereference is left out: in optimized builds gcc reports false
# positives inside libstdc++'s shared_ptr (weak_ptr::lock).
for skeleton_flag in -Wall -Wextra -Wpedantic -Wshadow -Wold-style-cast \
    -Wsuggest-override -Wnon-virtual-dtor -Wconversion -Wsign-conversion \
    -Wduplicated-cond -Wduplicated-branches -Wlogical-op \
    -Wcast-qual -Wformat=2 -Wdeprecated-copy-dtor; do
  AX_CHECK_COMPILE_FLAG([$skeleton_flag],
    [SKELETON_WARN_CXXFLAGS="$SKELETON_WARN_CXXFLAGS $skeleton_flag"], [], [-Werror])
done
# For the test programs only: Boost.Test's macros use __COUNTER__, which
# clang (>= 22) reports under -Wpedantic as a C2y extension, once per test
# case. Only for compilers that have the warning.
SKELETON_TEST_CXXFLAGS=""
AX_CHECK_COMPILE_FLAG([-Wc2y-extensions],
  [SKELETON_TEST_CXXFLAGS="-Wno-c2y-extensions"], [], [-Werror])
AC_SUBST([SKELETON_TEST_CXXFLAGS])
AC_LANG_POP([C++])
AC_ARG_ENABLE([werror],
  [AS_HELP_STRING([--enable-werror], [treat compiler warnings as errors])],
  [], [enable_werror=no])
if test "x$enable_werror" = "xyes"; then
  SKELETON_WARN_CXXFLAGS="$SKELETON_WARN_CXXFLAGS -Werror"
fi
AC_SUBST([SKELETON_WARN_CXXFLAGS])

#=================================================================
# Sanitizers: --enable-sanitizers builds everything with AddressSanitizer
# and UndefinedBehaviorSanitizer, --enable-sanitizers=LIST with the ones
# in LIST (e.g. address, or undefined). The flags are added here, after
# AC_ENABLE_DEBUG has set CXXFLAGS, so a debug build keeps them. "make
# check" then sets the sanitizer options (common.am) and, for the python
# tests, preloads the sanitizer runtimes: libtool links shared libraries
# with -nostdlib, so libskeleton and the extension modules don't pull them
# in, and python itself isn't built with them.
# In a conda environment, configure in one with conda's compiler
# activation (pixi run, or the build-rpath recipe in CLAUDE.md): without
# it the sanitizer runtime can link against the host's libraries.
#=================================================================

AC_ARG_ENABLE([sanitizers],
  [AS_HELP_STRING([--enable-sanitizers@<:@=LIST@:>@],
    [build with the sanitizers in LIST, comma separated (default: address,undefined)])],
  [], [enable_sanitizers=no])
case "$enable_sanitizers" in
  no) skeleton_sanitizers= ;;
  yes) skeleton_sanitizers=address,undefined ;;
  *) skeleton_sanitizers=$enable_sanitizers ;;
esac
SKELETON_SANITIZER_PRELOAD=
if test -n "$skeleton_sanitizers"; then
  # UBSan's vptr check together with Blitz's bounds checks (-DBZ_DEBUG,
  # from --enable-debug) makes gcc 15 take over half an hour on
  # blitz_array_serialize_support.cc (under a minute without either).
  # Keep the vptr check, which covers the casts in the GenericObject
  # hierarchy, and leave out the Blitz checks: a debug build without
  # sanitizers has them, and ASan finds most out of bounds accesses.
  case ",$skeleton_sanitizers," in
    *,undefined,*|*,vptr,*)
      case " $CXXFLAGS " in
        *" -DBZ_DEBUG "*)
          CXXFLAGS=`echo " $CXXFLAGS " | sed -e 's/ -DBZ_DEBUG / /g' -e 's/^ //' -e 's/ $//'`
          AC_MSG_NOTICE([no Blitz bounds checks (-DBZ_DEBUG) with the undefined sanitizer: gcc is too slow with both]) ;;
      esac ;;
  esac
  skeleton_san_flags="-fsanitize=$skeleton_sanitizers -fno-omit-frame-pointer"
  CXXFLAGS="$CXXFLAGS $skeleton_san_flags"
  CFLAGS="$CFLAGS $skeleton_san_flags"
  LDFLAGS="$LDFLAGS $skeleton_san_flags"
  AC_LANG_PUSH([C++])
  AC_MSG_CHECKING([whether $CXX builds with $skeleton_san_flags])
  AC_LINK_IFELSE([AC_LANG_PROGRAM([], [])], [AC_MSG_RESULT([yes])],
    [AC_MSG_RESULT([no])
     AC_MSG_ERROR([$CXX can't build with $skeleton_san_flags])])
  AC_LANG_POP([C++])
  for skeleton_san in address:asan undefined:ubsan; do
    case ",$skeleton_sanitizers," in
      *,${skeleton_san%%:*},*)
        SKELETON_SANITIZER_PRELOAD="$SKELETON_SANITIZER_PRELOAD `$CXX -print-file-name=lib${skeleton_san##*:}.so`" ;;
    esac
  done
fi
AC_SUBST([SKELETON_SANITIZER_PRELOAD])
AM_CONDITIONAL([SKELETON_SANITIZERS], [test -n "$skeleton_sanitizers"])

#=================================================================
# Test coverage: --enable-coverage builds everything with -O0 -g
# --coverage, for "make coverage" (skeleton.am). Added after the debug
# flags, so -O0 comes last on the compile line and wins.
#=================================================================

AC_ARG_ENABLE([coverage],
  [AS_HELP_STRING([--enable-coverage],
    [build for test coverage (-O0 -g --coverage), for "make coverage"])],
  [], [enable_coverage=no])
if test "x$enable_coverage" = "xyes"; then
  CXXFLAGS="$CXXFLAGS -O0 -g --coverage"
  CFLAGS="$CFLAGS -O0 -g --coverage"
  LDFLAGS="$LDFLAGS --coverage"
fi

#=================================================================
# Look for pkg-config files in the prefix, $THIRDPARTY (if set) and
# $CONDA_PREFIX (if set) as well as pkg-config's own path.

PKG_PROG_PKG_CONFIG

if test "x$THIRDPARTY" = x ; then
  pkg_extra_path=${prefix}/lib/pkgconfig
else
  pkg_extra_path=${prefix}/lib/pkgconfig:$THIRDPARTY/lib/pkgconfig
fi
if test "x$CONDA_PREFIX" != x; then
   pkg_extra_path=$CONDA_PREFIX/lib/pkgconfig:${pkg_extra_path}
fi
if test "x$PKG_CONFIG_PATH" = x; then
  PKG_CONFIG_PATH=$pkg_extra_path
else
  PKG_CONFIG_PATH=$PKG_CONFIG_PATH:$pkg_extra_path
fi
export PKG_CONFIG_PATH

AC_SUBST([pkgconfigdir], [${libdir}/pkgconfig])

])

#=================================================================
# The python bindings need python >= 3.13: PyErr_GetRaisedException
# (new in 3.12) in cxx_python_rules/nanobind/cxx_python_rules_nb.h, and
# Py_IsFinalizing (public since 3.13) in blitz_array.h. The shared
# config/m4/afids_python.m4 only asks for 3.4, so check here; call after
# AFIDS_PYTHON.
#=================================================================

AC_DEFUN([SKELETON_PYTHON_MINIMUM],[
AC_MSG_CHECKING([whether $PYTHON is at least python 3.13])
if $PYTHON -c "import sys; sys.exit(0 if sys.version_info >= (3, 13) else 1)" 2>/dev/null; then
   AC_MSG_RESULT([yes])
else
   AC_MSG_RESULT([no])
   AC_MSG_ERROR([python 3.13 or later is required, $PYTHON is $($PYTHON --version 2>&1)])
fi
])

#=================================================================
# Is Blitz built thread safe (--enable-threadsafe, BZ_THREADSAFE in its
# bzconfig.h)? Without it the reference count of the memory a
# blitz::Array shares isn't atomic, so classes that copy Blitz arrays
# can't be used from several threads at once. A warning, not an error:
# single threaded code works either way. Sets skeleton_blitz_threadsafe
# (yes/no) for the configure summary. Call after AC_BLITZ.
#=================================================================

AC_DEFUN([SKELETON_BLITZ_THREADSAFE],[
AC_LANG_PUSH([C++])
skeleton_save_CPPFLAGS="$CPPFLAGS"
CPPFLAGS="$CPPFLAGS $BLITZ_CFLAGS"
AC_MSG_CHECKING([whether Blitz is thread safe])
AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[#include <blitz/blitz.h>
#ifndef BZ_THREADSAFE
#error Blitz was built without --enable-threadsafe
#endif]], [])],
  [skeleton_blitz_threadsafe=yes], [skeleton_blitz_threadsafe=no])
AC_MSG_RESULT([$skeleton_blitz_threadsafe])
CPPFLAGS="$skeleton_save_CPPFLAGS"
AC_LANG_POP([C++])
if test "$skeleton_blitz_threadsafe" != yes; then
  AC_MSG_WARN([Blitz isn't thread safe (BZ_THREADSAFE not defined): classes that copy Blitz arrays can't be used from several threads at once])
fi
])
