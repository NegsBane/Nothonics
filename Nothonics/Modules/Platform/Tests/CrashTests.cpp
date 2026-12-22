#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Test.h>

#if NT_PLATFORM_WINDOWS
    #include <windows.h>
#endif

using namespace nt;
using namespace nt::platform;

namespace {
bool contains(StringView text, StringView part) {
    for (usize i = 0; i + part.size() <= text.size(); ++i) {
        if (text.substr(i, part.size()) == part) return true;
    }
    return false;
}
} // namespace

NT_TEST(Crash, StackTraces) {
    String trace;
    currentStackTrace(trace);
    NT_EXPECT(trace.size() > 0);
#if NT_PLATFORM_WINDOWS
    void* frames[32];
    const u32 count = captureStackTrace(frames, 32);
    NT_EXPECT(count >= 2);
    String name;
    NT_EXPECT(symbolizeAddress(frames[0], name));
    NT_EXPECT(contains(name, "ntTest_Crash_StackTraces"));
    NT_EXPECT(contains(trace, "ntTest_Crash_StackTraces"));
    NT_EXPECT(contains(trace, "CrashTests.cpp"));
#elif NT_PLATFORM_WEB
    NT_EXPECT(contains(trace, "ntTest_Crash_StackTraces")); // from the module's name section
#endif
}

#if NT_PLATFORM_WINDOWS

// Run in a child process by Crash.ChildProcessReport: crashes on purpose when asked to.
NT_TEST(CrashProbe, Run) {
    wchar_t directory[MAX_PATH];
    if (GetEnvironmentVariableW(L"NT_CRASH_PROBE_DIR", directory, MAX_PATH) == 0) {
        return; // a normal test run: nothing to do
    }
    char utf8[MAX_PATH * 3];
    WideCharToMultiByte(CP_UTF8, 0, directory, -1, utf8, sizeof(utf8), nullptr, nullptr);
    CrashHandlerDesc desc;
    desc.directory = utf8;
    installCrashHandler(desc);
    volatile int* nowhere = nullptr;
    *nowhere = 42;
}

namespace {
struct Found {
    String report;
    bool dump = false;
};
bool findCrashFiles(const char* relative, const DirectoryEntry&, void* user) {
    Found* found = static_cast<Found*>(user);
    if (pathExtension(relative) == ".txt") found->report = String(relative);
    if (pathExtension(relative) == ".dmp") found->dump = true;
    return true;
}
} // namespace

NT_TEST(Crash, ChildProcessReport) {
#if __has_feature(address_sanitizer)
    return; // the sanitizer reports the crash instead of the engine
#endif
    String temp;
    knownFolderPath(KnownFolder::Temp, temp);
    const String directory = pathJoin(temp, "NothonicsTests/Crash");
    deleteDirectory(directory.cStr(), true);
    createDirectory(directory.cStr(), true);

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t commandLine[MAX_PATH + 64];
    wsprintfW(commandLine, L"\"%s\" --filter=CrashProbe.Run", exe);
    wchar_t wideDirectory[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, directory.cStr(), -1, wideDirectory, MAX_PATH);
    SetEnvironmentVariableW(L"NT_CRASH_PROBE_DIR", wideDirectory); // inherited by the child
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = nullptr; // keep the child's report out of this test's output
    startup.hStdError = nullptr;
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(nullptr, commandLine, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                                        &startup, &process);
    SetEnvironmentVariableW(L"NT_CRASH_PROBE_DIR", nullptr);
    NT_REQUIRE(started);
    WaitForSingleObject(process.hProcess, 60000);
    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    NT_EXPECT_EQ(exitCode, static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION));

    Found found;
    walkDirectory(directory.cStr(), false, &findCrashFiles, &found);
    NT_EXPECT(found.dump);
    NT_REQUIRE(found.report.size() > 0);
    String report;
    NT_REQUIRE(readTextFile(pathJoin(directory, found.report).cStr(), report) == FileError::None);
    NT_EXPECT(contains(report, "EXCEPTION_ACCESS_VIOLATION"));
    NT_EXPECT(contains(report, "writing address 0x0"));
    NT_EXPECT(contains(report, "ntTest_CrashProbe_Run"));
    deleteDirectory(directory.cStr(), true);
}

#endif
