#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Json.h>

// Assets that are written by hand or by tools as JSON: materials, scenes, and short descriptions of how to make something
// from another file, such as a collision shape from a model. A text that begins with "@" is the path of another asset, from
// the asset folder: "@Models/Rock.glb". So tools find what an asset needs without knowing its kind.

namespace nt {

// Reads another file: "@Models/Rock.glb", or a path relative to the asset. False if it is not there (yet).
using FileLoader = FunctionRef<bool(StringView path, Array<u8>& data)>;

// Parses, and says in `error` where the problem is.
bool parseAssetText(Span<const u8> file, JsonDocument& out, String* error = nullptr);
// Whether a file is such a text and not a binary one: its first character that is not blank is a brace.
bool isAssetText(Span<const u8> file);

// The path without the "@"; empty if the value is something else.
StringView assetReference(const JsonValue& value);
// All of them, each once, in the order in which they appear.
void findAssetReferences(const JsonValue& value, Array<String>& out);

} // namespace nt
