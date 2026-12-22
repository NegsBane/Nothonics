#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Script/Value.h>

namespace nt::script {

namespace {

constexpr u32 kNoEntry = 0xFFFFFFFFu;
constexpr u32 kFew = 8; // entries are looked at one by one

u64 hashOf(const Value& v) {
    switch (v.type()) {
        case Type::Number: return hashMix(__builtin_bit_cast(u64, v.number() == 0.0 ? 0.0 : v.number())); // (-0 is 0)
        case Type::Text: return v.text()->hash;
        case Type::Vector: {
            const Vec3 p = v.vector() + Vec3{};
            return hashCombine(hashCombine(__builtin_bit_cast(u32, p.x), __builtin_bit_cast(u32, p.y)), __builtin_bit_cast(u32, p.z));
        }
        default: return hashMix(v.bits() ^ (static_cast<u64>(v.type()) << 56) ^ (static_cast<u64>(v.kind()) << 32));
    }
}

} // namespace

const char* nameOf(Type type) {
    constexpr const char* kNames[kTypeCount] = {"null",   "true or false", "a number",   "a vector",   "a range",  "an entity", "a part",  "a text",
                                                "a list", "a map",         "a function", "a function", "a script", "a task",    "a cell",  "a program"};
    return kNames[static_cast<u32>(type)];
}

bool operator==(const Value& a, const Value& b) {
    if (a.type() != b.type()) return false;
    switch (a.type()) {
        case Type::Null: return true;
        case Type::Number: return a.number() == b.number();
        case Type::Vector: return a.vector() == b.vector();
        case Type::Text: {
            const Text *s = a.text(), *t = b.text();
            return s == t || (s->hash == t->hash && s->size == t->size && s->view() == t->view());
        }
        case Type::Host: return a.bits() == b.bits() && a.kind() == b.kind();
        case Type::Bool:
        case Type::Range:
        case Type::Entity: return a.bits() == b.bits();
        default: return a.object() == b.object();
    }
}

u32 Map::indexOf(const Value& key) const {
    if (m_slots.empty()) {
        for (u32 i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].key == key) return i;
        }
        return kNoEntry;
    }
    const u32 mask = m_slots.size() - 1;
    for (u32 slot = static_cast<u32>(hashOf(key)) & mask;; slot = (slot + 1) & mask) {
        const u32 entry = m_slots[slot];
        if (entry == kNoEntry) return kNoEntry;
        if (m_entries[entry].key == key) return entry;
    }
}

Value* Map::find(const Value& key) {
    if (key.isNull()) return nullptr;
    const u32 i = indexOf(key);
    return i == kNoEntry ? nullptr : &m_entries[i].value;
}

Value* Map::findAt(u16& hint, const Text* key) {
    if (hint < m_entries.size()) {
        Entry& e = m_entries[hint];
        if (e.key.is(Type::Text) && e.key.text() == key) return &e.value;
    }
    const u32 i = indexOf(Value(const_cast<Text*>(key)));
    if (i == kNoEntry) return nullptr;
    hint = static_cast<u16>(i);
    return &m_entries[i].value;
}

void Map::set(const Value& key, const Value& value) {
    if (key.isNull()) return;
    if (const u32 i = indexOf(key); i != kNoEntry) {
        m_entries[i].value = value;
        return;
    }
    if ((m_entries.size() + 1) * 2 > m_slots.size() && (m_entries.size() >= kFew || !m_slots.empty())) rebuild();
    m_entries.push({key, value});
    ++m_size;
    if (m_slots.empty()) return;
    const u32 mask = m_slots.size() - 1;
    u32 slot = static_cast<u32>(hashOf(key)) & mask;
    while (m_slots[slot] != kNoEntry) slot = (slot + 1) & mask;
    m_slots[slot] = m_entries.size() - 1;
}

// Without those that were removed, and with room for more
void Map::rebuild() {
    u32 count = 0;
    for (const Entry& e : m_entries) {
        if (!e.key.isNull()) m_entries[count++] = e;
    }
    m_entries.resize(count);
    m_slots.clear();
    if (count < kFew) return;
    u32 slots = 32;
    while (slots < (count + 1) * 3) slots *= 2;
    m_slots.resize(slots);
    setMemory(m_slots.data(), 0xFF, slots * sizeof(u32));
    for (u32 i = 0; i < count; ++i) {
        u32 slot = static_cast<u32>(hashOf(m_entries[i].key)) & (slots - 1);
        while (m_slots[slot] != kNoEntry) slot = (slot + 1) & (slots - 1);
        m_slots[slot] = i;
    }
}

bool Map::remove(const Value& key) {
    const u32 i = key.isNull() ? kNoEntry : indexOf(key);
    if (i == kNoEntry) return false;
    m_entries[i] = {}; // its slot stays, so that those behind it are found
    if (--m_size == 0) clear();
    return true;
}

void Map::clear() {
    m_entries.clear();
    m_slots.clear();
    m_size = 0;
}

bool Map::next(u32& position, Value& key, Value& value) const {
    while (position < m_entries.size()) {
        const Entry& e = m_entries[position++];
        if (e.key.isNull()) continue;
        key = e.key, value = e.value;
        return true;
    }
    return false;
}

} // namespace nt::script
