# Run by ctest (test "consumer"): install the skeleton build into a
# directory in the build tree, then configure, build and run the consumer
# project against it.
#   cmake -DSKELETON_BUILD=<build dir> -DSKELETON_SOURCE=<this dir>
#         -DPREFIX_PATH=<CMAKE_PREFIX_PATH> [-DSANITIZER_FLAGS=<flags>] -P run.cmake
# SANITIZER_FLAGS: the skeleton build's sanitizer flags (a list), which the
# consumer program needs too (the sanitizer runtime has to come first).
set(prefix ${SKELETON_BUILD}/consumer_test/install)
set(build ${SKELETON_BUILD}/consumer_test/build)
string(REPLACE ";" " " SANITIZER_FLAGS "${SANITIZER_FLAGS}")
file(REMOVE_RECURSE ${SKELETON_BUILD}/consumer_test)
function(run)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "failed (${rc}): ${ARGN}")
  endif()
endfunction()
run(${CMAKE_COMMAND} --install ${SKELETON_BUILD} --prefix ${prefix})
run(${CMAKE_COMMAND} -S ${SKELETON_SOURCE} -B ${build}
  "-DCMAKE_PREFIX_PATH=${prefix};${PREFIX_PATH}"
  "-DCMAKE_BUILD_RPATH=${prefix}/lib;${prefix}/lib64"
  "-DCMAKE_CXX_FLAGS=${SANITIZER_FLAGS}" "-DCMAKE_EXE_LINKER_FLAGS=${SANITIZER_FLAGS}")
run(${CMAKE_COMMAND} --build ${build})
run(${build}/consumer)
