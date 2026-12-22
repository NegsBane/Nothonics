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

} // namespace nt::platform
