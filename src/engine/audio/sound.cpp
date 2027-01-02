#include "engine/audio/sound.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <utility>
#include <windows.h>
#include <wrl/client.h>
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>

struct Sound::Data {
    struct Voice {
        IXAudio2SourceVoice* v;
        IXAudio2SubmixVoice* to = nullptr;
        const SoundEvent* owner = nullptr;
        float vanishes = 1;
        double enters = 0, exits = 0;
        float crosses = 0, vol = 1;
        bool recovery = false, circles = false;
        int layer = -1;  // of a sound that is followed: which of the voices of its event
        int part = 0;    // the same, of any sound
        int which = 0;
        int channels = 1;
        float distance = 1, shaped = 1, ratio = 1;  // the volume by distance and by shape, and the pitch it began with
        double born = 0, left = 0;  // when it is first heard, and when it was told to stop
        float comes = 0, goes = 0;  // seconds of each
        bool stays() const { return vanishes == 1 && left == 0; }
        // The curves of Wwise for each one.
        float volume(double t) const {
            const float in = comes > 0 ? float(std::clamp((t - born) / comes, 0., 1.)) : 1, out = left > 0 ? float(std::clamp((t - left) / goes, 0., 1.)) : 0;
            return vol * distance * shaped * in * (3 - in) / 2 * (1 - out * (1 + out) / 2);
        }
        void end(double t, float quickly) {
            if (!stays()) return;
            if (goes > 0) left = t;
            else vanishes = quickly;
        }
        std::unique_ptr<std::vector<short>> own;  // what it plays, when it is not the sound as it was read
    };

    // missing: -1 endless
    struct Recovery {
        SoundVoice* v;
        const SoundEvent* owner;
        float gain;
        double when;
        int missing;
    };

    std::vector<Recovery> laps;
    Microsoft::WRL::ComPtr<IXAudio2> x;
    IXAudio2MasteringVoice* output = nullptr;
    IXAudio2SubmixVoice* blend = nullptr;
    IXAudio2SubmixVoice *effects = nullptr, *spoken = nullptr;  // before the limiter, each one with its volume
    IXAudio2SubmixVoice* level = nullptr;  // the volume, between the limiter and the output
    IXAudio2SubmixVoice* beside = nullptr;  // what has a volume of its own
    Mix mix;
    void close() {
        for (IXAudio2SubmixVoice** s : {&effects, &spoken, &blend, &level, &beside})
            if (*s) std::exchange(*s, nullptr)->DestroyVoice();
        if (output) std::exchange(output, nullptr)->DestroyVoice();
        x.Reset();
    }
    std::vector<Voice> voices;
    std::mt19937 rnd{std::random_device{}()};
    bool with = false;
};

Sound::Sound() : d_(std::make_unique<Data>()) {}

Sound::~Sound() {
    for (auto& v : d_->voices) v.v->DestroyVoice();
    d_->close();
    if (d_->with) CoUninitialize();
}

bool Sound::init(std::string& error) {
    d_->with = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    if (FAILED(XAudio2Create(&d_->x)) || FAILED(d_->x->CreateMasteringVoice(&d_->output, 2, 48000))
        || FAILED(d_->x->CreateSubmixVoice(&d_->level, 2, 48000, 0, 2)) || FAILED(d_->x->CreateSubmixVoice(&d_->beside, 2, 48000, 0, 2))) {
        error = "no sound output available";
        d_->close();
        return false;
    }
    d_->level->SetVolume(0);
    XAUDIO2_SEND_DESCRIPTOR toLevel{0, d_->level};
    const XAUDIO2_VOICE_SENDS sends{1, &toLevel};
    bool made = SUCCEEDED(d_->x->CreateSubmixVoice(&d_->blend, 2, 48000, 0, 1, &sends));
    XAUDIO2_SEND_DESCRIPTOR toBlend{0, d_->blend};
    const XAUDIO2_VOICE_SENDS both{1, &toBlend};
    for (IXAudio2SubmixVoice** s : {&d_->effects, &d_->spoken}) made = made && SUCCEEDED(d_->x->CreateSubmixVoice(s, 2, 48000, 0, 0, &both));
    if (!made) {
        error = "no sound output available";
        d_->close();
        return false;
    }
    // Limiter: the sum of the shot's layers goes past the maximum, and without it the sound crackles. The volume comes after it,
    // so the timbre does not change.
    Microsoft::WRL::ComPtr<IUnknown> lim, med;
    FXMASTERINGLIMITER_PARAMETERS p{FXMASTERINGLIMITER_DEFAULT_RELEASE, FXMASTERINGLIMITER_MIN_LOUDNESS};
    if (SUCCEEDED(CreateFX(__uuidof(FXMasteringLimiter), &lim, &p, sizeof p)) && SUCCEEDED(XAudio2CreateVolumeMeter(&med))) {
        XAUDIO2_EFFECT_DESCRIPTOR e[2] = {{lim.Get(), TRUE, 2}, {med.Get(), TRUE, 2}};
        const XAUDIO2_EFFECT_CHAIN c{2, e};
        d_->blend->SetEffectChain(&c);
    }
    return true;
}

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Repeats end to end, with nothing to roll: the output itself goes back to the start, without a gap.
static bool circles(const SoundVoice& v) {
    if (v.variations.size() == 1 && v.variations[0].loopFrom >= 0) return true;
    if (v.recovery <= 0 || v.times != 0 || v.crosses > 0 || v.variations.size() != 1) return false;
    const Variation& s = v.variations[0];
    return std::fabs(float(s.pcm.size()) / float(std::max(1, s.channels * s.rate)) - v.recovery) < .002f;
}

void Sound::play(SoundEvent& e, float lag, bool repeats, float gain) {
    if (repeats && (std::any_of(d_->laps.begin(), d_->laps.end(), [&](const auto& r) { return r.owner == &e; })
        || std::any_of(d_->voices.begin(), d_->voices.end(), [&](const auto& v) { return v.owner == &e && v.circles && v.stays(); })))
        return;  // already looping
    for (SoundVoice& v : e.voices) {
        const bool r = repeats && (v.recovery > 0 || circles(v));
        const size_t before = d_->voices.size();
        voice(v, gain, 0, &e, lag, r);
        if (d_->voices.size() > before) d_->voices.back().part = int(&v - e.voices.data());
        if (r && v.times != 1 && !circles(v))
            d_->laps.push_back({&v, &e, gain, now() + v.lag + lag + v.recovery, v.times > 0 ? v.times - 1 : -1});
    }
}

void Sound::playApart(SoundEvent& e, float volume) {
    for (SoundVoice& v : e.voices) voice(v, volume, 0, &e, 0, false, true);
}

void Sound::stopLoops(const SoundEvent& e) {
    std::erase_if(d_->laps, [&](const auto& r) { return r.owner == &e; });
    for (auto& v : d_->voices)
        if (v.owner == &e && v.recovery && v.vanishes == 1) v.vanishes = .97f;
}

void Sound::stop(const SoundEvent& e) {
    std::erase_if(d_->laps, [&](const auto& r) { return r.owner == &e; });
    for (auto& v : d_->voices)
        if (v.owner == &e) v.end(now(), .8f);
}

void Sound::release(const SoundEvent& e) {
    std::erase_if(d_->laps, [&](const auto& r) { return r.owner == &e; });
    std::erase_if(d_->voices, [&](const auto& v) {
        if (v.owner != &e) return false;
        v.v->DestroyVoice();  // waits until the output has let go of it
        return true;
    });
}

void Sound::stop(const SoundEvent& e, int which) {
    for (auto& v : d_->voices)
        if (v.owner == &e && v.which == which) v.end(now(), .8f);
}

void Sound::shape(const SoundEvent& e, const std::vector<float>& gains, const std::vector<float>& cents, int which) {
    for (auto& v : d_->voices) {
        if (v.owner != &e || v.which != which || !v.stays()) continue;
        if (size_t(v.part) < gains.size()) {
            v.shaped = gains[size_t(v.part)];
            v.v->SetVolume(v.volume(now()));
        }
        if (size_t(v.part) < cents.size()) v.v->SetFrequencyRatio(std::clamp(v.ratio * std::pow(2.f, cents[size_t(v.part)] / 1200), .5f, 2.f));
    }
}

namespace {
    // Second order filters, in the usual forms (Audio EQ Cookbook).
    struct Filter {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        static Filter lowPass(float hz, float rate) {
            const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), alpha = std::sin(w) * .70710678f, n = 1 / (1 + alpha);
            return {(1 - c) / 2 * n, (1 - c) * n, (1 - c) / 2 * n, -2 * c * n, (1 - alpha) * n};
        }
        static Filter highShelf(float hz, float db, float rate) {
            const float w = 6.2831853f * std::min(hz, rate * .49f) / rate, c = std::cos(w), a = std::pow(10.f, db / 40),
                k = 2 * std::sqrt(a) * std::sin(w) * .70710678f, n = 1 / ((a + 1) - (a - 1) * c + k);
            return {a * ((a + 1) + (a - 1) * c + k) * n, -2 * a * ((a - 1) + (a + 1) * c) * n, a * ((a + 1) + (a - 1) * c - k) * n,
                2 * ((a - 1) - (a + 1) * c) * n, ((a + 1) - (a - 1) * c - k) * n};
        }
        void run(std::vector<float>& v, size_t channels) const {
            for (size_t ch = 0; ch < channels; ch++) {
                float z1 = 0, z2 = 0;
                for (size_t i = ch; i < v.size(); i += channels) {
                    const float x = v[i], y = b0 * x + z1;
                    z1 = b1 * x - a1 * y + z2;
                    z2 = b2 * x - a2 * y;
                    v[i] = y;
                }
            }
        }
    };
}

std::vector<short> muffled(const Variation& s, const Muffle& m) {
    std::vector<float> v(s.pcm.begin(), s.pcm.end());
    const float rate = float(s.rate);
    const size_t channels = size_t(std::max(1, s.channels));
    for (const float hz : {m.dull, m.low})
        if (hz < Muffle::kClear) Filter::lowPass(hz, rate).run(v, channels);
    if (m.high < Muffle::kClear && m.gain < 0) Filter::highShelf(m.high, m.gain, rate).run(v, channels);
    std::vector<short> r(v.size());
    std::transform(v.begin(), v.end(), r.begin(), [](float x) { return short(std::clamp(x, -32768.f, 32767.f)); });
    return r;
}

static float volumeAt(const std::vector<float>& c, float dist) {
    const float x = std::clamp(dist / 250, 0.f, float(c.size() - 1));
    const size_t k = size_t(x), n = std::min(k + 1, c.size() - 1);
    return c[k] + (c[n] - c[k]) * (x - float(k));
}

static void place(IXAudio2SourceVoice* v, IXAudio2Voice* to, int channels, float side) {
    const float a = (std::clamp(side * .8f, -1.f, 1.f) + 1) * .78539816f, e = std::cos(a) * 1.41421356f, r = std::sin(a) * 1.41421356f;
    const float one[2] = {e, r}, two[4] = {e, 0, 0, r};
    v->SetOutputMatrix(to, UINT32(channels), 2, channels == 1 ? one : two);
}

void Sound::playFollowed(SoundEvent& e, const std::vector<std::vector<float>>& cs, float dist, const Whence& side, float from,
    int which) {
    for (size_t i = 0; i < e.voices.size() && i < cs.size(); i++) {
        const size_t before = d_->voices.size();
        voice(e.voices[i], 1, side, &e, -from, circles(e.voices[i]));
        if (d_->voices.size() == before) continue;
        d_->voices.back().layer = d_->voices.back().part = int(i);
        d_->voices.back().which = which;
    }
    follow(e, cs, dist, side, which);
}

void Sound::follow(const SoundEvent& e, const std::vector<std::vector<float>>& cs, float dist, const Whence& side, int which) {
    for (auto& v : d_->voices)
        if (v.owner == &e && v.which == which && v.layer >= 0 && size_t(v.layer) < cs.size() && v.vanishes == 1) {
            v.distance = volumeAt(cs[size_t(v.layer)], dist);
            v.v->SetVolume(v.volume(now()));
            if (v.channels > 0) place(v.v, v.to, v.channels, side.right);
        }
}

void Sound::playDistant(SoundEvent& e, const std::vector<std::vector<float>>& cs, float dist, const Whence& side,
    const Muffle& muffle) {
    for (size_t i = 0; i < e.voices.size() && i < cs.size(); i++) {
        const float g = volumeAt(cs[i], dist);
        if (g * e.voices[i].gain > .02f) voice(e.voices[i], g, side, &e, 0, false, false, muffle);
    }
}

std::vector<short> heardByEars(const Variation& s, const Whence& from) {
    const size_t channels = size_t(std::max(1, s.channels)), n = s.pcm.size() / channels;
    const float rate = float(s.rate), size = std::sqrt(from.right * from.right + from.ahead * from.ahead + from.up * from.up), k = size > 1e-4f ? 1 / size : 0;
    constexpr float kHead = .0875f / 343, kHalfPi = 1.57079633f;  // seconds that the sound takes for the radius of a head
    const size_t tail = size_t(rate * .002f);
    std::vector<float> one(n + tail);
    for (size_t i = 0; i < n; i++) {
        float sum = 0;
        for (size_t c = 0; c < channels; c++) sum += s.pcm[i * channels + c];
        one[i] = sum / float(channels);
    }
    // the outer ear: weaker copies some instants later, which change with the height; and what comes from behind loses its brightness
    const float up = std::asin(std::clamp(from.up * k, -1.f, 1.f)), azimuth = std::atan2(from.right, from.ahead), behind = std::clamp(-from.ahead * k, 0.f, 1.f);
    static constexpr float kCopies[5][4]{{.25f, 1, 2, 1}, {-.5f, 5, 4, .5f}, {.25f, 5, 7, .5f}, {-.12f, 5, 11, .5f}, {.12f, 5, 13, .5f}};
    std::vector<float> ear(one);
    for (const auto& [strong, wide, least, slope] : kCopies) {
        const float late = (wide * std::cos(azimuth / 2) * std::sin(slope * (kHalfPi - up)) + least) * rate / 44100;
        const size_t whole = size_t(std::max(0.f, late));
        const float part = late - float(whole);
        for (size_t i = whole + 1; i < ear.size(); i++) ear[i] += strong * (one[i - whole] * (1 - part) + one[i - whole - 1] * part);
    }
    if (behind > 0) Filter::highShelf(4000, -7 * behind, rate).run(ear, 1);
    std::vector<short> r(ear.size() * 2);
    for (int side = 0; side < 2; side++) {
        const float facing = std::clamp((side ? from.right : -from.right) * k, -1.f, 1.f), angle = std::acos(facing);
        // the shade of a sphere: one zero that moves with the angle, and one pole
        constexpr float kLeast = .1f, kDarkest = 2.61799388f;
        const float shade = (1 + kLeast / 2) + (1 - kLeast / 2) * std::cos(angle / kDarkest * 3.14159265f), w = 2 * (1 / kHead), t = 2 * rate;
        const float b0 = (w + shade * t) / (w + t), b1 = (w - shade * t) / (w + t), a1 = (w - t) / (w + t);
        const float late = (kHead + (angle < kHalfPi ? -kHead * std::cos(angle) : kHead * (angle - kHalfPi))) * rate;
        const size_t whole = size_t(late);
        const float part = late - float(whole);
        float before = 0, last = 0;
        for (size_t i = 0; i < ear.size(); i++) {
            const float a = i >= whole ? ear[i - whole] : 0, b = i > whole ? ear[i - whole - 1] : 0, x = a * (1 - part) + b * part;
            last = b0 * x + b1 * before - a1 * last;
            before = x;
            r[i * 2 + size_t(side)] = short(std::clamp(last * 1.3f / kOfEars, -32768.f, 32767.f));
        }
    }
    return r;
}

void Sound::voice(SoundVoice& v, float gain, const Whence& side, const SoundEvent* owner, float lag, bool repeats, bool apart,
    const Muffle& muffle) {
    if (!d_->output) return;
    if (d_->voices.size() >= 160) {
        // the oldest leaves, as it is already near its end
        d_->voices.front().v->DestroyVoice();
        d_->voices.erase(d_->voices.begin());
    }
    IXAudio2SubmixVoice* to = apart ? d_->beside : owner && owner->spoken ? d_->spoken : d_->effects;
    XAUDIO2_SEND_DESCRIPTOR sd{0, to};
    const XAUDIO2_VOICE_SENDS destination{1, &sd};
    if (v.variations.empty()) return;
    const int n = int(v.variations.size());
    int i = int(d_->rnd() % unsigned(n));
    if (n > 1 && i == v.last) i = (i + 1) % n;
    if (v.quieter < v.louder) gain *= std::pow(10.f, std::uniform_real_distribution<float>(v.quieter, v.louder)(d_->rnd) / 20);
    v.last = i;
    const Variation& s = v.variations[size_t(i)];
    if (s.pcm.empty()) return;
    // a sound that somebody else makes, and that ends by itself: from its place around the head
    const bool around3 = d_->mix.surround && !repeats && (side.right != 0 || side.ahead < .999f);
    const int channels = around3 ? 2 : s.channels;
    if (around3) gain *= kOfEars;
    WAVEFORMATEX f{WAVE_FORMAT_PCM, WORD(channels), DWORD(s.rate), DWORD(s.rate * channels * 2), WORD(channels * 2), 16, 0};
    // what is already gone of it
    const UINT32 gone = UINT32(std::max(0.f, -(v.lag + lag)) * float(s.rate));
    if (size_t(gone) * size_t(s.channels) >= s.pcm.size()) return;
    IXAudio2SourceVoice* o = nullptr;
    if (FAILED(d_->x->CreateSourceVoice(&o, &f, 0, 2, nullptr, &destination))) return;
    // The game's delay enters as silence before the sound, exact to the sample.
    static const std::vector<short> silence(48000 * 2, short(0));
    const UINT32 block = UINT32(channels * 2);
    UINT32 lacking = UINT32(std::clamp(v.lag + lag, 0.f, 60.f) * float(s.rate)) * block;
    const UINT32 fits = UINT32(silence.size() * 2) / block * block;
    while (lacking) {
        const UINT32 q = std::min(lacking, fits);
        XAUDIO2_BUFFER z{};
        z.AudioBytes = q;
        z.pAudioData = reinterpret_cast<const BYTE*>(silence.data());
        if (FAILED(o->SubmitSourceBuffer(&z))) break;
        lacking -= q;
    }
    std::unique_ptr<std::vector<short>> own;
    if (!muffle.clear()) own = std::make_unique<std::vector<short>>(muffled(s, muffle));
    if (around3) own = std::make_unique<std::vector<short>>(heardByEars(own ? Variation{s.channels, s.rate, std::move(*own)} : s, side));
    XAUDIO2_BUFFER b{};
    b.Flags = XAUDIO2_END_OF_STREAM;
    b.AudioBytes = UINT32((own ? *own : s.pcm).size() * 2);
    b.pAudioData = reinterpret_cast<const BYTE*>((own ? *own : s.pcm).data());
    b.PlayBegin = gone;
    const bool around = repeats && circles(v);
    if (around) b.LoopCount = XAUDIO2_LOOP_INFINITE;
    if (around && s.loopFrom > 0) {
        b.LoopBegin = UINT32(s.loopFrom);
        b.LoopLength = UINT32(s.pcm.size()) / UINT32(s.channels) - b.LoopBegin;
    }
    o->SubmitSourceBuffer(&b);
    o->SetVolume(v.enters > 0 ? 0 : v.gain * gain);
    if (side.right != 0 && !around3) place(o, to, s.channels, side.right);
    float ratio = 1;
    if (v.centMax != v.centMin || v.centMin != 0) {
        ratio = std::pow(2.f, std::uniform_real_distribution<float>(std::min(v.centMin, v.centMax),
            std::max(v.centMin, v.centMax) + 1e-3f)(d_->rnd) / 1200);
        o->SetFrequencyRatio(ratio);
    }
    o->Start();
    Data::Voice fresh{o, to, owner};
    fresh.ratio = ratio;
    fresh.born = now() + std::max(0.f, v.lag + lag);
    fresh.comes = v.enters;
    fresh.goes = owner ? owner->goes : 0;
    fresh.recovery = repeats;
    fresh.circles = around;
    fresh.channels = around3 ? 0 : s.channels;  // 0: already in its place
    fresh.vol = v.gain * gain;
    if (repeats && v.crosses > 0) {
        fresh.crosses = v.crosses;
        fresh.exits = now() + v.lag + lag + v.recovery;
    }
    fresh.own = std::move(own);
    d_->voices.push_back(std::move(fresh));
}

void Sound::update(const Mix& mix) {
    if (!d_->output) return;
    d_->level->SetVolume(std::clamp(mix.all, 0.f, 1.f));
    d_->effects->SetVolume(std::clamp(mix.effects, 0.f, 1.f));
    d_->spoken->SetVolume(std::clamp(mix.voices, 0.f, 1.f));
    if (mix.mono != d_->mix.mono) {
        const float own = mix.mono ? .5f : 1.f, other = mix.mono ? .5f : 0.f, sides[4]{own, other, other, own};
        for (IXAudio2SubmixVoice* s : {d_->level, d_->beside}) s->SetOutputMatrix(d_->output, 2, 2, sides);
    }
    d_->mix = mix;
    const double t = now();
    for (size_t i = 0; i < d_->laps.size();) {
        // the next lap: another roll, without the initial delay
        auto& r = d_->laps[i];
        if (t < r.when) {
            i++;
            continue;
        }
        const size_t n = d_->voices.size();
        voice(*r.v, r.gain, 0, r.owner, -r.v->lag, true);
        if (d_->voices.size() > n && r.v->crosses > 0) {
            d_->voices.back().enters = t;
            d_->voices.back().v->SetVolume(0);
        }
        r.when = std::max(r.when + r.v->recovery, t);
        if (r.missing > 0 && --r.missing == 0) d_->laps.erase(d_->laps.begin() + ptrdiff_t(i));
        else i++;
    }
    for (auto& v : d_->voices)
        if (v.crosses > 0 && v.vanishes == 1)
            v.v->SetVolume(v.vol * float(std::clamp(v.enters > 0 ? (t - v.enters) / v.crosses : 1., 0., 1.)
                * std::clamp(1 - (t - v.exits) / v.crosses, 0., 1.)));
    for (auto& v : d_->voices)
        if (v.vanishes == 1 && v.crosses <= 0 && (v.comes > 0 || v.left > 0)) v.v->SetVolume(v.volume(t));
    std::erase_if(d_->voices, [t](Data::Voice& v) {
        if (v.left > 0 && t - v.left >= v.goes) {
            v.v->DestroyVoice();
            return true;
        }
        if (v.vanishes < 1) {
            v.vanishes *= .8f;
            float g = 0;
            v.v->GetVolume(&g);
            v.v->SetVolume(g * .8f);
            if (v.vanishes < .01f) {
                v.v->DestroyVoice();
                return true;
            }
        }
        XAUDIO2_VOICE_STATE s;
        v.v->GetState(&s, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (s.BuffersQueued) return false;
        v.v->DestroyVoice();
        return true;
    });
}

void Sound::muteAll() {
    for (auto& v : d_->voices) v.v->DestroyVoice();
    d_->voices.clear();
    d_->laps.clear();
}

int Sound::sounding() const { return int(d_->voices.size()); }

float Sound::peak() const {
    if (!d_->output) return 0;
    float p[2]{}, r[2]{};
    XAUDIO2FX_VOLUMEMETER_LEVELS l{p, r, 2};
    return SUCCEEDED(d_->blend->GetEffectParameters(1, &l, sizeof l)) ? std::max(p[0], p[1]) : 0;
}
