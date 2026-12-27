# QEMU tests: a firmware for QEMU's mps2-an386 machine (Cortex-M4 with bit-band), which checks the
# bus accesses and side effects of the bit field operations on real (emulated) registers.
# Cross-compiled in a separate build tree, e.g.:
#   cmake -S . -B build/qemu --toolchain cmake/arm-none-eabi.cmake -DBITFILLED_QEMU_TESTS=ON
#   cmake --build build/qemu
#   ctest --test-dir build/qemu --output-on-failure
# Set QEMU_SYSTEM_ARM to select the emulator.

# the build type of the reference results (and of CI), unless one is given
get_property(QEMU_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT QEMU_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "Build type" FORCE)
endif()

find_program(QEMU_SYSTEM_ARM qemu-system-arm REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(QEMU_TEST ${PROJECT_NAME}-qemu-test)
set(QEMU_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/mps2-an386.ld)
add_executable(${QEMU_TEST} main.cpp startup.cpp)
target_link_libraries(${QEMU_TEST} PRIVATE ${PROJECT_NAME})
target_compile_options(${QEMU_TEST}
    PRIVATE
        -fno-exceptions
        -fno-rtti
        -fno-threadsafe-statics
        -ffunction-sections
        -fdata-sections
        -Wall
        -Wextra
        -Werror
        -Wsign-conversion
        -Wshadow
        -Wcast-qual
)
# newlib's semihosting runtime (rdimon) provides printf and the exit status,
# startup.cpp replaces its startup code
target_link_options(${QEMU_TEST}
    PRIVATE
        -nostartfiles
        --specs=rdimon.specs
        -T${QEMU_LINKER_SCRIPT}
        -Wl,--gc-sections
)
set_target_properties(${QEMU_TEST} PROPERTIES SUFFIX .elf LINK_DEPENDS ${QEMU_LINKER_SCRIPT})

# UART0 receives these bytes, one at a time: the next one arrives after the previous one is read
# from DATA (check_trace.py expects them to be 'r')
string(REPEAT "r" 256 QEMU_UART0_RX)
set(QEMU_UART0_RX_FILE ${CMAKE_CURRENT_BINARY_DIR}/uart0-rx.txt)
file(WRITE ${QEMU_UART0_RX_FILE} "${QEMU_UART0_RX}")

# the QEMU command line running the firmware, with UART0's transmitted bytes written to OUTPUT
function(qemu_command VAR OUTPUT)
    set(${VAR}
        ${QEMU_SYSTEM_ARM} -M mps2-an386 -nodefaults -nic none -display none
        -semihosting-config enable=on,target=native
        -chardev file,id=uart0,path=${OUTPUT},input-path=${QEMU_UART0_RX_FILE}
        -serial chardev:uart0
        -kernel $<TARGET_FILE:${QEMU_TEST}>
        PARENT_SCOPE
    )
endfunction()

# the firmware checks the register state after each case
qemu_command(SELF_CHECK_COMMAND ${CMAKE_CURRENT_BINARY_DIR}/self-check-uart0-tx.txt)
add_test(NAME ${QEMU_TEST}-self-check COMMAND ${SELF_CHECK_COMMAND})

# check_trace.py checks the bus accesses of each case
qemu_command(TRACE_COMMAND ${CMAKE_CURRENT_BINARY_DIR}/trace-uart0-tx.txt)
add_test(NAME ${QEMU_TEST}-trace
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_trace.py
        --log ${CMAKE_CURRENT_BINARY_DIR}/trace.log -- ${TRACE_COMMAND}
)

# The exit status of the firmware reaches QEMU only if both support the extended semihosting exit
# (SH_EXT_EXIT_EXTENDED): otherwise, on 32-bit Arm, exit(1) also makes QEMU exit with 0.
# The firmware and check_trace.py print "FAIL" on every failure, which catches that case.
set_tests_properties(${QEMU_TEST}-self-check ${QEMU_TEST}-trace
    PROPERTIES
        TIMEOUT 60
        FAIL_REGULAR_EXPRESSION "FAIL"
)
