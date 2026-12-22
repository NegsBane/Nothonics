#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

// Other programs: for tools and editors. Not available on the Web, where starting one fails.
namespace nt::platform {

struct ProcessDesc {
    StringView program; // a path, or a name to look for as the command line does
    Span<const StringView> arguments;
    StringView folder; // where it runs; empty: here
    bool capture = false; // keep what it prints for readOutput; otherwise it prints to our console
    bool window = false;  // let a console program have a window of its own
};

class Process {
public:
    Process() = default;
    ~Process() { detach(); }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    bool start(const ProcessDesc& desc);
    bool running();
    // Waits for the end. Returns false after the timeout (negative: none).
    bool wait(f64 timeoutSeconds = -1.0);
    i32 exitCode() const { return m_exitCode; } // once it has ended
    void kill();
    // Lets it run on, on its own.
    void detach();
    // Moves what it has printed since the last call to the end of `text`. Does not wait.
    void readOutput(String& text);

private:
    void collect();
    [[maybe_unused]] void* m_process = nullptr; // the Web has none
    [[maybe_unused]] void* m_pipe = nullptr;
    String m_output;
    i32 m_exitCode = -1;
};

// Starts a program, waits for its end and returns its exit code, or -1 if it did not start.
i32 runProcess(StringView program, Span<const StringView> arguments, String* output = nullptr);

// Opens a file, folder or Web page in the program that the user has chosen for it.
bool openExternally(StringView pathOrUrl);
String executablePath(); // of this program; empty on the Web
// Returns false if there is none of that name (on the Web always).
bool environmentVariable(const char* name, String& value);

} // namespace nt::platform
