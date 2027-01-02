// The part of XAudio2 the game uses, over Core Audio (mixer.cpp).
#pragma once
#include <windows.h>

struct WAVEFORMATEX { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; };
#define WAVE_FORMAT_PCM 1
#define XAUDIO2_END_OF_STREAM 0x40
#define XAUDIO2_LOOP_INFINITE 255
#define XAUDIO2_VOICE_NOSAMPLESPLAYED 0x100

struct XAUDIO2_BUFFER {
    UINT32 Flags, AudioBytes;
    const BYTE* pAudioData;
    UINT32 PlayBegin, PlayLength, LoopBegin, LoopLength, LoopCount;
    void* pContext;
};
struct XAUDIO2_VOICE_STATE { void* pCurrentBufferContext; UINT32 BuffersQueued; UINT64 SamplesPlayed; };
struct XAUDIO2_EFFECT_DESCRIPTOR { IUnknown* pEffect; BOOL InitialState; UINT32 OutputChannels; };
struct XAUDIO2_EFFECT_CHAIN { UINT32 EffectCount; const XAUDIO2_EFFECT_DESCRIPTOR* pEffectDescriptors; };
struct IXAudio2Voice;
struct XAUDIO2_SEND_DESCRIPTOR { UINT32 Flags; IXAudio2Voice* pOutputVoice; };
struct XAUDIO2_VOICE_SENDS { UINT32 SendCount; const XAUDIO2_SEND_DESCRIPTOR* pSends; };

struct IXAudio2Voice {
    virtual ~IXAudio2Voice() = default;
    virtual void DestroyVoice() = 0;
    virtual HRESULT SetVolume(float) = 0;
    virtual void GetVolume(float*) = 0;
    virtual HRESULT SetOutputMatrix(IXAudio2Voice* to, UINT32 from, UINT32 into, const float* matrix) = 0;
    virtual HRESULT SetEffectChain(const XAUDIO2_EFFECT_CHAIN*) = 0;
    virtual HRESULT GetEffectParameters(UINT32 effect, void* to, UINT32 size) = 0;
};
struct IXAudio2MasteringVoice : virtual IXAudio2Voice {};
struct IXAudio2SubmixVoice : virtual IXAudio2Voice {};
struct IXAudio2SourceVoice : virtual IXAudio2Voice {
    virtual HRESULT Start() = 0;
    virtual HRESULT Stop() = 0;
    virtual HRESULT SubmitSourceBuffer(const XAUDIO2_BUFFER*) = 0;
    virtual HRESULT FlushSourceBuffers() = 0;
    virtual HRESULT SetFrequencyRatio(float) = 0;
    virtual void GetState(XAUDIO2_VOICE_STATE*, UINT32 flags = 0) = 0;
};
struct IXAudio2 {
    virtual ~IXAudio2() = default;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;
    virtual HRESULT CreateMasteringVoice(IXAudio2MasteringVoice**, UINT32 channels = 2, UINT32 rate = 48000) = 0;
    virtual HRESULT CreateSubmixVoice(IXAudio2SubmixVoice**, UINT32 channels, UINT32 rate, UINT32 flags = 0, UINT32 stage = 0, const XAUDIO2_VOICE_SENDS* = nullptr) = 0;
    virtual HRESULT CreateSourceVoice(IXAudio2SourceVoice**, const WAVEFORMATEX*, UINT32 flags = 0, float mostRatio = 2, void* callback = nullptr, const XAUDIO2_VOICE_SENDS* = nullptr) = 0;
};
HRESULT XAudio2Create(IXAudio2**);

// Every submix with effects has the limiter and then the meter, which is the only chain the game asks for.
struct FXMASTERINGLIMITER_PARAMETERS { UINT32 Release, Loudness; };
#define FXMASTERINGLIMITER_DEFAULT_RELEASE 6
#define FXMASTERINGLIMITER_MIN_LOUDNESS 1
struct FXMasteringLimiter;
DECLARE_UUIDOF_HELPER(FXMasteringLimiter, 0xc4137916, 0x2be1, 0x46fd, 0x85, 0x99, 0x44, 0x15, 0x36, 0xf4, 0x98, 0x56)
inline HRESULT CreateFX(REFCLSID, IUnknown** to, const void* = nullptr, UINT32 = 0) { *to = nullptr; return S_OK; }
inline HRESULT XAudio2CreateVolumeMeter(IUnknown** to) { *to = nullptr; return S_OK; }
struct XAUDIO2FX_VOLUMEMETER_LEVELS { float *pPeakLevels, *pRMSLevels; UINT32 ChannelCount; };
