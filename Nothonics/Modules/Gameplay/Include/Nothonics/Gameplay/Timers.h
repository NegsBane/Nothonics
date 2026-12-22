#pragma once

// Things that happen later, or again and again.
//
//   Timers& timers = engine.timers;               // in game time: they wait while the game is paused
//   timers.after(3.0, [&] { door.open(); });
//   const TimerId tick = timers.every(1.0, [&] { --health; });
//   timers.cancel(tick);
//
// They run in the order in which they are due, however long a frame takes, and may start and cancel others, and themselves.
// Handles to timers that are over do nothing.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/SlotMap.h>

namespace nt::gameplay {

using TimerId = Handle;
using TimerFunction = Delegate<void(), 48>;

class Timers {
public:
    TimerId after(f64 seconds, TimerFunction function) { return start(seconds, 0.0, 1, move(function)); }
    // times: 0 is forever. The first time is after one interval. An interval of 0 is once per update.
    TimerId every(f64 seconds, TimerFunction function, u32 times = 0) { return start(seconds, seconds, times, move(function)); }
    void cancel(TimerId id);
    void clear();

    bool active(TimerId id) const { return m_timers.get(id) != nullptr; }
    f64 remaining(TimerId id) const; // until it runs next; 0 if it is over
    void setPaused(TimerId id, bool paused);
    bool paused(TimerId id) const;

    void update(f64 deltaSeconds);
    // Seconds that have been counted. While a timer runs, the time at which it was due, so that what it starts is exact.
    f64 now() const { return m_now; }
    u32 count() const { return m_timers.size(); }

private:
    struct Timer {
        TimerFunction function;
        f64 due = 0.0, interval = 0.0;
        u32 left = 1; // 0: forever
        u32 order = 0;
        bool paused = false; // `due` is then what remains
        bool running = false;
    };
    struct Entry { // of a heap; those that no longer match their timer are skipped
        f64 due;
        u32 order;
        TimerId id;
        bool atOnce; // begun in an update, with nothing to wait for
        bool before(const Entry& other) const { return due != other.due ? due < other.due : order < other.order; }
    };
    TimerId start(f64 delay, f64 interval, u32 times, TimerFunction&& function);
    void push(TimerId id, Timer& timer);
    Entry pop();

    SlotMap<Timer> m_timers;
    Array<Entry> m_heap;
    f64 m_now = 0.0, m_target = 0.0;
    u32 m_order = 0;
    bool m_updating = false;
};

} // namespace nt::gameplay
