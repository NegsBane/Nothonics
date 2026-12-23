#pragma once

#include <Nothonics/Core/String.h>

namespace nt::gameplay {

// Small texts that are still there the next time: best times, what a player has typed. `name` is that of a file in the
// folder of the application. For whole games: SaveGames.h; for settings: Options.h.
bool saveText(StringView name, StringView text);
String loadText(StringView name); // empty if there is none

} // namespace nt::gameplay
