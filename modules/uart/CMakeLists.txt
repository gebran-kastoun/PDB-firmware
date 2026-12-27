add_library(pdb_uart INTERFACE)
target_include_directories(pdb_uart INTERFACE include)
target_link_libraries(pdb_uart INTERFACE pdb_core)
if(CMAKE_CROSSCOMPILING)
  # Listed as a source, not a library, so its interrupt handler always gets linked.
  target_sources(pdb_uart INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/target/uart.cpp)
  target_include_directories(pdb_uart INTERFACE target)
endif()
pdb_add_test(uart_tests SOURCES tests/test_ring_buffer.cpp LIBS pdb_uart)
