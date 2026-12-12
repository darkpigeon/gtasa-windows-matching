// EAX 4.0, as much of it as the game's audio units use: the DirectSound device with EAX, the three property sets
// InitialiseEAX and the channels set, the properties and the environments. sa_modern's own, in place of Creative's
// SDK header: the property sets' GUIDs, ids and values are EAX 4.0's. The device is port/linux/audio/dsound_openal.cpp's
// on every platform (EAX 4.0's reverb on OpenAL Soft's EFX), which defines EAXDirectSoundCreate8.
#pragma once

#include <dsound.h>

// the property sets (defined where <initguid.h> comes first: AEAudioChannel.cpp)
DEFINE_GUID(EAXPROPERTYID_EAX40_Context, 0x1d4870ad, 0x0def, 0x43c0, 0xa4, 0x0c, 0x52, 0x36, 0x32, 0x29, 0x63, 0x42);
DEFINE_GUID(EAXPROPERTYID_EAX40_FXSlot0, 0xc4d79f1e, 0xf1ac, 0x436b, 0xa8, 0x1d, 0xa7, 0x38, 0xe7, 0x04, 0x54, 0x69);
DEFINE_GUID(EAXPROPERTYID_EAX40_Source, 0x1b86b823, 0x22df, 0x4eae, 0x8b, 0x3c, 0x12, 0x78, 0xce, 0x54, 0x42, 0x27);

#ifdef __cplusplus
extern "C" {
#endif
// a DirectSound 8 device whose buffers take EAX's property sets
HRESULT WINAPI EAXDirectSoundCreate8(GUID *pGuid, LPDIRECTSOUND8 *ppDS, IUnknown *pUnkOuter);
#ifdef __cplusplus
}
#endif

// the properties set: the context's primary effect slot, its reverb's environment and room, a source's room
enum
{
    EAXCONTEXT_PRIMARYFXSLOTID = 2
};
enum
{
    EAXREVERB_ENVIRONMENT = 2,
    EAXREVERB_ROOM = 5
};
enum
{
    EAXSOURCE_ROOM = 7
};

// a room is in mB, from silent to the most
#define EAXREVERB_MINROOM (-10000)
#define EAXREVERB_DEFAULTROOM (-1000)
#define EAXSOURCE_MINROOM (-10000)
#define EAXSOURCE_DEFAULTROOM 0

// the reverb's environments, which the slot's EAXREVERB_ENVIRONMENT takes
enum
{
    EAX_ENVIRONMENT_GENERIC,
    EAX_ENVIRONMENT_PADDEDCELL,
    EAX_ENVIRONMENT_ROOM,
    EAX_ENVIRONMENT_BATHROOM,
    EAX_ENVIRONMENT_LIVINGROOM,
    EAX_ENVIRONMENT_STONEROOM,
    EAX_ENVIRONMENT_AUDITORIUM,
    EAX_ENVIRONMENT_CONCERTHALL,
    EAX_ENVIRONMENT_CAVE,
    EAX_ENVIRONMENT_ARENA,
    EAX_ENVIRONMENT_HANGAR,
    EAX_ENVIRONMENT_CARPETEDHALLWAY,
    EAX_ENVIRONMENT_HALLWAY,
    EAX_ENVIRONMENT_STONECORRIDOR,
    EAX_ENVIRONMENT_ALLEY,
    EAX_ENVIRONMENT_FOREST,
    EAX_ENVIRONMENT_CITY,
    EAX_ENVIRONMENT_MOUNTAINS,
    EAX_ENVIRONMENT_QUARRY,
    EAX_ENVIRONMENT_PLAIN,
    EAX_ENVIRONMENT_PARKINGLOT,
    EAX_ENVIRONMENT_SEWERPIPE,
    EAX_ENVIRONMENT_UNDERWATER,
    EAX_ENVIRONMENT_DRUGGED,
    EAX_ENVIRONMENT_DIZZY,
    EAX_ENVIRONMENT_PSYCHOTIC,
    EAX_ENVIRONMENT_COUNT
};
