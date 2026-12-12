# The PSP port

GTA San Andreas PC 1.0, from this repository's decompiled source, as a native PSP program: the game's code is compiled
for the PSP's Allegrex CPU and draws with the PSP's graphics chip (the GE). Sound effects, the radio, the cutscenes'
music and the missions' streams play through the PSP's sound hardware, the streams' MP3 decoded by its Media Engine.
It's built with the pspdev toolchain ([psptoolchain-allegrex](https://github.com/pspdev/psptoolchain-allegrex),
[PSPSDK](https://github.com/pspdev/pspsdk)) into an `EBOOT.PBP`.

**No game files are included.** You need your own copy of GTA San Andreas for PC (1.0).

> **Status: it builds, and nothing has run it yet.** Both EBOOTs (PSP-2000/3000/Go and PSP-1000) compile and link,
> and the converter's output has been checked against the renderer's reader, but neither has been started on a PSP or
> in PPSSPP with the game's data. Expect the first runs to need fixing: see [What's left](#whats-left).

## Where the code comes from

- **The game and RenderWare** (`src/`) are [sa_modern](https://github.com/Almamu/sa_modern)'s (GPL-3), this
  repository's downstream: the same decompilation with its own RenderWare 3.6 headers (`src/RenderWare/include`), the
  fixes of PC's own bugs and the portability changes its Linux, macOS and 64-bit ports made. The matching build
  (`tools/build.py`) doesn't apply on this branch: its RenderWare SDK headers aren't committed, and the PSP's needs a
  source that's no longer held to the original's bytes. The PSP's own changes in `src/` are under `PLATFORM_PSP`.
- **The platform layer's POSIX parts** (`port/psp/include`, `platform/win32.cpp`, `crt.c`, `settings.cpp`,
  `dinput_*.cpp`, `osw_psp.cpp`'s base) and **the custom pipelines' PC logic** (`renderer/pipes/`) are sa_modern's Linux
  port's, adapted.
- **The PSP's own parts** (the GE renderer, the mixer, the Media Engine decoder, the controls, the converter) follow
  [reVC-psp](https://github.com/PSPNATIVEPORTS/reVC-psp), the Vice City port, whose librw PSP backend
  (`vendor/librw/src/psp`) and `skel/psp/` are the model for them: see [reVC-psp's ideas](#revc-psps-ideas-used-here).

## What you need

- A PSP-2000, PSP-3000, PSP Go or PSP Street (E1000) that runs homebrew (custom firmware), for `build/psp/EBOOT.PBP`.
- A PSP-1000 (32 MB) for `build/psp-lite/EBOOT.PBP`: shorter draw distance, fewer people and cars, 20 fps, smaller
  caches. It's tighter than the bigger models' by far: the game's code and fixed data alone are about 11 MB.
- Your GTA San Andreas PC 1.0 folder, Python 3.8+ with `numpy` and `Pillow`, and `ffmpeg` (for the streams).
- About 1.5 GB free on the Memory Stick with the streams, about 700 MB without (`--no-audio`, the game then has sound
  effects only).

## Building

```sh
# the toolchain: a pspdev release (https://github.com/pspdev/pspdev/releases), or built from psptoolchain-allegrex
export PSPDEV=/path/to/pspdev PATH=$PSPDEV/bin:$PATH

cmake -S port/psp -B build/psp -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake
cmake --build build/psp -j2                     # build/psp/EBOOT.PBP

cmake -S port/psp -B build/psp-lite -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DGTASA_PSP_LITE=ON
cmake --build build/psp-lite -j2                # build/psp-lite/EBOOT.PBP (PSP-1000)
```

## Putting the game on the Memory Stick

1. Copy your PC game folder somewhere (`C:\SA-PSP`); everything below is done on the copy. Put
   `port/psp/assets/models/padbtns.txd` (sa_modern's pad glyphs) in its `models` folder, so that the converter makes
   it the PSP's too: the prompts then show the PSP's buttons.
2. Convert it:
   ```sh
   python3 port/psp/tools/pspconv_sa.py C:\SA-PSP C:\SA-PSP-out
   ```
   Options: `--world 64|128|256` (the models' textures' largest side, 128 by default), `--low` (16 colours for the
   models' textures: half their memory; recommended for the PSP-1000), `--no-mips`, `--no-audio`, `--bitrate 64|96|128`.
   It writes `models\*.img` with every texture dictionary converted, the loose ones (`models\*.txd`,
   `models\generic\*.txd`, `txd\*.txd`), and `audio\streams\*` with `audio\CONFIG\TRAKLKUP.DAT`, each track an MP3.
3. Make a folder in `PSP/GAME/` (`PSP/GAME/GTASA/`), put `EBOOT.PBP` in it, then copy from the PC copy: `anim`,
   `audio`, `data`, `models`, `text`; then copy `C:\SA-PSP-out`'s folders over them, saying yes to overwrite. With `--no-audio`, leave
   `audio\streams` out to save the space: the game then has sound effects only (PC's own Ogg streams also play, on
   the CPU, slowly).
4. Start it from the XMB. The first start writes `User Files/psp_settings.txt` and `User Files/gta_sa_log.txt` next to
   the EBOOT; saves go in `User Files` too.

## Controls

The PSP has the PS2 pad's face buttons, L, R, Start, Select, the d-pad and one stick. The game is given a PlayStation 2
pad (PC's own joypad layout); what the PSP lacks is reached with **L held**, as in Liberty City Stories and Vice City
Stories:

| On the PSP | In the game |
|---|---|
| Stick | left stick (walk, steer) |
| L + stick, on foot | right stick: the camera (the player stands still) |
| L + stick left / right / down, in a vehicle | look left / right / behind (PS2's L2, R2, both) |
| L + stick up, in a vehicle | right stick up (hydraulics, a turret) |
| L + d-pad left / right | L2 / R2: previous / next weapon on foot |
| L + d-pad down / up | L3 / R3: crouch, horn / look behind, sub-mission |
| L pressed and let go on its own | L1: the action button, conversations |
| R | R1: aim, handbrake |
| d-pad | the d-pad: conversations (yes / no), the group's orders, the radio |
| Cross, Circle, Square, Triangle, Start, Select | as on the PS2 pad |

In the menus the pad is plain (L is L1). The prompts show PlayStation buttons with sa_modern's pad glyphs
(`port/psp/assets/models/padbtns.txd`, converted with the rest, step 1 of the Memory Stick's steps above; without it they show PC's names).

## psp_settings.txt

In `User Files`, written with its help at the first start; restart the game after editing it. The defaults are for a
steady 30 fps on a PSP-2000/3000 (20 on the PSP-1000):

`draw_distance`, `min_draw_distance` (auto quality's floor), `lod_scale`, `ped_density`, `car_density`, `shadows` (0
off, 1 the ones under people and cars, 2 PC's real-time shadows), `particles`, `car_reflections`, `heat_haze`,
`colour_filter`, `near_clip`, `audio`, `music`, `sfx_cache_kb`, `audio_rate` (44100 or 22050), `streaming_kb` (0: what's
left), `auto_quality`, `fps_target` (30 or 20), `fast_hud`, `show_fps` (timings in the log), `fps_counter`, `cpu_mhz`
(333, or 222 for the battery), `vsync`.

## How it works

`port/psp/`:

- `CMakeLists.txt`: every unit of `src/` but the platform units (`platform-units.cmake`), the game's third-party
  libraries, and the port's layers. `-G0 -O2 -ffast-math -fno-finite-math-only -fsingle-precision-constant`: the
  Allegrex FPU has no doubles, so the game's double constants would be software doubles; the game tests for NaN, so
  finite maths stays off. `malloc`, `sinf`, `cosf` and `sceGeListUpdateStallAddr` are wrapped (below).
- `platform/`: `main_psp.cpp` (the module, the clock, the log, `psp_settings.txt`, the memory guard: an allocation that
  fails lets go of streamed models and tries again; `sinf`/`cosf`'s large angles reduced first; auto quality: the draw
  distance and model detail follow the frame time), `osw_psp.cpp` (PC's `osw.cpp`: WinMain's state machine, the
  DirectInput pad code, the registry on `settings.ini`), `window_psp.cpp` (the screen's one mode, HOME and suspend,
  the pad mapping above), `cdstream_psp.cpp` (the CD stream on `sceIo` in a thread above the game's, reopening an
  image the suspend closed), `paths_psp.cpp`, and the POSIX layer shared with sa_modern's Linux port.
- `renderer/`: RenderWare's device on the GE. `rwpsp_device.cpp` (the display list, the frame's flip, cameras, render
  states, Im2D), `rwpsp_raster.cpp` (rasters, the PSP's native textures, PC's read at run time when not converted,
  camera textures in VRAM), `rwpsp_pipes.cpp` (instancing, lighting, hardware skinning, CPU clipping, Im3D),
  `rwpsp_custompipes.cpp` with `pipes/` (PC's building, day/night building and car pipelines).
- `audio/`: `dsound_psp.cpp` (DirectSound's subset on a mixer feeding `sceAudio`'s SRC channel: PC's audio units run as
  they are), `mp3decoder_psp.cpp` (the streams' MP3 on the Media Engine through `sceMp3`).
- `tools/pspconv_sa.py`: the converter.

### reVC-psp's ideas used here

From its librw PSP backend and `skel/psp/`, where they fit SA's code:

- the display list written through the CPU's cache, written back only up to the GE's stall address (several times
  faster than `sceGu`'s uncached writes);
- the frame's flip at the next frame's start, so the game's logic runs while the GE draws; the frame rate's target
  kept by the vertical blank count;
- rasters in the GE's formats: 4- and 8-bit palettes, swizzled, made offline by the converter, the world's textures
  shrunk to 128 pixels;
- models in the GE's vertex layout (bytes for normals), made once at the first draw;
- hardware skinning in batches of at most 8 bones;
- CPU clipping of what the GE would drop (a corner behind the camera or outside its 4096-pixel drawing area): the
  holes in the ground near the camera;
- the material and light maths on the GE (its `setMaterialLighting`);
- the memory guard, the streaming budget from the free heap, `sinf`/`cosf`'s range reduction, the frame profiler,
  auto quality, `psp_settings.txt`, the PSP-1000 build with smaller budgets;
- the streams as MP3 on the Media Engine, from a converter that makes the PC data the PSP's;
- the VCS-style controls with L as the modifier.

Not taken (yet): its baked display lists (models' commands recorded and replayed), the big ground polygons' split
(its clipping alone is used), its half-rate HUD (the setting is there; the HUD isn't replayed yet), the XMB save
dialog, the crash catcher PRX, the cheat menu.

## What's left

Nothing has run yet; the first runs on a PSP (or PPSSPP) will tell. What's known:

- **Render state details to check on hardware**: the cull winding (RenderWare's front faces are clockwise; the GE is
  set to match), the directional lights' direction, the fog's range, the Im2D depth.
- **Memory**: SA's PC data is far bigger than VC's. The converted textures and the streaming budget are the levers;
  `gta_sa_log.txt` logs the heap at the start and in play. The sound effect banks (`audio\SFX`) are PC's 16-bit PCM,
  as large as on PC: halving their rate in the converter would save several MB.
- **Speed**: SA's world is denser than VC's; auto quality brings the draw distance and detail down, but a lower
  default may be needed.
- Not done: matfx's environment maps on the world's objects (the base pass is drawn), the cars' specular light, the
  world sectors' geometry (SA's map is all atomics), the movies (skipped), user tracks, the XMB save dialog (saves are
  files in `User Files`), PC's stencil shadows (no stencil in the 16-bit frame buffer).
