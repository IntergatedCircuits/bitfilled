cmake_minimum_required(VERSION 3.21)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(bitfilled
    VERSION 0.2.0 # keep in sync with bitfilled/bitfilled/version.hpp
    LANGUAGES CXX
    DESCRIPTION "Bit fields for modern C++"
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(GNUInstallDirs)

add_library(${PROJECT_NAME} INTERFACE)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
add_subdirectory(${PROJECT_NAME})
add_subdirectory(bitfield_traits)

# installs the headers and a CMake package, which provides the targets bitfilled::bitfilled and
# bitfilled::bitfield_traits: find_package(bitfilled CONFIG REQUIRED)
option(BITFILLED_INSTALL "Generate the install target" ${PROJECT_IS_TOP_LEVEL})
if(BITFILLED_INSTALL)
    include(CMakePackageConfigHelpers)
    set(BITFILLED_CMAKE_DIR ${CMAKE_INSTALL_DATADIR}/cmake/${PROJECT_NAME})

    install(TARGETS ${PROJECT_NAME} bitfield_traits EXPORT ${PROJECT_NAME}Targets)
    # the headers keep their include paths: <bitfilled.hpp>, <bitfilled/bits.hpp>, ...
    install(DIRECTORY ${PROJECT_NAME}/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
        FILES_MATCHING PATTERN "*.hpp"
    )
    install(FILES bitfield_traits/bitfield_traits.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/bitfield_traits
    )
    # header-only, without dependencies: the exported targets are the whole package configuration
    install(EXPORT ${PROJECT_NAME}Targets
        FILE ${PROJECT_NAME}Config.cmake
        NAMESPACE ${PROJECT_NAME}::
        DESTINATION ${BITFILLED_CMAKE_DIR}
    )
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        COMPATIBILITY SameMinorVersion
        ARCH_INDEPENDENT
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        DESTINATION ${BITFILLED_CMAKE_DIR}
    )
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_CROSSCOMPILING)
    set(BITFILLED_TESTS_DEFAULT ON)
else()
    set(BITFILLED_TESTS_DEFAULT OFF)
endif()
option(BITFILLED_TESTS "Enable unit testing" ${BITFILLED_TESTS_DEFAULT})
# the SVD generator's tests and example are skipped without the cmsis-svd python package, unless:
option(BITFILLED_REQUIRE_SVD_TESTS "Fail without cmsis-svd, instead of skipping its tests" OFF)
# test coverage with GCC or Clang, reported by the bitfilled-coverage target (cmake/coverage.cmake)
option(BITFILLED_COVERAGE "Measure the test coverage" OFF)
# cross-compiled with cmake/arm-none-eabi.cmake, see test/qemu/CMakeLists.txt
option(BITFILLED_QEMU_TESTS "Enable the QEMU tests (Cortex-M4 firmware)" OFF)
if(BITFILLED_QEMU_TESTS AND NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "BITFILLED_QEMU_TESTS needs a cross build: "
        "cmake -S . -B build/qemu --toolchain cmake/arm-none-eabi.cmake -DBITFILLED_QEMU_TESTS=ON")
endif()
# the examples of example/ (run as tests on the host, only compiled in a cross build)
option(BITFILLED_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
if(BITFILLED_TESTS OR BITFILLED_QEMU_TESTS OR BITFILLED_EXAMPLES)
    enable_testing()
endif()
if(BITFILLED_TESTS)
    add_subdirectory(test)
endif()
if(BITFILLED_QEMU_TESTS)
    add_subdirectory(test/qemu)
endif()
if(BITFILLED_EXAMPLES)
    add_subdirectory(example)
endif()
