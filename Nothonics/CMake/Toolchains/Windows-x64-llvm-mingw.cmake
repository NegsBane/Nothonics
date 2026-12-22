# Windows x64 using llvm-mingw (Clang + lld + libc++ + UCRT).
# llvm-mingw's bin directory must be on PATH (winget adds it). The target-prefixed driver names
# exist only in llvm-mingw, so another Clang on PATH (such as the official LLVM) is never picked up.

set(CMAKE_C_COMPILER x86_64-w64-mingw32-clang)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-clang++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
