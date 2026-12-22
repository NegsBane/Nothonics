#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Jobs/FramePipeline.h>
#include <Nothonics/Jobs/TaskGraph.h>

namespace nt::jobs {

// --- TaskGraph -------------------------------------------------------------------------------

TaskGraph::TaskId TaskGraph::add(const JobDesc& job) {
    NT_ASSERT(!running(), "TaskGraph changed while running");
    Task task{job, this, m_tasks.size(), 0, 0, Array<TaskId>()};
    m_tasks.push(nt::move(task));
    return m_tasks.size() - 1;
}

void TaskGraph::precede(TaskId before, TaskId after) {
    NT_ASSERT(!running(), "TaskGraph changed while running");
    NT_ASSERT(before < m_tasks.size() && after < m_tasks.size() && before != after, "invalid TaskGraph edge");
    m_tasks[before].successors.push(after);
    ++m_tasks[after].predecessorCount;
}

bool TaskGraph::validate() const {
    // Kahn's algorithm: repeatedly remove tasks with no remaining predecessors.
    Array<u32> remaining;
    Array<TaskId> ready;
    remaining.resize(m_tasks.size());
    for (u32 i = 0; i < m_tasks.size(); ++i) {
        remaining[i] = m_tasks[i].predecessorCount;
        if (remaining[i] == 0) ready.push(i);
    }
    u32 visited = 0;
    while (!ready.empty()) {
        const TaskId id = ready.back();
        ready.pop();
        ++visited;
        for (TaskId successor : m_tasks[id].successors) {
            if (--remaining[successor] == 0) ready.push(successor);
        }
    }
    return visited == m_tasks.size();
}

void TaskGraph::clear() {
    NT_ASSERT(!running(), "TaskGraph cleared while running");
    m_tasks.clear();
}

void TaskGraph::submitTask(Task& task) {
    JobDesc desc = task.job;
    desc.function = &runTask;
    desc.data = &task;
    submit(desc, &m_done);
}

void TaskGraph::runTask(void* data) {
    Task& task = *static_cast<Task*>(data);
    task.job.function(task.job.data);
    TaskGraph& graph = *task.graph;
    // Successors are submitted before this task's own completion is counted, so the graph's
    // counter cannot reach zero while work remains.
    for (TaskId id : task.successors) {
        Task& successor = graph.m_tasks[id];
        if (__atomic_sub_fetch(&successor.remaining, 1, __ATOMIC_ACQ_REL) == 0) {
            graph.submitTask(successor);
        }
    }
}

void TaskGraph::run() {
    NT_ASSERT(!running(), "TaskGraph run while still running");
    NT_ASSERT(validate(), "TaskGraph has a dependency cycle");
    for (Task& task : m_tasks) {
        __atomic_store_n(&task.remaining, static_cast<i32>(task.predecessorCount), __ATOMIC_RELAXED);
    }
    __atomic_thread_fence(__ATOMIC_RELEASE);
    for (Task& task : m_tasks) {
        if (task.predecessorCount == 0) {
            submitTask(task);
        }
    }
}

void TaskGraph::wait() { waitForCounter(m_done); }

// --- FramePipeline ---------------------------------------------------------------------------

FramePipeline::FramePipeline(u32 framesInFlight) : m_framesInFlight(framesInFlight ? framesInFlight : 1) {}

FramePipeline::~FramePipeline() {
    flush();
    if (m_slots) {
        for (u32 i = 0; i < m_framesInFlight; ++i) {
            m_slots[i].~Slot();
        }
        heapAllocator().deallocate(m_slots, sizeof(Slot) * m_framesInFlight, alignof(Slot));
    }
}

void FramePipeline::addStage(const char* name, StageFunction function, void* user, bool mainThreadOnly, Priority priority) {
    NT_ASSERT(m_framesStarted == 0, "FramePipeline stages must be added before the first frame");
    m_stages.push(Stage{name, function, user, mainThreadOnly, priority, -1});
}

void FramePipeline::dependencyMet(Run& run) {
    if (__atomic_sub_fetch(&run.remaining, 1, __ATOMIC_ACQ_REL) == 0) {
        const Stage& stage = m_stages[run.stage];
        submit(JobDesc{&runStage, &run, stage.name, stage.priority, stage.mainThreadOnly});
    }
}

// The previous frame's run of the same stage has finished: release this run exactly once (both
// the finishing stage and beginFrame may notice, so the flag decides).
void FramePipeline::releasePrevious(Run& run) {
    if (__atomic_exchange_n(&run.prevSignal, 1u, __ATOMIC_ACQ_REL) == 0) {
        dependencyMet(run);
    }
}

void FramePipeline::runStage(void* data) {
    Run& run = *static_cast<Run*>(data);
    FramePipeline& pipeline = *run.pipeline;
    Stage& stage = pipeline.m_stages[run.stage];
    stage.function(stage.user, run.frame);

    __atomic_store_n(&stage.completedFrame, static_cast<i64>(run.frame), __ATOMIC_SEQ_CST);
    // The next stage of this frame.
    if (run.stage + 1 < pipeline.m_stages.size()) {
        pipeline.dependencyMet(pipeline.m_slots[run.slot].runs[run.stage + 1]);
    }
    // The same stage of the next frame, if that frame has begun (else beginFrame releases it).
    const u64 next = run.frame + 1;
    if (__atomic_load_n(&pipeline.m_begunFrame, __ATOMIC_SEQ_CST) >= static_cast<i64>(next)) {
        pipeline.releasePrevious(pipeline.m_slots[next % pipeline.m_framesInFlight].runs[run.stage]);
    }
    pipeline.m_slots[run.slot].done.decrement();
}

u64 FramePipeline::beginFrame() {
    if (!m_slots) {
        m_slots = static_cast<Slot*>(heapAllocator().allocate(sizeof(Slot) * m_framesInFlight, alignof(Slot)));
        for (u32 i = 0; i < m_framesInFlight; ++i) {
            NT_PLACEMENT_NEW(&m_slots[i]) Slot();
            m_slots[i].runs.resize(m_stages.size());
        }
    }
    const u64 frame = m_framesStarted++;
    const u32 slotIndex = static_cast<u32>(frame % m_framesInFlight);
    Slot& slot = m_slots[slotIndex];
    waitForCounter(slot.done); // the frame that used this slot has finished
    if (m_stages.empty()) {
        return frame;
    }

    for (u32 k = 0; k < m_stages.size(); ++k) {
        // Dependencies: the previous stage of this frame (k > 0) and the previous frame's run
        // of this stage (always counted; released below for frame 0).
        slot.runs[k] = Run{this, frame, slotIndex, k, (k > 0 ? 1 : 0) + 1, 0};
    }
    slot.done.increment(static_cast<i32>(m_stages.size()));
    __atomic_store_n(&m_begunFrame, static_cast<i64>(frame), __ATOMIC_SEQ_CST);
    for (u32 k = 0; k < m_stages.size(); ++k) {
        if (frame == 0 || __atomic_load_n(&m_stages[k].completedFrame, __ATOMIC_SEQ_CST) >= static_cast<i64>(frame - 1)) {
            releasePrevious(slot.runs[k]);
        }
    }
    return frame;
}

void FramePipeline::flush() {
    if (!m_slots) {
        return;
    }
    for (u32 i = 0; i < m_framesInFlight; ++i) {
        waitForCounter(m_slots[i].done);
    }
}

} // namespace nt::jobs
