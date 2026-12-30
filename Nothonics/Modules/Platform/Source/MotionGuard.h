#pragma once

#include <Nothonics/Math/Scalar.h>

// Movement of a held mouse (MouseRawMotion) as devices report it is wrong now and then: a browser that puts the hidden
// pointer back to the middle of its window, a remote desktop that connects again, or a driver sends one report of
// hundreds of counts in the middle of a slow movement, and one such report turns a camera by a quarter turn. A hand
// cannot do that: it speeds up and slows down over several reports. So a report that is large, and far beyond the ones
// before it, waits for the next one. If that one goes the same way and is not small, the hand is really that fast, and
// both go on together, one report late. If not, the large one stood alone and is dropped.
//
// The same takes away most of what piles up while a program hangs: the one report that comes after it, with all that
// the hand did in the meantime, would turn the view at once to where nobody was looking.
namespace nt::platform::internal {

struct MotionGuard {
    static constexpr f32 kMost = 300.0f; // counts: up to this every report goes on, whatever was before
    static constexpr f32 kTimes = 8.0f;  // and up to this many times the largest of the last tenth of a second
    static constexpr f64 kRecent = 0.1, kWait = 0.06; // seconds

    // One report and when it came, in seconds. False: nothing goes on to the game yet. True: dx and dy do, with the
    // report that waited if there was one.
    bool pass(f64 seconds, f32& dx, f32& dy) {
        const f32 size = sqrt(dx * dx + dy * dy);
        if (m_waits) {
            m_waits = false;
            if (seconds - m_heldAt < kWait && dx * m_heldX + dy * m_heldY > 0.0f && size * kTimes >= m_held) {
                dx += m_heldX, dy += m_heldY;
                m_usual = max(size, m_held), m_at = seconds;
                return true;
            }
            ++m_dropped;
        }
        // The largest of the reports before counts, and less and less as time goes by
        const f32 usual = m_usual * static_cast<f32>(clamp(1.0 - (seconds - m_at) / kRecent, 0.0, 1.0));
        if (size > max(kMost, kTimes * usual)) {
            m_waits = true, m_heldX = dx, m_heldY = dy, m_held = size, m_heldAt = seconds;
            return false;
        }
        m_usual = max(size, usual), m_at = seconds;
        return true;
    }
    // The mouse was taken or let go: what came before says nothing about what comes now
    void reset() { *this = {}; }
    u32 dropped() const { return m_dropped; } // how many reports stood alone

private:
    f64 m_at = 0.0, m_heldAt = 0.0;
    f32 m_usual = 0.0f, m_held = 0.0f, m_heldX = 0.0f, m_heldY = 0.0f;
    u32 m_dropped = 0;
    bool m_waits = false;
};

} // namespace nt::platform::internal
