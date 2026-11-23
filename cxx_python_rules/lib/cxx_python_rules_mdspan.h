#pragma once
// mdspan, as CXX_PYTHON_RULES_NAMESPACE::md (e.g. GeoCal::md): std::mdspan
// where the standard library has it (gcc 16 in C++23 mode), else the
// Kokkos reference implementation from the conda-forge "mdspan" package
// (pinned to the 0.6.1.dev20260223 snapshot; 0.6.0 only has
// std::experimental), which is in namespace Kokkos.
//
// Which one is decided when the project is configured, and recorded in
// its installed configuration header: CXX_PYTHON_RULES_STD_MDSPAN defined
// means std::mdspan. So a program compiled against the installed library
// with other flags gets the same md as the library (the types are in the
// library's interfaces). A project on gcc 16 that wants Kokkos anyway
// (for submdspan in C++23, which std::mdspan only has in C++26) leaves it
// undefined (configure --without-std-mdspan, CMake
// -DSKELETON_STD_MDSPAN=OFF).
//
// Index with m[i, j], as std::mdspan does (C++23 multidimensional
// subscript; Kokkos turns it on by itself in C++23 mode, and turns
// m(i, j) off). Use only what both have: no md::submdspan (std only in
// C++26; slice the Blitz array and take the view of the slice instead,
// as raster_sample.cc does), no md::dims (C++26).
//
// generic_object.h is the project's header that brings in its
// configuration, which defines CXX_PYTHON_RULES_NAMESPACE (see
// cxx_python_rules/README.md).
#include "generic_object.h"

#ifndef CXX_PYTHON_RULES_NAMESPACE
#error                                                                         \
    "CXX_PYTHON_RULES_NAMESPACE must be defined by the project's configuration header"
#endif

#ifdef CXX_PYTHON_RULES_STD_MDSPAN
#include <version>
#ifndef __cpp_lib_mdspan
#error                                                                         \
    "The library was configured with std::mdspan, which this compiler or -std doesn't have (gcc 16 and -std=c++23 do)"
#endif
#include <mdspan>
namespace CXX_PYTHON_RULES_NAMESPACE {
namespace md = std;
}
#else
#include <mdspan/mdspan.hpp>
namespace CXX_PYTHON_RULES_NAMESPACE {
namespace md = Kokkos;
}
#endif
