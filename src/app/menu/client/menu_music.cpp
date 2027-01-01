#include "app/menu/client/menu_music.h"
#include "engine/core/file_reader.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <utility>

namespace {
    constexpr float kComes = .9f, kGoes = 1.1f;  // seconds

    bool readMusic(const std::filesystem::path& file, SoundEvent& e) {
        try {
            FileReader l;
            if (!readWhole(file, l.b)) return false;
            char mark[4];
            l.copy(mark, 4);
            if (std::memcmp(mark, MenuMusic::kVersion, 4)) return false;
            Variation v;
            v.channels = l.one<int>();
            v.rate = l.one<int>();
            v.loopFrom = l.one<int>();
            const int frames = l.one<int>();
            if (v.channels < 1 || v.channels > 2 || v.rate < 8000 || v.rate > 192000 || v.loopFrom < 0 || frames <= v.loopFrom) return false;
            if (size_t(frames) > (l.b.size() - l.p) / 2 / size_t(v.channels)) return false;
            v.pcm.resize(size_t(frames) * size_t(v.channels));
            l.copy(v.pcm.data(), v.pcm.size() * 2);
            SoundVoice s;
            s.enters = kComes;
            s.variations.push_back(std::move(v));
            e.goes = kGoes;
            e.voices.push_back(std::move(s));
            return true;
        } catch (const std::exception&) { return false; }
    }
}

std::filesystem::path MenuMusic::fileOf(const std::filesystem::path& data, Page page) {
    static constexpr const char* kNames[kPages]{"home", "career", "collection", "store", "agents", "search"};
    return data / L"music" / (std::string(kNames[page]) + ".music");
}

// What is being played has to stop before its sound goes away.
MenuMusic::~MenuMusic() { sound_.muteAll(); }

void MenuMusic::call(Page page) {
    auto& t = tracks_[size_t(page)];
    if (t && t->left >= 0) return;  // still leaving: it begins again when it is gone
    if (!t) {
        t = std::make_unique<Track>();
        t->reading = std::async(std::launch::async, [file = fileOf(data_, page), e = &t->event] { return readMusic(file, *e); });
    }
    if (t->reading.valid()) {
        if (t->reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        t->ready = t->reading.get();
        t->failed = !t->ready;
    }
    if (!t->ready || t->sounds) return;
    float from = 0;
    if (page == Search) {
        // in step with the piece under it
        const Variation& v = t->event.voices[0].variations[0];
        const double whole = double(v.pcm.size()) / v.channels / v.rate, turn = double(v.loopFrom) / v.rate;
        double at = now_ - beganAt_;
        if (at >= whole) at = turn + std::fmod(at - turn, whole - turn);
        from = float(std::max(at, 0.));
    } else beganAt_ = now_;
    t->sounds = true;
    sound_.play(t->event, -from, true);
}

void MenuMusic::leave(Page page) {
    auto& t = tracks_[size_t(page)];
    if (!t) return;
    if (t->left < 0) {
        if (t->reading.valid() && t->reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;  // not in the middle of the reading
        t->left = now_;
        if (t->sounds) sound_.stop(t->event);
    }
    // the voices of it are already gone in the last update of the sound
    if (!t->sounds || now_ - t->left > kGoes + .5f) t.reset();
}

void MenuMusic::again() {
    for (auto& t : tracks_)
        if (t && t->failed) t.reset();
}

void MenuMusic::update(Page wanted, bool searches, float volume) {
    const double before = std::exchange(now_, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    const float gap = float(std::clamp(now_ - before, 0., .1));
    if (!opened_) {
        if (wanted == None || volume <= 0) return;
        opened_ = true;
        std::string e;
        works_ = sound_.init(e);
    }
    if (!works_) return;
    // it comes and goes softly with the window
    volume_ += (volume - volume_) * (1 - std::exp(-gap * 8));
    if (volume <= 0 && volume_ < .002f) volume_ = 0;
    sound_.update(volume_);
    page_ = wanted;
    for (int k = 0; k < Search; k++) k == wanted ? call(Page(k)) : leave(Page(k));
    const Track* under = wanted == None ? nullptr : tracks_[size_t(wanted)].get();
    searches && under && under->sounds && under->left < 0 ? call(Search) : leave(Search);
}
