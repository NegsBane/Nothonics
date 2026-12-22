#pragma once

#include <Nothonics/Core/Types.h>

namespace nt::platform {

struct DynamicLibrary {
    void* handle = nullptr;
};

bool openLibrary(DynamicLibrary& library, const char* utf8Path);
void closeLibrary(DynamicLibrary& library);

// Returns nullptr when the symbol is missing.
void* librarySymbol(const DynamicLibrary& library, const char* name);

// The library or program that a function or constant is in, to compare with others.
const void* moduleOf(const void* code);

} // namespace nt::platform
