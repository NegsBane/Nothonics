nt_add_module(Test DEPENDS Core)

# Linked into every <Module>Tests executable to provide main().
add_library(NothonicsTestMain OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/Main/TestMain.cpp)
target_link_libraries(NothonicsTestMain PRIVATE Nothonics::Test Nothonics::CompilerOptions)

# Linked into every <Module>Benchmarks executable to provide main().
add_library(NothonicsBenchmarkMain OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/Main/BenchmarkMain.cpp)
target_link_libraries(NothonicsBenchmarkMain PRIVATE Nothonics::Test Nothonics::CompilerOptions)
