#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/UI/Font.h>

// Fonts as assets. The files themselves can be used as they are; a text says that only a part is needed, which makes most
// fonts much smaller:
//
//   Menu.font:
//   {
//     "file": "@Fonts/Inter.ttf",
//     "face": 0,                                      // of a collection (.ttc)
//     "characters": ["U+0020-007E", "U+00A0-024F", "→✓"],  // ranges, or the characters themselves
//     "charactersOf": ["@Texts/German.json"]          // everything that appears in these files, for large scripts
//   }
//
// Without both lists all characters stay. Ligatures and joined forms of the characters are kept, as are kerning and the
// texts about license and author. The cooker makes a font file of it; loadFont reads both.
namespace nt::ui {

bool loadFont(Span<const u8> file, FileLoader load, Font& out, String* error = nullptr);
// The font file that a text describes.
bool makeFontFile(Span<const u8> text, FileLoader load, Array<u8>& out, String* error = nullptr);

// A font file of its own with only these characters; empty: all of them. PostScript fonts keep their size, but become much
// smaller when they are compressed.
bool makeFontSubset(const Font& font, Span<const char32_t> characters, Array<u8>& out);

} // namespace nt::ui
