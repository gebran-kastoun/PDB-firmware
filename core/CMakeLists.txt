add_library(pdb_core STATIC src/boot.cpp)
target_include_directories(pdb_core PUBLIC include)
target_link_libraries(pdb_core PUBLIC pdb_options)
pdb_add_test(core_tests SOURCES tests/test_board.cpp tests/test_boot.cpp tests/test_text_builder.cpp LIBS pdb_core)
