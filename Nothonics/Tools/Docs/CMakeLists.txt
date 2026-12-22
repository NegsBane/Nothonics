# NtDocs <modules folder> <output folder>: the API documentation as a website that needs no server.
#   cmake --build --preset windows-x64-debug --target nt_docs   writes it to Docs in the build folder
add_executable(NtDocs Main.cpp Parser.cpp Parser.h)
target_link_libraries(NtDocs PRIVATE Nothonics::Platform Nothonics::CompilerOptions)
nt_windows_manifest(NtDocs)
add_custom_target(nt_docs COMMAND NtDocs ${NT_ENGINE_DIR}/Modules ${CMAKE_BINARY_DIR}/Docs USES_TERMINAL)
if(NT_BUILD_TESTS)
    add_test(NAME NtDocs COMMAND NtDocs ${NT_ENGINE_DIR}/Modules ${CMAKE_BINARY_DIR}/Docs --self-test)
endif()
