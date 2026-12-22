#pragma once

// Texts in the player's language.
//
//   Texts/de.strings:                                         // Runtime: Engine::addTexts
//   {
//     "language": "de",
//     "strings": {
//       "menu.start": "Spiel starten",
//       "hello": "Hallo {name}!",
//       "coins": {"one": "{n} Münze", "other": "{n} Münzen"},
//       "price": "Das kostet {price:2} Taler"
//     }
//   }
//
//   Localization texts;
//   texts.add(table);                                         // one for each language, or several
//   texts.setLanguage(texts.bestFor(wanted));                 // wanted: from platform::preferredLanguages
//   texts.get("menu.start");
//   texts.format("coins", {"n", 5});                          // "5 Münzen"
//
// - The forms of a plural are those of the language (Unicode CLDR): zero, one, two, few, many, other. English has one and other,
//   Polish one, few and many. "by" names the number that decides, if it is not the first one.
// - {n:2} writes a number with two digits after the point, {{ and }} are braces. Numbers are written as the language does.
// - What a language lacks comes from the more general one ("de" for "de-AT"), then from the fallback; at last, the key is shown.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/String.h>

namespace nt::gameplay {

enum class PluralForm : u8 { Zero, One, Two, Few, Many, Other };
// `digits`: after the point, as the number is written: "1.0" is not always one.
PluralForm pluralForm(StringView language, f64 number, u32 digits = 0);
// 1234567.5 as "1,234,567.5", "1.234.567,5" or "1 234 567,5". digits: after the point; kAllDigits: as many as it has.
inline constexpr u32 kAllDigits = 0xFFFFFFFFu;
String formatNumber(StringView language, f64 number, u32 digits = kAllDigits);

bool isRightToLeft(StringView language); // Arabic, Hebrew...

struct TextArgument {
    TextArgument(StringView argumentName, StringView value) : name(argumentName), text(value) {}
    TextArgument(StringView argumentName, const char* value) : name(argumentName), text(value) {}
    TextArgument(StringView argumentName, const String& value) : name(argumentName), text(value) {}
    template <typename T>
        requires(kIsIntegral<T> || kIsFloatingPoint<T>)
    TextArgument(StringView argumentName, T value) : name(argumentName), number(static_cast<f64>(value)), isNumber(true) {}
    StringView name;
    StringView text;
    f64 number = 0.0;
    bool isNumber = false;
};

// The texts of one language.
class StringTable {
public:
    bool read(StringView json, String* error = nullptr);
    void set(StringView key, StringView text);
    const String& language() const { return m_language; }
    void setLanguage(StringView language) { m_language = language; }
    u32 count() const { return m_entries.size(); }

    struct Entry {
        String key;
        String forms[6]; // by PluralForm; Other is the one of texts without plurals
        String by;       // the argument that decides
        bool plural = false;
    };
    const Entry* find(StringView key) const;
    Span<const Entry> entries() const { return m_entries.span(); }

private:
    Entry& at(StringView key);
    String m_language;
    Array<Entry> m_entries;
    HashMap<u64, u32> m_index; // by the hash of the key
};

class Localization {
public:
    // Later ones win over earlier ones of the same language: for mods and updates. Tables must outlive this, or be removed.
    void add(const StringTable& table);
    void remove(const StringTable& table);
    void setFallback(StringView language) { m_fallback = language, changed(); }
    void setLanguage(StringView language) { m_language = language, changed(); }
    const String& language() const { return m_language; }
    void languages(Array<String>& out) const; // that there are tables for
    // The best of them for a player who reads these, or the fallback.
    String bestFor(Span<const String> wanted) const;
    // Goes up when texts may have changed: for what keeps them.
    u32 revision() const { return m_revision; }
    void changed();

    bool has(StringView key) const { return entryOf(key) != nullptr; }
    StringView get(StringView key) const; // as it is, or the key
    template <typename... Rest>
    String format(StringView key, const TextArgument& first, const Rest&... rest) const {
        const TextArgument arguments[] = {first, TextArgument(rest)...};
        return formatWith(key, {arguments, 1 + sizeof...(Rest)});
    }
    String formatWith(StringView key, Span<const TextArgument> arguments) const;
    String number(f64 value, u32 digits = kAllDigits) const { return formatNumber(m_language, value, digits); }

private:
    const StringTable::Entry* entryOf(StringView key, const StringTable** from = nullptr) const;
    void order();
    Array<const StringTable*> m_tables;
    Array<const StringTable*> m_chain; // where to look, the first one first
    String m_language = "en", m_fallback = "en";
    u32 m_revision = 0;
};

} // namespace nt::gameplay
