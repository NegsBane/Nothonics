# The editor: a library, so that games can have one with their own components, and NtEditor, which knows those of the engine.
nt_add_module(Editor GPU_TESTS DEPENDS Runtime Cook)

add_executable(NtEditor Program/Main.cpp)
target_link_libraries(NtEditor PRIVATE Nothonics::Editor Nothonics::CompilerOptions)
nt_windows_resources(NtEditor TITLE "Nothonics Editor" ICON ${NT_ENGINE_DIR}/Resources/Icon.png)
