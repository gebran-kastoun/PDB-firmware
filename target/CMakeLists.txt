set(HAL ${PROJECT_SOURCE_DIR}/third_party/stm32g4xx-hal-driver CACHE INTERNAL "")
set(DEVICE ${PROJECT_SOURCE_DIR}/third_party/cmsis-device-g4 CACHE INTERNAL "")
set(CMSIS ${PROJECT_SOURCE_DIR}/third_party/cmsis-core CACHE INTERNAL "")
if(NOT EXISTS ${HAL}/Src OR NOT EXISTS ${DEVICE}/Include OR NOT EXISTS ${CMSIS}/Include)
  message(FATAL_ERROR "ST drivers missing. Run: git submodule update --init")
endif()

set(HAL_SOURCES ${HAL}/Src/stm32g4xx_hal.c)
foreach(m cortex dma dma_ex exti fdcan flash flash_ex flash_ramfunc gpio i2c i2c_ex iwdg pwr
          pwr_ex rcc rcc_ex spi spi_ex uart uart_ex)
  list(APPEND HAL_SOURCES ${HAL}/Src/stm32g4xx_hal_${m}.c)
endforeach()

add_library(stm32_hal STATIC ${HAL_SOURCES} ${DEVICE}/Source/Templates/system_stm32g4xx.c)
target_include_directories(stm32_hal SYSTEM PUBLIC ${HAL}/Inc ${DEVICE}/Include ${CMSIS}/Include)
target_include_directories(stm32_hal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(stm32_hal PUBLIC STM32G474xx USE_HAL_DRIVER HSE_VALUE=20000000U)

add_library(pdb_target STATIC hal_gpio.cpp)
target_link_libraries(pdb_target PUBLIC pdb_core stm32_hal)

# Builds apps/<name>/ into <name>.elf, .hex and .bin
function(pdb_add_app name)
  cmake_parse_arguments(APP "" "" "SOURCES;LIBS" ${ARGN})
  set(startup ${DEVICE}/Source/Templates/gcc/startup_stm32g474xx.s)
  set(script ${PROJECT_SOURCE_DIR}/target/stm32g474ceux.ld)
  # system.cpp is listed directly so its SysTick_Handler always beats the weak default.
  add_executable(${name} ${APP_SOURCES} ${startup} ${PROJECT_SOURCE_DIR}/target/system.cpp)
  set_target_properties(${name} PROPERTIES SUFFIX .elf LINK_DEPENDS ${script})
  target_link_libraries(${name} PRIVATE pdb_target ${APP_LIBS})
  target_link_options(${name} PRIVATE -T${script} -Wl,-Map=$<TARGET_FILE_DIR:${name}>/${name}.map
                      -Wl,--print-memory-usage)
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${name}> $<TARGET_FILE_DIR:${name}>/${name}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${name}> $<TARGET_FILE_DIR:${name}>/${name}.bin)
endfunction()
