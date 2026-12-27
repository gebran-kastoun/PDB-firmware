add_library(pdb_protocol STATIC src/host_protocol.cpp)
target_include_directories(pdb_protocol PUBLIC include)
target_link_libraries(pdb_protocol PUBLIC pdb_core)
pdb_add_test(protocol_tests SOURCES tests/test_protocol.cpp LIBS pdb_protocol)
