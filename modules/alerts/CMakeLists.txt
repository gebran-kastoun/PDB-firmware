add_library(pdb_alerts INTERFACE)
target_include_directories(pdb_alerts INTERFACE include)
target_link_libraries(pdb_alerts INTERFACE pdb_core)
pdb_add_test(alerts_tests SOURCES tests/test_alerts.cpp LIBS pdb_alerts)
