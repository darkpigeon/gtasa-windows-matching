// The DirectSound 8 subset PC's audio device units call (include/prerelease/dsound.h), on the PSP's sound hardware, so
// that AEAudioHardwarePC, AEAudioChannel, AEStaticChannel_PC, AEStreamingChannel and AESmoothFadeThread run as PC's
// code, as sa_modern's Linux port does it on OpenAL (port/linux/audio/dsound_openal.cpp, whose interface this follows).
//
// A secondary buffer is a block of memory a software mixer reads at its play cursor: the units' Lock/Unlock,
// GetCurrentPosition and SetCurrentPosition keep DirectSound's meaning (a ring the streaming channel refills behind
// the cursor, a static sound's copies of its loop). The mixer runs on a thread of its own above the game's, sums the
// playing buffers at their own rates (linear interpolation) with their volume and their pan (a 3D buffer's position,
// the listener at the origin, as DirectSound's software 3D pans on stereo speakers) into blocks of the output rate
// (psp_settings.txt's audio_rate: 44100, or 22050 for less CPU), and plays them on the PSP's SRC channel, which takes
// any rate. The radio's EQ and EAX's reverb are left out (the build has no EAX: GTASA_PORT_NO_EAX).
#include <windows.h>
#include <dsound.h>

#include "../platform/psptune.h"
#include "../common/sfxadpcm.h"

#include <pspaudio.h>
#include <pspkernel.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
extern const GUID GUID_NULL = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
extern const GUID IID_IDirectSound3DListener = {0x279AFA84, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
extern const GUID IID_IDirectSound3DBuffer = {0x279AFA86, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
extern const GUID IID_IKsPropertySet = {0x31efac30, 0x515c, 0x11d0, {0xa9, 0xaa, 0x00, 0xaa, 0x00, 0x61, 0xbe, 0x93}};
extern const GUID IID_IDirectSoundFXParamEq = {0xc03ca9fe, 0xfe90, 0x4204, {0x80, 0x78, 0x82, 0x33, 0x4c, 0xd1, 0x77, 0xda}};
extern const GUID GUID_DSFX_STANDARD_PARAMEQ = {0x120ced89, 0x3bf4, 0x4173, {0xa1, 0x32, 0x3c, 0xb4, 0x06, 0xcf, 0x32, 0x31}};
extern const GUID GUID_All_Objects = {0xaa114de5, 0xc262, 0x4169, {0xa1, 0xc8, 0x23, 0xd6, 0x98, 0xcc, 0x73, 0xb5}};
// EAX 4.0's property sets, which the units name (eax.h's values): the property set refuses them all
extern const GUID EAXPROPERTYID_EAX40_Context = {0x1d4870ad, 0x0def, 0x43c0, {0xa4, 0x0c, 0x52, 0x36, 0x32, 0x29, 0x63, 0x42}};
extern const GUID EAXPROPERTYID_EAX40_FXSlot0 = {0xc4d79f1e, 0xf1ac, 0x436b, {0xa8, 0x1d, 0xa7, 0x38, 0xe7, 0x04, 0x54, 0x69}};
extern const GUID EAXPROPERTYID_EAX40_Source = {0x1b86b823, 0x22df, 0x4eae, {0x8b, 0x3c, 0x12, 0x78, 0xce, 0x54, 0x42, 0x27}};
}

namespace {

const int MIX_FRAMES = 512;  // a block: 11.6 ms at 44100, 23 ms at 22050
const int MAX_BUFFERS = 128;

SceUID mixLock = -1;
void MixLock() { sceKernelWaitSema(mixLock, 1, NULL); }
void MixUnlock() { sceKernelSignalSema(mixLock, 1); }

// Precomputed lookup tables (initialised once in OpenOutput) to avoid software powf/sinf/cosf every frame per channel
int16_t volGainLut[257];
int16_t panLeftLut[129];
int16_t panRightLut[129];
bool audioLutsReady;

void InitAudioLuts()
{
    if (audioLutsReady)
        return;
    for (int i = 0; i <= 256; i++) {
        // index 0 -> -10000 cB (silent), index 256 -> 0 cB (4096)
        float db100 = -10000.0f + (10000.0f / 256.0f) * i;
        int g = (int)(4096.0f * powf(10.0f, db100 / 2000.0f) + 0.5f);
        volGainLut[i] = (int16_t)(g > 4096 ? 4096 : g < 0 ? 0 : g);
    }
    volGainLut[0] = 0;
    volGainLut[256] = 4096;
    for (int i = 0; i <= 128; i++) {
        float pan = -1.0f + (2.0f / 128.0f) * i;
        float angle = (pan + 1.0f) * 0.25f * 3.14159265f;
        int l = (int)(cosf(angle) * 1.41421356f * 4096.0f + 0.5f);
        int r = (int)(sinf(angle) * 1.41421356f * 4096.0f + 0.5f);
        panLeftLut[i] = (int16_t)(l > 4096 ? 4096 : l < 0 ? 0 : l);
        panRightLut[i] = (int16_t)(r > 4096 ? 4096 : r < 0 ? 0 : r);
    }
    audioLutsReady = true;
}

// DirectSound's volume (hundredths of a decibel, -10000 to 0) as a gain in 1/4096ths
int VolumeGain(LONG volume)
{
    if (volume >= 0)
        return 4096;
    if (volume <= -10000)
        return 0;
    // Map [0..10000] onto [0..256] in fixed point (65536 / 10000 ≈ 16777216 / 2560000)
    unsigned int u = (unsigned int)(volume + 10000);
    unsigned int scaled = (u * 256u);
    unsigned int idx = scaled / 10000u;
    unsigned int rem = scaled - idx * 10000u;
    int a = volGainLut[idx];
    int b = volGainLut[idx + 1];
    return a + (int)(((b - a) * (int)rem) / 10000);
}

class Buffer;
Buffer *buffers[MAX_BUFFERS];
int outputRate = 44100;

class PropertySet : public IKsPropertySet
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }
    // no EAX: every property is refused, which InitialiseEAX takes as a card without it
    HRESULT STDMETHODCALLTYPE Set(REFGUID, ULONG, LPVOID, ULONG, LPVOID, ULONG) { return E_NOTIMPL; }
};
PropertySet propertySet;

class ParamEq : public IDirectSoundFXParamEq
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }
    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDSFXParamEq) { return DS_OK; }
};
ParamEq paramEq;

class Listener : public IDirectSound3DListener
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }
    HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE, D3DVALUE, D3DVALUE, DWORD) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetOrientation(D3DVALUE, D3DVALUE, D3DVALUE, D3DVALUE, D3DVALUE, D3DVALUE, DWORD)
    {
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetRolloffFactor(D3DVALUE, DWORD) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetDopplerFactor(D3DVALUE, DWORD) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE CommitDeferredSettings() { return DS_OK; }
};
Listener listener;

class Buffer3D : public IDirectSound3DBuffer
{
public:
    Buffer *owner;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef();
    ULONG STDMETHODCALLTYPE Release();
    HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD);
};

class Buffer : public IDirectSoundBuffer8
{
public:
    volatile LONG refs;
    bool primary;
    bool is3D;
    uint8_t *data;
    unsigned int bytes;
    unsigned int channels, blockAlign;
    unsigned int frames;
    unsigned int frequency, originalFrequency;
    // the mixer's: the play cursor in frames, 16.16
    volatile unsigned long long position;
    volatile bool playing, looping;
    int gain;                // the volume's
    int panLeft, panRight;   // 1/4096ths
    Buffer3D buffer3D;
    // a sound effect kept as the converter's ADPCM (PspCreateAdpcmBuffer): data is its bytes, frames its samples, and
    // the mixer decodes the blocks it plays (two kept: the one it's in and the next); a loop goes back to loopStart
    bool adpcm;
    uint32_t loopStart;
    int32_t blockIndex[2];
    int victim;
    int16_t blockCache[2][SFXA_BLOCK];

    Buffer() : refs(1), primary(false), is3D(false), data(NULL), bytes(0), channels(1), blockAlign(2), frames(0),
               frequency(22050), originalFrequency(22050), position(0), playing(false), looping(false), gain(4096),
               panLeft(4096), panRight(4096), adpcm(false), loopStart(0), victim(0)
    {
        blockIndex[0] = blockIndex[1] = -1;
        buffer3D.owner = this;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object)
    {
        if (iid == IID_IDirectSound3DBuffer) {
            AddRef();
            *object = &buffer3D;
            return DS_OK;
        }
        if (iid == IID_IDirectSound3DListener) {
            *object = &listener;
            return DS_OK;
        }
        if (iid == IID_IKsPropertySet) {
            *object = &propertySet;
            return DS_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() { return ++refs; }
    ULONG STDMETHODCALLTYPE Release()
    {
        LONG left = --refs;
        if (left == 0) {
            MixLock();
            for (int i = 0; i < MAX_BUFFERS; i++)
                if (buffers[i] == this)
                    buffers[i] = NULL;
            MixUnlock();
            free(data);
            delete this;
        }
        return left;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD play, LPDWORD write)
    {
        unsigned int frame = (unsigned int)(position >> 16);
        if (frames && frame >= frames)
            frame %= frames;
        DWORD p = frame * blockAlign;
        if (play)
            *play = p;
        if (write) {
            // DirectSound's write cursor is a little ahead of its play cursor: a mix block
            DWORD ahead = (DWORD)((unsigned long long)MIX_FRAMES * frequency / outputRate + 1) * blockAlign;
            *write = bytes ? (p + ahead) % bytes : 0;
        }
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE GetVolume(LPLONG volume)
    {
        *volume = 0;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD status)
    {
        *status = (playing ? DSBSTATUS_PLAYING : 0) | (playing && looping ? DSBSTATUS_LOOPING : 0) | DSBSTATUS_LOCSOFTWARE;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD count, LPVOID *audio1, LPDWORD bytes1, LPVOID *audio2,
                                   LPDWORD bytes2, DWORD flags)
    {
        if (!data || adpcm)
            return DSERR_INVALIDCALL;
        if (flags & DSBLOCK_ENTIREBUFFER) {
            offset = 0;
            count = bytes;
        }
        offset %= bytes;
        if (count > bytes)
            count = bytes;
        DWORD first = count < bytes - offset ? count : bytes - offset;
        *audio1 = data + offset;
        *bytes1 = first;
        if (audio2) {
            *audio2 = first < count ? data : NULL;
            if (bytes2)
                *bytes2 = count - first;
        }
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD flags)
    {
        looping = (flags & DSBPLAY_LOOPING) != 0;
        playing = !primary && data != NULL;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD where)
    {
        position = (unsigned long long)(where / blockAlign) << 16;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetVolume(LONG volume)
    {
        gain = VolumeGain(volume);
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD f)
    {
        frequency = f == 0 ? originalFrequency : f;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Stop()
    {
        playing = false;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Unlock(LPVOID, DWORD, LPVOID, DWORD) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE Restore() { return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetFX(DWORD count, LPDSEFFECTDESC, LPDWORD results)
    {
        for (DWORD i = 0; results && i < count; i++)
            results[i] = 0;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE GetObjectInPath(REFGUID, DWORD, REFGUID, LPVOID *out)
    {
        *out = &paramEq;
        return DS_OK;
    }

    // an ADPCM buffer's sample (the mixer's thread only)
    inline int AdpcmSample(uint32_t f)
    {
        int32_t b = (int32_t)(f / SFXA_BLOCK);
        if (blockIndex[0] == b)
            return blockCache[0][f % SFXA_BLOCK];
        if (blockIndex[1] == b)
            return blockCache[1][f % SFXA_BLOCK];
        int c = victim;
        victim ^= 1;
        SfxaDecodeBlock(data + SFXA_HEADER + (uint32_t)b * SFXA_BYTES, blockCache[c]);
        blockIndex[c] = b;
        return blockCache[c][f % SFXA_BLOCK];
    }

    // an ADPCM buffer's frames mixed (mono): decoded a block at a time as the cursor reaches it
    void MixAdpcm(int *mix, int count, unsigned int step, int gl, int gr)
    {
        uint32_t frame = (uint32_t)(position >> 16);
        uint32_t frac16 = (uint32_t)(position & 0xffffu);
        uint32_t stepInt = step >> 16, stepFrac = step & 0xffffu;
        uint32_t loopFrom = loopStart < frames ? loopStart : 0;
        uint32_t loopLen = frames - loopFrom;
        bool quiet = gl == 0 && gr == 0;
        for (int i = 0; i < count; i++) {
            if (frame >= frames) {
                if (!looping) {
                    playing = false;
                    position = (unsigned long long)frames << 16;
                    return;
                }
                frame = loopFrom + (frame - frames) % loopLen;
            }
            if (!quiet) {
                uint32_t next = frame + 1 < frames ? frame + 1 : (looping ? loopFrom : frame);
                int s0 = AdpcmSample(frame);
                int s1 = AdpcmSample(next);
                int v = s0 + (((s1 - s0) * (int)(frac16 >> 4)) >> 12);
                mix[i * 2] += v * gl;
                mix[i * 2 + 1] += v * gr;
            }
            frac16 += stepFrac;
            frame += stepInt + (frac16 >> 16);
            frac16 &= 0xffffu;
        }
        position = ((unsigned long long)frame << 16) | frac16;
    }

    // the mixer's: this buffer's next frames added into mix (stereo, 1/4096ths of a sample)
    void Mix(int *mix, int count)
    {
        if (!playing || !data || !frames)
            return;
        if (adpcm) {
            unsigned int astep = (unsigned int)(((unsigned long long)frequency << 16) / outputRate);
            MixAdpcm(mix, count, astep, gain * panLeft >> 12, gain * panRight >> 12);
            return;
        }
        unsigned long long pos = position;
        unsigned int step = (unsigned int)(((unsigned long long)frequency << 16) / outputRate);
        int gl = gain * panLeft >> 12, gr = gain * panRight >> 12;
        unsigned long long end = (unsigned long long)frames << 16;

        // O(1) advance for silent/muted channels (no sample decode or interpolation needed)
        if (gl == 0 && gr == 0) {
            pos += (unsigned long long)step * (unsigned int)count;
            if (pos >= end) {
                if (!looping) {
                    playing = false;
                    pos = end;
                } else {
                    pos %= end;
                }
            }
            position = pos;
            return;
        }

        const int16_t *samples = (const int16_t *)data;
        uint32_t frame = (uint32_t)(pos >> 16);
        uint32_t frac16 = (uint32_t)(pos & 0xffffu);
        uint32_t stepInt = step >> 16;
        uint32_t stepFrac = step & 0xffffu;
        uint32_t maxStep = stepInt + (stepFrac != 0 ? 1u : 0u);
        if (maxStep == 0)
            maxStep = 1;

        int i = 0;
        bool isStereo = (channels == 2);
        while (i < count) {
            if (frame >= frames) {
                if (!looping) {
                    playing = false;
                    position = end;
                    return;
                }
                frame %= frames;
            }
            // Branch-free 32-bit inner chunk while frame + 1 < frames is guaranteed
            if (frame + 1 < frames) {
                uint32_t avail = (frames - 1u) - frame;
                uint32_t chunk = avail / maxStep;
                if (chunk > 0) {
                    int n = count - i;
                    if ((uint32_t)n > chunk)
                        n = (int)chunk;
                    int *m = mix + i * 2;
                    if (isStereo) {
                        for (int k = 0; k < n; k++) {
                            int frac = (int)(frac16 >> 4);
                            const int16_t *s = samples + frame * 2;
                            int l = s[0] + (((s[2] - s[0]) * frac) >> 12);
                            int r = s[1] + (((s[3] - s[1]) * frac) >> 12);
                            m[0] += l * gl;
                            m[1] += r * gr;
                            m += 2;
                            frac16 += stepFrac;
                            frame += stepInt + (frac16 >> 16);
                            frac16 &= 0xffffu;
                        }
                    } else {
                        for (int k = 0; k < n; k++) {
                            int frac = (int)(frac16 >> 4);
                            int s0 = samples[frame];
                            int v = s0 + (((samples[frame + 1] - s0) * frac) >> 12);
                            m[0] += v * gl;
                            m[1] += v * gr;
                            m += 2;
                            frac16 += stepFrac;
                            frame += stepInt + (frac16 >> 16);
                            frac16 &= 0xffffu;
                        }
                    }
                    i += n;
                    continue;
                }
            }
            // Boundary sample (at most 1-2 per wrap)
            int frac = (int)(frac16 >> 4);
            uint32_t next = frame + 1 < frames ? frame + 1 : (looping ? 0u : frame);
            int l, r;
            if (isStereo) {
                l = samples[frame * 2] + (((samples[next * 2] - samples[frame * 2]) * frac) >> 12);
                r = samples[frame * 2 + 1] + (((samples[next * 2 + 1] - samples[frame * 2 + 1]) * frac) >> 12);
            } else {
                l = r = samples[frame] + (((samples[next] - samples[frame]) * frac) >> 12);
            }
            mix[i * 2] += l * gl;
            mix[i * 2 + 1] += r * gr;
            frac16 += stepFrac;
            frame += stepInt + (frac16 >> 16);
            frac16 &= 0xffffu;
            i++;
        }
        position = ((unsigned long long)frame << 16) | frac16;
    }
};

ULONG STDMETHODCALLTYPE Buffer3D::AddRef() { return owner->AddRef(); }
ULONG STDMETHODCALLTYPE Buffer3D::Release() { return owner->Release(); }

// DirectSound's software 3D on stereo speakers, the listener at the origin facing +z: an equal power pan by the
// source's direction (its distance is the game's own volume)
HRESULT STDMETHODCALLTYPE Buffer3D::SetPosition(D3DVALUE x, D3DVALUE, D3DVALUE z, DWORD)
{
    float d2 = x * x + z * z;
    float pan = d2 > 1e-6f ? x / sqrtf(d2) : 0.0f;  // -1 left, 1 right
    int idx = (int)((pan + 1.0f) * 64.0f + 0.5f);
    if (idx < 0) idx = 0;
    else if (idx > 128) idx = 128;
    owner->panLeft = panLeftLut[idx];
    owner->panRight = panRightLut[idx];
    return DS_OK;
}

class Device : public IDirectSound8
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **) { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }
    HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc, IDirectSoundBuffer **out, LPUNKNOWN)
    {
        Buffer *buffer = new Buffer;
        if (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) {
            buffer->primary = true;
            *out = buffer;
            return DS_OK;
        }
        const WAVEFORMATEX *format = desc->lpwfxFormat;
        if (!format || format->wBitsPerSample != 16 || desc->dwBufferBytes == 0) {
            delete buffer;
            return DSERR_INVALIDPARAM;
        }
        buffer->is3D = (desc->dwFlags & DSBCAPS_CTRL3D) != 0;
        buffer->channels = format->nChannels;
        buffer->blockAlign = format->nChannels * 2;
        buffer->frequency = buffer->originalFrequency = format->nSamplesPerSec;
        buffer->bytes = desc->dwBufferBytes;
        buffer->frames = desc->dwBufferBytes / buffer->blockAlign;
        buffer->data = (uint8_t *)calloc(desc->dwBufferBytes, 1);
        if (!buffer->data) {
            delete buffer;
            return DSERR_GENERIC;
        }
        MixLock();
        int slot = -1;
        for (int i = 0; i < MAX_BUFFERS && slot < 0; i++)
            if (!buffers[i])
                slot = i;
        if (slot >= 0)
            buffers[slot] = buffer;
        MixUnlock();
        if (slot < 0) {
            free(buffer->data);
            delete buffer;
            return DSERR_GENERIC;
        }
        *out = buffer;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS caps)
    {
        DWORD size = caps->dwSize;
        memset(caps, 0, sizeof(*caps));
        caps->dwSize = size;
        caps->dwMinSecondarySampleRate = 100;
        caps->dwMaxSecondarySampleRate = 100000;
        caps->dwPrimaryBuffers = 1;
        // no hardware 3D buffers: CAEAudioHardware::Initialise makes PC's software channels
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) { return DS_OK; }
    HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD config)
    {
        *config = 4;  // DSSPEAKER_STEREO
        return DS_OK;
    }
};
Device device;
bool deviceOpen;

}  // namespace

// A sound effect buffer that keeps the converter's ADPCM (a quarter of its PCM) and is decoded as it's mixed
// (AEStaticChannel_PC.cpp, sfx_mixer_decode): in place of a buffer of the whole sound's 16-bit samples, and of a
// looped sound's several copies of its loop. Its bytes and positions are the PCM's (2 a sample, mono); played looping
// it goes back to loopStartFrame at its end. NULL if there's no memory or no free buffer
IDirectSoundBuffer *PspCreateAdpcmBuffer(const void *sound, uint32_t soundBytes, uint32_t pcmFrames,
                                         uint32_t frequency, bool is3D, uint32_t loopStartFrame)
{
    if (!sound || soundBytes < SFXA_HEADER || !pcmFrames || !frequency)
        return NULL;
    Buffer *buffer = new Buffer;
    if (!buffer)
        return NULL;
    buffer->data = (uint8_t *)malloc(soundBytes);
    if (!buffer->data) {
        delete buffer;
        return NULL;
    }
    memcpy(buffer->data, sound, soundBytes);
    buffer->adpcm = true;
    buffer->is3D = is3D;
    buffer->channels = 1;
    buffer->blockAlign = 2;
    buffer->frequency = buffer->originalFrequency = frequency;
    buffer->frames = pcmFrames;
    buffer->bytes = pcmFrames * 2;
    buffer->loopStart = loopStartFrame;
    MixLock();
    int slot = -1;
    for (int i = 0; i < MAX_BUFFERS && slot < 0; i++)
        if (!buffers[i])
            slot = i;
    if (slot >= 0)
        buffers[slot] = buffer;
    MixUnlock();
    if (slot < 0) {
        free(buffer->data);
        delete buffer;
        return NULL;
    }
    return buffer;
}

namespace {

// with the sound off (psp_settings.txt's audio 0, or no channel), the buffers still play at their rates, silently, so
// that the game's sounds end as they would: PC's game can't run without its device (the menu's first sound needs it)
bool silent;

int MixerThread(SceSize, void *)
{
    pspInitFpu();
    static int mix[MIX_FRAMES * 2];
    static int16_t __attribute__((aligned(64))) out[2][MIX_FRAMES * 2];
    int which = 0;
    for (;;) {
        unsigned int start = pspTimeUs();
        memset(mix, 0, sizeof(mix));
        MixLock();
        for (int i = 0; i < MAX_BUFFERS; i++)
            if (buffers[i] && buffers[i]->playing)
                buffers[i]->Mix(mix, MIX_FRAMES);
        MixUnlock();
        int16_t *o = out[which];
        for (int i = 0; i < MIX_FRAMES * 2; i++) {
            int v = mix[i] >> 12;
            o[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        pspProf[PSPPROF_AUDIO] += pspTimeUs() - start;
        if (silent)
            sceKernelDelayThread((SceUInt)((unsigned long long)MIX_FRAMES * 1000000 / outputRate));
        else
            sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, o);
        which ^= 1;
    }
    return 0;
}

bool OpenOutput()
{
    if (deviceOpen)
        return true;
    InitAudioLuts();
    outputRate = pspTune.audioRate;
    mixLock = sceKernelCreateSema("dsound mix", 0, 1, 1, NULL);
    silent = !pspTune.audio;
    if (!silent && sceAudioSRCChReserve(MIX_FRAMES, outputRate, 2) < 0) {
        pspLog("audio: the SRC channel couldn't be reserved at %d Hz: silent\n", outputRate);
        silent = true;
    }
    SceUID thread = sceKernelCreateThread("dsound mixer", MixerThread, 0x12, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (thread < 0 || sceKernelStartThread(thread, 0, NULL) < 0)
        return false;
    pspLog(silent ? "audio: off (silent mixing)\n" : "audio: mixing at %d Hz on the SRC channel\n", outputRate);
    deviceOpen = true;
    return true;
}

}  // namespace

// the game's (CAEAudioHardware::Initialise, under GTASA_PORT_NO_EAX)
extern "C" HRESULT WINAPI DirectSoundCreate8(const GUID *, LPDIRECTSOUND8 *out, LPUNKNOWN)
{
    if (!OpenOutput())
        return DSERR_GENERIC;
    *out = &device;
    return DS_OK;
}

extern "C" HRESULT WINAPI EAXDirectSoundCreate8(GUID *, LPDIRECTSOUND8 *out, IUnknown *)
{
    return DirectSoundCreate8(NULL, out, NULL);
}
