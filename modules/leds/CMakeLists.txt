add_library(pdb_leds INTERFACE)
target_include_directories(pdb_leds INTERFACE include)
target_link_libraries(pdb_leds INTERFACE pdb_core)
pdb_add_test(leds_tests SOURCES tests/test_heartbeat.cpp LIBS pdb_leds)
