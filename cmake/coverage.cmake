# Test coverage with GCC or Clang (gcov format), reported by gcovr 8+ (pip install gcovr).
# Independent of bitfilled, usable with any CMake project:
#   list(APPEND CMAKE_MODULE_PATH <dir of this file>)
#   include(coverage)
#   add_coverage_report(mylib-coverage
#       TARGETS mylib-test        # instrumented
#       TESTS mylib-test          # run by the report
#       FILTERS ${PROJECT_SOURCE_DIR}/include/
#   )
#   cmake --build <build dir> --target mylib-coverage
# With Clang, the coverage data is read by its llvm-cov (`llvm-cov gcov`). Other compilers (e.g.
# MSVC) get a warning, and no instrumentation or report.
include_guard(GLOBAL)

# whether the compiler's coverage is supported, warning once if not
function(_coverage_supported VAR)
    if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        set(${VAR} TRUE PARENT_SCOPE)
        return()
    endif()
    get_property(WARNED GLOBAL PROPERTY COVERAGE_UNSUPPORTED_WARNED)
    if(NOT WARNED)
        message(WARNING "Coverage is only supported with GCC and Clang, not ${CMAKE_CXX_COMPILER_ID}")
        set_property(GLOBAL PROPERTY COVERAGE_UNSUPPORTED_WARNED TRUE)
    endif()
    set(${VAR} FALSE PARENT_SCOPE)
endfunction()

# target_coverage(<target>...)
# Compiles and links the targets with coverage instrumentation, without optimization (so that the
# lines of inlined code, e.g. of header-only libraries, are attributed to their source). The counters
# are atomic, as those of multi-threaded programs are corrupted otherwise, which gcovr rejects.
function(target_coverage)
    _coverage_supported(SUPPORTED)
    if(NOT SUPPORTED)
        return()
    endif()
    foreach(TARGET ${ARGN})
        target_compile_options(${TARGET} PRIVATE --coverage -fprofile-update=atomic -O0)
        target_link_options(${TARGET} PRIVATE --coverage)
    endforeach()
endfunction()

# add_coverage_report(<name> TESTS <test>... [TARGETS <target>...] [FILTERS <path>...]
#                     [EXCLUDES <path>...] [ROOT <dir>] [OUTPUT_DIR <dir>] [GCOVR_ARGS <arg>...])
# Instruments the TARGETS (see target_coverage()), and adds the target <name>, which builds them,
# runs the TESTS (labeled <name> for that), and reports their coverage of the sources matching
# FILTERS (regular expressions of paths, e.g. directories; default: all under ROOT) and not
# EXCLUDES, in OUTPUT_DIR (default: ${CMAKE_BINARY_DIR}/<name>): index.html (per file and line),
# coverage.xml (Cobertura, for CI services), and a summary on the console. The paths are reported
# relative to ROOT (default: ${PROJECT_SOURCE_DIR}). Lines of several template instances count once.
# The coverage data is deleted after each report, so that the next one is of its own test run.
# Without gcovr (or the gcov of the compiler), the targets are still instrumented, but there is no
# report.
function(add_coverage_report NAME)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "ROOT;OUTPUT_DIR"
        "TESTS;TARGETS;FILTERS;EXCLUDES;GCOVR_ARGS")
    if(NOT ARG_TESTS)
        message(FATAL_ERROR "add_coverage_report: TESTS is required")
    endif()
    _coverage_supported(SUPPORTED)
    if(NOT SUPPORTED)
        return()
    endif()
    target_coverage(${ARG_TARGETS})
    if(NOT ARG_ROOT)
        set(ARG_ROOT ${PROJECT_SOURCE_DIR})
    endif()
    if(NOT ARG_OUTPUT_DIR)
        set(ARG_OUTPUT_DIR ${CMAKE_BINARY_DIR}/${NAME})
    endif()

    find_program(GCOVR_EXE gcovr)
    # the gcov of the compiler's version reads its coverage data
    string(REGEX MATCH "^[0-9]+" COMPILER_MAJOR "${CMAKE_CXX_COMPILER_VERSION}")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        find_program(GCOV_EXE NAMES gcov-${COMPILER_MAJOR} gcov)
        set(GCOV_COMMAND "${GCOV_EXE}")
    else()
        find_program(LLVM_COV_EXE NAMES llvm-cov-${COMPILER_MAJOR} llvm-cov
            HINTS /usr/lib/llvm-${COMPILER_MAJOR}/bin)
        set(GCOV_EXE ${LLVM_COV_EXE})
        set(GCOV_COMMAND "${LLVM_COV_EXE} gcov")
    endif()
    if(NOT GCOVR_EXE OR NOT GCOV_EXE)
        message(STATUS "gcovr or gcov (llvm-cov with Clang) not found, ${NAME} disabled")
        return()
    endif()

    set_property(TEST ${ARG_TESTS} APPEND PROPERTY LABELS ${NAME})
    set(FILTER_ARGS)
    foreach(FILTER ${ARG_FILTERS})
        list(APPEND FILTER_ARGS --filter ${FILTER})
    endforeach()
    foreach(EXCLUDE ${ARG_EXCLUDES})
        list(APPEND FILTER_ARGS --exclude ${EXCLUDE})
    endforeach()
    add_custom_target(${NAME}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${ARG_OUTPUT_DIR}
        COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} -C $<CONFIG>
            --label-regex ^${NAME}$ --output-on-failure
        COMMAND ${GCOVR_EXE}
            --root ${ARG_ROOT}
            --object-directory ${CMAKE_BINARY_DIR}
            --gcov-executable "${GCOV_COMMAND}"
            ${FILTER_ARGS}
            # a line counts once, not once per template instance
            --merge-lines
            --exclude-unreachable-branches
            --exclude-throw-branches
            --html-details ${ARG_OUTPUT_DIR}/index.html
            --cobertura ${ARG_OUTPUT_DIR}/coverage.xml
            --print-summary
            --delete
            ${ARG_GCOVR_ARGS}
        DEPENDS ${ARG_TARGETS}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Running the tests of ${NAME}, and reporting their coverage in ${ARG_OUTPUT_DIR}"
        VERBATIM
    )
endfunction()
