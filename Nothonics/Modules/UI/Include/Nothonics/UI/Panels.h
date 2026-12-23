#pragma once

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/UI/Context.h>

// Windows for developers: a console, frame statistics and a profiler. Call draw() between beginFrame and endFrame.
namespace nt::ui {

// Shows the log, and takes commands: a console variable to print, a variable and a value to set, or a command of the
// program. Tab completes, the arrows go through earlier lines.
class Console {
public:
    using Command = void (*)(Console& console, StringView arguments, void* user);

    Console();
    ~Console(); // the log no longer goes here
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // The name must stay valid.
    void addCommand(StringView name, StringView help, Command command, void* user = nullptr);
    void run(StringView line);
    void print(StringView text, LogLevel level = LogLevel::Info); // from any thread
    void clear();

    void setOpen(bool open, bool takeFocus = true); // focus: what is typed goes to it
    bool open() const { return m_open; }
    void toggle() { setOpen(!m_open); }
    void draw(Context& ui);

    u32 lineCount();
    String line(u32 index); // from the oldest

private:
    static constexpr u32 kLines = 2000;
    struct Line {
        String text;
        LogLevel level = LogLevel::Info;
    };
    struct Entry {
        StringView name, help;
        Command command = nullptr;
        void* user = nullptr;
    };
    static void sink(LogLevel level, const char* channel, const char* message, void* user);
    void complete(StringView start, Array<StringView>& names) const;

    platform::Mutex m_mutex; // for the lines
    Array<Line> m_lines;     // a ring
    u32 m_oldest = 0;
    u64 m_printed = 0, m_drawn = 0;
    Array<Entry> m_commands;
    Array<String> m_history;
    u32 m_historyAt = 0;
    String m_input, m_filter;
    bool m_open = false, m_takeFocus = false;
    bool m_errorsOnly = false;
};

// Frames per second and their course, and values of the program.
class StatsPanel {
public:
    void frame(f64 deltaSeconds); // once per frame
    void draw(Context& ui, Span<const StringView> lines = {});
    f32 framesPerSecond() const { return m_smoothed > 0.0f ? 1000.0f / m_smoothed : 0.0f; }

private:
    static constexpr u32 kFrames = 180;
    f32 m_milliseconds[kFrames] = {};
    u32 m_next = 0, m_count = 0;
    f32 m_smoothed = 0.0f;
};

// Records the profiler's zones and lists where the time went.
class ProfilerPanel {
public:
    bool open = false;
    void draw(Context& ui);
    void start();
    void stop();

private:
    struct Row {
        String name;
        f64 perFrame = 0.0, average = 0.0, worst = 0.0; // milliseconds
        f64 calls = 0.0;                                 // per frame
    };
    Array<Row> m_rows;
    u32 m_frames = 0;
    TableSort m_sort{1, true};
    bool m_sorted = false;
    TableSort m_sortedBy;
};

} // namespace nt::ui
