#pragma once
//-----------------------------------------------------------------------
/// The version of the rules library (cxx_python_rules/). Every extension
/// module built with it, and its python half (_nanobind_support.py,
/// RULES_VERSION), must have the same number: an extension module checks
/// both when it is imported (init_statics and the type registry,
/// type_registry.h) and fails with an ImportError naming the versions,
/// instead of running with a second registry or a python half that
/// doesn't match. A downstream module builds with its own complete copy of
/// the rules library, at the version of the library it builds against
/// (geocal.pc has it as cxx_python_rules_version).
///
/// Bump it (here and in _nanobind_support.py) for any change to state
/// shared between modules (the registry's Entry or Map, the exception
/// list, the capsules) or to the type casters.
///
/// 1: before 2026-12-12 (no check; the registry key had "_v2_").
/// 2: 2026-12-12, the version check (geocal code quality follow-up step 2).
//-----------------------------------------------------------------------

#define CXX_PYTHON_RULES_VERSION 2
