#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Gameplay/Localization.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::gameplay {
namespace {

constexpr const char* kForms[] = {"zero", "one", "two", "few", "many", "other"};

// "de" of "de-AT"
StringView baseOf(StringView language) {
    for (u32 i = 0; i < language.size(); ++i) {
        if (language[i] == '-' || language[i] == '_') return language.substr(0, i);
    }
    return language;
}

bool isOneOf(StringView language, StringView list) {
    for (u32 at = 0; at + language.size() <= list.size();) {
        u32 end = at;
        while (end < list.size() && list[end] != ' ') ++end;
        if (list.substr(at, end - at) == language) return true;
        at = end + 1;
    }
    return false;
}

String digitsOf(f64 number, u32 digits) {
    if (digits != kAllDigits) return String::format("%.*f", static_cast<int>(min(digits, 15u)), number);
    if (number == floor(number) && abs(number) < 1e15) return String::format("%.0f", number);
    String text = String::format("%.6f", number);
    u32 size = static_cast<u32>(text.size());
    while (size > 0 && text.data()[size - 1] == '0') --size;
    if (size > 0 && text.data()[size - 1] == '.') --size;
    return String(text.view().substr(0, size));
}

} // namespace

PluralForm pluralForm(StringView tag, f64 number, u32 digits) {
    using enum PluralForm;
    const StringView language = baseOf(tag);
    number = abs(number);
    const bool whole = digits == 0 && number == floor(number);
    const f64 rounded = floor(number);
    const u32 ten = static_cast<u32>(rounded - floor(rounded / 10.0) * 10.0), hundred = static_cast<u32>(rounded - floor(rounded / 100.0) * 100.0);
    const bool teens = hundred >= 11 && hundred <= 14;
    if (isOneOf(language, "ja zh ko vi th id ms lo my km jv su yo ig bo dz")) return Other;
    if (isOneOf(language, "fr hy kab ff") || tag == "pt-BR" || tag == "pt") return number < 2.0 ? One : Other;
    if (isOneOf(language, "hi bn fa gu kn am zu as")) return number <= 1.0 ? One : Other;
    if (isOneOf(language, "ru uk be")) {
        if (!whole) return Other;
        return ten == 1 && !teens ? One : ten >= 2 && ten <= 4 && !teens ? Few : Many;
    }
    if (isOneOf(language, "sr hr bs sh")) {
        if (!whole) return Other;
        return ten == 1 && !teens ? One : ten >= 2 && ten <= 4 && !teens ? Few : Other;
    }
    if (language == "pl") {
        if (!whole) return Other;
        return number == 1.0 ? One : ten >= 2 && ten <= 4 && !teens ? Few : Many;
    }
    if (isOneOf(language, "cs sk")) return !whole ? Many : number == 1.0 ? One : number >= 2.0 && number <= 4.0 ? Few : Other;
    if (language == "lt") {
        if (!whole) return Many;
        const bool eleven = hundred >= 11 && hundred <= 19;
        return ten == 1 && !eleven ? One : ten >= 2 && !eleven ? Few : Other;
    }
    if (language == "lv") return !whole ? Other : ten == 0 || (hundred >= 11 && hundred <= 19) ? Zero : ten == 1 ? One : Other;
    if (isOneOf(language, "ro mo")) return !whole ? Few : number == 1.0 ? One : number == 0.0 || (hundred >= 1 && hundred <= 19) ? Few : Other;
    if (language == "sl") return !whole ? Few : hundred == 1 ? One : hundred == 2 ? Two : hundred == 3 || hundred == 4 ? Few : Other;
    if (language == "ar") {
        if (!whole) return Other;
        return number == 0.0 ? Zero : number == 1.0 ? One : number == 2.0 ? Two : hundred >= 3 && hundred <= 10 ? Few : hundred >= 11 ? Many : Other;
    }
    if (isOneOf(language, "he iw")) return whole && number == 1.0 ? One : whole && number == 2.0 ? Two : Other;
    if (language == "ga") return !whole ? Other : number == 1.0 ? One : number == 2.0 ? Two : number >= 3.0 && number <= 6.0 ? Few : number >= 7.0 && number <= 10.0 ? Many : Other;
    if (language == "cy") return !whole ? Other : number == 0.0 ? Zero : number == 1.0 ? One : number == 2.0 ? Two : number == 3.0 ? Few : number == 6.0 ? Many : Other;
    if (isOneOf(language, "is mk")) return whole && ten == 1 && hundred != 11 ? One : Other;
    if (isOneOf(language, "fil tl")) return whole && ten != 4 && ten != 6 && ten != 9 ? One : Other;
    // The digits do not matter in these.
    if (isOneOf(language, "es bg el tr hu ka az kk ky uz mn eu sq nb no nn da af")) return number == 1.0 ? One : Other;
    return whole && number == 1.0 ? One : Other; // en, de, nl, sv, it, fi, et, ca, pt-PT and most others
}

bool isRightToLeft(StringView language) { return isOneOf(baseOf(language), "ar he iw fa ur yi ps dv ckb sd ug"); }

String formatNumber(StringView tag, f64 number, u32 digits) {
    if (number != number) return String("?");
    const StringView language = baseOf(tag);
    const char *point = ".", *group = ",";
    u32 least = 4; // digits before the point from which on there are groups
    if (tag == "de-CH") group = "\u2019";
    else if (tag == "es-MX" || tag == "es-US") {
    } else if (isOneOf(language, "de nl it id tr da el ro hr sl sr bs vi mk is gl")) point = ",", group = ".";
    else if (isOneOf(language, "es ca pt")) point = ",", group = ".", least = tag == "pt-BR" ? 4 : 5;
    else if (language == "fr") point = ",", group = "\u202F";
    else if (language == "pl") point = ",", group = "\u00A0", least = 5;
    else if (isOneOf(language, "ru uk be cs sk fi sv nb no nn hu bg et lv lt kk sq hy ka")) point = ",", group = "\u00A0";
    const String plain = digitsOf(abs(number), digits);
    u32 before = 0;
    while (before < plain.size() && plain[before] != '.') ++before;
    bool zero = true;
    for (const char c : plain.view()) zero = zero && (c == '0' || c == '.');
    String result(number < 0.0 && !zero ? "-" : "");
    for (u32 i = 0; i < before; ++i) {
        if (i > 0 && (before - i) % 3 == 0 && before >= least) result += group;
        result += plain[i];
    }
    if (before < plain.size()) {
        result += point;
        result += plain.view().substr(before + 1, plain.size() - before - 1);
    }
    return result;
}

// --- Tables -----------------------------------------------------------------------------------------------------------

StringTable::Entry& StringTable::at(StringView key) {
    const u64 hash = hash64(key.data(), key.size());
    if (const u32* index = m_index.find(hash)) return m_entries[*index];
    m_index.set(hash, m_entries.size());
    Entry& entry = m_entries.emplace();
    entry.key = key;
    return entry;
}

const StringTable::Entry* StringTable::find(StringView key) const {
    const u32* index = m_index.find(hash64(key.data(), key.size()));
    return index && m_entries[*index].key == key ? &m_entries[*index] : nullptr;
}

void StringTable::set(StringView key, StringView text) {
    Entry& entry = at(key);
    entry = Entry{};
    entry.key = key;
    entry.forms[static_cast<u32>(PluralForm::Other)] = text;
}

bool StringTable::read(StringView json, String* error) {
    m_language.clear();
    m_entries.clear();
    m_index.clear();
    const auto fail = [&](String message) {
        if (error) *error = move(message);
        m_entries.clear();
        m_index.clear();
        return false;
    };
    JsonDocument document;
    if (!document.parse(json)) return fail(String::format("line %u: %s", document.error().line, document.error().message));
    m_language = document.root()["language"].asString();
    if (m_language.empty()) return fail("\"language\" is missing, for example \"en\"");
    if (!document.root()["strings"].isObject()) return fail("\"strings\" is missing");
    for (const JsonMember& member : document.root()["strings"].members()) {
        if (member.value.isString()) {
            set(member.key, member.value.asString());
            continue;
        }
        const String key(member.key);
        if (!member.value.isObject()) return fail(String::format("\"%s\" must be a text, or an object with the forms of a plural", key.cStr()));
        Entry& entry = at(member.key);
        entry.plural = true;
        for (const JsonMember& form : member.value.members()) {
            if (form.key == "by") {
                entry.by = form.value.asString();
                continue;
            }
            u32 index = 0;
            while (index < 6 && form.key != kForms[index]) ++index;
            if (index == 6 || !form.value.isString()) return fail(String::format("\"%s\": the forms of a plural are texts called zero, one, two, few, many and other", key.cStr()));
            entry.forms[index] = form.value.asString();
        }
        if (!member.value["other"].isString()) return fail(String::format("\"%s\" has no form \"other\"", key.cStr()));
    }
    return true;
}

// --- Localization -----------------------------------------------------------------------------------------------------

void Localization::changed() {
    ++m_revision;
    order();
}

void Localization::add(const StringTable& table) {
    m_tables.push(&table);
    changed();
}

void Localization::remove(const StringTable& table) {
    for (u32 i = m_tables.size(); i-- > 0;) {
        if (m_tables[i] == &table) m_tables.removeAt(i);
    }
    changed();
}

void Localization::order() {
    m_chain.clear();
    const StringView wanted[] = {m_language.view(), baseOf(m_language), m_fallback.view(), baseOf(m_fallback)};
    for (const StringView language : wanted) {
        for (u32 i = m_tables.size(); i-- > 0;) {
            bool known = m_tables[i]->language() != language;
            for (const StringTable* other : m_chain) known = known || other == m_tables[i];
            if (!known) m_chain.push(m_tables[i]);
        }
    }
}

void Localization::languages(Array<String>& out) const {
    out.clear();
    for (const StringTable* table : m_tables) {
        bool known = false;
        for (const String& other : out) known = known || other == table->language();
        if (!known) out.push(table->language());
    }
}

String Localization::bestFor(Span<const String> wanted) const {
    Array<String> there;
    languages(there);
    for (const String& language : wanted) {
        for (const String& have : there) {
            if (have == language) return have;
        }
        for (const String& have : there) { // "pt-BR" for someone who reads "pt", and the other way round
            if (baseOf(have) == baseOf(language)) return have;
        }
    }
    return m_fallback;
}

const StringTable::Entry* Localization::entryOf(StringView key, const StringTable** from) const {
    for (const StringTable* table : m_chain) {
        const StringTable::Entry* entry = table->find(key);
        if (!entry) continue;
        if (from) *from = table;
        return entry;
    }
    return nullptr;
}

StringView Localization::get(StringView key) const {
    const StringTable::Entry* entry = entryOf(key);
    return entry ? entry->forms[static_cast<u32>(PluralForm::Other)].view() : key;
}

String Localization::formatWith(StringView key, Span<const TextArgument> arguments) const {
    const StringTable* table = nullptr;
    const StringTable::Entry* entry = entryOf(key, &table);
    const StringView language = table ? table->language().view() : m_language.view();
    StringView text = key;
    // The digits that a number is written with, from its place in a text.
    const auto digitsIn = [](StringView form, StringView name) {
        for (u32 i = 0; i + name.size() + 2 < form.size(); ++i) {
            if (form[i] == '{' && form.substr(i + 1, name.size()) == name && form[i + 1 + name.size()] == ':') return static_cast<u32>(clamp(form[i + 2 + name.size()] - '0', 0, 9));
        }
        return 0u;
    };
    if (entry) {
        text = entry->forms[static_cast<u32>(PluralForm::Other)];
        for (const TextArgument& a : arguments) {
            if (!entry->plural || !a.isNumber || (!entry->by.empty() && a.name != entry->by)) continue;
            const String& form = entry->forms[static_cast<u32>(pluralForm(language, a.number, digitsIn(text, a.name)))];
            if (!form.empty()) text = form;
            break;
        }
    }
    String result;
    for (u32 i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if ((c == '{' || c == '}') && i + 1 < text.size() && text[i + 1] == c) {
            result += c;
            ++i;
            continue;
        }
        u32 end = i;
        while (c == '{' && end < text.size() && text[end] != '}') ++end;
        if (c != '{' || end == text.size()) {
            result += c;
            continue;
        }
        StringView name = text.substr(i + 1, end - i - 1);
        u32 digits = kAllDigits;
        if (name.size() > 2 && name[name.size() - 2] == ':' && name[name.size() - 1] >= '0' && name[name.size() - 1] <= '9') {
            digits = static_cast<u32>(name[name.size() - 1] - '0');
            name = name.substr(0, name.size() - 2);
        }
        const TextArgument* found = nullptr;
        for (const TextArgument& a : arguments) {
            if (a.name == name) found = &a;
        }
        if (!found) result += text.substr(i, end - i + 1); // so that it is seen
        else if (found->isNumber) result += formatNumber(language, found->number, digits);
        else result += found->text;
        i = end;
    }
    return result;
}

} // namespace nt::gameplay
