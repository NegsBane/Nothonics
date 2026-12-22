#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Jobs/Jobs.h>

// A graph of jobs with dependencies, built once and run (for example) every frame.
//
//   TaskGraph frame;
//   auto input   = frame.add({&readInput, ...});
//   auto physics = frame.add({&stepPhysics, ...});
//   auto anim    = frame.add({&animate, ...});
//   auto render  = frame.add({&buildDrawLists, ...});
//   frame.precede(input, physics);
//   frame.precede(input, anim);
//   frame.precede(physics, render);
//   frame.precede(anim, render);
//   frame.run(); ... frame.wait();
//
// A task starts as soon as all its predecessors have finished; independent tasks run in parallel.
namespace nt::jobs {

class TaskGraph {
public:
    using TaskId = u32;

    TaskGraph() = default;
    TaskGraph(const TaskGraph&) = delete;
    TaskGraph& operator=(const TaskGraph&) = delete;
    ~TaskGraph() { wait(); }

    TaskId add(const JobDesc& job);
    // `after` starts only once `before` has finished.
    void precede(TaskId before, TaskId after);
    u32 taskCount() const { return m_tasks.size(); }
    // False if the dependencies contain a cycle (the graph could never finish).
    bool validate() const;
    // Removes all tasks (not while running).
    void clear();

    // Starts the tasks without predecessors and returns; the rest follow as dependencies finish.
    void run();
    // Waits until every task of the current run has finished.
    void wait();
    bool running() const { return m_done.value() > 0; }

private:
    struct Task {
        JobDesc job;
        TaskGraph* graph;
        TaskId id;
        u32 predecessorCount;
        i32 remaining; // predecessors still running (atomic during a run)
        Array<TaskId> successors;
    };

    static void runTask(void* data);
    void submitTask(Task& task);

    Array<Task> m_tasks;
    Counter m_done;
};

} // namespace nt::jobs
