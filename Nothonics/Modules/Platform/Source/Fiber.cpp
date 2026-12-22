// Fiber context switching in naked functions (no assembler files).
//
// ntFiberSwitch(void** fromStackPointer, void* toStackPointer) pushes the callee-saved state on the
// current stack, stores the stack pointer through `fromStackPointer`, loads `toStackPointer` and
// pops the other context's state. A new fiber's stack is pre-filled with that state, its "return
// address" pointing at ntFiberEntry, which calls the fiber function.
//
// The TEB's stack bounds (StackBase, StackLimit, DeallocationStack) are switched too,
// so stack probes, exception dispatch and stack walking see the fiber's stack.

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/VirtualMemory.h>
#include <Nothonics/Platform/Fiber.h>

#if NT_ARCH_X64
    #define NT_FIBERS 1
#else
    #define NT_FIBERS 0
#endif

#if NT_FIBERS

extern "C" void ntFiberSwitch(void** fromStackPointer, void* toStackPointer);
extern "C" void ntFiberEntry();

// Microsoft x64: callee-saved rbx, rbp, rdi, rsi, r12-r15, xmm6-xmm15, MXCSR and the x87 control
// word. Saved frame, from the stack pointer up: xmm6-15 (160), MXCSR (4), x87 CW (2), padding
// (10), TEB StackBase, StackLimit, DeallocationStack (24), r15..rbp (64), return address.
extern "C" __attribute__((naked)) void ntFiberSwitch(void**, void*) {
    __asm__ volatile(
        "pushq %rbp\n\t"
        "pushq %rbx\n\t"
        "pushq %rdi\n\t"
        "pushq %rsi\n\t"
        "pushq %r12\n\t"
        "pushq %r13\n\t"
        "pushq %r14\n\t"
        "pushq %r15\n\t"
        "pushq %gs:0x1478\n\t" // DeallocationStack
        "pushq %gs:0x10\n\t"   // StackLimit
        "pushq %gs:0x08\n\t"   // StackBase
        "subq $176, %rsp\n\t"
        "movaps %xmm6, 0(%rsp)\n\t"
        "movaps %xmm7, 16(%rsp)\n\t"
        "movaps %xmm8, 32(%rsp)\n\t"
        "movaps %xmm9, 48(%rsp)\n\t"
        "movaps %xmm10, 64(%rsp)\n\t"
        "movaps %xmm11, 80(%rsp)\n\t"
        "movaps %xmm12, 96(%rsp)\n\t"
        "movaps %xmm13, 112(%rsp)\n\t"
        "movaps %xmm14, 128(%rsp)\n\t"
        "movaps %xmm15, 144(%rsp)\n\t"
        "stmxcsr 160(%rsp)\n\t"
        "fnstcw 164(%rsp)\n\t"
        "movq %rsp, (%rcx)\n\t"
        "movq %rdx, %rsp\n\t"
        "movaps 0(%rsp), %xmm6\n\t"
        "movaps 16(%rsp), %xmm7\n\t"
        "movaps 32(%rsp), %xmm8\n\t"
        "movaps 48(%rsp), %xmm9\n\t"
        "movaps 64(%rsp), %xmm10\n\t"
        "movaps 80(%rsp), %xmm11\n\t"
        "movaps 96(%rsp), %xmm12\n\t"
        "movaps 112(%rsp), %xmm13\n\t"
        "movaps 128(%rsp), %xmm14\n\t"
        "movaps 144(%rsp), %xmm15\n\t"
        "ldmxcsr 160(%rsp)\n\t"
        "fldcw 164(%rsp)\n\t"
        "addq $176, %rsp\n\t"
        "popq %gs:0x08\n\t"
        "popq %gs:0x10\n\t"
        "popq %gs:0x1478\n\t"
        "popq %r15\n\t"
        "popq %r14\n\t"
        "popq %r13\n\t"
        "popq %r12\n\t"
        "popq %rsi\n\t"
        "popq %rdi\n\t"
        "popq %rbx\n\t"
        "popq %rbp\n\t"
        "retq\n\t");
}

// Entered by the first switch to a fiber: r12 = function, r13 = user, rsp 16-byte aligned.
extern "C" __attribute__((naked)) void ntFiberEntry() {
    __asm__ volatile(
        "movq %r13, %rcx\n\t"
        "subq $32, %rsp\n\t" // shadow space for the callee
        "callq *%r12\n\t"
        "ud2\n\t"); // fiber functions must not return
}

namespace {
constexpr nt::usize kSavedFrameSize = 176 + 24 + 64 + 8;

void* buildInitialFrame(nt::u8* stackTop, nt::u8* stackLimit, void* reservation, nt::platform::FiberFunction function,
                        void* user) {
    // The return-address slot must sit at 8 mod 16 so that rsp is 16-aligned after the ret.
    nt::u8* retSlot = stackTop - 8 - 32;
    nt::u8* frame = retSlot - (kSavedFrameSize - 8);
    nt::u64* words = reinterpret_cast<nt::u64*>(frame);
    __builtin_memset(frame, 0, kSavedFrameSize);
    *reinterpret_cast<nt::u32*>(frame + 160) = 0x1F80;  // MXCSR default: all exceptions masked
    *reinterpret_cast<nt::u16*>(frame + 164) = 0x027F;  // x87 control word: 53-bit precision (Windows default)
    words[22] = reinterpret_cast<nt::u64>(stackTop);    // StackBase
    words[23] = reinterpret_cast<nt::u64>(stackLimit);  // StackLimit
    words[24] = reinterpret_cast<nt::u64>(reservation); // DeallocationStack
    // words[25..32] = r15, r14, r13, r12, rsi, rdi, rbx, rbp
    words[27] = reinterpret_cast<nt::u64>(user);         // r13
    words[28] = reinterpret_cast<nt::u64>(function);     // r12
    words[33] = reinterpret_cast<nt::u64>(&ntFiberEntry); // return address
    return frame;
}
} // namespace

#endif // NT_FIBERS

namespace nt::platform {

bool fibersSupported() { return NT_FIBERS != 0; }

#if NT_FIBERS

bool createFiber(Fiber& fiber, FiberFunction function, void* user, usize stackSize) {
    const usize page = vm::pageSize();
    const usize usable = alignUp(stackSize < 16 * 1024 ? 16 * 1024 : stackSize, page);
    const usize total = usable + page; // guard page at the bottom
    void* reservation = vm::reserve(total);
    if (!reservation) {
        return false;
    }
    u8* stackLimit = static_cast<u8*>(reservation) + page;
    if (!vm::commit(stackLimit, usable)) {
        vm::release(reservation, total);
        return false;
    }
    u8* stackTop = stackLimit + usable;
    fiber.stackReservation = reservation;
    fiber.stackReservationSize = total;
    fiber.context.stackPointer = buildInitialFrame(stackTop, stackLimit, reservation, function, user);
    return true;
}

void destroyFiber(Fiber& fiber) {
    if (fiber.stackReservation) {
        vm::release(fiber.stackReservation, fiber.stackReservationSize);
    }
    fiber = Fiber{};
}

void switchFiber(FiberContext& from, const FiberContext& to) { ntFiberSwitch(&from.stackPointer, to.stackPointer); }

#else

bool createFiber(Fiber&, FiberFunction, void*, usize) { return false; }
void destroyFiber(Fiber& fiber) { fiber = Fiber{}; }
void switchFiber(FiberContext&, const FiberContext&) { __builtin_trap(); }

#endif

} // namespace nt::platform
