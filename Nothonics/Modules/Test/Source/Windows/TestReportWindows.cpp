#include "TestReport.h"

#include <windows.h>

// With the system's own functions: the tests of Core and Platform should not need what they test to report on it.
namespace nt::test {
namespace {

Array<wchar_t> toWide(StringView text) {
    Array<wchar_t> wide;
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    wide.resize(static_cast<u32>(length) + 1);
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    wide[static_cast<u32>(length)] = L'\0';
    return wide;
}

String fromWide(const wchar_t* text) {
    String result;
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr); // with the zero
    if (length <= 1) return result;
    Array<char> bytes;
    bytes.resize(static_cast<u32>(length));
    WideCharToMultiByte(CP_UTF8, 0, text, -1, bytes.data(), length, nullptr, nullptr);
    result = bytes.data();
    return result;
}

} // namespace

bool saveReport(const String& path, StringView xml) {
    Array<wchar_t> wide = toWide(path);
    for (u32 i = 1; i < wide.size(); ++i) { // the folders that it is in
        if (wide[i] != L'/' && wide[i] != L'\\') continue;
        const wchar_t separator = wide[i];
        wide[i] = L'\0';
        CreateDirectoryW(wide.data(), nullptr);
        wide[i] = separator;
    }
    const HANDLE file = CreateFileW(wide.data(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, xml.data(), static_cast<DWORD>(xml.size()), &written, nullptr) && written == xml.size();
    return CloseHandle(file) && ok;
}

void defaultReport(String& path) {
    wchar_t folder[1024], program[1024];
    const DWORD length = GetEnvironmentVariableW(L"NT_JUNIT_FOLDER", folder, 1024);
    if (length == 0 || length >= 1024) return;
    const DWORD size = GetModuleFileNameW(nullptr, program, 1024);
    if (size == 0 || size >= 1024) return;
    const wchar_t* name = program;
    for (wchar_t* c = program; *c; ++c) {
        if (*c == L'\\' || *c == L'/') name = c + 1;
    }
    path = fromWide(folder) + "/" + fromWide(name);
    if (path.view().endsWith(".exe")) path.resize(path.size() - 4);
    path += ".xml";
}

} // namespace nt::test
