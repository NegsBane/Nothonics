#pragma once

// Saved games: files in the player's folder, with what a menu shows about them.
//
//   SaveGames saves;                                          // in %APPDATA%/<application>/Saves, or the browser's storage
//   saves.save("Slot 1", {.title = "The harbor", .playTime = 4810}, content);
//   Array<SaveInfo> all;
//   saves.list(all);                                          // the newest first
//   if (saves.load("Slot 1", info, content, &error)) ...
//
// The content is up to the game, for example WorldSave.h in Runtime. A save that is interrupted leaves the last one as it
// was, and if a file is damaged, the one before it is loaded.
// On the Web, files are there when ready() is true; runGame waits for that.

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/AsyncIo.h>

namespace nt::gameplay {

struct SaveInfo {
    String slot;         // set by list() and load()
    String title;        // the place, the chapter
    f64 playTime = 0.0;  // seconds
    i64 savedAt = 0;     // milliseconds since 1970, UTC; set by save()
    u32 gameVersion = 1; // the game's own number, so that it knows how to read older content
    Array<u8> picture;   // for example a small PNG
    bool restored = false; // the last one was damaged, this is the one before
};

class SaveGames {
public:
    // Empty: the usual folder. Nothing is created before the first save.
    explicit SaveGames(StringView folder = {});
    ~SaveGames();

    bool ready();
    // The browser has not kept the last save yet: warn players who leave.
    bool busy();

    // Slots are names of files: letters, digits, spaces, '-' and '_'.
    static bool isSlotName(StringView slot);
    bool save(StringView slot, const SaveInfo& info, Span<const u8> content, String* error = nullptr);
    bool load(StringView slot, SaveInfo& info, Array<u8>& content, String* error = nullptr);
    bool loadInfo(StringView slot, SaveInfo& info, String* error = nullptr); // without the content
    bool exists(StringView slot) const;
    bool remove(StringView slot);
    void list(Array<SaveInfo>& out);
    // For automatic saves: the slot out of "name 1" to "name <count>" that is empty or the oldest.
    String nextOf(StringView name, u32 count);

    const String& folder() const { return m_folder; }

private:
    String pathOf(StringView slot, bool before = false) const;
    bool read(StringView slot, SaveInfo& info, Array<u8>* content, String* error);
    void keep(); // on the Web

    String m_folder;
    platform::AsyncOperation m_loading, m_saving;
    bool m_started = false, m_again = false;
};

} // namespace nt::gameplay
