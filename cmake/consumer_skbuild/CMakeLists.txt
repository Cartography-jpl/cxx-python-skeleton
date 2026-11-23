# See pyproject.toml.
cmake_minimum_required(VERSION 3.27)
project(skeleton_consumer LANGUAGES CXX)
find_package(Python 3.13 COMPONENTS Interpreter Development.Module REQUIRED)
execute_process(COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
  OUTPUT_STRIP_TRAILING_WHITESPACE OUTPUT_VARIABLE nanobind_ROOT)
find_package(nanobind CONFIG REQUIRED)
find_package(skeleton REQUIRED)
message(STATUS "skeleton_DIR: ${skeleton_DIR}")
nanobind_add_module(skeleton_consumer NB_STATIC consumer_ext.cc)
target_link_libraries(skeleton_consumer PRIVATE skeleton::skeleton)
# No RPATH to skeleton_cxx/lib: the module relies on "import skeleton"
# having loaded libskeleton.so (see the test in script/ci_local.sh).
install(TARGETS skeleton_consumer LIBRARY DESTINATION .)
