cmake_minimum_required(VERSION 3.21)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(bitfilled
    VERSION 0.1.0
    LANGUAGES CXX
    DESCRIPTION "Bit fields for modern C++"
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(GNUInstallDirs)

add_library(${PROJECT_NAME} INTERFACE)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
add_subdirectory(${PROJECT_NAME})

# installs the headers and a CMake package, which provides the target bitfilled::bitfilled:
# find_package(bitfilled CONFIG REQUIRED)
option(BITFILLED_INSTALL "Generate the install target" ${PROJECT_IS_TOP_LEVEL})
if(BITFILLED_INSTALL)
    include(CMakePackageConfigHelpers)
    set(BITFILLED_CMAKE_DIR ${CMAKE_INSTALL_DATADIR}/cmake/${PROJECT_NAME})

    install(TARGETS ${PROJECT_NAME} EXPORT ${PROJECT_NAME}Targets)
    # the headers keep their include paths: <bitfilled.hpp>, <bitfilled/bits.hpp>, ...
    install(DIRECTORY ${PROJECT_NAME}/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
        FILES_MATCHING PATTERN "*.hpp"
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

option(BITFILLED_TESTS "Enable unit testing" ${PROJECT_IS_TOP_LEVEL})
if(BITFILLED_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
