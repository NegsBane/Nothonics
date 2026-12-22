#pragma once

#include <Nothonics/Core/Types.h>

// Fibers: user-mode execution contexts with their own stacks, switched explicitly (cooperative
// multitasking; the job system runs jobs on them). A switch saves the callee-saved registers on
// the current stack and resumes the other context: a few nanoseconds, no system call.
//
//   FiberContext main;                 // the thread's own context; filled in by the first switch
//   Fiber fiber;
//   createFiber(fiber, &run, user);    // run(user) starts on the first switch to it
//   switchFiber(main, fiber.context);  // ...run() later calls switchFiber(fiber.context, main)
//
// Available on Windows x64. Not on the Web (WebAssembly cannot switch stacks); there
// fibersSupported() is false and createFiber fails.
namespace nt::platform {

struct FiberContext {
    void* stackPointer = nullptr;
};

// The fiber's function must never return: it ends by switching to another context for good.
using FiberFunction = void (*)(void* user);

struct Fiber {
    FiberContext context;
    void* stackReservation = nullptr; // includes a guard page below the stack
    usize stackReservationSize = 0;
};

bool fibersSupported();

// Creates a fiber that will run `function(user)` on a new stack of at least `stackSize` bytes.
// The stack has an inaccessible guard page below it, so an overflow faults instead of corrupting.
bool createFiber(Fiber& fiber, FiberFunction function, void* user, usize stackSize = 64 * 1024);
// Frees the fiber's stack. Do not destroy the running fiber.
void destroyFiber(Fiber& fiber);

// Saves the current execution state into `from` and resumes `to`.
void switchFiber(FiberContext& from, const FiberContext& to);

} // namespace nt::platform
