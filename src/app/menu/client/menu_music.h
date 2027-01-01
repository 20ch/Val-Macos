// The music of the menus: one piece for each page, which goes around while the page is open, and a layer over it while a match is looked for.
// The pieces are big, so only the one that is heard, and the one that is leaving, stay in memory. Files in tools/extractor/Audio/Sounds.Music.cs.
#pragma once
#include "engine/audio/sound.h"
#include <array>
#include <filesystem>
#include <future>
#include <memory>

class MenuMusic {
public:
    static constexpr const char* kVersion = "TRM1";
    enum Page { Home, Career, Collection, Store, Agents, Search, kPages, None = -1 };  // Search: the layer
    static std::filesystem::path fileOf(const std::filesystem::path& data, Page page);

    explicit MenuMusic(std::filesystem::path data) : data_(std::move(data)) {}
    ~MenuMusic();
    // Once per frame, in the menus and in a match.
    void update(Page wanted, bool searches, float volume);
    void again();  // the files have just been read from the game
    float peak() const { return sound_.peak(); }
    int sounding() const { return sound_.sounding(); }
    Page heard() const { return page_; }

private:
    struct Track {
        SoundEvent event;
        std::future<bool> reading;
        bool ready = false, failed = false, sounds = false;
        double left = -1;  // when it began to go
    };
    void call(Page page);
    void leave(Page page);
    std::filesystem::path data_;
    Sound sound_;
    bool opened_ = false, works_ = false;
    Page page_ = None;
    double beganAt_ = 0;  // the piece of the page that is heard
    float volume_ = 0;
    double now_ = 0;  // seconds of a clock that never stops, as the one of the sounds
    std::array<std::unique_ptr<Track>, kPages> tracks_;
};
