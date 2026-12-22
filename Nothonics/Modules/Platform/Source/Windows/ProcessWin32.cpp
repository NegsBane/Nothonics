#include "Win32Common.h"

#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Process.h>

#include <shellapi.h>

namespace nt::platform {

namespace {

// Quotes an argument the way that programs take their command line apart (CommandLineToArgvW).
void appendArgument(String& line, StringView argument) {
    if (!line.empty()) line += ' ';
    if (!argument.empty() && argument.find(' ') == StringView::kNotFound && argument.find('\t') == StringView::kNotFound && argument.find('"') == StringView::kNotFound) {
        line += argument;
        return;
    }
    line += '"';
    u32 slashes = 0;
    for (const char c : argument) {
        // Backslashes count double in front of a quote only
        if (c == '"') {
            for (u32 i = 0; i <= slashes; ++i) line += '\\';
        }
        slashes = c == '\\' ? slashes + 1 : 0;
        line += c;
    }
    for (u32 i = 0; i < slashes; ++i) line += '\\';
    line += '"';
}

void toWide(StringView text, Array<wchar_t>& wide) {
    const int length = static_cast<int>(text.size());
    const int needed = length ? MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0) : 0;
    wide.resize(static_cast<u32>(needed) + 1);
    if (needed) MultiByteToWideChar(CP_UTF8, 0, text.data(), length, wide.data(), needed);
    wide[static_cast<u32>(needed)] = L'\0';
}

} // namespace

bool Process::start(const ProcessDesc& desc) {
    detach();
    m_output.clear();
    m_exitCode = -1;
    String line;
    String program(desc.program);
    for (u32 i = 0; i < program.size(); ++i) {
        if (program[i] == '/') program[i] = '\\';
    }
    appendArgument(line, program);
    for (const StringView argument : desc.arguments) appendArgument(line, argument);
    Array<wchar_t> wideLine, wideFolder;
    toWide(line, wideLine);
    toWide(desc.folder, wideFolder);

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    HANDLE write = nullptr, input = nullptr, read = nullptr;
    alignas(16) u8 attributes[128];
    if (desc.capture) {
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        if (!CreatePipe(&read, &write, &inherit, 1 << 16)) return false;
        SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
        input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = input;
        startup.StartupInfo.hStdOutput = write;
        startup.StartupInfo.hStdError = write;
        // It inherits these two handles and no others.
        SIZE_T size = sizeof(attributes);
        startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributes);
        HANDLE handles[] = {input, write};
        if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) startup.lpAttributeList = nullptr;
        else UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), nullptr, nullptr);
    }
    const DWORD flags = (startup.lpAttributeList ? EXTENDED_STARTUPINFO_PRESENT : 0) | (desc.window ? CREATE_NEW_CONSOLE : desc.capture ? CREATE_NO_WINDOW : 0);
    PROCESS_INFORMATION process{};
    const BOOL ok = CreateProcessW(nullptr, wideLine.data(), nullptr, nullptr, desc.capture, flags, nullptr, desc.folder.empty() ? nullptr : wideFolder.data(), &startup.StartupInfo, &process);
    if (startup.lpAttributeList) DeleteProcThreadAttributeList(startup.lpAttributeList);
    if (write) CloseHandle(write);
    if (input && input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (!ok) {
        if (read) CloseHandle(read);
        return false;
    }
    CloseHandle(process.hThread);
    m_process = process.hProcess;
    m_pipe = read;
    return true;
}

void Process::collect() {
    char buffer[4096];
    DWORD available = 0, got = 0;
    while (m_pipe && PeekNamedPipe(m_pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
        if (!ReadFile(m_pipe, buffer, available < sizeof(buffer) ? available : sizeof(buffer), &got, nullptr) || got == 0) return;
        m_output.append(StringView(buffer, got));
    }
}

bool Process::running() { return m_process && !wait(0.0); }

bool Process::wait(f64 timeoutSeconds) {
    if (!m_process) return true;
    const Instant start = Instant::now();
    for (;;) {
        // A full pipe would stop the program: keep emptying it while waiting.
        collect();
        const f64 left = timeoutSeconds < 0.0 ? 1e9 : timeoutSeconds - start.elapsed().seconds();
        const f64 slice = m_pipe && left > 0.005 ? 0.005 : left;
        const DWORD milliseconds = slice <= 0.0 ? 0 : slice > 1e6 ? INFINITE : static_cast<DWORD>(slice * 1000.0 + 0.5);
        if (WaitForSingleObject(m_process, milliseconds) == WAIT_OBJECT_0) break;
        if (left <= 0.0) return false;
    }
    collect();
    DWORD code = 0;
    GetExitCodeProcess(m_process, &code);
    m_exitCode = static_cast<i32>(code);
    detach();
    return true;
}

void Process::kill() {
    if (!m_process) return;
    TerminateProcess(m_process, 1);
    wait();
}

void Process::detach() {
    if (m_process) CloseHandle(m_process);
    if (m_pipe) CloseHandle(m_pipe);
    m_process = m_pipe = nullptr;
}

void Process::readOutput(String& text) {
    collect();
    text.append(m_output);
    m_output.clear();
}

bool openExternally(StringView pathOrUrl) {
    Array<wchar_t> wide;
    toWide(pathOrUrl, wide);
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", wide.data(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

bool environmentVariable(const char* name, String& value) {
    Array<wchar_t> wideName, text;
    toWide(name, wideName);
    SetLastError(ERROR_SUCCESS); // an empty one has no length either
    DWORD size = GetEnvironmentVariableW(wideName.data(), nullptr, 0);
    if (size == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return false;
    value.clear();
    for (DWORD length = size; length > 0 && length >= text.size();) { // it can grow in between
        text.resize(length + 1);
        length = GetEnvironmentVariableW(wideName.data(), text.data(), text.size());
        size = length;
    }
    if (size > 0 && !text.empty()) win32::appendWide(value, text.data(), static_cast<int>(size));
    return true;
}

String executablePath() {
    Array<wchar_t> path;
    DWORD length = 0;
    for (path.resize(260); (length = GetModuleFileNameW(nullptr, path.data(), path.size())) == path.size();) path.resize(path.size() * 2);
    String result;
    win32::appendWide(result, path.data(), static_cast<int>(length), true);
    return result;
}

} // namespace nt::platform
