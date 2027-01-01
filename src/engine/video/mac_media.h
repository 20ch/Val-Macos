// A line with mac/media.swift, the program of the Mac that reads the videos and chooses files. What goes through it is written there.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

class MacMedia {
public:
    // what: 's' the sound, 'v' the images, 'p' choose a file. Null: the program is not there. Takes a moment: never from the thread of the window.
    static std::unique_ptr<MacMedia> call(char what, const std::filesystem::path& file, const std::atomic<bool>& cancel);
    ~MacMedia();
    MacMedia(const MacMedia&) = delete;
    MacMedia& operator=(const MacMedia&) = delete;

    bool send(const void* data, size_t size);
    bool receive(void* to, size_t size);  // all of it; false: it hung up, or cancel
    template <class T> bool send(const T& value) { return send(&value, sizeof value); }
    template <class T> bool receive(T& value) { return receive(&value, sizeof value); }

private:
    MacMedia(uintptr_t line, const std::atomic<bool>& cancel) : line_(line), cancel_(cancel) {}
    uintptr_t line_;
    const std::atomic<bool>& cancel_;
};

// The window of macOS that chooses a video. Waits for the answer; empty if there is none.
std::filesystem::path chooseVideo(const std::atomic<bool>& cancel);
