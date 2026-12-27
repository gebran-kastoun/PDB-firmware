add_library(pdb_ina226 STATIC src/ina226.cpp)
target_include_directories(pdb_ina226 PUBLIC include)
target_link_libraries(pdb_ina226 PUBLIC pdb_core)
pdb_add_test(ina226_tests SOURCES tests/test_ina226.cpp LIBS pdb_ina226)
