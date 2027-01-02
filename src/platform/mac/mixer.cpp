// The sounds of the game on Core Audio. A source reads its samples at its own pace, a submix adds what comes to it, and the output is the one of the Mac.
#include <AudioToolbox/AudioToolbox.h>
#define BOOL WIN_BOOL
#include <xaudio2.h>
#undef BOOL
#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <mutex>
#include <vector>

namespace {
    constexpr double kRate = 48000;
    constexpr UINT32 kBlock = 4096;
    struct Engine;

    struct Mixed {
        std::vector<float> samples = std::vector<float>(kBlock * 2);
        float cross = 0;  // how much of each side goes to the other one: .5, both are the same
        float volume = 1, heard = 1;  // heard: where the last block left it, so that a change makes no click
        // Adds what is here to another one. matrix: of each side
        void into(Mixed& to, UINT32 frames) {
            const float step = (volume - heard) / float(frames);
            for (UINT32 i = 0; i < frames; i++) {
                heard += step;
                const float l = samples[i * 2], r = samples[i * 2 + 1];
                to.samples[i * 2] += (l + (r - l) * cross) * heard;
                to.samples[i * 2 + 1] += (r + (l - r) * cross) * heard;
            }
            heard = volume;
        }
        void clear(UINT32 frames) { std::fill_n(samples.begin(), frames * 2, 0.f); }
    };

    template <class Kind> struct Common : Kind {
        explicit Common(Engine& e) : engine(e) {}
        Engine& engine;
        Mixed out;
        Mixed* to = nullptr;
        HRESULT SetVolume(float v) override { out.volume = v; return S_OK; }
        void GetVolume(float* v) override { *v = out.volume; }
        HRESULT SetOutputMatrix(IXAudio2Voice*, UINT32, UINT32, const float*) override { return S_OK; }
        HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN*) override { return S_OK; }
        HRESULT GetEffectParameters(UINT32, void*, UINT32) override { return E_FAIL; }
    };

    struct Master final : Common<IXAudio2MasteringVoice> {
        using Common::Common;
        void DestroyVoice() override;
    };

    struct Submix final : Common<IXAudio2SubmixVoice> {
        using Common::Common;
        UINT32 stage = 0;
        bool limits = false;
        float gain = 1;
        std::atomic<float> peaks[2]{};
        void DestroyVoice() override;
        HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN*) override { limits = true; return S_OK; }
        HRESULT SetOutputMatrix(IXAudio2Voice*, UINT32, UINT32, const float* m) override { out.cross = m[1]; return S_OK; }
        HRESULT GetEffectParameters(UINT32, void* to_, UINT32) override {
            auto* l = static_cast<XAUDIO2FX_VOLUMEMETER_LEVELS*>(to_);
            for (UINT32 k = 0; k < std::min(l->ChannelCount, 2u); k++) l->pPeakLevels[k] = l->pRMSLevels[k] = peaks[k];
            return S_OK;
        }
        // The sum of the layers of a shot goes past the maximum: all of it goes down at once, and comes back little by little.
        void effects(UINT32 frames) {
            if (!limits) return;
            constexpr float kMost = .97f;
            const float back = 1 - std::exp(-1.f / float(kRate * .06));
            float top[2]{};
            for (UINT32 i = 0; i < frames; i++) {
                float *l = &out.samples[i * 2], most = std::max(std::fabs(l[0]), std::fabs(l[1]));
                gain += (1 - gain) * back;
                if (most * gain > kMost) gain = kMost / most;
                for (int k = 0; k < 2; k++) top[k] = std::max(top[k], std::fabs(l[k] *= gain));
            }
            peaks[0] = top[0], peaks[1] = top[1];
        }
    };

    struct Source final : Common<IXAudio2SourceVoice> {
        using Common::Common;
        std::deque<XAUDIO2_BUFFER> queue;
        double at = -1;  // frame of the first buffer; below 0: it did not begin
        UINT32 channels = 1, laps = 0;
        double rate = kRate, ratio = 1;
        float matrix[4]{1, 1, 0, 0};
        UINT64 played = 0;
        bool runs = false;
        void DestroyVoice() override;
        HRESULT Start() override;
        HRESULT Stop() override;
        HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER* b) override;
        HRESULT FlushSourceBuffers() override;
        HRESULT SetFrequencyRatio(float r) override { ratio = r; return S_OK; }
        HRESULT SetOutputMatrix(IXAudio2Voice*, UINT32 from, UINT32, const float* m) override;
        void GetState(XAUDIO2_VOICE_STATE* s, UINT32) override;

        void mix(UINT32 frames) {
            if (!runs || queue.empty() || !to) return;
            const double step = rate / kRate * ratio;
            const float change = (out.volume - out.heard) / float(frames);
            float level = out.heard;
            for (UINT32 i = 0; i < frames && !queue.empty(); i++) {
                const XAUDIO2_BUFFER* b = &queue.front();
                const UINT32 whole = b->AudioBytes / (2 * channels);
                if (at < 0) at = b->PlayBegin, laps = b->LoopCount;
                const UINT32 end = b->PlayLength ? std::min(whole, b->PlayBegin + b->PlayLength) : whole, turns = b->LoopLength ? std::min(end, b->LoopBegin + b->LoopLength) : end;
                if (laps && at >= turns && turns > b->LoopBegin) {
                    at = b->LoopBegin + std::fmod(at - turns, double(turns - b->LoopBegin));
                    if (laps != XAUDIO2_LOOP_INFINITE) laps--;
                }
                if (at >= end) {
                    const double over = at - end;
                    queue.pop_front();
                    at = -1;
                    if (queue.empty()) break;
                    at = queue.front().PlayBegin + over;
                    laps = queue.front().LoopCount;
                    i--;
                    continue;
                }
                const auto* s = reinterpret_cast<const short*>(b->pAudioData);
                const UINT32 a = UINT32(at);
                UINT32 n = a + 1;
                if (laps && n >= turns) n = b->LoopBegin;
                else if (n >= end) n = a;
                const float f = float(at - a), l = (s[a * channels] + (s[n * channels] - s[a * channels]) * f) / 32768.f;
                level += change;
                float* d = &to->samples[i * 2];
                if (channels == 1) d[0] += l * matrix[0] * level, d[1] += l * matrix[1] * level;
                else {
                    const float r = (s[a * channels + 1] + (s[n * channels + 1] - s[a * channels + 1]) * f) / 32768.f;
                    d[0] += (l * matrix[0] + r * matrix[1]) * level;
                    d[1] += (l * matrix[2] + r * matrix[3]) * level;
                }
                at += step;
                count += step;
            }
            played = UINT64(count);
            out.heard = out.volume;
        }
        double count = 0;
    };

    struct Engine final : IXAudio2 {
        std::mutex door;  // the thread of the output and the one of the game
        std::vector<Source*> sources;
        std::vector<Submix*> submixes;
        Master* master = nullptr;
        AudioUnit unit = nullptr;
        std::atomic<ULONG> holders = 1;

        ~Engine() override { stop(); }
        ULONG AddRef() override { return ++holders; }
        ULONG Release() override {
            const ULONG left = --holders;
            if (!left) delete this;
            return left;
        }
        void stop() {
            if (!unit) return;
            AudioOutputUnitStop(unit);
            AudioUnitUninitialize(unit);
            AudioComponentInstanceDispose(unit);
            unit = nullptr;
        }

        static OSStatus render(void* self, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* list) {
            Engine& e = *static_cast<Engine*>(self);
            float *left = static_cast<float*>(list->mBuffers[0].mData), *right = static_cast<float*>(list->mBuffers[1].mData);
            const std::lock_guard lock(e.door);
            for (UInt32 from = 0; from < frames; from += kBlock) {
                const UInt32 n = std::min<UInt32>(frames - from, kBlock);
                e.master->out.clear(n);
                for (Submix* s : e.submixes) s->out.clear(n);
                for (Source* s : e.sources) s->mix(n);
                for (UINT32 stage = 0; stage < 4; stage++)
                    for (Submix* s : e.submixes)
                        if (s->stage == stage) {
                            s->effects(n);
                            s->out.into(s->to ? *s->to : e.master->out, n);
                        }
                for (UInt32 i = 0; i < n; i++) {
                    left[from + i] = std::clamp(e.master->out.samples[i * 2] * e.master->out.volume, -1.f, 1.f);
                    right[from + i] = std::clamp(e.master->out.samples[i * 2 + 1] * e.master->out.volume, -1.f, 1.f);
                }
            }
            return noErr;
        }

        HRESULT CreateMasteringVoice(IXAudio2MasteringVoice** v, UINT32, UINT32) override {
            const AudioComponentDescription which{kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0};
            const AudioComponent c = AudioComponentFindNext(nullptr, &which);
            if (!c || AudioComponentInstanceNew(c, &unit)) return E_FAIL;
            const AudioStreamBasicDescription f{kRate, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved, 4, 1, 4, 2, 32, 0};
            const AURenderCallbackStruct call{render, this};
            master = new Master(*this);
            if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f) || AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &call, sizeof call)
                || AudioUnitInitialize(unit) || AudioOutputUnitStart(unit)) {
                stop();
                delete std::exchange(master, nullptr);
                return E_FAIL;
            }
            *v = master;
            return S_OK;
        }

        Mixed* placeOf(const XAUDIO2_VOICE_SENDS* s) {
            if (!s || !s->SendCount) return &master->out;
            IXAudio2Voice* to = s->pSends[0].pOutputVoice;
            if (auto* m = dynamic_cast<Submix*>(to)) return &m->out;
            return &master->out;
        }

        HRESULT CreateSubmixVoice(IXAudio2SubmixVoice** v, UINT32, UINT32, UINT32, UINT32 stage, const XAUDIO2_VOICE_SENDS* s) override {
            auto* m = new Submix(*this);
            const std::lock_guard lock(door);
            m->stage = stage;
            m->to = placeOf(s);
            submixes.push_back(m);
            *v = m;
            return S_OK;
        }

        HRESULT CreateSourceVoice(IXAudio2SourceVoice** v, const WAVEFORMATEX* f, UINT32, float, void*, const XAUDIO2_VOICE_SENDS* s) override {
            auto* m = new Source(*this);
            m->channels = f->nChannels;
            m->rate = f->nSamplesPerSec;
            if (m->channels == 2) m->matrix[1] = 0, m->matrix[3] = 1;
            m->out.samples = {};
            const std::lock_guard lock(door);
            m->to = placeOf(s);
            sources.push_back(m);
            *v = m;
            return S_OK;
        }
    };

    void Master::DestroyVoice() {
        engine.stop();
        engine.master = nullptr;
        delete this;
    }
    void Submix::DestroyVoice() {
        {
            const std::lock_guard lock(engine.door);
            std::erase(engine.submixes, this);
        }
        delete this;
    }
    // Once it comes back, the output does not touch the samples again
    void Source::DestroyVoice() {
        {
            const std::lock_guard lock(engine.door);
            std::erase(engine.sources, this);
        }
        delete this;
    }
    HRESULT Source::Start() {
        const std::lock_guard lock(engine.door);
        if (!runs) out.heard = out.volume;
        runs = true;
        return S_OK;
    }
    HRESULT Source::Stop() {
        const std::lock_guard lock(engine.door);
        runs = false;
        return S_OK;
    }
    HRESULT Source::SubmitSourceBuffer(const XAUDIO2_BUFFER* b) {
        const std::lock_guard lock(engine.door);
        queue.push_back(*b);
        return S_OK;
    }
    HRESULT Source::FlushSourceBuffers() {
        const std::lock_guard lock(engine.door);
        queue.clear();
        at = -1;
        return S_OK;
    }
    HRESULT Source::SetOutputMatrix(IXAudio2Voice*, UINT32 from, UINT32, const float* m) {
        const std::lock_guard lock(engine.door);
        std::copy_n(m, from * 2, matrix);
        return S_OK;
    }
    void Source::GetState(XAUDIO2_VOICE_STATE* s, UINT32) {
        const std::lock_guard lock(engine.door);
        *s = {nullptr, UINT32(queue.size()), played};
    }
}

HRESULT XAudio2Create(IXAudio2** to) {
    *to = new Engine;
    return S_OK;
}
