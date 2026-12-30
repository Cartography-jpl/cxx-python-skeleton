# CMake reference build of the C++ library and the nanobind python module.
# autotools is the primary build
# here; this is the small example framework (which uses CMake) can copy. It
# builds libskeleton, the extension module skeleton_cxx/_bindings and the
# C++ unit tests:
#
#   cmake -S <srcdir> -B <builddir> -G Ninja -DCMAKE_PREFIX_PATH=$CONDA_PREFIX
#   cmake --build <builddir>
#   ctest --test-dir <builddir>       # C++ and python tests, from the build tree
#   cmake --install <builddir> --prefix <prefix>
#
# The install has the library, its headers (include/skeleton, as with
# autotools) and a CMake package, so another project can
# find_package(skeleton) and link skeleton::skeleton (cmake/consumer_test
# is an example, run by ctest). The python module isn't installed by CMake
# here; framework packages its python its own way. Paths are relative to
# this directory (CMAKE_CURRENT_SOURCE_DIR), so the project also builds
# when pulled into another one with add_subdirectory or FetchContent.
cmake_minimum_required(VERSION 3.27)
project(skeleton VERSION 0.10 LANGUAGES CXX)

# -std=c++23, not gnu++23, as configure does. The library asks for C++23
# with target_compile_features (below), which users of it inherit.
set(CMAKE_CXX_EXTENSIONS OFF)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CheckCXXCompilerFlag)

find_package(Python 3.13 COMPONENTS Interpreter Development.Module REQUIRED)
# nanobind's CMake package comes with the python package
execute_process(COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
  OUTPUT_STRIP_TRAILING_WHITESPACE OUTPUT_VARIABLE nanobind_ROOT)
find_package(nanobind CONFIG REQUIRED)
find_package(Boost 1.84 REQUIRED COMPONENTS serialization iostreams)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(BLITZ REQUIRED IMPORTED_TARGET blitz)
# conda-forge's blitz.pc has the flags Blitz was built with in its Cflags
# (-DNDEBUG -D_FORTIFY_SOURCE=2 -O2), which would end every compile line
# here, turning off assert() and -O0 in a debug or coverage build. Keep only
# the include directories, as configure does (config/m4/ac_blitz.m4).
# cmake/skeletonConfig.cmake.in does the same for users of the package.
get_target_property(skeleton_blitz_opts PkgConfig::BLITZ INTERFACE_COMPILE_OPTIONS)
if(skeleton_blitz_opts)
  list(FILTER skeleton_blitz_opts EXCLUDE REGEX "^-(DNDEBUG|D_FORTIFY_SOURCE.*|O.*)$")
  set_target_properties(PkgConfig::BLITZ PROPERTIES INTERFACE_COMPILE_OPTIONS "${skeleton_blitz_opts}")
endif()
find_program(DOXYGEN doxygen)

# md (cxx_python_rules_mdspan.h) is std::mdspan where the compiler has it
# in C++23 mode (gcc 16), else the Kokkos mdspan package, as configure
# decides; -DSKELETON_STD_MDSPAN=OFF takes Kokkos anyway. Recorded in the
# installed skeleton_config.h.
option(SKELETON_STD_MDSPAN "Use std::mdspan for md where the compiler has it" ON)
set(skeleton_no_std_mdspan "// ")
set(MDSPAN_INCLUDE_DIR "")
if(SKELETON_STD_MDSPAN)
  include(CheckCXXSourceCompiles)
  set(CMAKE_CXX_STANDARD 23)
  check_cxx_source_compiles("#include <version>
#ifndef __cpp_lib_mdspan
#error no std::mdspan
#endif
#include <mdspan>
#include <cstddef>
int main() { int a[6] = {}; std::mdspan<int, std::dextents<std::size_t, 2>> m(a, 2, 3); return m[1, 2]; }
" SKELETON_HAVE_STD_MDSPAN)
  unset(CMAKE_CXX_STANDARD)
  if(SKELETON_HAVE_STD_MDSPAN)
    set(skeleton_no_std_mdspan "")
  endif()
endif()
set(SKELETON_USES_STD_MDSPAN ON)
if(skeleton_no_std_mdspan)
  set(SKELETON_USES_STD_MDSPAN OFF)
  find_path(MDSPAN_INCLUDE_DIR mdspan/mdspan.hpp REQUIRED)
endif()
message(STATUS "md is std::mdspan: ${SKELETON_USES_STD_MDSPAN}")

# The configuration headers autoconf makes: skeleton_config.h (from the
# same template; installed headers include it) and skeleton_build_config.h
# (private, as far as the code uses it).
set(skeleton_no_serialization "")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/lib/skeleton_config.h.in
  ${CMAKE_CURRENT_BINARY_DIR}/config/skeleton_config.h @ONLY)

# Exception::stacktrace() uses std::stacktrace when it links (with
# -lstdc++exp for gcc, and --exclude-libs so that static library's symbols stay
# out of libskeleton's exports), else Boost.Stacktrace (addresses and exported
# names). -DSKELETON_STD_STACKTRACE=OFF forces the fallback, as configure's
# --without-std-stacktrace.
option(SKELETON_STD_STACKTRACE "Use std::stacktrace for Exception::stacktrace() when it works" ON)
set(SKELETON_STACKTRACE_LIBS "")
set(SKELETON_STACKTRACE_LINK_OPTIONS "")
set(SKELETON_BUILD_CONFIG "")
if(SKELETON_STD_STACKTRACE)
  include(CheckCXXSourceCompiles)
  set(skeleton_stacktrace_source
    "#include <stacktrace>\n#include <string>\nint main() { return std::to_string(std::stacktrace::current()).empty(); }\n")
  set(CMAKE_CXX_STANDARD 23)
  set(skeleton_stacktrace_found OFF)
  foreach(skeleton_lib "" stdc++exp)
    string(MAKE_C_IDENTIFIER "SKELETON_STACKTRACE_LINKS_${skeleton_lib}" skeleton_var)
    set(CMAKE_REQUIRED_LIBRARIES ${skeleton_lib})
    check_cxx_source_compiles("${skeleton_stacktrace_source}" ${skeleton_var})
    if(${skeleton_var})
      set(skeleton_stacktrace_found ON)
      set(SKELETON_STACKTRACE_LIBS ${skeleton_lib})
      break()
    endif()
  endforeach()
  if(skeleton_stacktrace_found AND SKELETON_STACKTRACE_LIBS STREQUAL "stdc++exp")
    set(CMAKE_REQUIRED_LINK_OPTIONS -Wl,--exclude-libs,libstdc++exp.a)
    check_cxx_source_compiles("${skeleton_stacktrace_source}" SKELETON_STACKTRACE_EXCLUDE_LIBS)
    if(SKELETON_STACKTRACE_EXCLUDE_LIBS)
      set(SKELETON_STACKTRACE_LINK_OPTIONS -Wl,--exclude-libs,libstdc++exp.a)
    endif()
  endif()
  unset(CMAKE_CXX_STANDARD)
  unset(CMAKE_REQUIRED_LIBRARIES)
  unset(CMAKE_REQUIRED_LINK_OPTIONS)
  if(skeleton_stacktrace_found)
    set(SKELETON_BUILD_CONFIG "#define SKELETON_HAVE_STD_STACKTRACE 1\n")
  endif()
endif()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/config/skeleton_build_config.h "${SKELETON_BUILD_CONFIG}")

# Sanitizers, as configure's --enable-sanitizers: -DSKELETON_SANITIZERS=ON
# for AddressSanitizer and UndefinedBehaviorSanitizer, or a comma separated
# list (e.g. address). Everything built here gets the flags, nanobind's
# library too. The tests set the sanitizer options (script/lsan.supp has the
# accepted Boost leak), and the python test preloads the runtimes, since
# python itself isn't built with them. In a conda environment, configure in
# one with conda's compiler activation (env/asan): without it the sanitizer
# runtime can link against the host's libraries.
set(SKELETON_SANITIZERS "" CACHE STRING
  "Sanitizers to build with: ON for address,undefined, or a comma separated list")
if(SKELETON_SANITIZERS STREQUAL "ON")
  set(SKELETON_SANITIZERS address,undefined CACHE STRING "" FORCE)
elseif(SKELETON_SANITIZERS MATCHES "^(OFF|NO|FALSE|0)$")
  set(SKELETON_SANITIZERS "" CACHE STRING "" FORCE)
endif()
set(SKELETON_SANITIZER_FLAGS "")
set(SKELETON_SANITIZER_PRELOAD "")
if(SKELETON_SANITIZERS)
  set(SKELETON_SANITIZER_FLAGS -fsanitize=${SKELETON_SANITIZERS} -fno-omit-frame-pointer)
  include(CheckCXXSourceCompiles)
  set(CMAKE_REQUIRED_FLAGS "${SKELETON_SANITIZER_FLAGS}")
  set(CMAKE_REQUIRED_LINK_OPTIONS ${SKELETON_SANITIZER_FLAGS})
  check_cxx_source_compiles("int main() { return 0; }" SKELETON_SANITIZERS_LINK)
  unset(CMAKE_REQUIRED_FLAGS)
  unset(CMAKE_REQUIRED_LINK_OPTIONS)
  if(NOT SKELETON_SANITIZERS_LINK)
    message(FATAL_ERROR "${CMAKE_CXX_COMPILER} can't build with ${SKELETON_SANITIZER_FLAGS}")
  endif()
  add_compile_options(${SKELETON_SANITIZER_FLAGS})
  add_link_options(${SKELETON_SANITIZER_FLAGS})
  foreach(skeleton_san address:asan undefined:ubsan)
    string(REPLACE ":" ";" skeleton_san ${skeleton_san})
    list(GET skeleton_san 0 skeleton_san_name)
    list(GET skeleton_san 1 skeleton_san_lib)
    if(",${SKELETON_SANITIZERS}," MATCHES ",${skeleton_san_name},")
      execute_process(COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=lib${skeleton_san_lib}.so
        OUTPUT_VARIABLE skeleton_san_path OUTPUT_STRIP_TRAILING_WHITESPACE)
      list(APPEND SKELETON_SANITIZER_PRELOAD ${skeleton_san_path})
    endif()
  endforeach()
  string(REPLACE ";" " " SKELETON_SANITIZER_PRELOAD "${SKELETON_SANITIZER_PRELOAD}")
endif()
# The test environments (as common.am): the C++ tests check for leaks, the
# python test doesn't (python doesn't free everything at exit).
set(SKELETON_SANITIZER_ENV "")
set(SKELETON_SANITIZER_CXX_ENV "")
set(SKELETON_SANITIZER_PYTHON_ENV "")
if(SKELETON_SANITIZERS)
  set(SKELETON_SANITIZER_ENV
    "UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1:suppressions=${CMAKE_CURRENT_SOURCE_DIR}/script/ubsan.supp"
    "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/script/lsan.supp")
  set(SKELETON_SANITIZER_CXX_ENV ${SKELETON_SANITIZER_ENV} ASAN_OPTIONS=fast_unwind_on_malloc=0)
  set(SKELETON_SANITIZER_PYTHON_ENV ${SKELETON_SANITIZER_ENV} ASAN_OPTIONS=detect_leaks=0
    "LD_PRELOAD=${SKELETON_SANITIZER_PRELOAD}")
endif()

# A debug build in a conda environment: CMake starts CMAKE_CXX_FLAGS from
# conda's CXXFLAGS, which have -O2, and adds only -g for Debug. Use -Og
# then, as configure's --enable-debug does with conda's DEBUG_CXXFLAGS.
if(CMAKE_CXX_FLAGS MATCHES "(^| )-O[1-3s]( |$)")
  add_compile_options($<$<CONFIG:Debug>:-Og>)
endif()

# Test coverage: -DSKELETON_COVERAGE=ON builds everything with -O0 -g
# --coverage, and the target "coverage" runs the C++ and python tests and
# writes a report to coverage/ (index.html for the C++, python/index.html
# for the python), as "make coverage" does. Needs gcovr and pytest-cov.
option(SKELETON_COVERAGE "Build for test coverage (-O0 --coverage)" OFF)
if(SKELETON_COVERAGE)
  add_compile_options(-O0 -g --coverage)
  add_link_options(--coverage)
endif()

# Blitz's bounds checks (-DBZ_DEBUG) in a debug build, as configure's
# --enable-debug, but not with the undefined sanitizer: gcc takes over half
# an hour on blitz_array_serialize_support.cc with both (see
# config/m4_local/skeleton_common.m4).
set(SKELETON_BZ_DEBUG ON)
if(",${SKELETON_SANITIZERS}," MATCHES ",(undefined|vptr),")
  set(SKELETON_BZ_DEBUG OFF)
  message(STATUS "No Blitz bounds checks (-DBZ_DEBUG) with the undefined sanitizer: gcc is too slow with both")
endif()

# The C++ library: lib/*.cc and cxx_python_rules/lib/*.cc, without the tests,
# the bindings and the golden archive generator.
file(GLOB LIB_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*.cc ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/lib/*.cc)
list(FILTER LIB_SRC EXCLUDE REGEX "(_test|_nb|_nb_module|test_all|global_fixture|golden_archive_generator)\\.cc$")
add_library(skeleton SHARED ${LIB_SRC})
# The warnings configure uses (config/m4_local/skeleton_common.m4), for the
# project's own code (not nanobind's).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set(SKELETON_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wold-style-cast
    -Wsuggest-override -Wnon-virtual-dtor -Wconversion -Wsign-conversion
    -Wcast-qual -Wformat=2 -Wdeprecated-copy-dtor)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  list(APPEND SKELETON_WARNINGS -Wduplicated-cond -Wduplicated-branches
    -Wlogical-op)
endif()
# -DSKELETON_WERROR=ON makes them errors, as configure's --enable-werror.
option(SKELETON_WERROR "Treat the project's warnings as errors" OFF)
if(SKELETON_WERROR)
  list(APPEND SKELETON_WARNINGS -Werror)
endif()
target_compile_options(skeleton PRIVATE ${SKELETON_WARNINGS})
target_compile_features(skeleton PUBLIC cxx_std_23)
# As configure does: libstdc++'s assertions and Blitz's bounds checks in a
# debug build, Boost's asserts off otherwise (defined empty, as
# skeleton_build_config.h does).
set(SKELETON_BUILD_DEFINITIONS $<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>
  $<$<NOT:$<CONFIG:Debug>>:BOOST_DISABLE_ASSERTS=>)
if(SKELETON_BZ_DEBUG)
  list(APPEND SKELETON_BUILD_DEFINITIONS $<$<CONFIG:Debug>:BZ_DEBUG>)
endif()
target_compile_definitions(skeleton PRIVATE ${SKELETON_BUILD_DEFINITIONS})
# The installed headers: lib/ and cxx_python_rules/lib/ without the ones
# only the tests and bindings use, and the configuration header.
file(GLOB SKELETON_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*.h)
list(FILTER SKELETON_HEADERS EXCLUDE REGEX
  "/(unit_test_support|archive_test_support|global_fixture|skeleton_nb_opaque|.*_nb)\\.h$")
file(GLOB RULES_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/lib/*.h)
target_sources(skeleton PUBLIC FILE_SET HEADERS
  BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/lib ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/lib
    ${CMAKE_CURRENT_BINARY_DIR}/config
  FILES ${SKELETON_HEADERS} ${RULES_HEADERS} ${CMAKE_CURRENT_BINARY_DIR}/config/skeleton_config.h)
target_include_directories(skeleton PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/config)
if(MDSPAN_INCLUDE_DIR)
  target_include_directories(skeleton PUBLIC $<BUILD_INTERFACE:${MDSPAN_INCLUDE_DIR}>)
endif()
target_link_libraries(skeleton PUBLIC Boost::serialization Boost::iostreams
  PkgConfig::BLITZ Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(skeleton PRIVATE ${SKELETON_STACKTRACE_LIBS})
target_link_options(skeleton PRIVATE ${SKELETON_STACKTRACE_LINK_OPTIONS})

# Docstrings from doxygen (an empty table without doxygen).
file(GLOB LIB_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*.h)
set(NB_DOC ${CMAKE_CURRENT_BINARY_DIR}/nb_docstrings.cc)
set(NB_DOC_STAMP ${CMAKE_CURRENT_BINARY_DIR}/nb_docstrings.stamp)
set(DOXY2NANOBIND ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/doxy2nanobind.py)
# The keyword name exceptions (cxx_python_rules/nanobind/keyword_names.py)
set(NB_KEYWORD_TABLE ${CMAKE_CURRENT_SOURCE_DIR}/lib/nb_keyword_table.txt)
# nb_docstrings.cc is only replaced if its contents change (a byproduct of
# the stamp, so Ninja doesn't recompile it otherwise), as in nanobind.am.
if(DOXYGEN)
  # The library's .cc files too: a /// comment at a definition is a docstring.
  # (the rules library's headers too, as autotools does)
  string(REPLACE ";" " " DOX_INPUT "${LIB_HEADERS};${RULES_HEADERS};${LIB_SRC}")
  set(NB_DOC_XML nb_doc/xml)
  set(NB_DOC_DOXYGEN COMMAND ${CMAKE_COMMAND} -E env OUTDIR=nb_doc "INPUT=${DOX_INPUT}" NB_NAMESPACE=Skeleton
    ${DOXYGEN} ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/doxygen_nanobind.cfg)
else()
  set(NB_DOC_XML no_doxygen)
  set(NB_DOC_DOXYGEN)
endif()
add_custom_command(OUTPUT ${NB_DOC_STAMP} BYPRODUCTS ${NB_DOC}
  COMMAND ${CMAKE_COMMAND} -E rm -rf nb_doc
  ${NB_DOC_DOXYGEN}
  COMMAND ${Python_EXECUTABLE} ${DOXY2NANOBIND} ${NB_DOC_XML} ${NB_DOC}.tmp ${NB_KEYWORD_TABLE}
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${NB_DOC}.tmp ${NB_DOC}
  COMMAND ${CMAKE_COMMAND} -E rm -rf nb_doc ${NB_DOC}.tmp
  COMMAND ${CMAKE_COMMAND} -E touch ${NB_DOC_STAMP}
  DEPENDS ${LIB_HEADERS} ${RULES_HEADERS} ${LIB_SRC} ${DOXY2NANOBIND}
    ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/keyword_names.py ${NB_KEYWORD_TABLE}
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)
add_custom_target(nb_docstrings DEPENDS ${NB_DOC_STAMP})

# The python package in the build tree: skeleton_cxx/ with the module and
# the python files from cxx_python_rules/.
set(PKG ${CMAKE_CURRENT_BINARY_DIR}/python/skeleton_cxx)
file(MAKE_DIRECTORY ${PKG})
foreach(f __init__.py _nanobind_support.py py.typed)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/${f} ${PKG}/${f} COPYONLY)
endforeach()

file(GLOB NB_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*_nb.cc)
list(REMOVE_ITEM NB_SRC ${CMAKE_CURRENT_SOURCE_DIR}/lib/downstream_nb.cc)
nanobind_add_module(_bindings NB_STATIC ${NB_SRC}
  ${CMAKE_CURRENT_SOURCE_DIR}/lib/skeleton_nb_module.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/cxx_python_rules_nb.cc ${NB_DOC})
add_dependencies(_bindings nb_docstrings)
nanobind_add_module(_skeleton_downstream NB_STATIC ${CMAKE_CURRENT_SOURCE_DIR}/lib/downstream_nb.cc)
foreach(m _bindings _skeleton_downstream)
  target_include_directories(${m} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind)
  target_compile_definitions(${m} PRIVATE CXX_PYTHON_RULES_NB_PACKAGE="skeleton_cxx")
  target_link_libraries(${m} PRIVATE skeleton)
  target_compile_options(${m} PRIVATE ${SKELETON_WARNINGS})
  target_compile_definitions(${m} PRIVATE ${SKELETON_BUILD_DEFINITIONS})
  # nanobind and python headers as system headers (as configure does), so
  # the warnings above don't apply to them: with GCC an -isystem directory
  # that is also given with -I is searched as a system directory.
  target_include_directories(${m} SYSTEM PRIVATE ${Python_INCLUDE_DIRS}
    ${nanobind_ROOT}/../include ${nanobind_ROOT}/../ext/robin_map/include)
  # Default visibility for the binding code, see cxx_python_rules/nanobind/nanobind.am
  set_target_properties(${m} PROPERTIES CXX_VISIBILITY_PRESET default
    LIBRARY_OUTPUT_DIRECTORY ${PKG} BUILD_RPATH $<TARGET_FILE_DIR:skeleton>)
endforeach()

set(SKELETON_PYTHONPATH ${CMAKE_CURRENT_BINARY_DIR}/python:${CMAKE_CURRENT_SOURCE_DIR}/python)
# Python stubs (_bindings.pyi) for mypy and editors, from the built module,
# as nanobind.am makes them: nanobind.stubgen, then stub_postprocess.py
# (the C++ bases nanobind lacks, and the members the python package adds
# to the bound classes, from importing the skeleton package).
file(GLOB SKELETON_PY CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/python/skeleton/*.py)
set(STUB ${PKG}/_bindings.pyi)
add_custom_command(OUTPUT ${STUB}
  COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=${CMAKE_CURRENT_BINARY_DIR}/python
    ${SKELETON_SANITIZER_PYTHON_ENV}
    ${Python_EXECUTABLE} -m nanobind.stubgen -m skeleton_cxx._bindings -o ${STUB} -q -P
  COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=${SKELETON_PYTHONPATH}
    ${SKELETON_SANITIZER_PYTHON_ENV}
    ${Python_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/stub_postprocess.py
    skeleton_cxx._bindings ${STUB} skeleton
  DEPENDS _bindings ${SKELETON_PY}
    ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/nanobind/stub_postprocess.py
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} VERBATIM)
add_custom_target(stubs ALL DEPENDS ${STUB})

# Tests
enable_testing()
file(GLOB TEST_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*_test.cc)
set(unittestdata unit_test_data)
set(abs_top_srcdir ${CMAKE_CURRENT_SOURCE_DIR})
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/lib/global_fixture_default.cc.in
  ${CMAKE_CURRENT_BINARY_DIR}/global_fixture_default.cc @ONLY)
add_executable(skeleton_test_all ${CMAKE_CURRENT_SOURCE_DIR}/lib/test_all.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/lib/global_fixture.cc ${CMAKE_CURRENT_BINARY_DIR}/global_fixture_default.cc
  ${TEST_SRC})
target_link_libraries(skeleton_test_all PRIVATE skeleton)
target_compile_options(skeleton_test_all PRIVATE ${SKELETON_WARNINGS})
target_compile_definitions(skeleton_test_all PRIVATE ${SKELETON_BUILD_DEFINITIONS})
# Boost.Test's macros use __COUNTER__, which clang >= 22 reports under
# -Wpedantic (as configure does, only where the warning exists).
check_cxx_compiler_flag(-Wc2y-extensions SKELETON_HAVE_WC2Y)
if(SKELETON_HAVE_WC2Y)
  target_compile_options(skeleton_test_all PRIVATE -Wno-c2y-extensions)
endif()
add_test(NAME cpp COMMAND skeleton_test_all)
set_tests_properties(cpp PROPERTIES ENVIRONMENT
  "abs_top_srcdir=${CMAKE_CURRENT_SOURCE_DIR};${SKELETON_SANITIZER_CXX_ENV}")
# pytest's temporary directory in the build directory (pytest.ini's
# ./pytest_tmp would be in the source tree, shared with other builds).
add_test(NAME python COMMAND ${Python_EXECUTABLE} -m pytest -q -p no:cacheprovider
  --basetemp=${CMAKE_CURRENT_BINARY_DIR}/pytest_tmp tests
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/python)
set_tests_properties(python PROPERTIES ENVIRONMENT
  "PYTHONPATH=${SKELETON_PYTHONPATH};${SKELETON_SANITIZER_PYTHON_ENV}")

if(SKELETON_COVERAGE)
  find_program(GCOVR gcovr REQUIRED)
  # gcov from the same compiler (conda names it after the target).
  string(REGEX REPLACE "(g\\+\\+|c\\+\\+)$" "gcov" SKELETON_GCOV ${CMAKE_CXX_COMPILER})
  if(NOT EXISTS ${SKELETON_GCOV})
    set(SKELETON_GCOV gcov)
  endif()
  # As skeleton.am's "coverage": --merge-lines counts a line in a template
  # as covered if any instance runs it. gcov records the physical source
  # path, so the filter uses it too.
  file(REAL_PATH ${CMAKE_CURRENT_SOURCE_DIR} SKELETON_REAL_SOURCE_DIR)
  add_custom_target(coverage
    COMMAND ${CMAKE_COMMAND} -E rm -rf coverage
    COMMAND find . -name "*.gcda" -delete
    COMMAND ${CMAKE_COMMAND} -E make_directory coverage/python
    COMMAND ${CMAKE_COMMAND} -E env ${SKELETON_SANITIZER_CXX_ENV} abs_top_srcdir=${CMAKE_CURRENT_SOURCE_DIR}
      $<TARGET_FILE:skeleton_test_all>
    COMMAND ${CMAKE_COMMAND} -E chdir ${CMAKE_CURRENT_SOURCE_DIR}/python
      ${CMAKE_COMMAND} -E env PYTHONPATH=${SKELETON_PYTHONPATH} ${SKELETON_SANITIZER_PYTHON_ENV}
      COVERAGE_FILE=${CMAKE_CURRENT_BINARY_DIR}/coverage/.coverage
      ${Python_EXECUTABLE} -m pytest -q -p no:cacheprovider --basetemp=${CMAKE_CURRENT_BINARY_DIR}/pytest_tmp
      --cov=skeleton --cov-report=term --cov-report=html:${CMAKE_CURRENT_BINARY_DIR}/coverage/python tests
    COMMAND ${GCOVR} --gcov-executable ${SKELETON_GCOV} -r ${SKELETON_REAL_SOURCE_DIR} .
      --filter "${SKELETON_REAL_SOURCE_DIR}/(lib|cxx_python_rules/lib)/"
      --exclude ".*_test\\.cc" --exclude ".*golden_archive_generator.*"
      --exclude ".*(global_fixture|test_all).*"
      --merge-lines --print-summary --html-details coverage/index.html
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS skeleton_test_all _bindings _skeleton_downstream VERBATIM)
endif()

# Install: everything goes in the python package skeleton_cxx/, the C++
# SDK too (framework_prototype_plan.md P10):
#   skeleton_cxx/            the modules and python files   component python
#   skeleton_cxx/lib/        libskeleton.so                 component python
#   skeleton_cxx/include/skeleton/, skeleton_cxx/lib/cmake/skeleton/
#                            headers, CMake package         component sdk
# SKELETON_PACKAGE_DIR is that directory relative to the install root: under
# pip (scikit-build-core, which sets SKBUILD) the root is site-packages, else
# the environment's site-packages relative to the prefix, so that
# "cmake --install <build> --prefix $CONDA_PREFIX" puts it where pip would.
# A plain install also installs the pure python packages and a dist-info
# (pip installs them itself). -DSKELETON_INSTALL_SDK=OFF leaves out the
# sdk component's rules, as a pip build with install.components=["python"]
# does.
if(SKBUILD)
  set(skeleton_site_dir "")
else()
  execute_process(COMMAND "${Python_EXECUTABLE}" -c
    "import sysconfig; print(sysconfig.get_path('platlib', vars={'base': '', 'platbase': ''}).lstrip('/'))"
    OUTPUT_STRIP_TRAILING_WHITESPACE OUTPUT_VARIABLE skeleton_site_dir)
endif()
if(skeleton_site_dir)
  set(SKELETON_PACKAGE_DIR "${skeleton_site_dir}/skeleton_cxx")
else()
  set(SKELETON_PACKAGE_DIR skeleton_cxx)
endif()
option(SKELETON_INSTALL_SDK "Install the C++ SDK (headers, CMake package) in the python package" ON)
set(skeleton_cmake_dir ${SKELETON_PACKAGE_DIR}/lib/cmake/skeleton)
if(SKELETON_INSTALL_SDK)
  install(TARGETS skeleton EXPORT skeletonTargets
    LIBRARY DESTINATION ${SKELETON_PACKAGE_DIR}/lib COMPONENT python
    FILE_SET HEADERS DESTINATION ${SKELETON_PACKAGE_DIR}/include/skeleton COMPONENT sdk)
  install(EXPORT skeletonTargets NAMESPACE skeleton:: DESTINATION ${skeleton_cmake_dir}
    COMPONENT sdk)
else()
  install(TARGETS skeleton LIBRARY DESTINATION ${SKELETON_PACKAGE_DIR}/lib COMPONENT python)
endif()
configure_package_config_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/skeletonConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/skeletonConfig.cmake INSTALL_DESTINATION ${skeleton_cmake_dir})
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/skeletonConfigVersion.cmake
  COMPATIBILITY SameMinorVersion)
if(SKELETON_INSTALL_SDK)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/skeletonConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/skeletonConfigVersion.cmake
    DESTINATION ${skeleton_cmake_dir} COMPONENT sdk)
endif()
# The modules find libskeleton in lib/ next to them, wherever the package is.
set_target_properties(_bindings _skeleton_downstream PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
install(TARGETS _bindings _skeleton_downstream LIBRARY DESTINATION ${SKELETON_PACKAGE_DIR}
  COMPONENT python)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/__init__.py
  ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/_nanobind_support.py
  ${CMAKE_CURRENT_SOURCE_DIR}/cxx_python_rules/py.typed ${STUB}
  DESTINATION ${SKELETON_PACKAGE_DIR} COMPONENT python)
if(NOT SKBUILD)
  foreach(p skeleton skeleton_swig)
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/python/${p} DESTINATION "${skeleton_site_dir}"
      COMPONENT python PATTERN __pycache__ EXCLUDE PATTERN "*~" EXCLUDE REGEX "/\\.[^/]*$" EXCLUDE)
  endforeach()
  # The dist-info, so pip sees the package and "pip uninstall skeleton"
  # removes it: RECORD lists the files installed so far (this is the last
  # install rule), without hashes, which pip accepts for an uninstall.
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/write_dist_info.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/write_dist_info.cmake @ONLY)
  install(SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/write_dist_info.cmake COMPONENT python)
endif()

# The same CMake package for the build tree, in the build tree's python
# package (python/skeleton_cxx/lib/cmake/skeleton), so
# "python -m skeleton --cmakedir" works from there too.
if(SKELETON_INSTALL_SDK)
  export(EXPORT skeletonTargets NAMESPACE skeleton::
    FILE ${PKG}/lib/cmake/skeleton/skeletonTargets.cmake)
  configure_package_config_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/skeletonConfig.cmake.in
    ${PKG}/lib/cmake/skeleton/skeletonConfig.cmake
    INSTALL_DESTINATION ${PKG}/lib/cmake/skeleton INSTALL_PREFIX ${CMAKE_CURRENT_BINARY_DIR})
  configure_file(${CMAKE_CURRENT_BINARY_DIR}/skeletonConfigVersion.cmake
    ${PKG}/lib/cmake/skeleton/skeletonConfigVersion.cmake COPYONLY)

  # A small project that uses the package (find_package(skeleton)), with
  # skeleton_DIR from "python -m skeleton --cmakedir": configure, build and
  # run cmake/consumer_test against the build tree's package. PYTHON_ENV is
  # the helper's environment, a list separated with "|".
  string(REPLACE ";" "|" skeleton_consumer_python_env
    "PYTHONPATH=${SKELETON_PYTHONPATH};${SKELETON_SANITIZER_PYTHON_ENV}")
  add_test(NAME consumer COMMAND ${CMAKE_COMMAND}
    -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/consumer_test
    -DSKELETON_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/consumer_test
    -DPYTHON=${Python_EXECUTABLE}
    "-DPYTHON_ENV=${skeleton_consumer_python_env}"
    -DPREFIX_PATH=${CMAKE_PREFIX_PATH}
    "-DSANITIZER_FLAGS=${SKELETON_SANITIZER_FLAGS}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/consumer_test/run.cmake)
  if(SKELETON_SANITIZERS)
    set_tests_properties(consumer PROPERTIES ENVIRONMENT "${SKELETON_SANITIZER_CXX_ENV}")
  endif()
endif()
