#include "Win32Common.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Platform/Thread.h>

namespace nt::platform {
namespace {

struct ThreadStart {
    ThreadFunction function;
    void* user;
    ThreadDesc desc;
    char name[64];
};

int toWin32Priority(ThreadPriority priority) {
    switch (priority) {
    case ThreadPriority::Lowest: return THREAD_PRIORITY_LOWEST;
    case ThreadPriority::Low: return THREAD_PRIORITY_BELOW_NORMAL;
    case ThreadPriority::Normal: return THREAD_PRIORITY_NORMAL;
    case ThreadPriority::High: return THREAD_PRIORITY_ABOVE_NORMAL;
    case ThreadPriority::Highest: return THREAD_PRIORITY_HIGHEST;
    case ThreadPriority::TimeCritical: return THREAD_PRIORITY_TIME_CRITICAL;
    }
    return THREAD_PRIORITY_NORMAL;
}

DWORD WINAPI threadEntry(void* parameter) {
    ThreadStart* start = static_cast<ThreadStart*>(parameter);
    if (start->name[0] != '\0') {
        setCurrentThreadName(start->name);
    }
    if (start->desc.priority != ThreadPriority::Normal) {
        setCurrentThreadPriority(start->desc.priority);
    }
    if (start->desc.affinityMask != 0) {
        setCurrentThreadAffinity(start->desc.affinityMask);
    }
    const ThreadFunction function = start->function;
    void* user = start->user;
    deleteObject(heapAllocator(), start);
    function(user);
    return 0;
}

// The id of the thread that first called into the platform layer: main() runs there.
DWORD g_mainThreadId = GetCurrentThreadId();

} // namespace

Thread::~Thread() { NT_ASSERT(!joinable(), "Thread destroyed without join()"); }

bool Thread::start(ThreadFunction function, void* user, const ThreadDesc& desc) {
    NT_ASSERT(!joinable());
    ThreadStart* start = newObject<ThreadStart>(heapAllocator());
    start->function = function;
    start->user = user;
    start->desc = desc;
    start->name[0] = '\0';
    if (desc.name) {
        usize i = 0;
        for (; desc.name[i] != '\0' && i + 1 < sizeof(start->name); ++i) {
            start->name[i] = desc.name[i];
        }
        start->name[i] = '\0';
    }
    DWORD id = 0;
    HANDLE handle = CreateThread(nullptr, desc.stackSize, &threadEntry, start,
                                 desc.stackSize ? STACK_SIZE_PARAM_IS_A_RESERVATION : 0, &id);
    if (!handle) {
        deleteObject(heapAllocator(), start);
        return false;
    }
    m_handle = handle;
    m_id = id;
    return true;
}

void Thread::join() {
    if (!m_handle) {
        return;
    }
    WaitForSingleObject(static_cast<HANDLE>(m_handle), INFINITE);
    CloseHandle(static_cast<HANDLE>(m_handle));
    m_handle = nullptr;
}

bool threadsSupported() { return true; }

void setCurrentThreadName(const char* utf8Name) {
    // SetThreadDescription exists from Windows 10 1607; look it up rather than require it.
    using SetThreadDescriptionFn = HRESULT(WINAPI*)(HANDLE, PCWSTR);
    static const auto setDescription = reinterpret_cast<SetThreadDescriptionFn>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription")));
    if (setDescription) {
        wchar_t name[64];
        win32::utf8ToWide(utf8Name, name, 64);
        setDescription(GetCurrentThread(), name);
    }
}

bool setCurrentThreadPriority(ThreadPriority priority) {
    return SetThreadPriority(GetCurrentThread(), toWin32Priority(priority)) != FALSE;
}

bool setCurrentThreadAffinity(u64 mask) {
    return SetThreadAffinityMask(GetCurrentThread(), static_cast<DWORD_PTR>(mask)) != 0;
}

void yieldThread() { SwitchToThread(); }

bool isMainThread() { return GetCurrentThreadId() == g_mainThreadId; }

// --- Thread-local storage --------------------------------------------------------------------

bool tlsAllocate(TlsSlot& slot) {
    const DWORD index = TlsAlloc();
    if (index == TLS_OUT_OF_INDEXES) {
        return false;
    }
    slot.index = index;
    return true;
}

void tlsFree(TlsSlot& slot) {
    if (slot.index != kMaxU32) {
        TlsFree(slot.index);
        slot.index = kMaxU32;
    }
}

void tlsSet(TlsSlot slot, void* value) { TlsSetValue(slot.index, value); }

void* tlsGet(TlsSlot slot) { return TlsGetValue(slot.index); }

// --- Futex -----------------------------------------------------------------------------------

bool futexWait(const u32* address, u32 expected, f64 timeoutSeconds) {
    DWORD milliseconds = INFINITE;
    if (timeoutSeconds >= 0.0) {
        const f64 ms = timeoutSeconds * 1000.0;
        milliseconds = ms >= 4294967294.0 ? INFINITE - 1 : static_cast<DWORD>(ms + 0.999);
    }
    // WaitOnAddress takes a non-const pointer but does not write through it.
    if (WaitOnAddress(const_cast<u32*>(address), &expected, sizeof(u32), milliseconds)) {
        return true;
    }
    return GetLastError() != ERROR_TIMEOUT;
}

void futexWakeOne(const u32* address) { WakeByAddressSingle(const_cast<u32*>(address)); }

void futexWakeAll(const u32* address) { WakeByAddressAll(const_cast<u32*>(address)); }

} // namespace nt::platform
