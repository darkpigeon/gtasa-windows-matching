// The PSP port's performance settings and budgets (after reVC-psp's src/skel/psp/psptune.h). The defaults are for a
// steady 30 fps on a PSP-2000/3000/Go (GTASA_PSP_LITE: the PSP-1000's 32 MB); each can be changed without a rebuild
// in psp_settings.txt in the user folder ("User Files" beside the EBOOT), which the first start writes with its help.
#pragma once

struct PspTune
{
    float drawDistance;     // the furthest the world is drawn, in metres (PC's time cycle goes to 3000)
    float lodScale;         // multiplies the models' draw distances (PC's menu Draw Distance: 0.925 to 1.8)
    float minDrawDistance;  // the shortest autoQuality goes down to
    float minDetail;        // the lowest model detail autoQuality goes down to (or 0.6 of lodScale, if higher)
    float pedDensity;       // multiplies the population's ped density
    float carDensity;       // multiplies the traffic density
    int shadows;            // 0 none, 1 the player's and cars' (PC's real-time shadows off), 2 PC's
    int particles;          // 0 reduced, 1 full
    int carReflections;     // the cars' environment map
    int heatHaze;           // PC's post effects: heat haze, water ripples (each a full-screen copy)
    int colourFilter;       // 0 off, 1 PC's time cycle grading (a full-screen pass)
    float nearClip;         // the camera's near plane (PC 0.1 to 0.9 by camera), further = less depth fighting
    int audio;              // the sound on or off
    int music;              // the streams: radio, cutscene music, mission speech (MP3 on the Media Engine)
    int spareKB;            // memory kept free when the streaming budget is worked out (spare_kb)
    int audioRate;          // the mixer's output rate: 44100, 22050
    int streamingKB;        // memory for streamed models and textures (0: what's left, platform/main_psp.cpp)
    int autoQuality;        // lowers the draw distance and model detail when a frame is late
    int fpsTarget;          // 30 or 20
    int halfRateHud;        // 1: the HUD and radar built every other frame and replayed in between
    int showFps;            // 1: frames per second and the frame's parts in the log every 60 frames
    int fpsCounter;         // 1: the frames per second on screen
    int cpuMhz;             // 333 (or 222 to save the battery)
    int vsync;              // wait for the vertical blank when showing a frame
    // from reVC-psp's dca3-optimizations branch (docs/psp-port.md)
    int compactVertices;    // 16-bit positions and UVs for models without normals
    int cutouts;            // textures with alpha only 0 or 255 drawn with the alpha test, no blending
    int shareTextures;      // identical textures of several TXDs kept once
    int vramTextures;       // the fonts', HUD's and particles' textures in the free VRAM
    int skinGrouping;       // a skinned model's triangles grouped by bones into the GE's 8-bone batches
    int crowdMode;          // far or crowded peds' animations posed every 2nd or 4th frame
    int farBones;           // peds past 30 m: the fingers, toes, face and other small bones keep their last pose
    int vfpu;               // the skeletons' matrices and the animations' sines on the vector unit (pspvfpu.h)
    int settingsVersion;    // psp_settings.txt's version (settings_version): older files' old defaults are brought up to date
    int rwArenaKB;          // RenderWare's resource arena (the renderer's instance headers); PC's is 4096
    int deadBodyLimit;      // the most dead peds kept (0: no limit)
    int lodFirst;           // the memory guard lets go of unused LOD models first
    // the controls
    int logMode;            // gta_sa_log.txt: 0 none, 1 buffered, 2 every line at once
    int loadingPictures;
    int streamArenaKB;
    int extraMemory;
    int driveLookahead;     // in a moving vehicle, the models ahead asked for too (0.6 s ahead, up to 35 m)        // the PSP's volatile 4 MB for the streaming's area (the PSP can't sleep while it runs)      // the streaming's own area: -1 none, 0 the build's choice, or KB
    int musicBufferKB;
    int mipMode;            // 1 the mipmap level by each pixel's distance (GU_TEXTURE_SLOPE), 0 the GE's by triangle
    float mipSlope;         // mip_mode 1's: the level is log2(distance x this) + mip_bias
    float mipBias;          // the GE's mipmap level bias (rwpsp_device.cpp): below 0 sharper      // the music's (radio, mission audio's stream) buffer halves, KB each (3 of them in memory)
    int sfxMixerDecode;     // the sound effects decoded as they're mixed (no 16-bit copy of each playing sound)
    int hideWires;          // the overhead wires and cables (telegraph, power lines) not loaded or drawn
    int sfxCacheKB;         // the sound effect cache (sfxcache.h): -1 the build's choice, 0 whole banks (PC's way), or KB
    int loadingMusic;       // 1 the loading tune, 0 none (its two halves not read into the sound slots either)    // 1 the loading screens' pictures (loadscs.txd), 0 black with the bar
    int gore;
    int deathAnims;
    int bloodPools;
    int farAi, farCollision, farFreeze;  // m: the far world's policy (World.cpp), 0 = off
    int cameraReuse;        // cm: the camera's wall check reused while it moved less (Camera.cpp), 0 = off
    int fxBudget;           // 1: far looping effects stop emitting under slow frames (fxManager.cpp)
    int scriptFast;         // 1: the commonest script commands on a short path (script.cpp's PspFastCommand)
    int fastBones;          // 1: a bone's matrix in one go on the VFPU (rphanim.c, pspvfpu.cpp)
    int propDistance;       // m: models PC draws no further than this keep lod_scale's detail (BaseModelInfo.h)
    int hudEdges;           // 1: the HUD's corner pieces at the wide screen's edges (CSprite2d::AnchorHud), 0 PC's 4:3
    int carOccupants;       // m: people in closed cars not drawn past this (Vehicle.cpp), 0 = always drawn         // 1: dead peds' pools of blood even with shadows 0 (Shadows.cpp)         // 1: a gun death's animation from where the shot hit (Events.cpp)               // 0 nothing comes off, 1 PC's (heads), 2 arms and legs too, flying off as pieces
    int aimButtons;         // on foot with a gun: R + the face buttons aim (the right stick), R + L fires; L + square
                            // looks behind
};

extern PspTune pspTune;
// what auto quality is using now
extern float pspDynDrawDistance;
extern float pspDynLodScale;

void pspLoadTune(void);
// hide_wires: a model is an overhead wire or cable by its name (the IDE's), its objects are hidden when placed
void pspNoteWireModel(int modelIndex, const char *name);
bool pspIsWireModel(int modelIndex);

void pspApplyTune(void);  // the densities and detail, at the start of play
int pspStreamingBudget(void);  // bytes for CStreaming's models and textures
void pspMemMark(const char *what);  // logs the heap's use
// the memory breakdown (step 1 of splitting the map into areas): the heap's use now, in bytes, and a line with what
// it grew by since the last step
unsigned int pspHeapInUse(void);
void pspMemStep(const char *what);
int pspFreeHeapKB(void);
int pspLargestFreeKB(void);
void pspLog(const char *format, ...) __attribute__((format(printf, 1, 2)));
void pspLogFlush(void);
// text as it comes, pieces of lines too (stdout's and stderr's)
void pspLogText(const char *text, int n);
// for the watchdog: a line straight to the file; the buffer written if nobody holds it
void pspLogWriteNow(const char *text);
void pspLogBatch(bool begin);  // (true: lines held from log 2's writes; false: they're written as one)
void pspLogTryFlush(void);
// The files the program has open (sceIoOpen and sceIoDopen against their closes, paths_psp.cpp), and what the last
// open gave (a file, or the PSP's error code): a real PSP allows only a few at once
extern volatile int pspFilesOpen;
extern volatile int pspLastOpenResult;
// The CD stream's image files closed, for a file the PSP refused to open (cdstream_psp.cpp): the number closed
int CdStreamCloseFiles();
// how many times the CD stream has opened an image's file (it keeps a few open; for the log)
unsigned int CdStreamImageOpens();
// the crash catcher and the freeze watchdog (pspcrash.cpp)
void pspCrashStart(void);
// turn off Allegrex FPU exception traps and flush denormals to zero (per thread, as reVC-psp does)
void pspInitFpu(void);
extern volatile unsigned int pspFramesDone;
extern volatile int pspAllocDepth, pspMemFailures;
extern volatile int pspSoftAllocDepth;
extern volatile bool pspDeferredOomPurge;
unsigned int pspTimeUs(void);

// the frame profiler (microseconds a frame, logged with showFps): what the game spends its frame on
enum
{
    PSPPROF_PROCESS,   // CGame::Process: the world, peds, cars, scripts, streaming's requests
    PSPPROF_RENDER,    // the scene's render lists
    PSPPROF_EFFECTS,   // the world's effects (particles, coronas, shadows)
    PSPPROF_2D,        // HUD, radar, text, menus
    PSPPROF_GEWAIT,    // the GE: waiting for the last frame's list to finish
    PSPPROF_STREAM,    // the CD stream's reads (its thread's)
    PSPPROF_AUDIO,     // the mixer's (its thread's)
    // inside PROCESS (CWorld::Process):
    PSPPROF_ANIM,      // the animations' update (CEntity::UpdateAnim: keyframes found, blended)
    PSPPROF_PEDS,      // the peds' ProcessControl (their tasks, AI, physics)
    PSPPROF_CARS,      // the vehicles' ProcessControl
    PSPPROF_COLLISION, // the moving entities' collision passes
    // inside PROCESS or RENDER:
    PSPPROF_POSE,      // the skeletons' bone matrices (CEntity::UpdateRpHAnim)
    // inside RENDER:
    PSPPROF_SKIN,      // the skinned models' draws (the peds'): their batches and bone matrices to the GE
    // inside PROCESS (CGame::Process):
    PSPPROF_STREAMING, // CStreaming::Update: the models and textures read and made (their TXDs, collision)
    PSPPROF_SCRIPTS,   // CTheScripts::Process
    PSPPROF_POPULATION,// peds and cars made and removed (CPopulation, the car generators, random cars)
    PSPPROF_REPLAY,    // CReplay::Update: the replay's recording
    PSPPROF_WORLD,     // CWorld::Process: ANIM, PEDS, CARS and COLLISION and the rest of it
    PSPPROF_CAMERA,    // TheCamera.Process
    PSPPROF_PLANTS,    // CPlantMgr::Update: the grass and the plants near the camera
    PSPPROF_FX,        // g_fx.Update and the other managers at the end (breakables, interiors, objects, fish)
    PSPPROF_AUDIOSVC,  // AudioEngine.Service (on the game's thread)
    // inside RENDER:
    PSPPROF_RENDERLIST,// CRenderer::ConstructRenderList: what's visible
    PSPPROF_PRERENDER, // CRenderer::PreRender and the peds' after it (their skeletons posed, their weapons)
    PSPPROF_CLIP,      // the meshes clipped on the CPU (a corner behind the camera or out of the guard band)
    PSPPROF_INSTANCE,  // models made the GE's format the first time they're drawn (vertices, skin batches)
    // inside STREAMING (the log's hitch lines; outermost calls only):
    PSPPROF_MAKESPACE, // CStreaming::MakeSpaceFor: models and entities' objects let go for a load's room
    PSPPROF_CONVERT,   // CStreaming::ConvertBufferToObject: a model, texture dictionary... made from what was read
    PSPPROF_REMOVEMODEL, // CStreaming::RemoveModel
    PSPPROF_DELETERW,  // CEntity::DeleteRwObject
    // inside GEWAIT (rwpsp_device.cpp's EnsureFrame): the GE still drawing the last frame when the game had the next
    // one ready to start, and the wait for the frame rate's vertical blank (fps_target) or the held buffer
    PSPPROF_GEDRAW,
    PSPPROF_VBLANK,
    PSPPROF_SLOTS = 32
};
extern unsigned int pspProf[PSPPROF_SLOTS];
// per frame, summed like pspProf: peds' animations fully updated, advanced only (crowd mode), skeletons posed,
// rebased (crowd mode), skinned batches drawn
// and draw calls, triangles, meshes clipped on the CPU and their triangles, models made the GE's format
enum { PSPCOUNT_ANIM_FULL, PSPCOUNT_ANIM_ADVANCED, PSPCOUNT_POSED, PSPCOUNT_REBASED, PSPCOUNT_SKIN_BATCHES,
       PSPCOUNT_DRAWS, PSPCOUNT_TRIANGLES, PSPCOUNT_CLIP_MESHES, PSPCOUNT_CLIP_TRIANGLES, PSPCOUNT_INSTANCED,
       PSPCOUNT_REINSTANCED, PSPCOUNT_ANIM_FAR, PSPCOUNT_SKIN_BONES,
       PSPCOUNT_CLIP_CUT, PSPCOUNT_CLIP_VERTICES,
       // frames shown after their vertical blank (fps_target's): the game's work not done by it (the CPU), or done
       // but the GE still drawing (the GE); and frames shown on time
       PSPCOUNT_LATE_CPU, PSPCOUNT_LATE_GE, PSPCOUNT_ON_TIME, PSPCOUNT_SLOTS };
extern unsigned int pspCount[PSPCOUNT_SLOTS];
// the last 10 seconds' sums (the log's "time:" line, osw_psp.cpp's heartbeat), whatever show_fps is
extern unsigned int pspProfSum[PSPPROF_SLOTS], pspCountSum[PSPCOUNT_SLOTS], pspProfSumFrames, pspProfSumUs;
#define PSPPROF_DECL unsigned int pspT_ = pspTimeUs()
#ifdef __cplusplus
// the time of the outermost of nested calls into slot n
struct PspProfScope
{
    int n;
    unsigned int start;
    static int depth[PSPPROF_SLOTS];
    explicit PspProfScope(int slot) : n(slot), start(depth[slot]++ == 0 ? pspTimeUs() : 0) {}
    ~PspProfScope()
    {
        if (--depth[n] == 0)
            pspProf[n] += pspTimeUs() - start;
    }
};
#endif
#define PSPPROF_LAP(n)                         \
    do {                                       \
        unsigned int t_ = pspTimeUs();         \
        pspProf[n] += t_ - pspT_;              \
        pspT_ = t_;                            \
    } while (0)

// the textures kept loaded the whole time (fonts, HUD, particles) moved into VRAM, once the game has loaded them
void pspTexturesToVram(void);
// free cached GE instances and flush deferred frees (e.g. before cutscenes on PSP-1000)
void pspDrasticTidyUp(void);
// full PSP heap and streaming clean-up when restarting / loading a game
void pspOnRestart(void);
// PSP-1000 init hook after Init2: pre-allocate emergency reserve and log free RAM outside the C heap
void pspPostInit2(void);
// the sound effect packs are the converter's 4-bit ADPCM (audio/config/sfxadpcm.dat is there)
bool pspSfxAdpcm(void);

// auto quality's measure of the last frame (platform/main_psp.cpp, from psCameraShowRaster)
void pspAutoQualityFrame(unsigned int frameUs);
