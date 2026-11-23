# Run by ctest (test "consumer"), and by script/ci_local.sh against a pip
# install: get the skeleton CMake package's directory from the python
# package ("python -m skeleton --cmakedir"), then configure, build and run
# the consumer project against it.
#   cmake -DWORK_DIR=<scratch dir> -DSKELETON_SOURCE=<this dir> -DPYTHON=<python>
#         [-DPYTHON_ENV=<VAR=value|VAR=value...>] [-DPREFIX_PATH=<CMAKE_PREFIX_PATH>]
#         [-DSANITIZER_FLAGS=<flags>] -P run.cmake
# PYTHON_ENV: the environment for the python helper ("|" separated), e.g. a
# PYTHONPATH. SANITIZER_FLAGS: the skeleton build's sanitizer flags (a list),
# which the consumer program needs too (the sanitizer runtime has to come
# first).
set(build ${WORK_DIR}/build)
string(REPLACE ";" " " SANITIZER_FLAGS "${SANITIZER_FLAGS}")
string(REPLACE "|" ";" PYTHON_ENV "${PYTHON_ENV}")
file(REMOVE_RECURSE ${WORK_DIR})
function(run)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "failed (${rc}): ${ARGN}")
  endif()
endfunction()
execute_process(COMMAND ${CMAKE_COMMAND} -E env ${PYTHON_ENV} ${PYTHON} -m skeleton --cmakedir
  RESULT_VARIABLE rc OUTPUT_VARIABLE skeleton_dir OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "python -m skeleton --cmakedir failed (${rc})")
endif()
message(STATUS "skeleton_DIR: ${skeleton_dir}")
run(${CMAKE_COMMAND} -S ${SKELETON_SOURCE} -B ${build} -Dskeleton_DIR=${skeleton_dir}
  "-DCMAKE_PREFIX_PATH=${PREFIX_PATH}"
  "-DCMAKE_CXX_FLAGS=${SANITIZER_FLAGS}" "-DCMAKE_EXE_LINKER_FLAGS=${SANITIZER_FLAGS}")
run(${CMAKE_COMMAND} --build ${build})
run(${build}/consumer)
