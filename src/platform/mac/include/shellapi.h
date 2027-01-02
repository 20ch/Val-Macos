#pragma once
#include <windows.h>
// Opens a folder or a file with the program of the Mac for it.
void* ShellExecuteW(HWND, const wchar_t* verb, const wchar_t* file, const wchar_t* arguments, const wchar_t* folder, int show);
