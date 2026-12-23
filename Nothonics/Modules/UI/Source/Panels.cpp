#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Panels.h>

namespace nt::ui {

// --- Console -----------------------------------------------------------------------------------------------------

Console::Console() {
    addLogSink(&Console::sink, this);
    addCommand("help", "Lists the commands and variables, or those that contain a word", [](Console& console, StringView word, void*) {
        for (const Entry& e : console.m_commands) {
            if (!e.name.contains(word)) continue;
            String line(e.name);
            line.append("  ").append(e.help);
            console.print(line);
        }
        Array<String> lines;
        forEachCVar([&](CVarBase& variable) {
            if (!variable.name().contains(word)) return;
            String line(variable.name());
            line.append(" = ").append(variable.toString()).append("  ").append(variable.description());
            lines.push(move(line));
        });
        sort(lines.span(), [](const String& a, const String& b) { return a.view() < b.view(); });
        for (const String& line : lines) console.print(line);
    });
    addCommand("clear", "Removes all lines", [](Console& console, StringView, void*) { console.clear(); });
}

Console::~Console() { removeLogSink(&Console::sink, this); }

void Console::sink(LogLevel level, const char* channel, const char* message, void* user) {
    String line;
    line.append("[").append(channel).append("] ").append(message);
    static_cast<Console*>(user)->print(line, level);
}

void Console::addCommand(StringView name, StringView help, Command command, void* user) { m_commands.push({name, help, command, user}); }

void Console::print(StringView text, LogLevel level) {
    platform::MutexGuard guard(m_mutex);
    // One entry for each line, so that all are equally high
    for (usize begin = 0; begin <= text.size();) {
        usize end = text.find('\n', begin);
        if (end == StringView::kNotFound) end = text.size();
        Line line{String(text.substr(begin, end - begin)), level};
        if (m_lines.size() < kLines) {
            m_lines.push(move(line));
        } else {
            m_lines[m_oldest] = move(line);
            m_oldest = (m_oldest + 1) % kLines;
        }
        ++m_printed;
        begin = end + 1;
    }
}

void Console::clear() {
    platform::MutexGuard guard(m_mutex);
    m_lines.clear();
    m_oldest = 0;
}

u32 Console::lineCount() {
    platform::MutexGuard guard(m_mutex);
    return m_lines.size();
}

String Console::line(u32 index) {
    platform::MutexGuard guard(m_mutex);
    return index < m_lines.size() ? m_lines[(m_oldest + index) % m_lines.size()].text : String();
}

void Console::run(StringView line) {
    line = line.trimmed();
    if (line.empty()) return;
    String echo("> ");
    echo.append(line);
    print(echo, LogLevel::Debug);
    const usize space = line.find(' ');
    const StringView name = line.substr(0, space), rest = space == StringView::kNotFound ? StringView() : line.substr(space).trimmed();
    for (const Entry& e : m_commands) {
        if (!e.name.equalsIgnoreCase(name)) continue;
        e.command(*this, rest, e.user);
        return;
    }
    CVarBase* variable = findCVar(name);
    if (!variable) {
        String text("There is no command or variable '");
        print(text.append(name).append("'. Try 'help'."), LogLevel::Warning);
        return;
    }
    if (!rest.empty() && !variable->setFromString(rest)) {
        String text("'");
        print(text.append(rest).append("' is no value for ").append(name), LogLevel::Warning);
        return;
    }
    String text(variable->name());
    print(text.append(" = ").append(variable->toString()));
}

void Console::complete(StringView start, Array<StringView>& names) const {
    names.clear();
    if (start.empty()) return;
    const auto matches = [&](StringView name) { return name.size() >= start.size() && name.substr(0, start.size()).equalsIgnoreCase(start); };
    for (const Entry& e : m_commands) {
        if (matches(e.name)) names.push(e.name);
    }
    forEachCVar([&](CVarBase& variable) {
        if (matches(variable.name())) names.push(variable.name());
    });
    sort(names.span(), [](StringView a, StringView b) { return a < b; });
}

void Console::setOpen(bool open, bool takeFocus) {
    m_takeFocus = takeFocus && open && !m_open;
    m_open = open;
}

void Console::draw(Context& ui) {
    if (!m_open) return;
    if (m_takeFocus) ui.focusWindow("Console");
    if (ui.beginWindow("Console", {.position = {30, 30}, .size = {760, 360}, .open = &m_open})) {
        const f32 widths[] = {70.0f, 1.0f, 130.0f};
        ui.row(widths);
        if (ui.button("Clear")) clear();
        ui.textField("##filter", m_filter, "Filter");
        ui.checkbox("Problems only", m_errorsOnly);

        const f32 line = ui.style().fontSize * 1.45f, input = ui.style().fontSize * 1.3f + 2.0f * ui.style().itemPadding.y + ui.style().spacing;
        const f32 height = max(ui.remainingHeight() - input, line * 3.0f);
        ui.beginScroll("lines", height / ui.scale());
        const bool atEnd = ui.scrolledToEnd();
        {
            platform::MutexGuard guard(m_mutex);
            Array<u32> shown;
            for (u32 i = 0; i < m_lines.size(); ++i) {
                const u32 index = (m_oldest + i) % m_lines.size();
                if (m_errorsOnly && m_lines[index].level < LogLevel::Warning) continue;
                if (!m_filter.empty() && !m_lines[index].text.view().contains(m_filter)) continue;
                shown.push(index);
            }
            const f32 step = ceil(line);
            const RowRange rows = ui.beginRows(shown.size(), step - ui.style().spacing);
            for (u32 i = rows.begin; i < rows.end; ++i) {
                const Line& l = m_lines[shown[i]];
                const Color color = l.level >= LogLevel::Error ? ui.style().error : l.level == LogLevel::Warning ? ui.style().warning
                                    : l.level <= LogLevel::Debug ? ui.style().textDim : ui.style().text;
                const Rect rect = ui.allocate({0.0f, step - ui.style().spacing});
                ui.windowList().text(rect.min, {ui.fontFamily(), ui.style().fontSize}, l.text, color);
            }
            ui.endRows();
            if (m_printed != m_drawn && atEnd) ui.scrollToEnd();
            m_drawn = m_printed;
        }
        ui.endScroll();

        Array<StringView> names;
        const bool typing = !m_input.empty() && m_input.view().find(' ') == StringView::kNotFound;
        if (typing) complete(m_input, names);
        if (ui.takeTab() && !names.empty()) {
            // As far as all of them agree
            usize common = names[0].size();
            for (const StringView name : names) {
                usize same = 0;
                while (same < common && same < name.size() && name[same] == names[0][same]) ++same;
                common = same;
            }
            m_input = names[0].substr(0, max(common, static_cast<usize>(m_input.size())));
            if (names.size() == 1) m_input.append(' ');
            ui.caretToEnd();
        }
        if (m_takeFocus) ui.focusNext();
        m_takeFocus = false;
        ui.textField("##input", m_input, "Command or variable");
        const Rect field = ui.lastRect();
        if (const i32 step = ui.editingLast() ? ui.lineStep() : 0; step != 0 && !m_history.empty()) {
            if (step < 0 && m_historyAt > 0) --m_historyAt;
            if (step > 0 && m_historyAt < m_history.size()) ++m_historyAt;
            m_input = m_historyAt < m_history.size() ? m_history[m_historyAt].view() : StringView();
            ui.caretToEnd();
        }
        if (ui.submitted()) {
            if (!m_input.empty()) {
                if (m_history.empty() || !(m_history.back() == m_input)) m_history.push(m_input);
                m_historyAt = m_history.size();
                const String entered(m_input);
                m_input.clear();
                run(entered);
            }
            m_takeFocus = true; // for the next one
        }
        // What the word could become, over the input
        if (typing && !names.empty()) {
            const u32 count = min(names.size(), 8u);
            const f32 step = ceil(line), pad = ui.style().itemPadding.y;
            DrawList& over = ui.foreground();
            const Rect box = Rect::at({field.min.x, field.min.y - step * static_cast<f32>(count) - 3.0f * pad}, {min(field.width(), 420.0f * ui.scale()), step * static_cast<f32>(count) + 2.0f * pad});
            over.box(box, {.fill = ui.style().popup, .border = ui.style().border, .borderWidth = ui.style().borderWidth, .radius = ui.style().radius});
            over.pushClip(box);
            for (u32 i = 0; i < count; ++i) {
                String text(names[i]);
                if (const CVarBase* variable = findCVar(names[i])) text.append(" = ").append(variable->toString());
                over.text({box.min.x + ui.style().itemPadding.x, box.min.y + pad + step * static_cast<f32>(i)}, {ui.fontFamily(), ui.style().fontSize}, text,
                          i == 0 ? ui.style().text : ui.style().textDim);
            }
            over.popClip();
        }
    }
    ui.endWindow();
}

// --- Statistics --------------------------------------------------------------------------------------------------

void StatsPanel::frame(f64 deltaSeconds) {
    const f32 ms = static_cast<f32>(deltaSeconds * 1000.0);
    m_milliseconds[m_next] = ms;
    m_next = (m_next + 1) % kFrames;
    m_count = min(m_count + 1, kFrames);
    m_smoothed = m_smoothed > 0.0f ? lerp(m_smoothed, ms, 0.05f) : ms;
}

void StatsPanel::draw(Context& ui, Span<const StringView> lines) {
    if (ui.beginWindow("Statistics", {.position = {12, 12}, .anchored = true, .anchor = {1, 0}, .titleBar = false, .input = false})) {
        f32 ordered[kFrames], worst = 0.0f;
        for (u32 i = 0; i < m_count; ++i) {
            ordered[i] = m_milliseconds[(m_next + kFrames - m_count + i) % kFrames];
            worst = max(worst, ordered[i]);
        }
        ui.labelFormat("%.0f fps   %.2f ms   worst %.1f ms", static_cast<f64>(framesPerSecond()), static_cast<f64>(m_smoothed), static_cast<f64>(worst));
        ui.plotLines("##frames", {ordered, m_count}, 0.0f, max(worst, 20.0f), 44.0f);
        for (const StringView line : lines) ui.label(line, ui.style().textDim);
    }
    ui.endWindow();
}

// --- Profiler ----------------------------------------------------------------------------------------------------

void ProfilerPanel::start() { profiler::startCapture(); }

void ProfilerPanel::stop() {
    const profiler::Capture capture = profiler::stopCapture();
    m_rows.clear();
    m_sorted = false;
#if NT_ENABLE_PROFILER
    m_frames = capture.frameCount();
    const f64 frames = static_cast<f64>(max(m_frames, 1u));
    for (const profiler::ZoneStatistics& zone : capture.zoneStatistics()) {
        m_rows.push({String(zone.name), zone.total.milliseconds() / frames, zone.total.milliseconds() / static_cast<f64>(zone.count), zone.maximum.milliseconds(),
                     static_cast<f64>(zone.count) / frames});
    }
#else
    NT_UNUSED(capture);
#endif
}

void ProfilerPanel::draw(Context& ui) {
    if (!open) return;
    if (ui.beginWindow("Profiler", {.position = {60, 120}, .size = {620, 420}, .open = &open})) {
        if (!NT_ENABLE_PROFILER) {
            ui.paragraph("The profiler is not part of this build.");
        } else if (profiler::isCapturing()) {
            if (ui.primaryButton("Stop")) stop();
            ui.sameLine();
            ui.label("Recording...");
        } else {
            if (ui.primaryButton("Record")) start();
            ui.sameLine();
            if (m_rows.empty()) ui.label("Nothing recorded yet");
            else ui.labelFormat("%u frames", m_frames);
        }
        if (!m_rows.empty()) {
            const TableColumn columns[] = {{"Zone"}, {"ms per frame", 105.0f}, {"ms per call", 95.0f}, {"Longest", 80.0f}, {"Calls", 70.0f}};
            if (ui.beginTable("zones", columns, {.height = ui.remainingHeight() / ui.scale() - 36.0f, .sort = &m_sort})) {
                if (!m_sorted || m_sortedBy.column != m_sort.column || m_sortedBy.descending != m_sort.descending) {
                    m_sorted = true;
                    m_sortedBy = m_sort;
                    const TableSort by = m_sort;
                    sort(m_rows.span(), [by](const Row& x, const Row& y) {
                        const Row &a = by.descending ? y : x, &b = by.descending ? x : y;
                        switch (by.column) {
                        case 0: return a.name.view() < b.name.view();
                        case 1: return a.perFrame < b.perFrame;
                        case 2: return a.average < b.average;
                        case 3: return a.worst < b.worst;
                        default: return a.calls < b.calls;
                        }
                    });
                }
                const RowRange rows = ui.beginRows(m_rows.size(), ui.tableRowHeight());
                for (u32 i = rows.begin; i < rows.end; ++i) {
                    const Row& row = m_rows[i];
                    ui.tableRow();
                    ui.tableCell();
                    ui.label(row.name);
                    const f64 values[] = {row.perFrame, row.average, row.worst};
                    for (const f64 value : values) {
                        ui.tableCell();
                        ui.labelFormat("%.3f", value);
                    }
                    ui.tableCell();
                    ui.labelFormat("%.1f", row.calls);
                }
                ui.endRows();
                ui.endTable();
            }
        }
    }
    ui.endWindow();
}

} // namespace nt::ui
