# The examples: complete programs, one topic each, which the documentation shows and links to.
# Built by CI with every compiler, so the code shown to readers always compiles. The examples that
# run on the host are tests, which check their output. Register examples run on simulated registers
# in RAM on the host; those that need the hardware are only compiled. Cross-compiled (e.g. with
# cmake/arm-none-eabi.cmake), all examples are only compiled.

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(EXAMPLE_WARNINGS /W4 /WX /permissive-)
else()
    set(EXAMPLE_WARNINGS -Wall -Wextra -Werror -Wsign-conversion -Wshadow)
endif()

# bitfilled_example(NAME [COMPILE_ONLY] [NO_MSVC] [OUTPUT line...])
# builds NAME.cpp; unless COMPILE_ONLY, runs it as a test, which passes if its output has the
# OUTPUT lines (regular expressions), in this order
function(bitfilled_example NAME)
    cmake_parse_arguments(PARSE_ARGV 1 EXAMPLE "COMPILE_ONLY;NO_MSVC" "" "OUTPUT")
    if(EXAMPLE_NO_MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        return()
    endif()
    set(TARGET ${PROJECT_NAME}-example-${NAME})
    if(EXAMPLE_COMPILE_ONLY OR CMAKE_CROSSCOMPILING)
        add_library(${TARGET} OBJECT ${NAME}.cpp)
    else()
        add_executable(${TARGET} ${NAME}.cpp)
        add_test(NAME ${TARGET} COMMAND ${TARGET})
        if(EXAMPLE_OUTPUT)
            # PASS_REGULAR_EXPRESSION ignores the exit status: the whole output is matched
            list(JOIN EXAMPLE_OUTPUT "[\r\n]+" EXAMPLE_REGEX)
            set_tests_properties(${TARGET} PROPERTIES PASS_REGULAR_EXPRESSION "${EXAMPLE_REGEX}")
        endif()
    endif()
    target_link_libraries(${TARGET} PRIVATE ${PROJECT_NAME})
    target_compile_options(${TARGET} PRIVATE ${EXAMPLE_WARNINGS})
endfunction()

# general purpose (also on MSVC)
bitfilled_example(hello_bitfilled OUTPUT
    "boolean: 1, enumerated: 3, bitset\\[3\\]: 1"
    "flags: 0x00080087"
)
bitfilled_example(packed_integer OUTPUT
    "value: 0x12345b"
    "bytes: 12 34 5b"
    "label: 0xabcde, traffic class: 1, bottom of stack: 1"
)
bitfilled_example(ipv4_header OUTPUT
    "version: 4, header length: 5 words, total length: 115"
    "don't fragment: 1, TTL: 64, protocol: 17"
    "source: 192\\.168\\.0\\.1"
    "destination: 192\\.168\\.0\\.199"
    "source after writing octet 3: 0xc0a80007"
    "bytes 6\\.\\.7 after writing the fragment offset: 52 34"
)
bitfilled_example(runtime_bits OUTPUT
    "speed: 1234"
    "gear: 5"
    "rpm: 3000"
    "bits 60\\.\\.70 of 8 bytes: rejected"
    "rpm \\(static position\\): 3000"
)
bitfilled_example(builder NO_MSVC OUTPUT
    "initial: 0x2805, modified: 0x280b"
    "header: 45 00 05 dc"
)
bitfilled_example(atomic_storage NO_MSVC OUTPUT
    "events: 0x28, then: 0x00"
    "state: 2, errors: 2, overrun: 1, events: 0x01, attempts: 2"
    "word: 0x00800000"
    "claimed buffers: 33, 40"
)

# memory-mapped registers (not on MSVC)
bitfilled_example(systick NO_MSVC OUTPUT
    "CSR: 0x00000007, RVR: 0x000003e7"
    "enabled: 1, interrupt: 1, wrapped: 0"
)
bitfilled_example(write_actions NO_MSVC OUTPUT
    "mode write, with the masks: 0x20, without: 0x23"
    "overrun acknowledged: 0x22"
    "line 2 acknowledged: 0x004"
)
bitfilled_example(write_once NO_MSVC OUTPUT
    "CFG: 0xc3e8"
    "CFG \\(constant\\): 0xc3e8"
    "CMD: 0xaaaa"
)
bitfilled_example(groups_and_views NO_MSVC OUTPUT
    "TSR after aborting mailbox 2: 0x00800000"
    "mailbox 1: ok, TSR written: 0x00000302"
    "CCMR1: 0x31, output mode: 3"
)
bitfilled_example(register_arrays NO_MSVC OUTPUT
    "AFRL: 0x00000700, AFRH: 0x00000700"
    "SQR1: 0x00600000, SQR2: 0x00000002, SQR3: 0x12509023"
)
bitfilled_example(bitband COMPILE_ONLY NO_MSVC)

# a register map generated from an SVD file at build time
# (needs the cmsis-svd python package, tools/requirements.txt)
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    include(svd2mmregmap)
    bitfilled_svd2mmregmap_available(SVD2MMREGMAP_AVAILABLE)
    if(SVD2MMREGMAP_AVAILABLE)
        set(EXAMPLE_REGMAP_DIR ${CMAKE_CURRENT_BINARY_DIR}/regmap)
        bitfilled_svd2mmregmap_generate(OUTPUT ${EXAMPLE_REGMAP_DIR}/example_device.hpp
            SVD ${CMAKE_CURRENT_SOURCE_DIR}/svd/example_device.svd
            ARGS --enums
        )
        bitfilled_example(svd_regmap COMPILE_ONLY)
        target_sources(${PROJECT_NAME}-example-svd_regmap
            PRIVATE ${EXAMPLE_REGMAP_DIR}/example_device.hpp)
        target_include_directories(${PROJECT_NAME}-example-svd_regmap PRIVATE ${EXAMPLE_REGMAP_DIR})
    endif()
endif()
