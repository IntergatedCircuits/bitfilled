# A project that uses bitfilled the ways that docs/getting-started/installation.md describes.
# Configured by run.cmake, as a project of its own.
cmake_minimum_required(VERSION 3.21)
project(bitfilled-package-test LANGUAGES CXX)

# the source tree to add, or empty to find the installed package
set(BITFILLED_SUBDIRECTORY "" CACHE PATH "bitfilled source tree")
set(BITFILLED_EXPECTED_VERSION "" CACHE STRING "the version of bitfilled")

if(BITFILLED_SUBDIRECTORY)
    add_subdirectory(${BITFILLED_SUBDIRECTORY} bitfilled)
    # nothing but the libraries is added to the build of a user
    foreach(OPTION TESTS EXAMPLES INSTALL)
        if(BITFILLED_${OPTION})
            message(FATAL_ERROR "BITFILLED_${OPTION} is on in a subdirectory")
        endif()
    endforeach()
else()
    find_package(bitfilled ${BITFILLED_EXPECTED_VERSION} EXACT CONFIG REQUIRED)
    message(STATUS "Found bitfilled ${bitfilled_VERSION} in ${bitfilled_DIR}")
endif()

# the C++ standard isn't set here: it's a requirement of the library
add_executable(package-test main.cpp)
target_link_libraries(package-test PRIVATE bitfilled::bitfilled bitfilled::bitfield_traits)
target_compile_definitions(package-test
    PRIVATE EXPECTED_VERSION="${BITFILLED_EXPECTED_VERSION}")

enable_testing()
add_test(NAME package-test COMMAND package-test)
