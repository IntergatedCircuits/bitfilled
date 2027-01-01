set(BITFILLED_HEADERS
    bitfilled.hpp
    ${PROJECT_NAME}/access.hpp
    ${PROJECT_NAME}/atomic_field.hpp
    ${PROJECT_NAME}/atomic_storage.hpp
    ${PROJECT_NAME}/base_ops.hpp
    ${PROJECT_NAME}/bitband_ops.hpp
    ${PROJECT_NAME}/bits.hpp
    ${PROJECT_NAME}/builder.hpp
    ${PROJECT_NAME}/bytes.hpp
    ${PROJECT_NAME}/concepts.hpp
    ${PROJECT_NAME}/group.hpp
    ${PROJECT_NAME}/integer.hpp
    ${PROJECT_NAME}/macros.hpp
    ${PROJECT_NAME}/mmreg.hpp
    ${PROJECT_NAME}/size.hpp
    ${PROJECT_NAME}/span.hpp
    ${PROJECT_NAME}/span_props.hpp
    ${PROJECT_NAME}/version.hpp
)
list(TRANSFORM BITFILLED_HEADERS PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)

# the headers are listed for IDEs, only in the build tree (an installed target can't refer to
# the source tree, the headers are installed by the top-level CMakeLists.txt)
target_sources(${PROJECT_NAME}
    INTERFACE
        "$<BUILD_INTERFACE:${BITFILLED_HEADERS}>"
)

target_include_directories(${PROJECT_NAME}
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}>
)

# users inherit the C++20 requirement, unless the toolchain forces the compiler (e.g. the MCUXpresso
# SDK): CMake knows no compile features then, and the requirement would fail at generate time
if(CMAKE_CXX_COMPILE_FEATURES)
    target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_20)
endif()
