# The SVD register map generator, tools/svd2mmregmap.py, in a build: generating register maps at
# build time, and golden output tests of the generator.
# Needs the cmsis-svd python package (tools/requirements.txt), set Python3_EXECUTABLE to select an
# interpreter, e.g. of a virtual environment.
include_guard(GLOBAL)

# the generator, from the functions (a variable of the module would only be set in the directory
# that includes it first)
function(_bitfilled_svd2mmregmap_script VAR)
    set(SCRIPT ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tools/svd2mmregmap.py)
    cmake_path(NORMAL_PATH SCRIPT)
    set(${VAR} ${SCRIPT} PARENT_SCOPE)
endfunction()

# bitfilled_svd2mmregmap_available(<var>)
# Sets <var> to whether the generator can run (Python 3 with cmsis-svd), and reports once if not.
# That's an error with BITFILLED_REQUIRE_SVD_TESTS, so that CI can't skip what needs it.
function(bitfilled_svd2mmregmap_available VAR)
    get_property(CHECKED GLOBAL PROPERTY BITFILLED_SVD2MMREGMAP_CHECKED SET)
    if(NOT CHECKED)
        find_package(Python3 COMPONENTS Interpreter)
        set(AVAILABLE FALSE)
        if(Python3_FOUND)
            execute_process(COMMAND ${Python3_EXECUTABLE} -c "import cmsis_svd"
                RESULT_VARIABLE CMSIS_SVD_MISSING OUTPUT_QUIET ERROR_QUIET)
            if(NOT CMSIS_SVD_MISSING)
                set(AVAILABLE TRUE)
            endif()
        endif()
        if(NOT AVAILABLE)
            if(BITFILLED_REQUIRE_SVD_TESTS)
                message(FATAL_ERROR "BITFILLED_REQUIRE_SVD_TESTS needs Python 3 with the cmsis-svd "
                    "package: pip install -r tools/requirements.txt")
            endif()
            message(STATUS "Python cmsis-svd package not found, svd2mmregmap disabled")
        endif()
        set_property(GLOBAL PROPERTY BITFILLED_SVD2MMREGMAP_CHECKED ${AVAILABLE})
        set_property(GLOBAL PROPERTY BITFILLED_SVD2MMREGMAP_PYTHON "${Python3_EXECUTABLE}")
    endif()
    get_property(AVAILABLE GLOBAL PROPERTY BITFILLED_SVD2MMREGMAP_CHECKED)
    set(${VAR} ${AVAILABLE} PARENT_SCOPE)
endfunction()

function(_bitfilled_svd2mmregmap_command VAR)
    bitfilled_svd2mmregmap_available(AVAILABLE)
    if(NOT AVAILABLE)
        message(FATAL_ERROR "svd2mmregmap can't run, check bitfilled_svd2mmregmap_available() first")
    endif()
    get_property(PYTHON GLOBAL PROPERTY BITFILLED_SVD2MMREGMAP_PYTHON)
    _bitfilled_svd2mmregmap_script(SCRIPT)
    set(${VAR} ${PYTHON} ${SCRIPT} PARENT_SCOPE)
endfunction()

# bitfilled_svd2mmregmap_generate(OUTPUT <header> SVD <file> [ARGS <generator argument>...])
# Generates the register map header OUTPUT from SVD at build time: list OUTPUT among the sources
# of a target, and add its directory to the target's include directories.
function(bitfilled_svd2mmregmap_generate)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "OUTPUT;SVD" "ARGS")
    _bitfilled_svd2mmregmap_command(COMMAND)
    _bitfilled_svd2mmregmap_script(SCRIPT)
    cmake_path(GET ARG_OUTPUT PARENT_PATH OUTPUT_DIR)
    cmake_path(GET ARG_OUTPUT FILENAME OUTPUT_NAME)
    add_custom_command(OUTPUT ${ARG_OUTPUT}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OUTPUT_DIR}
        COMMAND ${COMMAND} ${ARG_SVD} ${ARG_ARGS} -o ${ARG_OUTPUT}
        DEPENDS ${ARG_SVD} ${SCRIPT}
        COMMENT "Generating the register map ${OUTPUT_NAME}"
        VERBATIM
    )
endfunction()

# bitfilled_svd2mmregmap_golden_test(NAME <name> SVD <file> GOLDEN <header> [ARGS <argument>...])
# Tests that the generator makes GOLDEN from SVD with ARGS: the test svd2mmregmap-generate-<name>
# writes the header, svd2mmregmap-golden-<name> compares it (ignoring line endings).
function(bitfilled_svd2mmregmap_golden_test)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "NAME;SVD;GOLDEN" "ARGS")
    _bitfilled_svd2mmregmap_command(COMMAND)
    set(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/svd2mmregmap-${ARG_NAME}.hpp)
    add_test(NAME svd2mmregmap-generate-${ARG_NAME}
        COMMAND ${COMMAND} ${ARG_SVD} ${ARG_ARGS} -o ${OUTPUT}
    )
    add_test(NAME svd2mmregmap-golden-${ARG_NAME}
        COMMAND ${CMAKE_COMMAND} -E compare_files --ignore-eol ${ARG_GOLDEN} ${OUTPUT}
    )
    set_tests_properties(svd2mmregmap-generate-${ARG_NAME} PROPERTIES
        FIXTURES_SETUP svd2mmregmap-${ARG_NAME})
    set_tests_properties(svd2mmregmap-golden-${ARG_NAME} PROPERTIES
        FIXTURES_REQUIRED svd2mmregmap-${ARG_NAME})
endfunction()
