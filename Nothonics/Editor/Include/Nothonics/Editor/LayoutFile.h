#pragma once

// A .ui file as something to edit: a tree of elements with the properties that they themselves have, as texts, so that
// nothing is lost of what the styles give and of what an editor does not know. See ui::View for what they mean.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/String.h>

namespace nt::editor {

struct LayoutProperty {
    String key;
    String value; // JSON: "\"#FF8800\"", "[20, 8]"
};

struct LayoutElement {
    Array<LayoutProperty> properties; // all but "children"
    Array<LayoutElement> children;

    const String* find(StringView key) const; // null: it has none of its own
    void set(StringView key, StringView json); // empty: takes it away
    // Of an object in it: "hovered", "appear". Empty groups go.
    String find(StringView group, StringView key) const; // empty: none
    void set(StringView group, StringView key, StringView json);
    String text(StringView key) const; // of a string; empty: none
    u32 count() const; // with all below
};
struct LayoutNamed {
    String name;
    LayoutElement element;
};

struct LayoutFile {
    LayoutElement root;
    Array<LayoutNamed> styles, templates;
    Array<LayoutProperty> images; // by name: a path, or an object with "image" and "pixelArt"
    Array<LayoutProperty> others;

    const LayoutElement* style(StringView name) const;
    // What an element has for a property, by itself or by its styles; empty: neither
    String valueOf(const LayoutElement& element, StringView group, StringView key, u32 depth = 0) const;
};

bool readLayoutFile(Span<const u8> file, LayoutFile& layout, String* error = nullptr);
void writeLayoutFile(const LayoutFile& layout, String& text);
// One element with those in it, for the clipboard
void writeLayoutElement(const LayoutElement& element, String& text);
bool readLayoutElement(StringView text, LayoutElement& element);

// Texts of values
String jsonOf(StringView text);
String jsonOf(f32 number);
String jsonOf(bool value);
String jsonOf(Span<const f32> numbers);

} // namespace nt::editor
