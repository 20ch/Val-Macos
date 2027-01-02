// The small calls of Windows the game makes, and the shaders.
#include <d3d11.h>
#include <d3dcompiler.h>
#include <psapi.h>
#include <shellapi.h>
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <pthread.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

DWORD GetCurrentThreadId() {
    uint64_t id = 0;
    pthread_threadid_np(nullptr, &id);
    return DWORD(id);
}

int WideCharToMultiByte(UINT, DWORD, const wchar_t* from, int letters, char* to, int room, const char*, BOOL*) {
    const std::u32string wide(reinterpret_cast<const char32_t*>(from), letters < 0 ? std::wcslen(from) + 1 : size_t(letters));
    std::string r;
    for (const char32_t c : wide) {
        if (c < 0x80) r += char(c);
        else if (c < 0x800) r += char(0xC0 | c >> 6), r += char(0x80 | (c & 63));
        else if (c < 0x10000) r += char(0xE0 | c >> 12), r += char(0x80 | (c >> 6 & 63)), r += char(0x80 | (c & 63));
        else r += char(0xF0 | c >> 18), r += char(0x80 | (c >> 12 & 63)), r += char(0x80 | (c >> 6 & 63)), r += char(0x80 | (c & 63));
    }
    if (!room) return int(r.size());
    if (r.size() > size_t(room)) return 0;
    std::memcpy(to, r.data(), r.size());
    return int(r.size());
}

int MultiByteToWideChar(UINT, DWORD, const char* from, int letters, wchar_t* to, int room) {
    const std::string s(from, letters < 0 ? std::strlen(from) + 1 : size_t(letters));
    std::wstring r;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        char32_t v = more ? c & (0x3F >> more) : c;
        for (int k = 1; k <= more && i + size_t(k) < s.size(); k++) v = v << 6 | (static_cast<unsigned char>(s[i + size_t(k)]) & 63);
        r += wchar_t(v);
        i += size_t(more) + 1;
    }
    if (!room) return int(r.size());
    if (r.size() > size_t(room)) return 0;
    std::memcpy(to, r.data(), r.size() * sizeof(wchar_t));
    return int(r.size());
}

int getenv_s(size_t* needed, char* to, size_t room, const char* name) {
    const char* v = std::getenv(name);
    *needed = v ? std::strlen(v) + 1 : 0;
    if (room) *to = 0;
    if (!v) return 0;
    if (*needed > room) return 34;
    std::memcpy(to, v, *needed);
    return 0;
}

HRESULT CoInitializeEx(void*, DWORD) { return S_OK; }

BOOL GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS* to, DWORD) {
    task_vm_info_data_t info;
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &n) != KERN_SUCCESS) return 0;
    to->WorkingSetSize = info.phys_footprint;
    return 1;
}

namespace {
    struct Code final : ID3DBlob {
        std::vector<char> bytes;
        std::atomic<ULONG> holders = 1;
        HRESULT QueryInterface(REFIID, void** to) override {
            *to = this;
            AddRef();
            return S_OK;
        }
        ULONG AddRef() override { return ++holders; }
        ULONG Release() override {
            const ULONG left = --holders;
            if (!left) delete this;
            return left;
        }
        void* GetBufferPointer() override { return bytes.data(); }
        SIZE_T GetBufferSize() override { return bytes.size(); }
    };
}

extern "C" HRESULT WINAPI D3DCreateBlob(SIZE_T size, ID3DBlob** to) {
    auto* b = new Code;
    b->bytes.resize(size);
    *to = b;
    return S_OK;
}

// Nothing compiles the shaders of the game on a Mac: they come ready. While it is being made, VAL_HLSL is a script that does, and keeps them in its folder.
extern "C" HRESULT WINAPI D3DCompile(const void* source, SIZE_T size, const char*, const D3D_SHADER_MACRO*, ID3DInclude*, const char* entry, const char* target, UINT flags, UINT, ID3DBlob** to, ID3DBlob** why) {
    if (const char* script = std::getenv("VAL_HLSL")) {
        const std::string text(static_cast<const char*>(source), size);
        const size_t name = std::hash<std::string>{}(text + entry + target + std::to_string(flags));
        const auto folder = std::filesystem::path(script).parent_path() / "made";
        std::error_code e;
        std::filesystem::create_directories(folder, e);
        const auto from = folder / (std::to_string(name) + ".hlsl"), made = folder / (std::to_string(name) + ".cso");
        if (!std::filesystem::exists(made, e)) {
            std::ofstream(from, std::ios::binary).write(text.data(), std::streamsize(size));
            const std::string call = std::string("\"") + script + "\" \"" + from.string() + "\" " + entry + " " + target + " " + std::to_string(flags) + " \"" + made.string() + "\" 1>&2";
            std::system(call.c_str());
        }
        if (std::ifstream f(made, std::ios::binary); f) {
            const std::string code((std::istreambuf_iterator<char>(f)), {});
            D3DCreateBlob(code.size(), to);
            std::memcpy((*to)->GetBufferPointer(), code.data(), code.size());
            return S_OK;
        }
    }
    std::fprintf(stderr, "shader that did not come ready: %s %s\n", entry, target);
    if (why) {
        const std::string text = std::string("The shader ") + entry + " did not come with the application.";
        D3DCreateBlob(text.size() + 1, why);
        std::memcpy((*why)->GetBufferPointer(), text.c_str(), text.size() + 1);
    }
    return E_FAIL;
}

// Declared in the headers of Direct3D, and written only in the ones of Windows.
CD3D11_SHADER_RESOURCE_VIEW_DESC::CD3D11_SHADER_RESOURCE_VIEW_DESC(ID3D11Buffer*, DXGI_FORMAT format, UINT first, UINT size, UINT flags) {
    Format = format;
    ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
    BufferEx = {first, size, flags};
}
