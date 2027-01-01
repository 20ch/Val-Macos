#include "engine/video/video_player.h"
#include "engine/video/mac_media.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <future>
#include <mutex>
#include <optional>
#include <thread>
#include <wrl/client.h>
#include <xaudio2.h>

namespace {
    template <class T> using P = Microsoft::WRL::ComPtr<T>;
    double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    // The whole sound of a video, left and right.
    struct Pcm {
        int status = -1;  // 1 it is here, 0 the video has none, -1 it could not be read
        unsigned rate = 0;
        double seconds = 0;
        std::vector<short> samples;
        size_t frames() const { return samples.size() / 2; }
    };
    using Hearing = std::shared_future<std::shared_ptr<const Pcm>>;

    std::shared_ptr<const Pcm> readPcm(const std::filesystem::path& file) {
        static const std::atomic<bool> never = false;
        auto r = std::make_shared<Pcm>();
        const auto line = MacMedia::call('s', file, never);
        int32_t status = -1;
        uint32_t rate = 0;
        double seconds = 0;
        uint64_t frames = 0;
        if (!line || !line->receive(status) || !line->receive(rate) || !line->receive(seconds) || !line->receive(frames)) return r;
        if (status != 1) {
            r->status = status;
            return r;
        }
        if (!rate || frames > (1ull << 29)) return r;  // three hours
        r->samples.resize(size_t(frames) * 2);
        if (!line->receive(r->samples.data(), r->samples.size() * sizeof(short))) return std::make_shared<Pcm>();
        r->rate = rate;
        r->seconds = seconds;
        r->status = 1;
        return r;
    }

    // The player, the equalizer and the editor want the same one at the same time: the last stays in memory.
    Hearing hear(const std::filesystem::path& file) {
        static std::mutex door;
        static std::filesystem::path last;
        static std::filesystem::file_time_type changed;
        static Hearing sound;
        std::error_code e;
        const auto date = std::filesystem::last_write_time(file, e);
        const std::lock_guard hold(door);
        const bool failed = sound.valid() && sound.wait_for(std::chrono::seconds(0)) == std::future_status::ready && sound.get()->status < 0;
        if (!sound.valid() || last != file || changed != date || failed) {
            last = file;
            changed = date;
            // in a thread that nobody waits for: letting go of it must not stop the window
            auto made = std::make_shared<std::promise<std::shared_ptr<const Pcm>>>();
            sound = made->get_future().share();
            std::thread([made, file] { made->set_value(readPcm(file)); }).detach();
        }
        return sound;
    }

    struct Image {
        double at = 0;
        std::vector<unsigned char> pixels;
    };

    // The images of a video, a few ahead of the one on the screen.
    class Images {
    public:
        explicit Images(const std::filesystem::path& file) : thread_([this, file] { work(file); }) {}
        ~Images() {
            {
                const std::lock_guard hold(door_);
                cancel_ = true;
            }
            moved_.notify_all();
            thread_.join();
        }

        void seek(double second) {
            {
                const std::lock_guard hold(door_);
                wanted_ = second;
                ready_.clear();
                isOver_ = false;
            }
            moved_.notify_all();
        }

        // The newest one up to this second. any: the first one there is, whenever it is from. Takes the place of the one in "to".
        bool take(double second, bool any, Image& to) {
            bool found = false;
            {
                const std::lock_guard hold(door_);
                if (wanted_) return false;
                while (!ready_.empty() && (any || ready_.front().at <= second)) {
                    std::swap(to, ready_.front());
                    spare_.push_back(std::move(ready_.front().pixels));
                    ready_.pop_front();
                    found = true;
                    any = false;
                }
            }
            if (found) moved_.notify_all();
            return found;
        }

        struct Facts {
            int status = 2;  // 2: not known yet
            unsigned width = 0, height = 0;
            double seconds = 0;
            bool over = false;
        };
        Facts facts() const {
            const std::lock_guard hold(door_);
            Facts f = facts_;
            f.over = isOver_ && !wanted_ && ready_.empty();
            return f;
        }

    private:
        static constexpr size_t kAhead = 5;

        void work(const std::filesystem::path& file) {
            const auto line = MacMedia::call('v', file, cancel_);
            Facts f;
            int32_t status = -1;
            uint32_t width = 0, height = 0;
            if (!line || !line->receive(status) || !line->receive(width) || !line->receive(height) || !line->receive(f.seconds) || width > 4096 || height > 4096) status = -1;
            f.status = status;
            f.width = width;
            f.height = height;
            {
                const std::lock_guard hold(door_);
                facts_ = f;
            }
            if (status != 1) return;
            for (;;) {
                double ask = -1;
                Image image;
                {
                    std::unique_lock hold(door_);
                    moved_.wait(hold, [&] { return cancel_ || wanted_ || (!isOver_ && ready_.size() < kAhead); });
                    if (cancel_) return;
                    if (wanted_) ask = *wanted_;
                    if (!spare_.empty()) {
                        image.pixels = std::move(spare_.back());
                        spare_.clear();
                    }
                }
                image.pixels.resize(size_t(width) * height * 4);
                const bool answers = line->send(ask) && line->receive(status) && line->receive(image.at);
                if (answers && status == 1 && !line->receive(image.pixels.data(), image.pixels.size())) status = -1;
                const std::lock_guard hold(door_);
                if (!answers) status = -1;
                if (ask >= 0 && wanted_ == ask) wanted_.reset();
                if (!wanted_) {  // another moment may have been asked meanwhile, and this one is of no use
                    if (status == 1) ready_.push_back(std::move(image));
                    else isOver_ = true;
                }
                if (!answers) return;
            }
        }

        mutable std::mutex door_;
        std::condition_variable moved_;
        std::atomic<bool> cancel_ = false;
        std::optional<double> wanted_ = 0.;
        std::deque<Image> ready_;
        std::vector<std::vector<unsigned char>> spare_;
        bool isOver_ = false;
        Facts facts_;
        std::thread thread_;  // the last one: it uses the others
    };
}

struct VideoPlayer::Data {
    P<ID3D11Device> device;
    P<ID3D11DeviceContext> context;
    P<IXAudio2> audio;
    IXAudio2MasteringVoice* output = nullptr;
    IXAudio2SourceVoice* voice = nullptr;
    P<ID3D11Texture2D> texture;
    P<ID3D11ShaderResourceView> view;
    Hearing hearing;
    std::shared_ptr<const Pcm> sound;
    std::unique_ptr<Images> images;
    Images::Facts facts;
    Image image;
    bool isOpen = false, onlySound = false, hasImage = false, seeking = false, playing = false;
    double at = 0, since = 0;  // the second where it began to play, and when that was
    double rate = 1;
    float volume = 1;
    std::string error;

    bool hasSound() const { return sound && sound->status == 1; }
    double duration() const { return hasSound() ? sound->seconds : facts.seconds; }

    // The sound says what time it is. Without one, the clock.
    double time() const {
        if (!playing) return at;
        double t = at + (now() - since) * rate;
        if (voice) {
            XAUDIO2_VOICE_STATE s;
            voice->GetState(&s);
            t = s.BuffersQueued ? at + double(s.SamplesPlayed) / sound->rate : duration();
        }
        return duration() > 0 ? std::min(t, duration()) : t;
    }

    void silence() {
        if (voice) voice->DestroyVoice();
        voice = nullptr;
    }

    void start() {
        silence();
        since = now();
        if (!output || !hasSound()) return;
        const size_t first = size_t(at * sound->rate);
        if (first >= sound->frames()) return;
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, sound->rate, sound->rate * 4, 4, 16, 0};
        XAUDIO2_BUFFER b{};
        b.AudioBytes = UINT32(sound->samples.size() * sizeof(short));
        b.pAudioData = reinterpret_cast<const BYTE*>(sound->samples.data());
        b.PlayBegin = UINT32(first);
        if (FAILED(audio->CreateSourceVoice(&voice, &f))) voice = nullptr;
        if (!voice) return;
        voice->SetVolume(volume);
        voice->SetFrequencyRatio(float(rate));
        if (FAILED(voice->SubmitSourceBuffer(&b)) || FAILED(voice->Start())) silence();
    }

    // Stays where it is, ready to go on from there.
    void hold() {
        at = time();
        silence();
    }
};

VideoPlayer::VideoPlayer() : d_(std::make_unique<Data>()) {}

VideoPlayer::~VideoPlayer() {
    close();
    if (d_->output) d_->output->DestroyVoice();
}

bool VideoPlayer::init(ID3D11Device* device, std::string&) {
    d_->device = device;
    device->GetImmediateContext(&d_->context);
    // without an output the songs still play, in silence
    if (FAILED(XAudio2Create(&d_->audio)) || FAILED(d_->audio->CreateMasteringVoice(&d_->output))) d_->output = nullptr;
    return true;
}

void VideoPlayer::open(const std::filesystem::path& file, bool onlySound) {
    close();
    d_->onlySound = onlySound;
    std::error_code e;
    if (!std::filesystem::exists(file, e)) {
        d_->error = "Video file not found";
        return;
    }
    d_->isOpen = true;
    d_->hearing = hear(file);
    if (onlySound) return;
    d_->seeking = true;
    d_->images = std::make_unique<Images>(file);
}

void VideoPlayer::close() {
    d_->silence();
    d_->images.reset();
    d_->hearing = {};
    d_->sound.reset();
    d_->facts = {};
    d_->view.Reset();
    d_->texture.Reset();
    d_->isOpen = d_->hasImage = d_->onlySound = d_->seeking = d_->playing = false;
    d_->at = 0;
    d_->error.clear();
}

void VideoPlayer::update(bool wantsImage) {
    if (!d_->isOpen || !d_->error.empty()) return;
    if (!d_->sound && d_->hearing.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        d_->hold();
        d_->sound = d_->hearing.get();
        if (d_->sound->status < 0) d_->error = "macOS cannot read this video";
        else if (d_->onlySound && d_->sound->status == 0) d_->error = "This video has no sound";
        else if (d_->playing) d_->start();
    }
    if (!d_->images || !d_->error.empty()) return;
    d_->facts = d_->images->facts();
    if (d_->facts.status == 0) d_->error = "This file has no image";
    if (d_->facts.status < 0) d_->error = "macOS cannot read this video";
    if (d_->facts.status != 1) return;
    const bool isNew = d_->images->take(d_->time(), d_->seeking, d_->image);
    if (isNew || d_->facts.over) d_->seeking = false;  // past the last image there is nothing to wait for
    if (!isNew || (d_->hasImage && !wantsImage)) return;
    if (!d_->texture) {
        const CD3D11_TEXTURE2D_DESC t(DXGI_FORMAT_B8G8R8A8_UNORM, d_->facts.width, d_->facts.height, 1, 1, D3D11_BIND_SHADER_RESOURCE);
        if (FAILED(d_->device->CreateTexture2D(&t, nullptr, &d_->texture))
            || FAILED(d_->device->CreateShaderResourceView(d_->texture.Get(), nullptr, &d_->view))) {
            d_->error = "The video image could not be created";
            return;
        }
    }
    d_->context->UpdateSubresource(d_->texture.Get(), 0, nullptr, d_->image.pixels.data(), d_->facts.width * 4, 0);
    d_->hasImage = true;
}

void VideoPlayer::play() {
    if (!d_->isOpen || isPlaying()) return;
    if (hasEnded()) seek(0);
    d_->playing = true;
    d_->start();
}

void VideoPlayer::pause() {
    if (!d_->playing) return;
    d_->hold();
    d_->playing = false;
}

void VideoPlayer::seek(double seconds) {
    if (!d_->isOpen) return;
    d_->at = std::max(0., seconds);
    if (d_->images) {
        d_->images->seek(d_->at);
        d_->seeking = true;
    }
    if (d_->playing) d_->start();
}

void VideoPlayer::setRate(double rate) {
    if (d_->playing && !d_->voice) {
        d_->hold();
        d_->since = now();
    }
    d_->rate = rate;
    if (d_->voice) d_->voice->SetFrequencyRatio(float(rate));
}

void VideoPlayer::setVolume(float volume) {
    volume = std::clamp(volume, 0.f, 1.f);
    if (d_->voice && volume != d_->volume) d_->voice->SetVolume(volume);
    d_->volume = volume;
}

bool VideoPlayer::isReady() const { return d_->isOpen && d_->sound && d_->error.empty() && (d_->onlySound || d_->hasImage); }
bool VideoPlayer::isOnlySound() const { return d_->onlySound; }
bool VideoPlayer::isPlaying() const { return d_->playing && !hasEnded(); }
bool VideoPlayer::isSeeking() const { return d_->seeking; }
bool VideoPlayer::hasEnded() const { return d_->duration() > 0 && d_->time() >= d_->duration(); }
double VideoPlayer::time() const { return d_->time(); }
double VideoPlayer::duration() const { return d_->duration(); }
float VideoPlayer::aspect() const { return d_->facts.height ? float(d_->facts.width) / float(d_->facts.height) : 16.f / 9; }
ID3D11ShaderResourceView* VideoPlayer::image() const { return d_->hasImage ? d_->view.Get() : nullptr; }
const std::string& VideoPlayer::error() const { return d_->error; }

std::vector<float> readAudioPeaks(const std::filesystem::path& file, int slicesPerSecond) {
    const auto sound = hear(file).get();
    std::vector<float> peaks;
    for (size_t i = 0; i < sound->samples.size(); i++) {
        const size_t k = size_t(double(i / 2) / sound->rate * slicesPerSecond);
        if (k >= peaks.size()) peaks.resize(k + 1);
        peaks[k] = std::max(peaks[k], std::min(1.f, std::fabs(float(sound->samples[i]) / 32768)));
    }
    return peaks;
}

SoundTrack readSoundTrack(const std::filesystem::path& file) {
    const auto sound = hear(file).get();
    SoundTrack t;
    if (sound->status != 1) return t;
    const size_t together = std::max(1u, (sound->rate + 12000) / 24000);
    t.rate = int(sound->rate / together);
    t.middle.resize(sound->frames() / together + 1);
    t.side.resize(t.middle.size());
    const float part = 1 / (32768.f * float(2 * together));
    for (size_t i = 0; i < sound->frames(); i++) {
        const float left = sound->samples[i * 2], right = sound->samples[i * 2 + 1];
        t.middle[i / together] += (left + right) * part;
        t.side[i / together] += (left - right) * part;
    }
    return t;
}
