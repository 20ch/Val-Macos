// What window.cpp does on Windows: the keys, the mouse and the window go to the state of the interface and to Dear ImGui.
#include "app/window.h"
#include "engine/render/renderer.h"
#include "platform/mac/window.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <shellapi.h>
#include <chrono>
#include <filesystem>
#include <string>

UiState ui;

namespace {
    bool held[256]{};
    bool tapped[256]{};  // quick click / trackpad tap that went down and up within one frame
    float restX = 0, restY = 0;  // less than a count

    ImGuiKey keyOf(int k) {
        if (k >= 'A' && k <= 'Z') return ImGuiKey(ImGuiKey_A + (k - 'A'));
        if (k >= '0' && k <= '9') return ImGuiKey(ImGuiKey_0 + (k - '0'));
        if (k >= VK_F1 && k <= VK_F24) return ImGuiKey(ImGuiKey_F1 + (k - VK_F1));
        if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) return ImGuiKey(ImGuiKey_Keypad0 + (k - VK_NUMPAD0));
        switch (k) {
            case VK_TAB: return ImGuiKey_Tab;
            case VK_LEFT: return ImGuiKey_LeftArrow;
            case VK_RIGHT: return ImGuiKey_RightArrow;
            case VK_UP: return ImGuiKey_UpArrow;
            case VK_DOWN: return ImGuiKey_DownArrow;
            case VK_PRIOR: return ImGuiKey_PageUp;
            case VK_NEXT: return ImGuiKey_PageDown;
            case VK_HOME: return ImGuiKey_Home;
            case VK_END: return ImGuiKey_End;
            case VK_INSERT: return ImGuiKey_Insert;
            case VK_DELETE: return ImGuiKey_Delete;
            case VK_BACK: return ImGuiKey_Backspace;
            case VK_SPACE: return ImGuiKey_Space;
            case VK_RETURN: return ImGuiKey_Enter;
            case VK_ESCAPE: return ImGuiKey_Escape;
            case VK_LSHIFT: return ImGuiKey_LeftShift;
            case VK_RSHIFT: return ImGuiKey_RightShift;
            case VK_LCONTROL: return ImGuiKey_LeftCtrl;
            case VK_RCONTROL: return ImGuiKey_RightCtrl;
            case VK_LMENU: return ImGuiKey_LeftAlt;
            case VK_RMENU: return ImGuiKey_RightAlt;
            case VK_LWIN: return ImGuiKey_LeftSuper;
            case VK_RWIN: return ImGuiKey_RightSuper;
            default: return ImGuiKey_None;
        }
    }

    bool isOpen() { return ui.ready && (ui.menuOpen || ui.shopOpen); }

    void modifiers() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Shift, held[VK_LSHIFT] || held[VK_RSHIFT]);
        // what copies and pastes on a Mac is Command, and the interface asks for Ctrl
        io.AddKeyEvent(ImGuiMod_Ctrl, held[VK_LCONTROL] || held[VK_RCONTROL] || held[VK_LWIN] || held[VK_RWIN]);
        io.AddKeyEvent(ImGuiMod_Alt, held[VK_LMENU] || held[VK_RMENU]);
    }

    std::string narrow(const wchar_t* t) { return t ? std::filesystem::path(t).string() : ""; }
}

void mac::onKey(int k, bool down, bool again) {
    if (k <= 0 || k > 255) return;
    held[k] = down;
    // letting go of a key always goes to the interface: one that closed before that would think it is still down
    if (ui.ready && (isOpen() || !down)) {
        modifiers();
        if (const ImGuiKey q = keyOf(k); q != ImGuiKey_None) ImGui::GetIO().AddKeyEvent(q, down);
    }
    if (!down || again || k != VK_ESCAPE) return;
    if (ui.captureAction >= 0) ui.captureAction = -1;
    else if (ui.holdsEscape) return;
    else if (ui.shopOpen) ui.shopOpen = false;
    else ui.menuOpen = !ui.menuOpen;
}

void mac::onText(const char* text) { if (isOpen()) ImGui::GetIO().AddInputCharactersUTF8(text); }

void mac::onMove(float dx, float dy) {
    restX += dx;
    restY += dy;
    const long x = long(restX), y = long(restY);
    restX -= float(x);
    restY -= float(y);
    ui.mouseX += x;
    ui.mouseY += y;
}

void mac::onCursor(float x, float y) {
    if (!ui.ready) return;
    const Renderer& r = *ui.renderer;
    const Renderer::Place at = r.shownAt();
    ImGui::GetIO().AddMousePosEvent((x - at.x) * r.screenWidth() / at.w, (y - at.y) * r.screenHeight() / at.h);
}

void mac::onButton(int k, bool down) {
    if (k <= 0 || k > 255) return;
    held[k] = down;
    if (down && !isOpen()) tapped[k] = true;
    static constexpr int kPlaces[]{-1, 0, 1, -1, 2, 3, 4};
    if (k < int(sizeof(kPlaces) / sizeof(kPlaces[0])) && kPlaces[k] >= 0 && ui.ready && (isOpen() || !down))
        ImGui::GetIO().AddMouseButtonEvent(kPlaces[k], down);
}

void mac::onWheel(float turns) {
    if (isOpen()) ImGui::GetIO().AddMouseWheelEvent(0, turns);
    ui.wheel[turns < 0]++;
}

void mac::onFocus(bool yes) {
    ui.focused = yes;
    if (ui.ready) ImGui::GetIO().AddFocusEvent(yes);
    if (yes) return;
    for (bool& k : held) k = false;
    for (bool& k : tapped) k = false;
    ui.menuOpen = true;
    ui.shopOpen = ui.holdsEscape = false;
    capture(false);
}

void mac::onSize(int wide, int tall) { if (ui.ready) ui.renderer->resize(UINT(wide), UINT(tall)); }
void mac::onClose() { ui.quit = true; }

HWND createWindow(HINSTANCE, bool full) { return mac::openWindow(full); }

BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT) {
    mac::pump();
    if (!ui.unattended) mac::capture(ui.ready && ui.focused && !ui.menuOpen && !ui.shopOpen && mac::isInFront());
    return 0;
}

BOOL GetClientRect(HWND, RECT* r) {
    int w, h;
    mac::size(w, h);
    *r = {0, 0, w, h};
    return 1;
}
// Places are always the ones of the window, and nothing has to keep the cursor inside: mac::capture does.
BOOL GetCursorPos(POINT* p) {
    int x, y;
    mac::cursor(x, y);
    *p = {x, y};
    return 1;
}
BOOL SetCursorPos(int, int) { return 1; }
BOOL ScreenToClient(HWND, POINT*) { return 1; }
BOOL ClientToScreen(HWND, POINT*) { return 1; }
HWND GetForegroundWindow() { return nullptr; }
BOOL SetForegroundWindow(HWND) { return 1; }
BOOL ShowWindow(HWND, int how) {
    mac::showWindow(how == SW_SHOW);
    return 1;
}
UINT GetDpiForWindow(HWND) { return UINT(96 * mac::scale()); }
short GetAsyncKeyState(int k) {
    auto take = [](int q) {
        const bool hit = held[q] || tapped[q];
        tapped[q] = false;
        return hit;
    };
    const bool any = k == VK_SHIFT ? held[VK_LSHIFT] || held[VK_RSHIFT]
        : k == VK_CONTROL ? held[VK_LCONTROL] || held[VK_RCONTROL]
        : k == VK_MENU ? held[VK_LMENU] || held[VK_RMENU]
        : k > 0 && k < 256 && take(k);
    return any ? short(0x8000) : short(0);
}
int MessageBoxW(HWND, const wchar_t* text, const wchar_t* title, UINT) {
    mac::say(narrow(text).c_str(), narrow(title).c_str());
    return 1;
}
int MessageBoxA(HWND, const char* text, const char* title, UINT) {
    mac::say(text, title);
    return 1;
}
UINT MapVirtualKeyW(UINT k, UINT) { return mac::letterOf(int(k)); }
void* ShellExecuteW(HWND, const wchar_t*, const wchar_t* file, const wchar_t*, const wchar_t*, int) {
    mac::open(narrow(file).c_str());
    return reinterpret_cast<void*>(33);
}

bool ImGui_ImplWin32_Init(void*) {
    ImGui::GetIO().BackendPlatformName = "mac";
    return true;
}
void ImGui_ImplWin32_Shutdown() {}
void ImGui_ImplWin32_NewFrame() {
    static auto last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    ImGui::GetIO().DeltaTime = std::max(std::chrono::duration<float>(now - std::exchange(last, now)).count(), 1e-5f);
}
