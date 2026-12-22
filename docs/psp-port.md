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
- Your GTA San Andreas PC 1.0 folder, and the converter (`port/psp/tools/pspconv`, below).
- About 1.6 GB free on the Memory Stick with all the sound, about 700 MB with silent radio. An ISO is the same size, a
  CSO a little smaller.

## Building

```sh
# the toolchain: a pspdev release (https://github.com/pspdev/pspdev/releases), or built from psptoolchain-allegrex
export PSPDEV=/path/to/pspdev PATH=$PSPDEV/bin:$PATH

cmake -S port/psp -B build/psp -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake
cmake --build build/psp -j2                     # build/psp/EBOOT.PBP

cmake -S port/psp -B build/psp-lite -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DGTASA_PSP_LITE=ON
cmake --build build/psp-lite -j2                # build/psp-lite/EBOOT.PBP (PSP-1000)

# the converter (any computer; on Windows also SAPSPConverter.exe, the window)
cmake -S port/psp/tools/pspconv -B build/pspconv && cmake --build build/pspconv -j4
# ...or the Windows programs from Linux, with MinGW-w64:
cmake -S port/psp/tools/pspconv -B build/pspconv-win -DCMAKE_TOOLCHAIN_FILE=$PWD/port/psp/tools/pspconv/mingw-w64.cmake
cmake --build build/pspconv-win -j4
```

Or let GitHub build them: `.github/workflows/psp.yml` builds both EBOOTs and the converter (Linux, and Windows with
MinGW-w64) on every push to the `psp` branch, and its `GTASA-PSP` artifact is the ready download, laid out as below.

Put the converter's programs in one folder with `EBOOT.PBP` (`build/psp`'s), `EBOOT-PSP1000.PBP` (`build/psp-lite`'s,
renamed) and `port/psp/assets` as `assets`: the converter finds them there.

A release: `port/psp/tools/release.sh [OUT]` builds both EBOOTs at the current commit and makes
`GTASA-PSP-converter.zip` again with them (and BUILD.txt naming the commit), then unpacks it and checks that each
EBOOT is byte for byte the one just built; if not, it stops and leaves no zip. `CONVERTERS=1` copies the converters
in too.

## The converter

Repurposed from reVC-psp's (its dca3-optimizations branch, `utils/pspconv`) for SA's files: you point it at your PC
game folder, it reads it (it never changes it) and makes the game the PSP's, ready to play, as

- **a game folder**: copy it into `PSP/GAME/` on the Memory Stick (`PSP/GAME/GTASA/`, with `EBOOT.PBP` in it) and
  start it from the XMB; or
- **an ISO**, or a **CSO** (a compressed ISO): copy it into `ISO/` and start it with a custom firmware that starts
  ISOs (ARK-4, PRO, ME). The PSP-2000/3000/Go version needs that firmware's extra memory setting for it ("Use Extra
  Memory" in ARK-4, "Force High Memory Layout" in PRO): without it the game says so and quits.

`SAPSPConverter.exe` (Windows) is a window: browse to the game, choose what to make, the PSP model, the textures and
the sound, press Convert. `pspconv` is the same from the command line (Windows, Linux, macOS):

```sh
pspconv "C:\Games\GTA San Andreas" D:\GTASA            # a game folder, for a PSP-2000/3000/Go/Street
pspconv "C:\Games\GTA San Andreas" D:\sanandreas.cso lite   # a CSO for a PSP-1000
```

Options: `lite` (the PSP-1000: its EBOOT, 64-pixel textures, 64 kbit/s radio), `--textures 64|128|256`
(the models' textures' largest side), `--ui 128|256|512` (the fonts', HUD's, menus' and loading screens', their own
choice in the window too: the models' size doesn't change them),
`--colours auto|16|256` (`auto`, the default for both: 16 colours for each texture that looks the same with them, below), `--no-mips`, `--no-model-packing`, `--audio all|sfx` (`sfx`: the sound effects and speech with silent radio, about
1.5 GB smaller), `--bitrate 64|80|96|128` (the radio's MP3s; 80 is about 95 MB smaller than the default 96, 64 about 190 MB; the window offers the same four), `--threads N`, `--eboot <file>`, `--assets <folder>|none`, `--iso`, `--cso`.

What it does:

- copies what the game reads (`anim`, `audio`, `data`, `models`, `text`, `stream.ini`; not the exe, DLLs, movies or
  mods);
- **the data files**: the package's `assets/` has, besides the port's own `models/padbtns.txd`, the game's text
  data files with their fixes and the texts (`text/*.gxt`) built with the new ones this code asks for, from
  [sa_data_files](https://github.com/Almamu/sa_data_files) at `port/psp/data-files-commit`'s commit, as sa_modern's
  releases ship them (CI stages them with `port/psp/tools/stage-data-files.py`, which compiles the texts with
  sa_modern's `tools/gxt.py`). They take the place of the PC folder's own: PC 1.0's `timecyc.dat` has no directional
  light multiplier on any line, so without them nothing got the sun's light;
- **textures**: every texture dictionary in `models\*.img` (and `anim\*.img`) and every loose one (fonts, HUD,
  menus, loading screens, `models\generic`): each PC texture (DXT, 8888, 565, 1555, 4444, palettes; D3D9 or D3D8) is
  decoded, shrunk to a power of two each side no bigger than the size chosen (the area average, weighted by alpha),
  quantised to 256 or 16 colours (median cut, then k-means; 16 whenever a texture has no more; with `auto`, also
  whenever its 16-colour version is within an RMS of 5 per channel of its 256-colour one, with at most 2% of its
  pixels off by more than 24: on a PSP-1000 conversion's 25578 8-bit textures that took 85%, 51% of their memory.
  The 16 are chosen from the 256-colour picture. DXT1, which the GE also reads, would have added 2% more, not worth
  the renderer's other paths; the LOD dictionaries, the biggest the PSP-1000 streams, went from 716 to 342 KB
  (`laeast2_lod`), 590 to 260 KB (`lod2lae1`) and 430 to 203 KB (`lod_las2`); the log lists the largest made),
  given smaller levels
  and swizzled the way the GE reads it fastest. Textures whose alpha is only 0 or 255 stay so and are marked cutouts
  (below), but not the fonts', HUD's and menus' when they're shrunk: their letters' and symbols' thin strokes come
  out of the shrinking with alpha in between, and cut at 128 they broke up; they keep it and are blended. The fonts
  (`font1`, `font2`: white, their letters in the alpha) are 16 colours (16 levels of alpha) at the UI size and
  drawn with bilinear filtering (PC's nearest is for its 1:1 size). The palette lookup's cache marked an empty slot
  0xffffffff, which is opaque white's own colour: every opaque white pixel took the palette's first entry, so the
  fonts' letters lost their insides (hollow, broken outlines in the menus) and any texture's white was wrong. The radar's tiles keep 128 pixels and the weapons' HUD icons (`*icon`) at least 128. Textures the game's code edits pixel by pixel
  as PC's 32-bit ones stay 32-bit (the GE's 8888, no palette): `player.img`'s (CJ's clothes, blended and laid over
  each other; at least 128 pixels, 64 with `lite`), the cars' dirt `vehiclegrunge256` (64 pixels) and the letters of
  the number plates and road signs (`platecharset`, `roadsignfont`, at PC's size);
- **models**: every `.dff` in `models\gta3.img`, `gta_int.img` and `cutscene.img` (not `player.img`: CJ's clothes,
  which the game takes apart triangle by triangle) gets its geometry in the forms the renderer reduces it to anyway
  (`tools/pspconv/dffconv.h`): positions as 16-bit steps of the model's box (at most 2 mm, for a box up to 128 m
  across; bigger ones keep floats, but a LOD model's, its file named `lod...`, up to 2 km across, in steps of at most
  3 cm: they're drawn from 100 m and more), texture coordinates as 16-bit steps of their range (up to 16, else floats),
  the prelit colours as the GE's 16-bit 5650 where they're opaque by day and by night (SA's extra vertex colours:
  the renderer blends the two into these vertices, `rwPspUpdateNativePrelitColours`, and the clipper and the day
  colours' reading understand it; 4 steps of 255 at most off; a quarter off those vertices). On 3279 of the PC's
  models, 2865 world and 1200 LOD geometries: the world's vertex memory 10% less, the LODs' 37%,
  normals as bytes, the meshes' indices as 16-bit, and no triangle list (the game draws the meshes; RenderWare only
  builds meshes from triangles for a geometry that has none). The PSP's RenderWare reads them back into the floats
  the game uses (`world/bageomet.c`, `bamesh.c`). About 45% off the models (gta_int.img: 82 MB to 56 MB), half the
  bytes to read when one streams in, and the triangles' 8 bytes each no longer in memory. The renderer packs what it
  reads the same way again: the texture coordinates and normals come out the same; positions within a step, one in
  3,000 a step off. The streaming counts a model's memory by its file's size, so what the packing took off is counted
  with it (`streaming.cpp`, `rwPspPackedSavedBytes`): the budget means what it did. `--no-model-packing` leaves them
  as PC has them;
- **cutscene animations**: `anim\cuts.img`'s `.ifp` files (252 of its 257 MB, PC's ANPK with every key in 32-bit
  floats) become ANP3 files with the 16-bit keys the game already turned them into as it loaded them (the quaternion
  inverted, 1/4096; the translation 1/1024; the time 1/60 s): 257 MB down to about 133 MB, and half the bytes to read
  when a cutscene loads. The animations a cutscene's `.cut` file names in its `uncompress` section (23, in 8
  cutscenes) keep their floats, as the game keeps them. What the game has in memory is the same, key for key
  (`tools/pspconv/ifpconv.h`); a file that couldn't be written the same would be kept as it is (none is);
- **sound effects**: the packs in `audio\SFX` (16-bit PCM, speech included) become 4-bit ADPCM, a quarter of the
  size, and `BANKLKUP.DAT` and `BANKSLOT.DAT` are made to match: the game's sound memory is a quarter of PC's
  (`audio\CONFIG\SFXADPCM.DAT` tells the game);
- **streams** (the radio, the cutscenes' music, mission streams): every Ogg Vorbis track decoded (stb_vorbis) and
  encoded as an MP3 (shine; CBR, 44.1 kHz stereo, no Xing frame) for the Media Engine, the packs rewritten with PC's
  headers and XOR, `TRAKLKUP.DAT` made to match. This is the long part: every core of the computer is used;
- adds the port's own files (`assets`: the button pictures, of which it keeps only the PS3 set, the one the PSP's
  pad uses: about 34 KB instead of eight sets) and the EBOOT;
- for an ISO or CSO, lays the disc out as a UMD game (`UMD_DATA.BIN`, `PSP_GAME/PARAM.SFO` with the EBOOT's title
  and memory setting, its icon and picture, `PSP_GAME/SYSDIR/EBOOT.BIN`, the game in `PSP_GAME/USRDIR` in upper
  case) and writes it, compressed block by block for a CSO.

`port/psp/tools/pspconv/thirdparty`: shine (LGPL 2, its `COPYING`) and stb_vorbis (public domain).

## Running it

From the Memory Stick: `User Files/` next to the EBOOT gets `psp_settings.txt`, `gta_sa_log.txt`, the saves and the
menu settings at the first start. From an ISO or CSO: those go in `PSP/SAVEDATA/GTSA00001SYS` (the savedata utility
makes it the first time; "Settings and saves" in Saved Data), with the screenshots and the gallery's photos. The
first start from the ISO or CSO moves what an EBOOT install made in its `User Files` (any `PSP/GAME/<folder>/User
Files` with a `psp_settings.txt`, on the Memory Stick or a PSP Go's internal storage) into that folder: the saves,
settings, `psp_settings.txt`, screenshots and the `Gallery` folder, each copied, checked by its size, then deleted
from the old folder. A file the save folder already has stays in the old one, and the old log, crash report and
crash catcher module aren't moved. `moved_user_files.txt` in the save folder lists what came from where; it's done
once, so an EBOOT install still used beside the disc image keeps what it makes after.

## Controls

The game runs with PC's joypad controls and cameras (its mouse camera off: the menu's control method is the joypad's on
the PSP). The PSP has the PS2 pad's face buttons, L, R, Start, Select, the d-pad and one stick. The game is given a PlayStation 2
pad (PC's own joypad layout); what the PSP lacks is reached with **L held**, as in Liberty City Stories and Vice City
Stories:

| On the PSP | In the game |
|---|---|
| Stick | left stick (walk, steer) |
| L + stick, on foot or in a vehicle | right stick: turns the camera round the player or the car (stick up: the camera up, as R + triangle; the player stands still) |
| L + d-pad left / right | L2 / R2: previous / next weapon on foot; look left / right in a vehicle (both: behind) |
| L + d-pad down / up | L3 / R3: crouch, horn / look behind, sub-mission |
| L pressed and let go on its own, in a vehicle | L1 |
| L tapped twice quickly, on foot | L1: the camera behind the player; held after the second tap, the player's stats stay up |
| R | R1: aim, handbrake |
| R + triangle / cross / square / circle, on foot with a gun | right stick up / down / left / right: the aim (starts slow for small corrections, full speed after 0.4 s); in first person the analog stick aims too, up as up (CPad::SniperModeLookUpDown and, for a passenger's drive-by, AimWeaponUpDown turn the left stick's up, minus, round: the aim reads up as plus), and a crouching player doesn't crawl with it there (PlayerControlDucked) |
| d-pad left / right, aiming with R (a gun, fists or a melee weapon) | switch the lock-on's target (L2 / R2, as on the PS2) |
| d-pad down, aiming with R (a gun, fists or a melee weapon) | crouch (L3) |
| d-pad up, aiming with R (a gun, fists or a melee weapon) | as always: aimed at a gang member, recruit him |
| L + square, on foot | look behind (R3, as on the PS2; no jump while L is held) |
| R + L, on foot with a gun | fire (held: automatic weapons keep firing); the only fire button while aiming |
| d-pad | the d-pad: conversations (yes / no), the group's orders, the radio |
| Circle, Cross, Square, Triangle | attack, sprint (accelerate), jump (brake), in and out of vehicles: as on the PS2 pad |
| Start, Select | as on the PS2 pad |

"With a gun" is a weapon aimed in third person: pistols, shotguns, SMGs, assault and country rifles, the minigun, and
the spray can and fire extinguisher. Not the sniper rifle, rocket launchers or camera (first person when aimed), melee
weapons, thrown ones or the flamethrower. `aim_buttons 0` in `psp_settings.txt` turns this off, with the aiming d-pad, L + square's look behind and the double tap (a single tap of L is then L1 on foot too) (R + the
face buttons and the d-pad are then themselves, R + L does nothing special, and L + square jumps). Without R, or without such a gun, the face buttons are themselves: the PS2's layout, Circle attacks, Cross sprints
(accelerates in a vehicle), Square jumps (brakes), Triangle gets in and out of vehicles. It's PC's default joypad
layout for a pad that isn't its one special adapter, which the PSP's pad is given. A face button still held when R is let go stays
quiet until it's let go, so letting go of the aim doesn't jump or get into a car.

In the menus the pad is plain (L is L1). The prompts show PlayStation buttons with sa_modern's pad glyphs
(`port/psp/assets/models/padbtns.txd`, which the converter adds; without it they show PC's names).

## psp_settings.txt

In `User Files`, written with its help at the first start (and again, with the values you had, when a new version
adds keys); restart the game after editing it. The defaults are for a steady 30 fps on a PSP-2000/3000. The PSP-1000's
are the ones its runs settled on: `draw_distance` 220, `min_draw_distance` 125, `lod_scale` 0.9, `ped_density` 0.5,
`car_density` 0.3, `shadows` 1, `particles` 1, `car_reflections` 0, `audio_rate` 22050, `spare_kb` 438, `fps_target`
30, `fps_counter` 1, `compact_vertices` 0, `rw_arena_kb` 32, `dead_body_limit` 12, `mip_bias` 0, `extra_memory` 1,
`hide_wires` 1, `music_buffer_kb` 48 (auto quality lowers the distance and the detail when it must):

`draw_distance`, `min_draw_distance` (auto quality's floor), `min_detail` (its floor for the model detail, 0.55, or 0.6 of `lod_scale` if higher; it was 0.6 of `lod_scale` alone, 0.42-0.44 on a PSP-1000 without the extra 4 MB, street props late), `lod_scale`, `ped_density`, `car_density`, `shadows` (0
off, 1 the ones under people and cars, 2 PC's real-time shadows), `particles`, `car_reflections`, `heat_haze`,
`colour_filter`, `near_clip`, `audio`, `music`, `spare_kb` (memory kept free when the streaming budget is worked out, on top of its reserve: 1170, 438 on the PSP-1000; more means more free memory and fewer models kept loaded. It was `sfx_cache_kb`, which only ever did this: the sound effects' memory is sized by the converted packs, 2.2 MB, and taken before the budget; an older file's value becomes the `spare_kb` it amounted to, 2/7 of it), `audio_rate` (44100 or 22050), `streaming_kb` (0: what's
left), `auto_quality`, `fps_target` (30 or 20), `fast_hud`, `show_fps` (timings in the log), `fps_counter`, `cpu_mhz`
(333, or 222 for the battery), `vsync`; and the optimisations below, each 1 (on) or 0: `compact_vertices`, `cutouts`,
`texture_sharing`, `vram_textures`, `skin_grouping`, `crowd_mode`, `far_bones`, `vfpu`, `lod_first`, `log` (below), and
`dead_body_limit` (12; 0 no limit); `gore` (2 arms and legs come off too and fly, 1 PC's heads only, 0 nothing; below); `death_anims` (1 a gun death's
animation from where the shot hit, below; 0 PC's); `far_ai`, `far_collision`, `far_freeze`, `camera_reuse`, `fx_budget`,
`car_occupants` (the busy-scene cuts, below); `hud_edges` (1: the HUD's corner pieces, the radar, trip skip and vital stats, the help box, the player's info, wanted stars, timers and counters, and the area, car and mission names, drawn at the 16:9 screen's edges at 4:3's shape, CSprite2d::AnchorHud moving them by the width the centred 4:3 HUD leaves at each side, about 59 pixels, and CFont taking the move into the text it buffers and clipping at the wide screen's edges; messages, subtitles, the crosshair, the scripts' text and the menus stay centred; 0 the 4:3 places); `prop_distance` (120 m: models the PC draws no further than this, lamp posts, bins, signs, fences, keep `lod_scale`'s detail when auto quality lowers it, BaseModelInfo.h's GetLodDistance; 0 off); `script_fast` and `fast_bones` (1 each: the scripts' short path and the bones in one go, below; 0 the old way); `blood_pools` (1 a dead ped's pool of blood, and the bloody
footprints from it, even with `shadows 0`, which skips every other ground decal; the PSP-1000's poly bunches are 96
then, not 48); `aim_buttons` (1: aiming with R + the face buttons, above); and `settings_version`, the file's own (a file written before it, or with version 1, has the old default `rw_arena_kb 1024` made 512 once, and is written again). On a PSP-2000/3000/Go/Street the
defaults have `ped_density` and `car_density` 0.5, `shadows` 1, `particles` 0 and `car_reflections` 0.

## Camera-relative drawing

The GE keeps a matrix's numbers as 24-bit floats (16 bits of mantissa), so a translation of 2500 (Grove Street)
moves in steps of 4 cm: a car, a character and the camera, moving each by their own steps, shook against the still
buildings. The GE's view matrix has no translation (`rwpsp_device.cpp`'s SetCameraMatrices), and every model matrix
goes to it with the camera's position taken off its translation on the CPU, in full floats (`rwPspSetModel`); the
immediate mode's world-space vertices (the sky, the shadows, the road marks) are made camera relative as they're
copied. `rwPspCamera.view` keeps the whole matrix for the CPU's clipper.

## The log, crashes and freezes

As reVC-psp's dca3-optimizations branch does it (`platform/main_psp.cpp`, `platform/pspcrash.cpp`, `crashprx/`):

- **`gta_sa_log.txt`** in the user folder (`User Files`, or the ISO's save folder). Every line has the seconds since
  the start. It has: the start (the build, the firmware, where the game runs from, the heap, every setting), the
  game's states (front end, loading, playing) with how long each took, missions (the script loaded, the title,
  passed, failed), cutscenes (loading time, memory, whether everything else had to go), interiors entered and left,
  the city the player is in (Los Santos, San Fierro, Las Venturas, the countryside), every 10 seconds of play three
  lines (the game's clock, where the player is, in which vehicle or with which weapon, health, wanted level, frame
  rate, draw distance, free memory; every pool's slots used; the models and textures loaded, their memory against the
  budget, the requests waiting, the most of the GE's display list a frame used, the least VRAM left), a warning when a
  pool is 90% full (SA crashes when one fills), a sound bank or sound bigger than its slot, the frame timings with `show_fps 1`, memory running short and what was let go of, the
  files the game looked for and didn't find, saves read and written, the textures moved into VRAM and shared, the
  sound and the GE's set-up, suspend and resume, HOME, the errors shown, and anything written to stdout or stderr.
  `log` in `psp_settings.txt`: 0 none, 1 (default) written every 2 seconds and at important moments, 2 every line at
  once (slower; for finding what led to a crash). A write takes the Memory Stick some 30 ms, so log 2's 10-second
  report, 18 lines written one by one, was a 550 ms stutter every 10 seconds: the report is now written as one block.
  The hitch lines give the time spent writing the log in that frame. The `time: frame` line's GE wait is split: the
  GE still drawing the last frame when the game had the next one ready, and the wait for the frame rate's vertical
  blank (`fps_target`); with the frames shown on time, late because the game's work wasn't done by their blank (the
  CPU's), or done but the GE still drawing (the GE's). Which of the two holds a busy scene back says what to make
  cheaper: the CPU's work (the second core, the Media Engine, could take some) or what the GE draws.
- **The crash catcher**: a small kernel module inside the EBOOT, loaded at the start. When the game crashes it writes
  the registers and the stack to `gta_sa_crash.txt` and shows them on the screen instead of freezing. The log's
  `code base` line says where the code was and which build it is; `port/psp/tools/crash2line.sh gta_sa_log.txt
  gta_sa gta_sa_crash.txt` turns the addresses into source files and lines with the ELF of the same build (the CI's
  `gta_sa-elf` artifact). A firmware that doesn't allow it (and PPSSPP) runs the game without; the log says so.
  Before that, a load or store at an address its size doesn't divide (PC's code reads packed data in place, which a
  PC allows; a real PSP's CPU raises an address error, and PPSSPP doesn't check) is done by the module a byte at a
  time and the game goes on; each place goes to the log as an `unaligned:` line with its ELF address, to be fixed in
  the code (the script's packed reads are: `SCRIPT_INT32_AT`, `ReadUInt16FromScript`).
- **The freeze watchdog**: when no frame has been shown for 3 seconds, the log gets a `FREEZE` line (the main
  thread's state, how long the GE has been drawing, whether it was inside the allocator, the models waiting to load,
  the allocations refused), again every 10 seconds while it lasts.

## How it works

`port/psp/`:

- `CMakeLists.txt`: every unit of `src/` but the platform units (`platform-units.cmake`), the game's third-party
  libraries, and the port's layers. `-G0 -O2 -ffast-math -fno-finite-math-only -fsingle-precision-constant`: the
  Allegrex FPU has no doubles, so the game's double constants would be software doubles; the game tests for NaN, so
  finite maths stays off. `malloc`, `sinf`, `cosf` and `sceGeListUpdateStallAddr` are wrapped (below).
- `platform/`: `main_psp.cpp` (the module, the clock, the log, `psp_settings.txt`, the memory guard: an allocation that
  fails lets go of streamed models and tries again; `sinf`/`cosf`'s large angles reduced first; auto quality: the draw
  distance and model detail follow the frame time, and come down too when models drawn in the last few seconds are
  thrown out for room, more than 4 a second, the view not fitting the streaming's memory; they don't go back up for
  30 s after that), `osw_psp.cpp` (PC's `osw.cpp`: WinMain's state machine, the
  DirectInput pad code, the registry on `settings.ini`), `window_psp.cpp` (the screen's one mode, HOME and suspend,
  the pad mapping above), `cdstream_psp.cpp` (the CD stream on `sceIo` in a thread above the game's, reopening an
  image the suspend closed; a real PSP allows a program only a few open files, where PC keeps its 9 sound packs and
  every IMG open, so an image is opened when it's read and at most 4 are kept open, and a file the PSP refuses to
  open anywhere in the game has them closed and is tried again: the log's `files:` line counts both), `paths_psp.cpp`, and the POSIX layer shared with sa_modern's Linux port.
- `renderer/`: RenderWare's device on the GE. `rwpsp_device.cpp` (the display list, the frame's flip, cameras, render
  states, Im2D), `rwpsp_raster.cpp` (rasters, the PSP's native textures, PC's read at run time when not converted,
  camera textures in VRAM), `rwpsp_pipes.cpp` (instancing, lighting, hardware skinning, CPU clipping, Im3D),
  `rwpsp_custompipes.cpp` with `pipes/` (PC's building, day/night building and car pipelines).
- `audio/`: `dsound_psp.cpp` (DirectSound's subset on a mixer feeding `sceAudio`'s SRC channel: PC's audio units run as
  they are), `mp3decoder_psp.cpp` (the streams' MP3 on the Media Engine through `sceMp3`).
- `common/sfxadpcm.h`: the ADPCM sound effects' codec, the game's and the converter's.
- `platform/pspopt.cpp`: the permanent textures moved into VRAM, the ADPCM packs' detection.
- `tools/pspconv/`: the converter (`conv.cpp` the steps, `txdconv.cpp` the textures, `audioconv.cpp` the sound,
  `imgarchive.cpp` the IMG archives, `isowrite.cpp` and `deflate.cpp` the ISO and CSO, `fsutil.cpp` the files;
  `pspconv.cpp` the command line, `gui.cpp` the window).

### reVC-psp's ideas used here

From its librw PSP backend and `skel/psp/`, where they fit SA's code:

- the display list written through the CPU's cache, written back only up to the GE's stall address (several times
  faster than `sceGu`'s uncached writes);
- the GE's state kept in step with the device's record of it: a texture without pixels turned texturing off behind
  that record, and the next textures drawn stayed untextured. It's drawn untextured through the record now (and
  logged);
- a texture the game draws itself (the road signs' lines of letters, 8888) is blended by its alpha, read when it's
  unlocked, as D3D9's driver blends a texture of an alpha format: up close (alpha 255, not fading) the signs drew
  their letters' white without its alpha, white boards;
- `fast_hud`'s replayed frames set Render2dStuff's render states (no depth, vertex alpha, ordinary alpha blending, no
  fog, no culling) as its live frames do: what followed the replay (the frame rate counter, the area name, the
  fades) drew with the 3D's last states, with `particles` on the effects' additive blending, and the text was white
  blocks (the font is white all over, its letters only in its alpha) with the screen flashing;
- the frame's flip at the next frame's start, so the game's logic runs while the GE draws; the frame rate's target
  kept by the vertical blank count. In a vertical blank (or with `vsync` 0) the switch is made at once; a late frame
  (vsync on, between blanks) switches at the next blank, and until then the GE is held off the old buffer, which is
  still being shown (the stall address isn't moved; the CPU goes on building the list). It drew straight into it,
  and a real PSP showed the new frame's beginnings in bands across the screen; PPSSPP shows whole frames;
- rasters in the GE's formats: 4- and 8-bit palettes, swizzled, made offline by the converter, the world's textures
  shrunk to 128 pixels;
- models in the GE's vertex layout (bytes for normals), made once at the first draw;
- hardware skinning in batches of at most 8 bones;
- CPU clipping of what the GE would drop (a corner behind the camera or outside its 4096-pixel drawing area): the
  holes in the ground near the camera (the cut pieces drawn in blocks as each fills: one block of 512 vertices
  dropped a mesh's cut triangles past the first 17 or so, a big piece of pavement beside a low camera missing);
- the material and light maths on the GE (its `setMaterialLighting`);
- the memory guard, the streaming budget from the free heap, `sinf`/`cosf`'s range reduction, the frame profiler,
  auto quality, `psp_settings.txt`, the PSP-1000 build with smaller budgets;
- the streams as MP3 on the Media Engine, from a converter that makes the PC data the PSP's;
- the VCS-style controls with L as the modifier.

Taken since (see [Optimisations by where they came from](#optimisations-by-where-they-came-from)): its baked display
lists, its half-rate HUD (`fast_hud`), its 8x8 grids for big models (clipping and collision), its memory guard, ANPV
animations, the cheat menu and the gore branch's flying limbs. Not taken: the big ground polygons' split into smaller
ones (the grid groups a model's triangles by cell; none are cut up ahead of time), the XMB save dialog.

### From reVC-psp's dca3-optimizations branch (and dca3)

[darkpigeon/reVC-psp's dca3-optimizations branch](https://github.com/darkpigeon/reVC-psp/tree/dca3-optimizations)
brought optimisations from [dca3](https://github.com/Bruceleeto/dca3-game) (GTA III and VC on the Dreamcast, another
small-memory machine) to the PSP. Those that fit SA's code:

- **16-bit vertices** (`rwpsp_pipes.cpp`, ChooseCompact; its 8310df8): models without normals (SA's prelit world:
  buildings, roads, LODs) keep positions as 16-bit steps from their centre (within 64 m) and UVs as 16-bit fractions
  of their range (within 16): the GE reads them itself, the world matrix and the texture scale turn them back. A
  textured prelit vertex is 16 bytes instead of 24: a third less memory and GE reading. The clipper decodes and
  interpolates them.
- **Cutouts** (`rwpsp_device.cpp`; its 7a03f12): a texture whose alpha is only 0 or 255 (trees, fences, bushes, the
  converter marks them) drawn with normal blending and no vertex alpha is drawn with the alpha test and no blending:
  the GE skips reading the frame buffer, and they don't need sorting against each other.
- **Texture sharing** (`rwpsp_raster.cpp`; its 7e5c04b): identical textures in several dictionaries (hashed, then
  compared byte for byte) are kept once and counted; a write gives a raster its own copy first. The log says how much
  it saved.
- **The permanent textures in VRAM** (`platform/pspopt.cpp`; its a56b272): the fonts', HUD's and particles'
  dictionaries are moved into the VRAM the frame buffers leave free, once the game has loaded them.
- **Bone-grouped skinning** (SkinOrderTriangles; its 8c93420): a character's triangles go into the GE's 8-bone
  batches grouped by the bones they use, not in the file's order: fewer batches and matrix uploads.
- **The memory guard lets LOD models go first** (`CStreaming::PspRemoveLeastUsedLod`; its 2212772).
- **Crowd mode** (`Entity.cpp`, `AnimBlendUpdate.cpp`, `AnimBlendNode.cpp`; its 73bf788, 21ace34, 01b8b49,
  5cbbdab): far or crowded peds are posed every 2nd or 4th frame (with more than 16 peds every 2nd within 10 m, every
  4th beyond; otherwise every 2nd past 30 m and every 4th past 60 m, spread by their random seed). On the frames
  between, their animations' clocks and keyframes advance and the root's movement is extracted as always; the last
  pose's bone matrices are moved with the ped, so bone positions (weapons in hands, heads) stay right. Never the
  player; a ped that is looking or aiming only past 20 m, and then posed at least every 2nd frame (its IK of the
  frames between goes into keyframes the next full update writes again). A ped is moved once a frame, however many
  times its matrices are asked for that frame (the IK chains ask before CPed::PreRender).
- **Far bones** (`far_bones`; `Entity.cpp`, `AnimBlendUpdate.cpp`; the port's own): past 30 m a ped's 12 small bones
  (fingers, toes, jaw, brows, belly, breasts) only advance their animations' clocks, and are interpolated on one frame
  in eight; they keep their last local pose and move with their parents, whose matrices are worked out as always.
- **Lean skinning** (`rwpsp_pipes.cpp`'s SkinBone; the port's own): a character's bone matrices are worked out for the
  GE as its batches first use them, one product each (bone-from-skin times the bone), in the GE's layout; SA's peds'
  bones are in world space, so the GE's model matrix is the identity for them. It was every bone's two products into
  RenderWare's matrix cache (the second taking the model's matrix back out), then each batch converting its bones.
- **The vector unit** (`vfpu`; `platform/pspvfpu.cpp`; the port's own): RenderWare's matrix product (each bone's matrix
  in RpHAnimHierarchyUpdateMatrices, the frames' LTMs, the lean skinning's bones) and the two sines of the animations'
  quaternion interpolation (CQuaternion::Slerp) on the VFPU, after pspsdk's gumMultMatrix. At startup each is checked
  against the C routine on test values and timed; one that disagrees or isn't faster stays off (`vfpu:` in the log).
- **A dead body limit** (`Population.cpp`; its 3b64a52, d955da4): past `dead_body_limit`, an off-screen body is
  removed, else the longest dead fades out.
- **Limbs come off** (`gore`, after darkpigeon's reVC-psp gore branch, III's flying limbs): PC already picks an arm or a
  leg for a killing shot from a Desert Eagle, shotgun, rifle or minigun, or an explosion (CEventDamage::
  ComputeBodyPartToRemove), but CPed keeps only that part (m_nLimbRemoveIndex) and draws only a lost head. With
  `gore 2` (the default) the parts gone are kept in CPed's padding byte at 0x755 (m_pspLostParts; the layout doesn't
  change) and their bones shrunk to nothing in PreRenderAfterTest, blood comes from the shoulder or hip while the ped
  dies, and a lost head stays lost when a limb comes off after it. The arm or leg flies off (CPed::
  SpawnFlyingComponent, empty in SA): another instance of the ped's model, every bone shrunk but the limb's, posed
  from the piece in CObject::Render; a temporary object with III's body part collision (MODELID_BODYPART_1/2, still in
  SA), 15 s, at most 8, outdoors and within 40 m of the camera, not the player's. It touches only the ground and
  buildings (CPhysical's sector lists). `gore 1` is PC's, `gore 0` no part comes off (CLocalisation::ShootLimbs).
  PC's guns only take a part off on an instant kill, and a gun's instant kill is only ever a head shot
  (ComputeWillForceDeath), so its arms and legs only came off in explosions: with `gore 2` any killing shot from those
  guns takes off the arm or leg it hit (CEventDamage::ProcessDamage). The log has a `gore:` line for the first 20.
- **Deaths by where the shot hit** (`death_anims`, CEventDamage::ComputeDeathAnim): III and VC had a death animation
  for each arm and leg; SA's ped.ifp has none, and its table points all four KO directions at KO_shot_front, so a gun
  death never looked at the hit. With `death_anims 1` it picks from ped.ifp's own: the head KO_shot_face, the stomach
  KO_shot_stom (until now only a melee kill's and a fight's), the left or right arm KO_spin_L or _R, the left or right
  leg KD_left or _right (explosions', heavy guns' and cars' until now); the chest keeps PC's choice.
- **4-bit ADPCM sound effects** (`port/psp/common/sfxadpcm.h`, `AEPCBankLoader.cpp`, `AEStaticChannel_PC.cpp`; its
  d7460e3, c6de0b9, 20a688e): the converter's packs; the banks stay compressed in memory and are decoded where SA
  copies a sound into a channel's buffer (any sample is one 128-sample block away).
- **Running from an ISO or CSO** (`paths_psp.cpp`; its 426d1e0): the data from `disc0:/PSP_GAME/USRDIR` (the paths
  upper-cased for the disc's file system: `sceIoOpen`, `sceIoGetstat`, `sceIoDopen` and `sceIoChdir` wrapped), the
  user files in a save folder of the game's own; the converter's ISO and CSO writer.

Not taken: its pre-instanced models and pre-compressed animations and collision (VC's formats; SA's PC animations and
collision are compressed already, and SA's models are instanced at the first draw), the source geometry freed after
instancing (SA's day/night prelighting and breakable objects read it), main.scm's crowd patches (VC's missions).

## Memory

- **The streaming's own area** (`platform/streamarena.cpp`, `stream_arena_kb`): on the PSP-1000 the streamed models,
  textures, collision, animations and scripts are allocated from one block taken from the heap when stream.ini is
  read (what's free then less 3.5 MB, 4 MB with the sound on), the rest of the game from the heap; either overflows into the other when it's
  full. From one heap, the dropped models' blocks were left as gaps between the game's long-lived data and the heap
  was cut into pieces (4.9 MB free, the largest piece 105 KB, after the first cutscene; the next one's 171 KB
  refused). The memory upkeep follows what's free in the area. The log's `streaming area:` line every 10 s gives its
  room and what spilled either way. `stream_arena_kb -1` turns it off; a size in KB sets it (the other build has none
  unless it's set).
- **Half-rate sound effects** (the converter's PSP-1000 default, `--sfx-rate half`, a checkbox in the window): each
  sound above 16 kHz at half its rate (two samples averaged; its frequency and loop start halved in the bank's
  header), so the bank slots in BANKSLOT.DAT take about half (2213 KB -> about 1.1 MB), and so does the buffer each
  sound effect playing gets. The game reads the rate from the header: nothing changes in it.
- **The PSP-1000's music buffers** (`AEStreamingChannel.h`): each half of the stream's buffer is 0.5 s at 48 kHz
  (PC's 2 s), so the buffer and the read buffer take 288 KB instead of 1152; the stream thread refills every 5 ms.
- **Overhead wires hidden** (`hide_wires`, the PSP-1000's default 1, the other's 0; the street-clutter idea of the
  Nintendo DS port of SA, kept to what hangs overhead): the models named like SA's wires and cables (*wire*, cables*,
  *powercable*, *tellines*, *teline*: telegraph and power lines in all three cities and the countryside, 185 models
  and their LODs) are noted as the IDEs load, and their objects placed hidden, so they're neither streamed in nor
  drawn. Barbed wire fences, cable rolls and cable boxes don't count; the poles, pylons, bins, bags and the rest of
  the street stay. `hide_wires 0` draws them as PC.
- **Sound effects decoded as they're mixed** (`sfx_mixer_decode`, 1 by default; with the converter's 4-bit packs): a
  playing sound's buffer (dsound_psp.cpp's PspCreateAdpcmBuffer) keeps its ADPCM, a quarter of the 16-bit copy each
  playing sound had from the heap, and the mixer decodes the 128-sample blocks it reaches (two kept). A looped sound
  goes back to its loop start inside the mixer, where the static channel made several copies of its loop (24 KB at
  least) and refilled them. `sfx_mixer_decode 0` brings the 16-bit copies back.
- **Fixed memory:** the JPEG writer and reader's buffer is 16 KB (PC's 200 KB; it's filled and emptied a piece at a
  time), 184 KB back to the heap. The log's "model infos" lines at the start of play give each model info store's
  use, to size them to what the game's IDEs fill. On the PSP-1000, TempVertexBuffer's 3D half is 1024 vertices
  (PC's 2048; its users flush on the name, the glass's three parts are halves and quarters of it): 36 KB. The static
  shadows' polygon bunches come from the heap at the start, all 360 with `shadows` 1 or 2, 48 with `shadows` 0 (only
  oil is stored then): 31 KB.
- **Smaller program** (`GTASA_PSP_SIZE`, the PSP-1000's default ON): the code that isn't the frame's hot path (the
  tasks, the scripts' commands and the rest of Control, the menus, events, interiors, saving, clothes, text, weapons,
  objects, the game's sound entities, the third-party libraries) is compiled with -Os, and the functions and data
  nothing reaches are left out of the link (-ffunction-sections, -fdata-sections, --gc-sections). pspsdk's
  linkfile.prx doesn't KEEP the module's export and stub tables, so the build links with a copy that does
  (linkfile_gc.prx in the build directory; without it the PSP can't start the module). The PSP-1000's code and constants went
  from 5.4 MB to 4.4 MB: 1.1 MB more heap with the data dropped, the streaming's area takes it. What every ped runs
  each frame stays at -O2 (Task.cpp, TaskManager, TaskBasic, TaskGoTo, TaskCollisionResponse, EventGroup): 28 KB.
- **Collision's triangle planes**: kept for up to 64 models in 192 KB on the PSP-1000 (96 in 640 KB on the full
  build), the least recently tested let go of first, the 4 most recent always kept. It was a fixed 20 models, made
  again (a malloc, each triangle's plane, the grid) whenever more were tested in a frame. The PSP-1000 built a model's
  8x8 grid only with 2.5 MB of heap free, never the case in play, so each test went through every triangle; now with
  640 KB. The heartbeat's `collision planes:` line gives what's kept and how many were made in the last 10 s.
- **What holds the streaming's area** (`streaming area holds`, every 10 s): its used blocks by whose they are (no
  streaming load's; a loaded model's; a model's that has gone, which should be none) with how many of each are small
  and alone between free pieces, and the free pieces by size. A PSP-1000's log without the extra memory had 2.3 MB
  free in 1768 pieces, the largest 59 KB. Each load's pieces cut one after another from one block of their own did
  worse in a simulation of the area (10% of loads finding no room became 11-15%), so this is to find what's pinning it
  first. The next log found it: 700-750 KB in 1600-2000 blocks of models long gone, mostly TXDs, 300-400 of them
  alone between free pieces. A shared texture's levels (texture_sharing) stay where the first TXD's load put them,
  among that TXD's pieces, after it goes; now they're copied to a block of their own at the area's top when it goes
  (rwpsp_raster.cpp's ShareRehome), every raster sharing them, the texture cache and the baked lists told. The line
  names the gone models holding the most, and counts the shared and the moved textures. With `streaming by kind`, every
  30 s, its cost logged (3-8 ms). The one after: 241 textures moved, but gone models' blocks still 660 KB, the most
  33-36 KB each of TXDs and a vehicle: RenderWare's free lists' blocks (128 rasters or textures, 256 materials...),
  grown in whichever load needed one more and kept while any entry in them lives. From the heap (the next log) they
  emptied the area's gone models' blocks (660 -> 35-156 KB, its largest free piece 14 KB -> 120-218 KB) but took 0.5-1.5
  MB of the heap, down to 316 KB free and a largest piece of 48 KB: they're now the area's again, no load's, carved
  from the top end of the highest free piece that fits, with the small blocks (bamemory.c, pspArenaLongLived); and a moved texture's entry moves
  with it, both untagged even when its TXD went during another load.
- **What fills the streaming's budget**: the heartbeat's `streaming by kind` line splits what's loaded into world models,
  LODs, vehicles, peds, weapons, textures (with what went to VRAM), collision, IPLs, paths, animations, car recordings
  and scripts, in KB and how many of each, counted as the budget counts them; `streaming's largest` names the four
  biggest loaded files (a model's index, a TXD's, ...). `compact_vertices` matters only for models not made by the
  converter: its models are already 16-bit wherever they can be, whatever the setting says.
- **What the program carried and didn't use** (from the link map and the symbol sizes; the PSP-1000's program went
  from 7.9 MB to 7.5 MB, 479 KB more heap, the full build's 202 KB):
  - libvorbis and libogg, 222 KB of the PSP-1000's code and tables (their encoder's with them), for the tracks the
    converter couldn't make MP3s of: the PSP-1000 build leaves them out, an Ogg track there is silent (logged), as a
    damaged track on PC. The full build keeps them.
  - libstdc++'s demangler, 55 KB: its default terminate handler names the exception, demangled. The game throws
    nothing (-fno-exceptions); main_psp.cpp's handler aborts, which the crash catcher reports. Both builds.
  - The gallery's JPEG encoder (libjpeg, 30 KB, and its 16 KB buffer): the PSP-1000 build saves no photos to
    `User Files\Gallery` (the camera works as before). The full build saves them.
  - CStreamingInfo in 16 bytes in place of 20 (a position is 24 bits of sectors, the image 5 bits, the status 3,
    the size the image directory's 16): 104 KB over its 26316 entries. Both builds.
  - The log's buffer (16 KB) and the streaming's reload record (26 KB, only the log uses it) are on the heap when
    there is a log: with `log` 0, 42 KB back.
- **Music buffer** (`music_buffer_kb`, the PSP-1000's default 48, the other's 384 as PC): the music stream's two
  halves and its read buffer, each this size (the PSP-1000's were 96 KB: 144 KB back). A quarter of a second a half at
  48 kHz; the stream thread refills a half every 5 ms of need, so a bigger one only helps if the radio stutters while
  the Memory Stick is busy. That assumed the stream thread ran when it needed to: it was a pthread at the default
  priority (0x3c), below the game's main thread (0x20), and ran only when the main thread waited; at 15-20 fps a half
  played out before the other was refilled, the buffer went round, and the radio repeated short pieces. The stream
  thread now runs at 0x1e (it sleeps 5 ms a turn; the Media Engine decodes the MP3s), and a refill that came after
  the buffer went round is logged ("music: the stream's buffer refilled ... late").
- **Fewer animation keyframes** (the converter): ped.ifp and the images' animations leave out the keyframes the
  game's own slerp and lerp between the kept ones bring back within a quarter of a degree and half a millimetre (the first and
  last stay, so the lengths and end poses are the same; ANPV keeps each key's time, so the game needs nothing new).
  The converter's report gives the share kept. Older converted files keep their keyframes until converted again.
- **Animation translations in 2048ths of a metre** (ANPV's ABS_DELTA_FINE_TRANS, the converter and the game's own
  encoding of unconverted files): the first ANPV kept translations in 128ths (truncated) and their changes in 127ths,
  8 mm steps, and the face's bones (the jaw, the lips, the brows), which move a few millimetres, jumped and sat off
  their places in cutscenes. Now rounded 2048ths (under 0.25 mm off), an int16 change past 6 cm, floats past 15.9 m.
  Files converted before keep the old steps (the flag isn't set) until converted again; the log's "ANPV" line counts
  the bones still in them.
- **The streaming area's best fit** (streamarena.cpp's AllocLocked): an allocation over 8 KB takes the smallest free
  block that fits (the first that fitted was the last freed, a large piece as often as not), and a smaller one the
  highest block that fits, so the small pieces gather at the area's top end. In a simulation (models of one large
  piece and a few small ones, loaded and let go of at random, the area 90% full) the allocations finding no room fell
  by 42% and the largest free piece grew by a quarter. A model's small pieces (its frames, atomics and materials, a small texture) were cut out
  of whatever large piece was freed last and stayed in its middle when the rest of the model went: a PSP-1000's log
  after 8 minutes of driving had 650-3000 KB free in the area with the largest piece 24-65 KB, and loads spilling
  into the heap with 345 KB free there. The `streaming area:` line counts the free pieces and those of 64 KB or more.
- **Joining the streaming area's pieces** (streamarena.cpp's pspArenaFindWindow, CStreaming::PspMakeContiguousRoom):
  each block of the area is tagged with the model it was loaded for. After a quarter of an hour the area was in
  pieces, 2-4 MB free with the largest 40-60 KB, and the memory upkeep let go of the least used models every 10 s
  (and the guard on each load that didn't fit), the ones in view among them: those seldom joined any pieces, so the
  buildings around a player standing still went and came back, and some kept their far-away models. Now the cheapest
  run of neighbouring blocks that adds up to the room asked for is found, free or of models nothing uses (no entity's
  object, no model's textures, not the mission's), the ones drawn lately left for last, and only those go. The log's
  "streaming area" line counts them.
- **Stutters**: a load that doesn't fit in the streaming's area gets the joining of its pieces, then 4 of the memory
  guard's tries (up to 32 unused models), then the heap; the guard's last stages (every street's object let go, the
  emergency reserve), which walked every building and gave the area nothing, are the heap's only. A frame of over
  100 ms in play gets a "hitch:" line in the log (at most 20 in 10 s): its time's parts, the streaming's loads and
  removals in it, its waits for loading with the code that asked (crash2line.sh) and the model, the models made for
  the GE, the memory upkeep's time and the allocations refused.
- **Making room without rescanning**: with the budget full, making room for one model called
  DeleteLeastUsedEntityRwObject 20-40 times, each walking the ~2000 entities with objects from the end again: the
  log's hitch lines showed 100-370 ms frames all in the streaming. Each of its passes now goes on from where the last
  call stopped for the rest of the frame (RemoveEntity moves the place off a link that goes).
- **The farthest model searched once**: RemoveLeastUsedModel's second pass searched all the loaded models for the
  farthest again for each model left in its list: with every model in use, 160,000 steps a call, and making room
  for one 260 KB model called it 30-40 times (500-800 ms stutters while driving). The search is done once a call. The
  hitch lines give the time making room, in RemoveModel, in entities' DeleteRwObject and in making what was read.
- **Mipmaps** (`mip_bias`, default -1): the GE picks a texture's mipmap level for a whole triangle, so a strip of
  pavement or wall seen edge-on from near to far took its smallest level for all of it (the converted 64x64
  textures' 8x8, near enough one colour), as if its texture were missing at some camera angles. Levels under 16
  texels are no longer used, and the level is biased one sharper. That still left big ground triangles flat (Grove
  Street's lawn and pavement, one brown from under the camera to the houses): `mip_mode` 1 (the default) has the GE
  pick the level for each pixel from its distance (its slope mode: log2(w x `mip_slope`) + `mip_bias`; `mip_slope`
  0.05 keeps the full texture to 20 m, half size to 40 m), as PSP games draw their ground. `mip_mode` 0 is the
  triangle's level as before.
- **LOD groups' children kept**: a LOD group shows its children only when every one near enough has its model;
  until then they're hidden behind the LOD, so they weren't marked seen, and with the budget full the children
  already loaded were the first models let go for the others: some groups kept their LODs however near. A child in
  the LOD render list now counts as seen. The log's "lods:" line counts the LODs kept by a child with no model.
- **The 85 m LOD cap by the entity's own distance**: the PSP-1000's cap on a LOD'd entity's distance (85 m) was
  checked against the LOD's centre, as the game measures it, so a long road or a big building whose LOD's centre
  was over 85 m away kept its LOD with the camera on it. Within 60 m of its own bounds an entity has PC's distance.
- **A LOD'd entity measured from its own bounds too**: the game measures a model with a LOD from its LOD's centre,
  and with `lod_scale` under PC's (0.7) a big piece of ground or road was out of its range with the camera on top of
  it: its LOD's flat, blurred ground was drawn under the player. Its distance is the nearer of the LOD's and the
  camera's to its own bounds (both builds).
- **Screenshots**: L + R + SELECT saves the next frame shown to User Files/shotNNN.bmp (480x272, the frame buffer's
  565 as 24-bit), for comparing a real PSP's picture with PPSSPP's. It's taken when the buttons are let go, and not
  with DOWN pressed as well (the cheat menu's).
- **A cheat menu** (`cheatmenu_psp.cpp`, after darkpigeon's reVC-psp `pspcheats.cpp`): L + R + SELECT + DOWN in play
  opens and closes it; up/down choose, left/right change the weapon set or vehicle (L / R: 10 vehicles), cross
  applies, circle or triangle closes. Health and armour, clear the wanted level, SA's three weapon sets, a vehicle
  (119: cars, bikes, helicopters, planes but the two biggest, boats; named from the game's text, delivered by
  CCheat::VehicleCheat, in front of the vehicle when the player is in one), $250000, a jetpack, a parachute. Each
  marks the game as cheated, as a typed cheat does. While it's open, and until what was held when it closed is let
  go, the game gets no buttons; drawn after the HUD each frame (outside fast_hud's replay).
- **Tracks with the sound off** (`audio 0`): a cutscene's or beat track's preload is ready at once and ends when it's
  played, and a track the stream couldn't open (music 0, a missing pack) counts as ready and then over. The intro's
  script waits for its beat track to load after the second cutscene (GET_BEAT_TRACK_STATUS while loading), and with the
  sound off it waited for good behind a faded-out screen.
- The log's 10-second lines name the running mission script's place, wait and the screen's fade, and its last 32
  commands with their first argument, to find what a stuck mission waits on.
- The log's Init2 has memory steps for each of its parts (the paths, the first vehicles and peds, ped.ifp, the
  radar, the scripts...).
- **Sound effect cache** (`sfx_cache_kb`, the PSP-1000's default -1 = 384 KB; the full build's whole banks; from the
  Nintendo DS port of SA, jans-gtasands): the bank slots get only their banks' headers, and each sound is read from
  its pack into a 384 KB ring (port/psp/platform/sfxcache.cpp) the first time it's played, in place of the whole
  slots' 1.1-2.2 MB. The oldest sounds go first, and a sound played again from the ring's older half is moved to the
  front, so footsteps, guns and engines stay. A play that misses waits for its read (one per frame on the sound
  banks' CD stream channel) and shows the sound manager 0 ms meanwhile; it's given up after 0.4 s (a loop 2 s). A
  lone sound (speech, the scripts') is read into the ring when it's loaded, as SA reads it into its slot. The static
  channels decode a sound into their own buffer at once, and a loop's later refill is copied from the buffer's own
  first copy of the loop, so nothing holds the ring's bytes after a sound starts. The log's "sound cache:" line every
  10 s gives its use, hits, reads, drops and the waits. A sound bigger than the ring isn't played (the log says; the
  loading tune's halves are, so `loading_music 1` wants `sfx_cache_kb 0`).
- **Driving lookahead** (`drive_lookahead`, on by default; from the Nintendo DS port of SA, jans-gtasands): in a
  vehicle at 10 m/s or more, every 4th frame CStreaming::Update asks for the models round the point 0.6 s ahead (35 m
  at most) too, after the camera's, unless the streaming is very busy.
- **The PSP's volatile 4 MB** (`extra_memory`, the PSP-1000's default 1): the memory partition the system borrows
  to sleep (0x08400000) is locked at stream.ini time and added to the streaming's area as a second region; the PSP's
  sleep is held off while the game runs (scePowerLock, as DaedalusX64 does: the system waits for the unlock to
  sleep), so the power switch does nothing and the game is left from the HOME menu. `extra_memory 0` gives it back.
  The rest of the heap keeps its share either way; only the streaming's area shrinks, from 10.7 MB to about 7. The
  PSP-1000 then draws less far and with less detail for that run (the draw distance and `lod_scale` times the square
  root of the area's share of 10.7 MB, about 0.81: 260 m and 0.9 become 210 m and 0.73; logged on the "streaming
  area" line), since the logs had the 10.7 MB area 99% full at the full settings.
  The nearest PSP thing to the GameCube port of VC's ARAM (gamecube-reVC).
- **Recently drawn or asked-for models kept** (`CStreaming::PspMarkSeen`, `PspMarkRequested` in RequestModel and
  ConvertBufferToObject): a model drawn, asked for or loaded in the last 5 seconds, and a drawn model's texture
  dictionary, are dropped for room only when nothing older is left; then the farthest it was drawn goes first, a
  detail model before a LOD (gamecube-reVC's eviction). The stamps count frames (5 s at 30 fps), not the game's
  time, which stands still through a long load and then jumps (RemoveLeastUsedModel, PspRemoveLeastUsedLod and
  DeleteLeastUsedEntityRwObject look twice). The stamp sits in CStreamingInfo's padding.
- **No loading pictures** (`loading_pictures 0`, the default): PC keeps `loadscs.txd`'s pictures (about 1 MB on the
  PSP) from the start to the end, so they were still held when the streaming's budget is worked out while the game
  loads. Only the title is kept, for the start, and let go of as the game starts loading; the loading screens are
  black with their bar. `loading_pictures 1` brings PC's back. The loading tune is off too (`loading_music 0`; 1 brings it back): it costs
  no memory (it plays from the sound banks' fixed slots), but its two halves aren't read from the Memory Stick.
- **No replays** (`Control/replay.cpp`): PC's replay (F1-F3: the last 30 seconds recorded and played back, saved to
  `replay.rep`) is gone on the PSP. CReplay::Update, the triggers and the recording of deleted cars and peds return
  at once, and the eight 100,000-byte buffers are four bytes each: 781 KB of fixed memory back.
- **A smaller RenderWare arena** (`rw_arena_kb`, 512; `skeleton/skeleton.cpp`, `plcore/baresour.c`): PC's
  RwEngineInit reserves a 4 MB resource arena for its D3D instance data. The PSP's renderer keeps only each
  instance's header there (its vertices, indices and meshes are in the heap), so 512 KB (a drive through Los Santos
  used at most 57 KB), and the 3.5 MB go to the streaming budget (worked out from the heap left). The log's `RenderWare arena` line, every 10 seconds, has the
  instances' bytes and their most, the arena's blocks and largest free one, and the instances freed for room (each
  made again when next drawn); a warning past 90%.
- **The memory breakdown in the log** (the first step of splitting the map into areas, below): the program's own
  memory (code, data, fixed arrays); `memory step` lines through the game's initialisation, each with what the heap
  grew by (the pools, the model infos, the paths, DEFAULT.DAT, GTA.DAT, Init2, the start script, Init3...); each map
  file's buildings and dummies; each .dat's heap by kind of line (textures, image lists, collision files, models,
  model types, map instances); the pools' memory at the start of play (slots, their size, how many used); and, every
  10 seconds, each pool's most used since play started and the streaming's churn (loads, removals, what came back
  within 20 seconds, the entities' models let go for room, the waits for loading), and the least free memory in
  those 10 seconds and since play started (read every 2nd frame, the reading's cost logged) with the largest free
  block: how big the streaming budget can be with the cutscenes' and missions' room left.
  Measured over Ryder and Tagging up Turf (cutscenes included), the least free in play was 11.8 MB with the
  streaming churning at its budget, so the full build's budget is the free heap less 10 MB (was 12 MB) and the rest
  as before: about 2 MB more for streaming. The collision pool has 10650 slots (PC's 10150 were 9983 full).
- **A full pool skips, not crashes**: a pool's operator new returns NULL when it's full (CPool::New, logged), and the
  map loader skips that building or dummy, but GCC ran the constructor on the NULL before the check (a crash writing
  to address 0 in LoadObjectInstance, with the PSP-1000's 12200 buildings full). The game is built with
  `-fcheck-new`, so a NULL from operator new skips the constructor everywhere. The PSP-1000's building pool is back
  to PC's 13000: an interior's pieces come in on top of the city's (10036 in Los Santos, and Intro 2's burger shop
  filled the 12200).

The area split this measures for: SA keeps every map file's buildings (the low detail ones of the whole state, and
the few only the text map files have) loaded all the time; the detailed buildings, collision and paths are already
loaded by area. With the PSP's draw distance at 300 m, the far ones are never seen. The plan: the converter sorts the
text map files' instances into areas (Los Santos, Red County, San Fierro, Flint County, Whetstone, Las Venturas,
Tierra Robada, Bone County, the lakes and the bridges, by `info.zon` and `map.zon`'s boxes), rewrites the stream map
files' links to their low detail buildings, and the game streams each area's file by its boxes plus the draw
distance, as CIplStore streams the detailed ones; the scripts' building swaps and hidden buildings are put back when
an area comes in, the saves find them by area and place, and the pools are cut to the measured most.

## Optimisations by where they came from

Everything the port does to fit SA in a PSP's memory and run it at speed, by the project its idea or code came from.
Most have their own entry above, linked by name; the ones with no entry are described here. Settings are in
`psp_settings.txt`; "the PSP-1000" means the `GTASA_PSP_LITE` build.

### reVC-psp (the PSP port of VC)

[PSPNATIVEPORTS/reVC-psp](https://github.com/PSPNATIVEPORTS/reVC-psp) and darkpigeon's fork. Its librw PSP backend
and `skel/psp/` are the model for the renderer and the platform layer:

- **The GE's display list** written through the CPU's cache, the frame's flip at the next frame's start, and
  **direct GE submission** (`rwpsp_device.cpp`, its pspdevice.cpp's drawArray/kickGE): a draw goes straight into the
  list with its matrices, the stall address moved every 16 draws; lights and material state cached, sent only when
  they change. Each atomic's setup (matrices, lights, the pipeline's choices) done once, not per mesh.
- **Textures and models in the GE's formats**, made offline by the converter (palettes, swizzling, 128-pixel world
  textures; bytes for normals), and **hardware skinning** in 8-bone batches.
- **CPU clipping** of what the GE would drop, with **an 8x8 grid per big world model** (its buildChunks; a rigid
  model of 48 triangles or more and 10 m across, built the first time it crosses the near plane or the guard band):
  cells out of view are skipped by their boxes, cells wholly in view go to the GE as they are in merged runs, and
  only the one or two cells round the camera have their vertices tested; each atomic's vertex tests are cached for
  its next mesh (its clipCache and cellTest). The cut pieces are drawn in blocks as each fills.
- **Baked display lists** (its bakePool; `rwpsp_device.cpp`, `rwpsp_pipes.cpp`): a static building's GE commands
  (up to 4 per instance: lighting and fog contexts) are recorded once and played back with a GE CALL each frame. Only
  the building pipelines' meshes without an environment map pass; the pool is made lazily, at the first bake.
- **The half-rate HUD** (`fast_hud`, its overlayBegin/End/Replay): the radar, the HUD and the text are built every
  other frame and their GE list replayed between, moved to where the frame's list is; live every frame when aiming,
  in a scope or first-person camera, in a shop's or garage's menu, or paused. The 3D markers placed from CHud::Draw
  are still placed on the replayed frames, and the replayed frames set the 2D render states.
- **The memory guard** (its PSP_LITE guard, followFreeMemory, memoryMaintenance, pspLetStreetsGo, emergencyReserve;
  `main_psp.cpp`, `streaming.cpp`): the streaming budget follows the free heap; a refused allocation lets streamed
  models go and tries again, in stages, the last letting go of the models the street buildings hold
  (PspLetStreetsGo) and then a 512 KB block kept for that. Mission and cutscene models are kept; a new game or a
  load starts with the streamed models all gone (an unfragmented heap).
- **ANPV animations** (from reVC-psp and dca3; the converter's `ifpconv.cpp`, `AnimBlendSequence.cpp`): every
  animation's rotations kept as spherical-quaternion deltas, in memory as on disk (a 512-entry table turns them back),
  with fewer keyframes and fine translations ([above](#memory)); CAnimBlendPlayer from a pool of 64-player chunks.
- `sinf`/`cosf`'s range reduction, the frame profiler, **auto quality**, `psp_settings.txt`, the log, the crash
  catcher and the freeze watchdog; flat water everywhere (its `detail_water 0`); no two-pass distance fade for models
  (drawn opaque at once); the streams as MP3 on the Media Engine; the controls.
- **Collision's 8x8 grid** for big ground and building models (its CColGrid; `ColModel.cpp`, `Collision.cpp`): a
  test looks only at the triangles of the cells it touches. The PSP-1000 has it in play since the grid's free-heap
  threshold came down to 640 KB.
- From its gore branch: **flying limbs** (`gore`, [above](#from-revc-psps-dca3-optimizations-branch-and-dca3)) and
  **the cheat menu**.
- From its a2ab794 (after reVC-psp-DX): **the scripts' short path** (`script_fast`; script.cpp's
  CRunningScript::PspFastCommand): WAIT, GOTO, GOTO_IF_FALSE, GOSUB, RETURN, AND_OR, setting, adding to and
  subtracting from variables, comparing a variable with a number and IS_PLAYER_PLAYING are done straight from the
  script's bytes, without the handler table, the handlers' switch and CollectParameters' loop; an array, a text label,
  a full GOSUB stack or anything else unusual goes to the handler as before. The mission's command trace is kept.
  (Its other change there, timing scripts per command only after a slow run, doesn't apply: SA's loop isn't timed.)
  **Bones in one go** (`fast_bones`; rphanim.c, pspvfpu.cpp): RpHAnimHierarchyUpdateMatrices builds each bone's
  rotation from its quaternion, multiplies it by the parent and adds the translation in the vector unit's registers,
  where it made the rotation into a matrix in memory and multiplied it out after; the bone's own matrix is written
  only where a frame wants it; for RenderWare's own scheme and SA's (RpAnimBlend.cpp's RtAnimBlendKeyFrameApply, every
  ped's, whose frame has no keyframe pointers before the quaternion: the first build missed it, 0% in one go). Checked against the C sums at start (the log's `vfpu: bones in one go` line) and left
  off if they disagree. The `busy scenes:` line counts the script commands and the share on the short path, and the
  bones and the share made in one go.

### reVC-psp's dca3-optimizations branch, and dca3 (GTA III and VC on the Dreamcast)

[Above](#from-revc-psps-dca3-optimizations-branch-and-dca3): 16-bit vertices (`compact_vertices`), cutouts,
texture sharing, the permanent textures in VRAM (`vram_textures`), bone-grouped skinning (`skin_grouping`), LOD
models let go of first (`lod_first`), crowd mode (`crowd_mode`), the dead body limit, 4-bit ADPCM sound effects,
running from an ISO or CSO.

### The Nintendo DS port of SA (jhelb1993/jans-gtasands)

- **The sound effect cache** (`sfx_cache_kb`): sounds read into a 384 KB ring as they're played, not whole banks.
- **Driving lookahead** (`drive_lookahead`): the models round where the car will be in 0.6 s asked for too.
- **Overhead wires hidden** (`hide_wires`): its street-clutter idea, kept to telegraph and power lines.

### gamecube-reVC (VC on the GameCube)

- **Recently drawn models kept, the farthest let go of first**, a detail model before a LOD (its eviction).
- **The PSP's volatile 4 MB** (`extra_memory`) for the streaming: the nearest PSP thing to its ARAM.

### Others

- **DaedalusX64** (N64 emulator for the PSP): sleep held off with scePowerLock while the volatile 4 MB is used.
- **SilentPatch** (MIT, by Silent and aap): fixes in the car pipeline (no specular on blown-up cars, the specular
  pass's lighting), the heat haze set up again for the screen, the static shadows drawn without the alpha test.
- **GTA SA for Android** (libGTASA): the effects' blueprint pool at its 512 KB on the PSP-1000 (512 KB back).

### RESA-3DS and PS2RC (SA's PS2 code recompiled for the 3DS and the PSP)

[Epic0522/RESA-3DS](https://github.com/Epic0522/RESA-3DS), on SandstoneDev's PS2RC, whose PSP settings it shares.
Its busy-scene cuts, written again for this source (PS2RC's licence is source-available; no code is taken):

- **The far world** (`far_ai`, `far_collision`, `far_freeze`; `World.cpp`'s CWorld::Process): past `far_ai` m
  (20) peds, parked or wrecked vehicles and objects run ProcessControl every 2nd frame, half of them each frame by
  their address; past `far_collision` m (20) moving peds and vehicles skip the collision passes every 2nd frame (in a
  safe position for them); on an off frame they move on at their own speed (ApplyMoveSpeed and ApplyTurnSpeed, as
  the collision pass would have). Past `far_freeze` m (300) they stand still (not planes and helicopters). Never the
  player or what the player drives, a mission's, a train, a trailer, something attached or a ped in a vehicle; a car
  its control placed on its path, or anything stuck, is left to the passes. The choice is kept in CPhysical's padding
  byte at 0xbb (m_pspFarState) from the control pass to the collision pass.
- **The camera's wall check reused** (`camera_reuse`, 25 cm; CCamera::ConeCastCollisionResolve): the cone cast
  against the world is reused on the next frame, on the new points, while neither end moved more than that and the
  sphere's size is within 10%; then it runs again (at most every 2nd frame). RESA measured it at 2.2-2.5 ms of the
  camera's 3.1 ms a frame on a PSP.
- **The effects budget** (`fx_budget`; `fxManager.cpp`, FxSystem_c::Update): after a third of a second of frames a
  quarter over the target, the farthest third of the looping effect systems make no new particles from their next
  loop on (two thirds after more); never within 12 m, never one-off systems; a second of quick frames brings a third
  back. The particles already made live on.
- **Car occupants** (`car_occupants`, 20 m times the camera's LOD multiplier; CVehicle::RenderDriverAndPassengers):
  the people in a closed car past it aren't drawn, fading over the last 6 m (the clump's alpha); not in an open car
  or a convertible (the port's list), not the player's vehicle, not in a cutscene.
- The heartbeat's `far world:` and `busy scenes:` lines count what each did in the last 10 s.

### The port's own

Found from the logs of this port's runs on a PSP-1000 and PPSSPP:

- **Drawing**: far bones (`far_bones`), lean skinning, the vector unit (`vfpu`), camera-relative matrices, the
  GE's slope mipmap level (`mip_mode`, `mip_slope`, `mip_bias`), the GE held off a frame still shown (the bands on a
  real PSP), the clipper's blocks (no dropped triangles), mesh index buffers shared when the ranges match, the
  converter's packed model geometry (16-bit positions, UVs and indices, byte normals on disk).
- **Effects** (the first pass): the colour filter and the scripts' overlays blended straight onto the frame buffer
  (no 512 KB VRAM copy of the screen, only for heat haze and ripples); the 34 real-time shadow cameras' rasters (656
  KB of VRAM) only with `shadows 2`; no 3D grass's data with `particles 0`; ground decals but oil and blood pools
  off with `shadows 0` (`blood_pools`); the day/night building colours updated in 25 steps across an hour, writing
  only each vertex's colour; coronas' additive quads drawn grouped by texture, their line of sight tested once a
  flare, not 26 times.
- **CPU** (the fourth pass): the mixer's volume and pan from tables (no powf, log10f, sinf per channel), silent
  channels skipped in O(1); the audio environment's volumes from tables; trees swayed only within 45 m and at 15 Hz;
  the renderer's sector scan stopped at the draw distance plus 80 m; the occlusion's cone tests without atan2f;
  collision's triangle planes kept by a byte budget, the per-ped task
  code at -O2 in the smaller program; `auto_quality` that also follows models in view thrown out for room.
- **Memory**: the streaming's own area, joining its pieces, making room without rescanning, the farthest model
  searched once, the smaller program and the unused code left out, CStreamingInfo in 16 bytes, the PSP-1000's pools
  cut to their measured most (with headroom), the GE list, RenderWare's arena (`rw_arena_kb`) and the GE's cached
  instances capped, streamed textures spilled into the VRAM left over (counted out of the budget), smaller music
  buffers (`music_buffer_kb`) and fixed buffers, half-rate sound effects, sounds decoded as they're mixed
  (`sfx_mixer_decode`), no replays (781 KB), no loading pictures, cutscene animations at half the size and 80 kbit/s
  streams from the converter, the log's buffers only with a log.
- **Pop-in**: LOD groups' children kept, the 85 m LOD cap and LOD'd entities measured by their own bounds,
  requested models kept, the stutter fixes ([above](#memory)).

## What's left

It runs on a PSP-1000 and in PPSSPP; the logs of those runs drive the work. What's known:

- **Render state details to check on hardware**: the cull winding (RenderWare's front faces are clockwise; the GE is
  set to match), the directional lights' direction, the fog's range, the Im2D depth.
- **Memory**: SA's PC data is far bigger than VC's. The converted textures and the streaming budget are the levers;
  `gta_sa_log.txt` logs the heap at the start and in play.
- **Speed**: SA's world is denser than VC's; auto quality brings the draw distance and detail down, but a lower
  default may be needed.
- Not done: matfx's environment maps on the world's objects (the base pass is drawn), the cars' specular light, the
  world sectors' geometry (SA's map is all atomics), the movies (skipped), user tracks, the XMB save dialog (saves are
  files in `User Files`), PC's stencil shadows (no stencil in the 16-bit frame buffer).
