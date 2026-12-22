#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Path.h>

// What the shader compiler says about the files that it has read.
namespace nt::rhi {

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
