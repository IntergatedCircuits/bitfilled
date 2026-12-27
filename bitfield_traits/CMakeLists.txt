# bitfield_traits: compile-time traits of the implementation-defined layout of standard C++ bit
# fields (packing, straddling, endianness, overflow), independent of bitfilled
add_library(bitfield_traits INTERFACE)
add_library(${PROJECT_NAME}::bitfield_traits ALIAS bitfield_traits)

target_sources(bitfield_traits
    INTERFACE
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/bitfield_traits.hpp>"
)

target_include_directories(bitfield_traits
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/bitfield_traits>
)

target_compile_features(bitfield_traits INTERFACE cxx_std_20)
