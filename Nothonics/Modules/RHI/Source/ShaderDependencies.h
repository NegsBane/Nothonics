#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

// Running the shader compiler: a folder for what it writes, and what it says about the files that it has read.
namespace nt::rhi {

// A new folder among the temporary files, or nothing. Other threads and programs may be compiling too, so no two may
// ever get the same one.
inline String makeCompilerFolder() {
    String base;
    if (platform::knownFolderPath(platform::KnownFolder::Temp, base) != platform::FileError::None) return {};
    char unique[Guid::kTextSize + 1];
    Guid::create().print(unique);
    String path = platform::pathJoin(base, String("NothonicsShaders-") + unique);
    if (platform::createDirectory(path.cStr(), false) != platform::FileError::None) return {};
    return path;
}

// So that the same file is always the same text.
inline String shaderFileKey(StringView path) {
    String key = platform::pathNormalize(path);
    for (u32 i = 0; i < key.size(); ++i) {
        if (key[i] >= 'A' && key[i] <= 'Z') key[i] = static_cast<char>(key[i] + 32);
    }
    return key;
}

// The files after the colon of "output: file file ...", as compilers write for make.
inline void parseDependencies(StringView text, Array<String>& files) {
    files.clear();
    String word;
    bool output = true;
    for (usize i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : '\n';
        const char next = i + 1 < text.size() ? text[i + 1] : '\n';
        if (c == '\\' && (next == '\\' || next == ':' || next == ' ' || next == '#')) {
            word += next;
            ++i;
        } else if (c == '\\' && (next == '\n' || next == '\r')) { // the line goes on
        } else if (output && c == ':') {
            output = false;
            word.clear();
        } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!output && !word.empty()) files.push(shaderFileKey(word));
            word.clear();
        } else {
            word += c;
        }
    }
}

} // namespace nt::rhi
