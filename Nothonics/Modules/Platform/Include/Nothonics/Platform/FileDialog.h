#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Window.h>

namespace nt::platform {

struct FileFilter {
    const char* name;       // "Pictures"
    const char* extensions; // "png;jpg"
};

enum class FileDialogKind : u8 { Open, OpenMany, Save, Folder };

struct FileDialogDesc {
    FileDialogKind kind = FileDialogKind::Open;
    const char* title = nullptr; // null: the system's
    Span<const FileFilter> filters;
    const char* folder = nullptr;   // where it starts; null: the last one used
    const char* fileName = nullptr; // suggested
    Window* owner = nullptr;
};

// The system's dialog for choosing files. The program goes on running meanwhile: ask update() every frame.
//
// The Web: the browser opens it only shortly after a click or key press. The chosen files arrive as copies in
// memory. There is no dialog for saving: Save names a file in memory at once, and deliverFile downloads it.
class FileDialog {
public:
    enum class State : u8 { Closed, Open, Accepted, Cancelled };

    FileDialog() = default;
    ~FileDialog();
    FileDialog(const FileDialog&) = delete;
    FileDialog& operator=(const FileDialog&) = delete;

    bool show(const FileDialogDesc& desc);
    // Accepted and Cancelled come once; after that it is Closed.
    State update();
    Span<const String> files() const { return m_files.span(); } // after Accepted
    void cancel();

private:
    void* m_state = nullptr;
    Array<String> m_files;
};

// Call it after writing the file that a Save dialog named: the browser downloads it then. Nothing to do elsewhere.
void deliverFile(StringView path);

} // namespace nt::platform
