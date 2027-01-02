// What the code of the game takes from windows.h, on a Mac. The types come from the headers of Direct3D for systems that are not Windows;
// here are only the calls the game makes, and src/platform/mac does their work.
#pragma once
#include "windows_base.h"
#include "unknwn.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cwchar>
#include <strings.h>
#include <unistd.h>

using WPARAM = uintptr_t;
using LPARAM = intptr_t;
using LRESULT = intptr_t;
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; };

#define CALLBACK
#define PM_REMOVE 1
#define SW_SHOW 5
#define SW_SHOWNORMAL 1
#define SW_SHOWNOACTIVATE 4
#define MB_ICONERROR 0x10
#define MB_ICONWARNING 0x30
#define LOWORD(v) (WORD((v) & 0xFFFF))
#define HIWORD(v) (WORD(((v) >> 16) & 0xFFFF))

// The window and the mouse (window.mm). A message is dealt with as soon as it comes: there is never one left for the caller.
BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
inline BOOL TranslateMessage(const MSG*) { return 1; }
inline LRESULT DispatchMessageW(const MSG*) { return 0; }
BOOL GetClientRect(HWND, RECT*);
BOOL GetCursorPos(POINT*);
BOOL SetCursorPos(int x, int y);
BOOL ScreenToClient(HWND, POINT*);
BOOL ClientToScreen(HWND, POINT*);
HWND GetForegroundWindow();
BOOL SetForegroundWindow(HWND);
BOOL ShowWindow(HWND, int);
UINT GetDpiForWindow(HWND);
short GetAsyncKeyState(int key);
int MessageBoxW(HWND, const wchar_t* text, const wchar_t* title, UINT icon);
int MessageBoxA(HWND, const char* text, const char* title, UINT icon);

// Codes of the keys, as the settings of the game keep them.
inline constexpr int
    VK_LBUTTON = 1, VK_RBUTTON = 2, VK_MBUTTON = 4, VK_XBUTTON1 = 5, VK_XBUTTON2 = 6, VK_BACK = 8, VK_TAB = 9, VK_RETURN = 13, VK_SHIFT = 16,
    VK_CONTROL = 17, VK_MENU = 18, VK_PAUSE = 19, VK_CAPITAL = 20, VK_ESCAPE = 27, VK_SPACE = 32, VK_PRIOR = 33, VK_NEXT = 34, VK_END = 35,
    VK_HOME = 36, VK_LEFT = 37, VK_UP = 38, VK_RIGHT = 39, VK_DOWN = 40, VK_INSERT = 45, VK_DELETE = 46, VK_LWIN = 91, VK_RWIN = 92, VK_APPS = 93,
    VK_NUMPAD0 = 96, VK_NUMPAD9 = 105, VK_MULTIPLY = 106, VK_ADD = 107, VK_SUBTRACT = 109, VK_DECIMAL = 110, VK_DIVIDE = 111, VK_F1 = 112,
    VK_F4 = 115, VK_F5 = 116, VK_F6 = 117, VK_F24 = 135, VK_NUMLOCK = 144, VK_SCROLL = 145, VK_LSHIFT = 160, VK_RSHIFT = 161, VK_LCONTROL = 162,
    VK_RCONTROL = 163, VK_LMENU = 164, VK_RMENU = 165, VK_OEM_1 = 186, VK_OEM_PLUS = 187, VK_OEM_COMMA = 188, VK_OEM_MINUS = 189,
    VK_OEM_PERIOD = 190, VK_OEM_2 = 191, VK_OEM_3 = 192, VK_OEM_4 = 219, VK_OEM_5 = 220, VK_OEM_6 = 221, VK_OEM_7 = 222, VK_OEM_102 = 226;
#define MAPVK_VK_TO_CHAR 2
UINT MapVirtualKeyW(UINT key, UINT how);  // what is printed on it

// The header of a picture, as the files have it.
#pragma pack(push, 2)
struct BITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; };
#pragma pack(pop)
struct BITMAPINFOHEADER { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; };

// The rest of the system (system.cpp).
DWORD GetCurrentThreadId();
#define CP_UTF8 65001
int WideCharToMultiByte(UINT page, DWORD, const wchar_t* from, int letters, char* to, int room, const char*, BOOL*);
int MultiByteToWideChar(UINT page, DWORD, const char* from, int letters, wchar_t* to, int room);
int getenv_s(size_t* needed, char* to, size_t room, const char* name);
template <size_t N> int getenv_s(size_t* needed, char (&to)[N], const char* name) { return getenv_s(needed, to, N, name); }
#define _stricmp strcasecmp
#define sscanf_s sscanf
inline int localtime_s(tm* to, const time_t* from) { return localtime_r(from, to) ? 0 : 1; }
inline DWORD GetEnvironmentVariableA(const char* name, char*, DWORD) { return std::getenv(name) ? 1 : 0; }
inline void Sleep(DWORD ms) { usleep(ms * 1000); }
HRESULT CoInitializeEx(void*, DWORD);
inline void CoUninitialize() {}
#define COINIT_MULTITHREADED 0

struct SYSTEM_POWER_STATUS { BYTE ACLineStatus; };  // 0: on its battery
BOOL GetSystemPowerStatus(SYSTEM_POWER_STATUS* to);
