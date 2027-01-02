// The window of the Mac. The types of Cocoa and the ones of Windows do not fit in one file: window.mm only knows this one, and events.cpp does with
// what comes what window.cpp does on Windows.
#pragma once

namespace mac {
    void startApplication();  // its menus. The launcher comes before the game
    void* openWindow(bool full);  // its view, which is what Direct3D draws on
    void showWindow(bool inFront);
    void pump();  // everything that came since the last time
    void waitForScreen(bool yes);  // VSync
    void capture(bool yes);  // one plays: the cursor is not seen and stays where it is, and only how much the mouse moves matters
    bool isInFront();
    void size(int& wide, int& tall);       // pixels
    void cursor(int& x, int& y);           // in the window, from its top left, in pixels
    float scale();                         // pixels for each point
    void say(const char* text, const char* title);
    void open(const char* path);
    bool trash(const char* path);
    unsigned letterOf(int key);            // printed on a key of the keyboard in use; 0: nothing

    // What window.mm tells events.cpp. key: as VK_ of windows.h
    void onKey(int key, bool down, bool again);
    void onText(const char* text);
    void onMove(float dx, float dy);       // counts of the mouse
    void onCursor(float x, float y);
    void onButton(int key, bool down);
    void onWheel(float turns);
    void onFocus(bool yes);
    void onSize(int wide, int tall);
    void onClose();
}
