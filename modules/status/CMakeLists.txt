add_library(pdb_status INTERFACE)
target_include_directories(pdb_status INTERFACE include)
target_link_libraries(pdb_status INTERFACE pdb_core)
pdb_add_test(status_tests SOURCES tests/test_status.cpp LIBS pdb_status)
