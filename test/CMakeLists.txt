include(get_cpm)
CPMAddPackage("gh:boost-ext/ut@2.3.1")
include(CTest)

add_library(${PROJECT_NAME}-build-test OBJECT main.cpp)
add_executable(${PROJECT_NAME}-test)
target_sources(${PROJECT_NAME}-test
    PRIVATE
        bytes.test.cpp
        concepts.test.cpp
        integer.test.cpp
        size.test.cpp
        variable_bits.test.cpp
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:builder.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:group.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:mmreg.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:span.test.cpp>
)
target_link_libraries(${PROJECT_NAME}-build-test
    PUBLIC
        ${PROJECT_NAME}
)
target_link_libraries(${PROJECT_NAME}-test
    PRIVATE
        ${PROJECT_NAME}-build-test
        ut
)
add_test(NAME ${PROJECT_NAME}-test COMMAND ${PROJECT_NAME}-test)

# customizes BITFILLED_ASSERT, which must be the same in all translation units of a program
add_executable(${PROJECT_NAME}-index-check-test index_check.test.cpp)
target_link_libraries(${PROJECT_NAME}-index-check-test
    PRIVATE
        ${PROJECT_NAME}
        ut
)
add_test(NAME ${PROJECT_NAME}-index-check-test COMMAND ${PROJECT_NAME}-index-check-test)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(${PROJECT_NAME}-build-test PUBLIC /W4 /WX /permissive-)
    return()
endif()

# https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
# https://embeddedartistry.com/blog/2023/09/20/leveraging-your-toolchain-to-improve-security/
foreach(TEST_TARGET ${PROJECT_NAME}-test ${PROJECT_NAME}-index-check-test)
target_link_options(${TEST_TARGET}
    PRIVATE
        -fsanitize=bounds,signed-integer-overflow,address,undefined
)
target_compile_options(${TEST_TARGET}
    PRIVATE
        -ftrivial-auto-var-init=pattern
        -fstack-protector-all
        -fno-omit-frame-pointer
        -fsanitize=bounds,signed-integer-overflow,address,undefined
        -Wall
        -Wextra
        -Werror
        -Wformat=2
        -Wsign-conversion
        -Wuninitialized
        -Wcast-qual
        -Wshadow
        -Wimplicit-fallthrough
        -Wfloat-equal
        -Wstack-protector
        $<$<CXX_COMPILER_ID:GNU>:
            -fconcepts-diagnostics-depth=20
            #-fanalyzer
            -Wshift-overflow=2
            -Warray-bounds=2
            -Wstringop-overflow=4
            -Wuse-after-free=3
            -Wformat-overflow=2
            -Wformat-truncation=2
            -Wformat-signedness
            -Wlogical-op
            -Wduplicated-cond
            -Wduplicated-branches
            #-Wswitch-default
            -Wcast-align=strict
            -Wno-error=maybe-uninitialized
            -Wno-error=uninitialized
        >
        $<$<CXX_COMPILER_ID:Clang>:
            -Wshift-sign-overflow
            -Warray-bounds-pointer-arithmetic
            -Wformat-type-confusion
            -Wcast-align
            -Wconditional-uninitialized
            -Wloop-analysis
            -Wtautological-constant-in-range-compare
            -Wcomma
            -Wassign-enum
            -Wunreachable-code-aggressive
        >
        -Wno-unknown-pragmas
)
endforeach()

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    find_program(CLANG_TIDY_EXE NAMES "clang-tidy" "clang-tidy-20")
    # main.cpp checks the library headers, so it uses the library's configuration,
    # not the relaxed one of the tests in this directory
    set_target_properties(${PROJECT_NAME}-build-test
        PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_EXE};--config-file=${PROJECT_SOURCE_DIR}/.clang-tidy"
    )
    message(STATUS "Enabled clang-tidy for ${PROJECT_NAME}-test")
endif()
