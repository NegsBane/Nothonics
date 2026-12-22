#pragma once

#include <Nothonics/Core/Types.h>

// Control of the browser's event loop for WebAssembly builds.
//
// The browser owns the loop: a program that keeps running after main() hands the thread back and is
// called again once per animation frame. Exported functions the host page can call:
//   nt_main()                 runs static constructors and main()
//   nt_frame(milliseconds)    one frame of the active frame loop (the loader calls it)
//   nt_alloc(size)            heap memory the host can fill (16-byte aligned)
//   nt_free(pointer, size)
namespace nt::web {

#if NT_PLATFORM_WEB

// Return false to stop the loop.
using FrameCallback = bool (*)(f64 timeSeconds, void* user);

// Calls `callback` once per animation frame (requestAnimationFrame; paused while the page is
// hidden) until it returns false or exitProgram is called. Never returns: control goes back to the
// browser without unwinding the C++ stack, so main()'s locals stay alive (their destructors never
// run).
[[noreturn]] void runFrameLoop(FrameCallback callback, void* user);

// Ends the program: stops the frame loop and reports `code` to the page as the exit code.
void exitProgram(int code);

// True while a frame loop is active.
bool frameLoopRunning();

// Sets currentThreadId() for the calling thread (threaded builds; Platform numbers its workers).
void setCurrentThreadId(u64 id);

#endif

} // namespace nt::web
