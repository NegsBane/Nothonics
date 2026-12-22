# NtCook <asset folder> <package>: prepares a game's assets for shipping.
add_executable(NtCook Main.cpp)
target_link_libraries(NtCook PRIVATE Nothonics::Cook Nothonics::CompilerOptions)
nt_windows_manifest(NtCook)
