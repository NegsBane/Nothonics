# Keeps the template for new games working. Not a part of the engine.
file(GLOB sources CONFIGURE_DEPENDS Game/Source/*.cpp Game/Source/*.h)
add_library(NtGameTemplate OBJECT ${sources})
target_link_libraries(NtGameTemplate PRIVATE Nothonics::Runtime Nothonics::CompilerOptions)
target_compile_definitions(NtGameTemplate PRIVATE "NT_GAME_TITLE=\"Template\"" "NT_GAME_PACKAGE=\"Template.ntpak\"")

if(NOT NT_PLATFORM STREQUAL "Web" AND CMAKE_GENERATOR STREQUAL "Ninja")
    add_test(NAME NewGame COMMAND ${CMAKE_COMMAND} -DWORK=${CMAKE_BINARY_DIR}/Testing/NewGame -DTOOLCHAIN=${CMAKE_TOOLCHAIN_FILE} -P ${CMAKE_CURRENT_SOURCE_DIR}/TestNewGame.cmake)
endif()
