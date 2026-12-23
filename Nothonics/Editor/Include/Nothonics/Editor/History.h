#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

namespace nt::editor {

// Undo for what is edited as a whole, by keeping each state of it. T has bytes(), how much memory it takes. Something has to
// be there from the start: reset().
template <typename T>
class History {
public:
    void reset(T state) {
        m_steps.clear();
        m_steps.push({move(state), {}, 0});
        m_at = m_saved = 0;
    }
    const T& now() const { return m_steps[m_at].state; }
    // To change it without a step, as for what is selected, or while the mouse drags something after a push()
    T& current() { return m_steps[m_at].state; }
    // Changes with the same `merge`, one after the other, are one step. 0: never.
    void push(T state, StringView label, u64 merge = 0) {
        if (merge != 0 && m_at > 0 && m_at + 1 == m_steps.size() && m_steps[m_at].merge == merge && m_saved != m_at) {
            m_steps[m_at].state = move(state);
            return;
        }
        while (m_steps.size() > m_at + 1) m_steps.pop();
        if (m_saved != kNever && m_saved > m_at) m_saved = kNever; // what was saved is gone
        m_steps.push({move(state), String(label), merge});
        ++m_at;
        u64 bytes = 0;
        for (const Step& step : m_steps) bytes += step.state.bytes();
        while (m_steps.size() > 2 && (m_steps.size() > kMostSteps || bytes > kMostBytes)) {
            bytes -= m_steps[0].state.bytes();
            m_steps.removeAt(0);
            --m_at;
            m_saved = m_saved == kNever || m_saved == 0 ? kNever : m_saved - 1;
        }
    }
    void seal() { m_steps[m_at].merge = 0; } // the next change is a step of its own
    bool canUndo() const { return m_at > 0; }
    bool canRedo() const { return m_at + 1 < m_steps.size(); }
    bool undo() { return canUndo() && (--m_at, true); }
    bool redo() { return canRedo() && (++m_at, true); }
    StringView undoLabel() const { return canUndo() ? m_steps[m_at].label.view() : StringView(); }
    StringView redoLabel() const { return canRedo() ? m_steps[m_at + 1].label.view() : StringView(); }
    bool modified() const { return m_saved != m_at; }
    void markSaved() { m_saved = m_at; }

private:
    static constexpr u32 kMostSteps = 200, kNever = 0xFFFFFFFFu;
    static constexpr u64 kMostBytes = 512ull << 20;
    struct Step {
        T state;
        String label;
        u64 merge = 0;
    };
    Array<Step> m_steps;
    u32 m_at = 0, m_saved = 0;
};

} // namespace nt::editor
