nt_add_module(Runtime GPU_TESTS DEPENDS Core Math Platform Jobs ECS Input Geometry Asset RHI Render Terrain Physics Animation Audio UI Navigation Script Network Gameplay)

# The code of a game changes while it runs.
if(NT_BUILD_TESTS AND NT_GAME_CODE_SUPPORTED AND NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
    add_executable(ReloadTest Tests/Reload/Main.cpp)
    target_link_libraries(ReloadTest PRIVATE Nothonics::Runtime Nothonics::CompilerOptions)
    nt_game_code(ReloadTestOld ReloadTest SOURCES Tests/Reload/Game.cpp)
    nt_game_code(ReloadTestNew ReloadTest SOURCES Tests/Reload/Game.cpp)
    target_compile_definitions(ReloadTestOld PRIVATE NEW=0)
    target_compile_definitions(ReloadTestNew PRIVATE NEW=1)
    add_test(NAME ReloadTest COMMAND ReloadTest)
    nt_test_environment(ReloadTest)
endif()
