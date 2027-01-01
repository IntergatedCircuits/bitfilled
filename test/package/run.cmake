# Builds and runs the project in this directory from scratch, with bitfilled from MODE:
#   install       the package installed from the build tree BITFILLED_BINARY_DIR
#   subdirectory  the source tree
# cmake -DMODE=... -DWORK_DIR=... [-D...] -P run.cmake, see test/CMakeLists.txt for the variables
cmake_minimum_required(VERSION 3.21)

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE RESULT)
    if(NOT RESULT EQUAL 0)
        list(JOIN ARGN " " COMMAND_LINE)
        message(FATAL_ERROR "failed (${RESULT}): ${COMMAND_LINE}")
    endif()
endfunction()

# no files of an earlier run, e.g. headers that aren't installed anymore
file(REMOVE_RECURSE ${WORK_DIR})

if(MODE STREQUAL "install")
    run(${CMAKE_COMMAND} --install ${BITFILLED_BINARY_DIR} --config ${CONFIG}
        --prefix ${WORK_DIR}/prefix)
    set(SOURCE_ARGS -DCMAKE_PREFIX_PATH=${WORK_DIR}/prefix)
elseif(MODE STREQUAL "subdirectory")
    cmake_path(SET ROOT NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../..)
    set(SOURCE_ARGS -DBITFILLED_SUBDIRECTORY=${ROOT})
else()
    message(FATAL_ERROR "unknown MODE: ${MODE}")
endif()

set(GENERATOR_ARGS -G ${GENERATOR})
if(GENERATOR_PLATFORM)
    list(APPEND GENERATOR_ARGS -A ${GENERATOR_PLATFORM})
endif()
run(${CMAKE_COMMAND} -S ${CMAKE_CURRENT_LIST_DIR} -B ${WORK_DIR}/build ${GENERATOR_ARGS}
    -DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}
    -DCMAKE_CXX_COMPILER=${CXX_COMPILER}
    -DCMAKE_BUILD_TYPE=${CONFIG}
    -DBITFILLED_EXPECTED_VERSION=${VERSION}
    ${SOURCE_ARGS})
run(${CMAKE_COMMAND} --build ${WORK_DIR}/build --config ${CONFIG})
run(${CMAKE_CTEST_COMMAND} --test-dir ${WORK_DIR}/build -C ${CONFIG} --output-on-failure)
