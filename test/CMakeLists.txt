include(get_cpm)
CPMAddPackage("gh:boost-ext/ut@2.3.1")
include(CTest)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

add_library(${PROJECT_NAME}-build-test OBJECT main.cpp)
add_executable(${PROJECT_NAME}-test)
target_sources(${PROJECT_NAME}-test
    PRIVATE
        bitfield_traits.test.cpp
        bytes.test.cpp
        concepts.test.cpp
        integer.test.cpp
        size.test.cpp
        variable_bits.test.cpp
        version.test.cpp
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:atomic.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:builder.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:group.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:mmreg.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:span.test.cpp>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:svd2mmregmap.test.cpp>
)
set_source_files_properties(version.test.cpp PROPERTIES COMPILE_DEFINITIONS
    "BITFILLED_PROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};BITFILLED_PROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR};BITFILLED_PROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
)
target_link_libraries(${PROJECT_NAME}-build-test
    PUBLIC
        ${PROJECT_NAME}
        bitfield_traits
)
target_link_libraries(${PROJECT_NAME}-test
    PRIVATE
        ${PROJECT_NAME}-build-test
        Threads::Threads # atomic.test.cpp
        ut
)
add_test(NAME ${PROJECT_NAME}-test COMMAND ${PROJECT_NAME}-test)

set(HEADER_ROOT ${PROJECT_SOURCE_DIR}/${PROJECT_NAME})
file(GLOB_RECURSE BITFILLED_HEADERS CONFIGURE_DEPENDS ${HEADER_ROOT}/*.hpp)
# header_check/<header>.inc: the usage of a header, compiled after it, to check that the header
# also provides what its usage needs (e.g. the types the macros expand to)
set(HEADER_CHECK_USAGE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/header_check)
file(GLOB_RECURSE HEADER_CHECK_USAGES CONFIGURE_DEPENDS ${HEADER_CHECK_USAGE_ROOT}/*.inc)

# compile each library header on its own (twice, to check its include guard),
# so that every header includes everything it needs
include(header_check)
add_header_check(${PROJECT_NAME}-header-check
    LIBRARY ${PROJECT_NAME}
    HEADERS ${BITFILLED_HEADERS} # all of them, also checking that the target lists them
    USAGE_DIR ${HEADER_CHECK_USAGE_ROOT}
    LINK ${PROJECT_NAME}-build-test
)

# the single header, compiled on its own, and with each header usage check
include(single_header)
bitfilled_single_header_check(TARGET ${PROJECT_NAME}-single-header-check
    HEADERS ${BITFILLED_HEADERS}
    USAGES ${HEADER_CHECK_USAGES}
)
if(TARGET ${PROJECT_NAME}-single-header-check)
    set(BITFILLED_SINGLE_HEADER_CHECK ${PROJECT_NAME}-single-header-check)
endif()

# customizes BITFILLED_ASSERT, which must be the same in all translation units of a program
add_executable(${PROJECT_NAME}-index-check-test index_check.test.cpp)
target_link_libraries(${PROJECT_NAME}-index-check-test
    PRIVATE
        ${PROJECT_NAME}
        ut
)
add_test(NAME ${PROJECT_NAME}-index-check-test COMMAND ${PROJECT_NAME}-index-check-test)

# a separate project that uses the library as an installed package, and as a subdirectory
foreach(PACKAGE_MODE install subdirectory)
    if(PACKAGE_MODE STREQUAL "install" AND NOT BITFILLED_INSTALL)
        continue()
    endif()
    add_test(NAME ${PROJECT_NAME}-package-${PACKAGE_MODE}-test
        COMMAND ${CMAKE_COMMAND}
            -DMODE=${PACKAGE_MODE}
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/package-${PACKAGE_MODE}
            -DBITFILLED_BINARY_DIR=${PROJECT_BINARY_DIR}
            -DVERSION=${PROJECT_VERSION}
            # a build type is needed to select the configuration, if the build tree has none
            -DCONFIG=$<IF:$<BOOL:$<CONFIG>>,$<CONFIG>,Release>
            -DGENERATOR=${CMAKE_GENERATOR}
            -DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}
            -DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}
            -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/package/run.cmake
    )
endforeach()

# golden output tests of the SVD register map generator
include(svd2mmregmap)
bitfilled_svd2mmregmap_available(SVD2MMREGMAP_AVAILABLE)
if(SVD2MMREGMAP_AVAILABLE)
    # generate NAME.hpp from test.svd with the given generator arguments,
    # and compare it with the golden svd2mmregmap/NAME.hpp
    function(svd2mmregmap_golden_test NAME)
        bitfilled_svd2mmregmap_golden_test(NAME ${NAME}
            SVD ${CMAKE_CURRENT_SOURCE_DIR}/svd2mmregmap/test.svd
            GOLDEN ${CMAKE_CURRENT_SOURCE_DIR}/svd2mmregmap/${NAME}.hpp
            ARGS ${ARGN}
        )
    endfunction()
    svd2mmregmap_golden_test(test --enums --bitband)
    svd2mmregmap_golden_test(test_infer EVT --enums --infer-write-actions --namespace test_infer)
    svd2mmregmap_golden_test(test_macro ACC UART --ops-macro --namespace test_macro)
    svd2mmregmap_golden_test(test_nospans SPN --no-spans --namespace test_nospans)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        # an --ops-macro header requires its macros
        add_test(NAME svd2mmregmap-ops-macro-required
            COMMAND ${CMAKE_CXX_COMPILER} -std=c++20 -fsyntax-only -x c++
                -I${PROJECT_SOURCE_DIR}/bitfilled
                ${CMAKE_CURRENT_SOURCE_DIR}/svd2mmregmap/test_macro.hpp
        )
        set_tests_properties(svd2mmregmap-ops-macro-required PROPERTIES
            PASS_REGULAR_EXPRESSION "define BF_ACC_MMR_OPS")
    endif()
endif()

# coverage of the library by the tests (BITFILLED_COVERAGE, see cmake/coverage.cmake)
if(BITFILLED_COVERAGE)
    include(coverage)
    add_coverage_report(${PROJECT_NAME}-coverage
        TARGETS ${PROJECT_NAME}-test ${PROJECT_NAME}-index-check-test
        TESTS ${PROJECT_NAME}-test ${PROJECT_NAME}-index-check-test
        FILTERS ${HEADER_ROOT}/ ${PROJECT_SOURCE_DIR}/bitfield_traits/
        OUTPUT_DIR ${CMAKE_BINARY_DIR}/coverage
    )
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(${PROJECT_NAME}-build-test PUBLIC /W4 /WX /permissive-)
    if(BITFILLED_SINGLE_HEADER_CHECK)
        target_compile_options(${BITFILLED_SINGLE_HEADER_CHECK} PRIVATE /W4 /WX /permissive-)
    endif()
    return()
endif()

# https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
# https://embeddedartistry.com/blog/2023/09/20/leveraging-your-toolchain-to-improve-security/
foreach(TEST_TARGET ${PROJECT_NAME}-test ${PROJECT_NAME}-index-check-test ${PROJECT_NAME}-header-check
        ${BITFILLED_SINGLE_HEADER_CHECK})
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

# the atomic storage tests again with ThreadSanitizer (which excludes AddressSanitizer), where its
# programs can be built and run: it needs a runtime library, and support for the memory layout of
# the kernel. It finds data races, not lost updates, which the tests detect by comparing the values.
include(CheckCXXSourceRuns)
set(CMAKE_REQUIRED_FLAGS -fsanitize=thread)
set(CMAKE_REQUIRED_LINK_OPTIONS -fsanitize=thread)
check_cxx_source_runs("int main() { return 0; }" BITFILLED_THREAD_SANITIZER)
unset(CMAKE_REQUIRED_FLAGS)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(BITFILLED_THREAD_SANITIZER)
    add_executable(${PROJECT_NAME}-atomic-tsan-test atomic.test.cpp main.cpp)
    target_link_libraries(${PROJECT_NAME}-atomic-tsan-test
        PRIVATE
            ${PROJECT_NAME}
            bitfield_traits
            Threads::Threads
            ut
    )
    target_compile_options(${PROJECT_NAME}-atomic-tsan-test
        PRIVATE -fsanitize=thread -Wall -Wextra -Werror)
    target_link_options(${PROJECT_NAME}-atomic-tsan-test PRIVATE -fsanitize=thread)
    add_test(NAME ${PROJECT_NAME}-atomic-tsan-test COMMAND ${PROJECT_NAME}-atomic-tsan-test)
endif()

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    find_program(CLANG_TIDY_EXE NAMES "clang-tidy" "clang-tidy-20")
    # main.cpp checks the library headers, so it uses the library's configuration,
    # not the relaxed one of the tests in this directory
    set_target_properties(${PROJECT_NAME}-build-test
        PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_EXE};--config-file=${PROJECT_SOURCE_DIR}/.clang-tidy"
    )
    message(STATUS "Enabled clang-tidy for ${PROJECT_NAME}-test")

    # misc-include-cleaner only reports the main file of a translation unit,
    # so each header is checked as the main file
    if(CLANG_TIDY_EXE)
        set(INCLUDE_CLEANER_STANDARD 20)
        if(CMAKE_CXX_STANDARD)
            set(INCLUDE_CLEANER_STANDARD ${CMAKE_CXX_STANDARD})
        endif()
        set(INCLUDE_CLEANER_STAMPS)
        foreach(HEADER ${BITFILLED_HEADERS})
            file(RELATIVE_PATH HEADER_INCLUDE ${HEADER_ROOT} ${HEADER})
            string(REPLACE "/" "_" STAMP_NAME ${HEADER_INCLUDE})
            set(STAMP ${CMAKE_CURRENT_BINARY_DIR}/include-cleaner-${STAMP_NAME}.stamp)
            add_custom_command(OUTPUT ${STAMP}
                COMMAND ${CLANG_TIDY_EXE} --quiet
                    --config-file=${PROJECT_SOURCE_DIR}/.clang-tidy
                    --checks=-*,misc-include-cleaner --warnings-as-errors=* ${HEADER}
                    -- -x c++ -std=c++${INCLUDE_CLEANER_STANDARD} -I${HEADER_ROOT}
                    -Wno-pragma-once-outside-header
                COMMAND ${CMAKE_COMMAND} -E touch ${STAMP}
                DEPENDS ${BITFILLED_HEADERS}
                COMMENT "Checking the includes of ${HEADER_INCLUDE}"
                VERBATIM
            )
            list(APPEND INCLUDE_CLEANER_STAMPS ${STAMP})
        endforeach()
        add_custom_target(${PROJECT_NAME}-include-cleaner ALL DEPENDS ${INCLUDE_CLEANER_STAMPS})
    endif()
endif()
