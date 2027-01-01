// The extractor.exe that the game opens under Wine. It starts mac/bridge.sh, which runs the native extractor, waits for it and ends with its code.
// Wine gives no handle for a process of the Mac, so the script leaves that code in a file of build/run.
#include <windows.h>
#include <cstdlib>
#include <string>

int wmain() {
    wchar_t self[32768];
    GetModuleFileNameW(nullptr, self, 32768);
    std::wstring root = self;
    for (int up = 0; up < 3; up++) root.resize(root.find_last_of(L'\\'));  // <root>\play\extractor\extractor.exe

    std::wstring arguments = GetCommandLineW();  // as they came, without the name of this program
    const size_t end = arguments[0] == L'"' ? arguments.find(L'"', 1) : arguments.find(L' ');
    arguments = end == std::wstring::npos ? L"" : arguments.substr(arguments[0] == L'"' ? end + 1 : end);

    const std::wstring id = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    const std::wstring script = root + L"\\mac\\bridge.sh", done = root + L"\\build\\run\\" + id;
    std::wstring command = L"\"" + script + L"\" " + id + arguments;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(script.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) return 90;
    for (;; Sleep(100)) {
        const HANDLE f = CreateFileW(done.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        char code[16]{};
        DWORD n = 0;
        ReadFile(f, code, sizeof code - 1, &n, nullptr);
        CloseHandle(f);
        DeleteFileW(done.c_str());
        return std::atoi(code);
    }
}
