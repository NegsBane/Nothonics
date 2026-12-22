#pragma once

namespace nt::platform {

bool isDebuggerAttached();

// Writes to the debugger's output window.
void debugOutput(const char* utf8Text);

// Shows a blocking error dialog. Avoid in automated runs.
void showErrorMessageBox(const char* utf8Title, const char* utf8Message);

} // namespace nt::platform
