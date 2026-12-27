# CMake toolchain file for bare-metal Cortex-M4 targets with the GNU Arm Embedded Toolchain
# (arm-none-eabi-gcc), e.g.:
#   cmake -S . -B build/qemu --toolchain cmake/arm-none-eabi.cmake
# The compiler is looked up in PATH, unless ARM_NONE_EABI_TOOLCHAIN_PATH names its bin directory.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(ARM_NONE_EABI_TOOLCHAIN_PATH "" CACHE PATH "bin directory of the arm-none-eabi toolchain")
if(ARM_NONE_EABI_TOOLCHAIN_PATH)
    set(ARM_NONE_EABI_PREFIX "${ARM_NONE_EABI_TOOLCHAIN_PATH}/arm-none-eabi-")
else()
    set(ARM_NONE_EABI_PREFIX "arm-none-eabi-")
endif()
set(CMAKE_C_COMPILER ${ARM_NONE_EABI_PREFIX}gcc)
set(CMAKE_CXX_COMPILER ${ARM_NONE_EABI_PREFIX}g++)
set(CMAKE_ASM_COMPILER ${ARM_NONE_EABI_PREFIX}gcc)

# the compiler checks can't link an executable without a startup and linker script
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(ARM_NONE_EABI_CPU_FLAGS "-mcpu=cortex-m4 -mthumb")
set(CMAKE_C_FLAGS_INIT "${ARM_NONE_EABI_CPU_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${ARM_NONE_EABI_CPU_FLAGS}")
set(CMAKE_ASM_FLAGS_INIT "${ARM_NONE_EABI_CPU_FLAGS}")

# host programs (e.g. the emulator) are found on the host, libraries and headers in the toolchain
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
