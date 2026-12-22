#pragma once

#include "Payload.h"

#include <Nothonics/Core/Atomic.h>

namespace nt::setup {

struct InstallOptions {
    String folder;
    bool registration = true;    // shortcuts, and an entry in Windows' list of apps
    bool desktopShortcut = false;
};

// Where the game is, or would be by default.
String defaultFolder(const SetupInfo& info, bool registration);

// Puts the game into the folder, over an older version if there is one. Files of the older version that the new one does
// not have go away; everything else that is in the folder stays. `progress`: 0 to 1000.
bool install(const Payload& payload, const char* setupProgram, const InstallOptions& options, Atomic<u32>& progress, String& problem);

bool readRecord(StringView folder, SetupInfo& info);
// Removes what install() put there, and the folder if nothing else is in it.
bool uninstall(StringView folder, String& problem);

} // namespace nt::setup
