// The window of macOS that chooses a video. It runs on its own thread, so the application keeps drawing behind it.
#pragma once
#include <windows.h>
#include <atomic>
#include <filesystem>
#include <future>

class FilePicker {
public:
    ~FilePicker() { cancel_ = true; }  // closes it too
    void open();
    std::filesystem::path poll();  // the chosen file, once; empty while there is none
private:
    std::atomic<bool> cancel_ = false;
    std::future<std::filesystem::path> choice_;
};
