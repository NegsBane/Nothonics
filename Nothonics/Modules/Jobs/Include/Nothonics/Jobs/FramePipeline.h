#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Jobs/Jobs.h>

// Frame pipelining: consecutive frames overlap stage by stage, so (for example) frame n+1
// simulates while frame n renders. Stage k of frame n starts once stage k-1 of frame n and stage
// k of frame n-1 have finished: each stage sees frames in order, each frame sees stages in order,
// and different stages of different frames run at the same time. At most framesInFlight frames
// are in progress; beginFrame waits for the oldest to finish before starting another.
//
//   FramePipeline pipeline(2);
//   pipeline.addStage("simulate", &simulate, &game);
//   pipeline.addStage("render", &render, &renderer, /*mainThreadOnly*/ true);
//   for (;;) { pipeline.beginFrame(); ... }   // the main thread keeps running main-thread stages
//   pipeline.flush();
//
// Stage data shared between consecutive frames must be double-buffered by the caller: use
// frame % framesInFlight to pick the buffer.
namespace nt::jobs {

class FramePipeline {
public:
    using StageFunction = void (*)(void* user, u64 frame);

    explicit FramePipeline(u32 framesInFlight = 2);
    ~FramePipeline();
    FramePipeline(const FramePipeline&) = delete;
    FramePipeline& operator=(const FramePipeline&) = delete;

    // Add every stage before the first beginFrame.
    void addStage(const char* name, StageFunction function, void* user, bool mainThreadOnly = false,
                  Priority priority = Priority::High);

    // Starts the next frame (0, 1, 2, ...) and returns its number.
    u64 beginFrame();
    // Waits for every started frame to finish.
    void flush();
    u64 framesStarted() const { return m_framesStarted; }
    u32 framesInFlight() const { return m_framesInFlight; }

private:
    struct Stage {
        const char* name;
        StageFunction function;
        void* user;
        bool mainThreadOnly;
        Priority priority;
        i64 completedFrame; // last frame this stage finished (atomic)
    };
    struct Run {
        FramePipeline* pipeline;
        u64 frame;
        u32 slot;
        u32 stage;
        i32 remaining;  // unmet dependencies (atomic)
        u32 prevSignal; // set once the previous frame's same stage has released this run (atomic)
    };
    struct Slot {
        Array<Run> runs; // one per stage
        Counter done;    // stages of this slot's frame still to finish
    };

    static void runStage(void* data);
    void releasePrevious(Run& run);
    void dependencyMet(Run& run);

    u32 m_framesInFlight;
    Array<Stage> m_stages;
    Slot* m_slots = nullptr;
    u64 m_framesStarted = 0;
    i64 m_begunFrame = -1; // atomic
};

} // namespace nt::jobs
