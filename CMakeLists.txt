cmake_minimum_required(VERSION 3.22)
project(pdb_firmware LANGUAGES C CXX)

# Two builds from one project: the "host" preset builds unit tests for this PC,
# the "firmware" presets build apps for the STM32.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(pdb_options INTERFACE)
if(MSVC)
  target_compile_options(pdb_options INTERFACE /W4 /WX /permissive-)
else()
  target_compile_options(pdb_options INTERFACE -Wall -Wextra -Wshadow -Werror)
endif()

# Registers a PC unit test. Does nothing in firmware builds.
function(pdb_add_test name)
  if(CMAKE_CROSSCOMPILING)
    return()
  endif()
  cmake_parse_arguments(T "" "" "SOURCES;LIBS" ${ARGN})
  add_executable(${name} ${T_SOURCES} ${PROJECT_SOURCE_DIR}/tests/test_main.cpp)
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
  target_link_libraries(${name} PRIVATE pdb_options ${T_LIBS})
  if(MSVC)
    target_compile_options(${name} PRIVATE /wd4127)  # allow CHECK on compile-time values
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

if(CMAKE_CROSSCOMPILING)
  enable_language(ASM)
else()
  enable_testing()
endif()

add_subdirectory(core)
if(CMAKE_CROSSCOMPILING)
  add_subdirectory(target)
endif()

# Every modules/<name>/ and apps/<name>/ with a CMakeLists.txt is found on its own,
# so branches that add different modules don't conflict in this file.
file(GLOB module_lists CONFIGURE_DEPENDS modules/*/CMakeLists.txt)
foreach(list_file IN LISTS module_lists)
  get_filename_component(dir "${list_file}" DIRECTORY)
  add_subdirectory("${dir}")
endforeach()

if(CMAKE_CROSSCOMPILING)
  file(GLOB app_lists CONFIGURE_DEPENDS apps/*/CMakeLists.txt)
  foreach(list_file IN LISTS app_lists)
    get_filename_component(dir "${list_file}" DIRECTORY)
    add_subdirectory("${dir}")
  endforeach()
endif()
