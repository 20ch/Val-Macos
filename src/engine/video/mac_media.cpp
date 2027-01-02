#include "engine/video/mac_media.h"
#ifdef __APPLE__
#include "platform/mac/self.h"
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#else
#include <winsock2.h>
#include <windows.h>
#endif
#include <algorithm>
#include <chrono>

#ifdef __APPLE__
namespace {
    using SOCKET = int;
    constexpr int INVALID_SOCKET = -1;
    void closesocket(int s) { close(s); }
    std::string ofMac(const std::filesystem::path& file) { return file.string(); }
    std::filesystem::path ofWine(const std::string& file) { return file; }
    bool startProgram(unsigned port) {
        std::error_code e;
        for (auto d = mac::self().parent_path(); d != d.parent_path(); d = d.parent_path())
            if (std::filesystem::exists(d / "mac/media.sh", e)) return mac::start(d / "mac/media.sh", {std::to_string(port)}) > 0;
        return false;
    }
}
#endif

#ifndef __APPLE__
namespace {
    // Paths of Wine and paths of the Mac, translated by Wine itself: C: is inside its folder, and Z: is the whole disk.
    std::string ofMac(const std::filesystem::path& file) {
        using Translate = char*(__cdecl*)(const wchar_t*);
        const auto f = reinterpret_cast<Translate>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "wine_get_unix_file_name")));
        char* const p = f ? f(file.c_str()) : nullptr;
        const std::string r = p ? p : "";
        if (p) HeapFree(GetProcessHeap(), 0, p);
        return r;
    }

    std::filesystem::path ofWine(const std::string& file) {
        using Translate = wchar_t*(__cdecl*)(const char*);
        const auto f = reinterpret_cast<Translate>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "wine_get_dos_file_name")));
        wchar_t* const p = f ? f(file.c_str()) : nullptr;
        const std::filesystem::path r = p ? p : L"";
        if (p) HeapFree(GetProcessHeap(), 0, p);
        return r;
    }

    bool startProgram(unsigned port) {
        wchar_t self[32768];
        GetModuleFileNameW(nullptr, self, 32768);
        const auto script = std::filesystem::path(self).parent_path().parent_path() / L"mac" / L"media.sh";
        std::wstring command = L"\"" + script.wstring() + L"\" " + std::to_wstring(port);
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(script.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
        if (pi.hThread) CloseHandle(pi.hThread);  // Wine gives none for a program of the Mac
        if (pi.hProcess) CloseHandle(pi.hProcess);
        return true;
    }
}
#endif

namespace {
    // Something to read, or a hang-up. In short waits, to notice a cancel.
    bool waits(SOCKET s, const std::atomic<bool>& cancel, double seconds) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (!cancel && (seconds <= 0 || std::chrono::steady_clock::now() < until)) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(s, &set);
            const timeval moment{0, 50000};
            const int r = select(int(s) + 1, &set, nullptr, nullptr, const_cast<timeval*>(&moment));
            if (r) return r > 0;
        }
        return false;
    }
}

std::unique_ptr<MacMedia> MacMedia::call(char what, const std::filesystem::path& file, const std::atomic<bool>& cancel) {
#ifdef __APPLE__
    constexpr bool ready = true;
#else
    static const bool ready = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
#endif
    const std::string path = file.empty() ? "" : ofMac(file);
    if (!ready || (path.empty() && !file.empty())) return nullptr;
    const SOCKET door = socket(AF_INET, SOCK_STREAM, 0);
    if (door == INVALID_SOCKET) return nullptr;
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // nobody from outside of this computer
#ifdef __APPLE__
    socklen_t size = sizeof at;
#else
    int size = sizeof at;
#endif
    SOCKET line = INVALID_SOCKET;
    if (!bind(door, reinterpret_cast<sockaddr*>(&at), sizeof at) && !listen(door, 1) && !getsockname(door, reinterpret_cast<sockaddr*>(&at), &size)
        && startProgram(ntohs(at.sin_port)) && waits(door, cancel, 15))
        line = accept(door, nullptr, nullptr);
    closesocket(door);
    if (line == INVALID_SOCKET) return nullptr;
    std::unique_ptr<MacMedia> r(new MacMedia(uintptr_t(line), cancel));
    const uint32_t letters = uint32_t(path.size());
    return r->send(what) && r->send(letters) && r->send(path.data(), path.size()) ? std::move(r) : nullptr;
}

MacMedia::~MacMedia() { closesocket(SOCKET(line_)); }

bool MacMedia::send(const void* data, size_t size) {
    const char* p = static_cast<const char*>(data);
    while (size) {
        const auto n = ::send(SOCKET(line_), p, int(std::min<size_t>(size, 1 << 20)), 0);
        if (n <= 0) return false;
        p += n;
        size -= size_t(n);
    }
    return true;
}

bool MacMedia::receive(void* to, size_t size) {
    char* p = static_cast<char*>(to);
    while (size) {
        if (!waits(SOCKET(line_), cancel_, 0)) return false;
        const auto n = recv(SOCKET(line_), p, int(std::min<size_t>(size, 4 << 20)), 0);
        if (n <= 0) return false;
        p += n;
        size -= size_t(n);
    }
    return true;
}

std::filesystem::path chooseVideo(const std::atomic<bool>& cancel) {
    const auto line = MacMedia::call('p', {}, cancel);
    uint32_t size = 0;
    if (!line || !line->receive(size) || !size || size > 32768) return {};
    std::string path(size, 0);
    return line->receive(path.data(), size) ? ofWine(path) : std::filesystem::path{};
}
