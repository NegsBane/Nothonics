#pragma once

// What players can choose: volume, picture quality, difficulty. Kept in a file, and shown by a menu that needs to know nothing
// about them (Runtime: OptionsMenu.h).
//
//   Options options;
//   options.slider("volume", "Sound", 0.8f, 0, 1, 0.05f, [&](f32 v) { audio.setMasterVolume(v); });
//   options.toggle("subtitles", "Sound", true, [&](bool on) { subtitles.enabled = on; });
//   options.choice("quality", "Picture", 1, {names}, [&](u32 i) { applyQuality(i); });
//   options.load();                                  // applies all of them
//   options.set("volume", 0.5f);                     // applies it
//   options.save();                                  // if something has changed
//
// Texts are the names here, or keys for a Localization. Console variables with CVarFlags::Archive are kept in the same file.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/AsyncIo.h>

namespace nt::gameplay {

enum class OptionKind : u8 { Toggle, Slider, Choice };

struct Option {
    Name id;
    String group;
    OptionKind kind = OptionKind::Toggle;
    f32 value = 0.0f, standard = 0.0f; // toggles: 0 or 1; choices: the index
    f32 low = 0.0f, high = 1.0f, step = 0.0f;
    Array<String> choices;
    bool restart = false; // has its effect after the next start: for the menu
    bool visible = true;  // false: kept, but not in the menu
};

class Options {
public:
    // Empty: Options.json in the player's folder.
    explicit Options(StringView path = {});
    ~Options();

    // `apply` runs whenever the value changes, and once in load().
    Option& toggle(StringView id, StringView group, bool standard, Delegate<void(bool), 48> apply = {});
    Option& slider(StringView id, StringView group, f32 standard, f32 low, f32 high, f32 step = 0.0f, Delegate<void(f32), 48> apply = {});
    Option& choice(StringView id, StringView group, u32 standard, Span<const char* const> choices, Delegate<void(u32), 48> apply = {});

    f32 get(StringView id) const; // 0 if there is no such option
    bool on(StringView id) const { return get(id) != 0.0f; }
    u32 chosen(StringView id) const { return static_cast<u32>(get(id)); }
    void set(StringView id, f32 value); // is brought into its range
    void reset(StringView group = {});  // to the standard: a group, or all
    const Option* find(StringView id) const;
    u32 count() const { return m_options.size(); }
    const Option& at(u32 index) const { return m_options[index]->option; }

    // All options that are there, in the file or not, are applied. False if there is no file, or if it is damaged.
    bool load();
    bool save();
    bool changed() const { return m_changed; } // since load() or save()

    String write() const;
    bool read(StringView json, String* error = nullptr);

private:
    struct Entry {
        Option option;
        Delegate<void(bool), 48> toggle;
        Delegate<void(f32), 48> slider;
        Delegate<void(u32), 48> choice;
        void apply() const;
    };
    Entry& add(StringView id, StringView group, OptionKind kind, f32 standard);
    Entry* entryOf(StringView id) const;

    String m_path;
    Array<UniquePtr<Entry>> m_options;
    String m_unknown; // options of the file that nobody has added (yet): kept
    platform::AsyncOperation m_keeping;
    bool m_changed = false;
};

} // namespace nt::gameplay
