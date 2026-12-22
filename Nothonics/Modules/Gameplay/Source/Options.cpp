#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Gameplay/Options.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>

namespace nt::gameplay {
namespace {

f32 fit(const Option& o, f32 value) {
    if (value != value) return o.standard;
    if (o.kind == OptionKind::Toggle) return value != 0.0f ? 1.0f : 0.0f;
    if (o.kind == OptionKind::Choice) return o.choices.empty() ? 0.0f : clamp(floor(value + 0.5f), 0.0f, static_cast<f32>(o.choices.size() - 1));
    if (o.step > 0.0f) value = o.low + floor((value - o.low) / o.step + 0.5f) * o.step;
    return clamp(value, o.low, o.high);
}

} // namespace

Options::Options(StringView path) : m_path(path) {
    if (m_path.empty() && platform::knownFolderPath(platform::KnownFolder::UserData, m_path) == platform::FileError::None) m_path = platform::pathJoin(m_path, "Options.json");
}

Options::~Options() {
#if !NT_PLATFORM_WEB
    while (m_keeping.pending()) platform::pollAsyncIo();
#endif
}

void Options::Entry::apply() const {
    if (toggle) toggle(option.value != 0.0f);
    if (slider) slider(option.value);
    if (choice) choice(static_cast<u32>(option.value));
}

Options::Entry* Options::entryOf(StringView id) const {
    const Name name(id);
    for (const UniquePtr<Entry>& e : m_options) {
        if (e->option.id == name) return e.get();
    }
    return nullptr;
}

const Option* Options::find(StringView id) const {
    const Entry* entry = entryOf(id);
    return entry ? &entry->option : nullptr;
}

Options::Entry& Options::add(StringView id, StringView group, OptionKind kind, f32 standard) {
    NT_ASSERT(!entryOf(id), "this option is there already");
    m_options.push(makeUnique<Entry>());
    Entry& entry = *m_options.back();
    entry.option.id = Name(id);
    entry.option.group = group;
    entry.option.kind = kind;
    entry.option.value = entry.option.standard = standard;
    return entry;
}

Option& Options::toggle(StringView id, StringView group, bool standard, Delegate<void(bool), 48> apply) {
    Entry& entry = add(id, group, OptionKind::Toggle, standard ? 1.0f : 0.0f);
    entry.toggle = move(apply);
    return entry.option;
}

Option& Options::slider(StringView id, StringView group, f32 standard, f32 low, f32 high, f32 step, Delegate<void(f32), 48> apply) {
    Entry& entry = add(id, group, OptionKind::Slider, standard);
    entry.option.low = low;
    entry.option.high = high;
    entry.option.step = step;
    entry.slider = move(apply);
    return entry.option;
}

Option& Options::choice(StringView id, StringView group, u32 standard, Span<const char* const> choices, Delegate<void(u32), 48> apply) {
    Entry& entry = add(id, group, OptionKind::Choice, static_cast<f32>(standard));
    for (const char* const c : choices) entry.option.choices.push(String(c));
    entry.choice = move(apply);
    return entry.option;
}

f32 Options::get(StringView id) const {
    const Entry* entry = entryOf(id);
    return entry ? entry->option.value : 0.0f;
}

void Options::set(StringView id, f32 value) {
    Entry* entry = entryOf(id);
    if (!entry) return;
    value = fit(entry->option, value);
    if (value == entry->option.value) return;
    entry->option.value = value;
    m_changed = true;
    entry->apply();
}

void Options::reset(StringView group) {
    for (const UniquePtr<Entry>& e : m_options) {
        if (!group.empty() && e->option.group != group) continue;
        if (e->option.value == e->option.standard) continue;
        e->option.value = e->option.standard;
        m_changed = true;
        e->apply();
    }
}

String Options::write() const {
    String text;
    JsonWriter json(text, true);
    json.beginObject().key("options").beginObject();
    for (const UniquePtr<Entry>& e : m_options) {
        const Option& o = e->option;
        json.key(o.id.view());
        if (o.kind == OptionKind::Toggle) json.boolean(o.value != 0.0f);
        else if (o.kind == OptionKind::Slider) json.number(o.value);
        else if (const u32 index = static_cast<u32>(o.value); index < o.choices.size()) json.string(o.choices[index]); // the order may change
        else json.null();
    }
    JsonDocument unknown;
    if (!m_unknown.empty() && unknown.parse(m_unknown)) {
        for (const JsonMember& member : unknown.root().members()) {
            if (entryOf(member.key)) continue;
            json.key(member.key);
            writeJson(json, member.value);
        }
    }
    json.endObject().key("variables").beginObject();
    forEachCVar([&](CVarBase& v) {
        if ((v.flags() & CVarFlags::Archive) == CVarFlags::None || v.isDefault()) return;
        json.key(v.name()).string(v.toString());
    });
    json.endObject().endObject();
    return text;
}

bool Options::read(StringView text, String* error) {
    JsonDocument document;
    if (!document.parse(text) || !document.root().isObject()) {
        if (error) *error = document.error().message ? String::format("line %u: %s", document.error().line, document.error().message) : String("these are no options");
        return false;
    }
    const JsonValue& options = document.root()["options"];
    m_unknown.clear();
    JsonWriter unknown(m_unknown);
    unknown.beginObject();
    for (const JsonMember& member : options.members()) {
        Entry* entry = entryOf(member.key);
        if (!entry) {
            unknown.key(member.key);
            writeJson(unknown, member.value);
            continue;
        }
        Option& o = entry->option;
        const JsonValue& v = member.value;
        if (o.kind == OptionKind::Toggle && v.isBool()) o.value = v.asBool() ? 1.0f : 0.0f;
        if (o.kind == OptionKind::Slider && v.isNumber()) o.value = fit(o, static_cast<f32>(v.asNumber()));
        for (u32 i = 0; o.kind == OptionKind::Choice && i < o.choices.size(); ++i) {
            if (v.isString() && o.choices[i] == v.asString()) o.value = static_cast<f32>(i);
        }
    }
    unknown.endObject();
    for (const JsonMember& member : document.root()["variables"].members()) {
        CVarBase* variable = findCVar(member.key);
        if (variable && (variable->flags() & CVarFlags::Archive) != CVarFlags::None && member.value.isString()) variable->setFromString(member.value.asString());
    }
    return true;
}

bool Options::load() {
    String text, error;
    bool ok = platform::readTextFile(m_path.cStr(), text) == platform::FileError::None;
    if (ok && !read(text, &error)) {
        NT_LOG_WARNING("Gameplay", "The options in '%s' cannot be read: %s", m_path.cStr(), error.cStr());
        ok = false;
    }
    for (const UniquePtr<Entry>& e : m_options) e->apply();
    m_changed = false;
    return ok;
}

bool Options::save() {
    const String text = write();
    const StringView bytes = text;
    platform::createDirectory(String(platform::pathParent(m_path)).cStr());
    if (platform::writeFileAtomic(m_path.cStr(), bytes.data(), bytes.size()) != platform::FileError::None) return false;
    if (!m_keeping.pending()) platform::beginPersistentSave(m_keeping);
    m_changed = false;
    return true;
}

} // namespace nt::gameplay
