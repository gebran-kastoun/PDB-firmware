set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Looks on PATH, then in Arm's default Windows folder, then in ~/tools (the installer
# unpacked without admin rights, see README).
set(ARM_BIN_HINTS "")
foreach(root "C:/Program Files" "$ENV{USERPROFILE}/tools/*/PFiles64")
  file(GLOB dirs "${root}/Arm/GNU Toolchain*arm-none-eabi/*/bin" "${root}/Arm/GNU Toolchain*/bin")
  list(APPEND ARM_BIN_HINTS ${dirs})
endforeach()
find_program(ARM_GCC arm-none-eabi-gcc HINTS ${ARM_BIN_HINTS} REQUIRED)
get_filename_component(ARM_BIN "${ARM_GCC}" DIRECTORY)
find_program(CMAKE_C_COMPILER arm-none-eabi-gcc HINTS ${ARM_BIN} REQUIRED)
find_program(CMAKE_CXX_COMPILER arm-none-eabi-g++ HINTS ${ARM_BIN} REQUIRED)
find_program(CMAKE_OBJCOPY arm-none-eabi-objcopy HINTS ${ARM_BIN} REQUIRED)
set(CMAKE_ASM_COMPILER ${CMAKE_C_COMPILER})

set(CPU "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
set(CMAKE_C_FLAGS_INIT "${CPU} -ffunction-sections -fdata-sections")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT} -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit")
set(CMAKE_ASM_FLAGS_INIT "${CPU} -x assembler-with-cpp")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${CPU} --specs=nano.specs --specs=nosys.specs -nostartfiles -Wl,--gc-sections")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
