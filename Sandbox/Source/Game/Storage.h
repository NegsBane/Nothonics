#pragma once

#include <Nothonics/Core/String.h>

namespace sandbox {

// Small texts that are still there the next time: settings, best times. `name` is that of a file.
bool saveText(nt::StringView name, nt::StringView text);
nt::String loadText(nt::StringView name); // empty if there is none

} // namespace sandbox
