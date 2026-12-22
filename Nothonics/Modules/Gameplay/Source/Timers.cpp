#include <Nothonics/Gameplay/Timers.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::gameplay {

void Timers::push(TimerId id, Timer& timer) {
    timer.order = m_order++;
    m_heap.push({timer.due, timer.order, id, m_updating && timer.due <= m_now});
    for (u32 i = m_heap.size() - 1; i > 0;) {
        const u32 parent = (i - 1) / 2;
        if (!m_heap[i].before(m_heap[parent])) break;
        swap(m_heap[i], m_heap[parent]);
        i = parent;
    }
}

Timers::Entry Timers::pop() {
    const Entry top = m_heap[0];
    m_heap[0] = m_heap.back();
    m_heap.pop();
    for (u32 i = 0;;) {
        u32 least = i;
        for (u32 child = 2 * i + 1; child <= 2 * i + 2 && child < m_heap.size(); ++child) {
            if (m_heap[child].before(m_heap[least])) least = child;
        }
        if (least == i) break;
        swap(m_heap[i], m_heap[least]);
        i = least;
    }
    return top;
}

TimerId Timers::start(f64 delay, f64 interval, u32 times, TimerFunction&& function) {
    const TimerId id = m_timers.emplace();
    Timer& timer = *m_timers.get(id);
    timer.function = move(function);
    timer.due = m_now + max(delay, 0.0);
    timer.interval = interval;
    timer.left = times;
    push(id, timer);
    return id;
}

void Timers::cancel(TimerId id) { m_timers.remove(id); } // its entry in the heap finds nothing then

void Timers::clear() {
    m_timers.clear();
    m_heap.clear();
}

f64 Timers::remaining(TimerId id) const {
    const Timer* timer = m_timers.get(id);
    return !timer ? 0.0 : timer->paused ? timer->due : max(timer->due - m_now, 0.0);
}

bool Timers::paused(TimerId id) const {
    const Timer* timer = m_timers.get(id);
    return timer && timer->paused;
}

void Timers::setPaused(TimerId id, bool paused) {
    Timer* timer = m_timers.get(id);
    if (!timer || timer->paused == paused) return;
    timer->paused = paused;
    timer->due = paused ? max(timer->due - m_now, 0.0) : m_now + timer->due;
    if (paused) timer->order = kMaxU32; // no entry matches
    else if (!timer->running) push(id, *timer);
}

void Timers::update(f64 deltaSeconds) {
    m_target = m_now + max(deltaSeconds, 0.0);
    // Those that begin now with nothing to wait for run in the next update, or this would never end.
    m_updating = true;
    Array<Entry> later;
    while (!m_heap.empty() && m_heap[0].due <= m_target) {
        const Entry entry = pop();
        Timer* timer = m_timers.get(entry.id);
        if (!timer || timer->paused || timer->order != entry.order) continue;
        if (entry.atOnce) {
            later.push(entry);
            continue;
        }
        m_now = max(m_now, entry.due);
        // It may change or remove any timer, this one too, so its function waits outside.
        const TimerFunction function = move(timer->function);
        const bool again = timer->left != 1;
        if (timer->left > 1) --timer->left;
        if (again) timer->due = timer->interval > 0.0 ? entry.due + timer->interval : m_target;
        timer->running = true;
        function();
        timer = m_timers.get(entry.id);
        if (!timer) continue;
        timer->running = false;
        if (!again) {
            m_timers.remove(entry.id);
            continue;
        }
        timer->function = move(const_cast<TimerFunction&>(function));
        if (timer->paused) continue;
        if (timer->interval > 0.0) {
            push(entry.id, *timer);
        } else {
            timer->order = m_order++;
            later.push({timer->due, timer->order, entry.id, false});
        }
    }
    m_now = m_target;
    m_updating = false;
    for (const Entry& entry : later) {
        if (Timer* timer = m_timers.get(entry.id); timer && !timer->paused && timer->order == entry.order) push(entry.id, *timer);
    }
}

} // namespace nt::gameplay
