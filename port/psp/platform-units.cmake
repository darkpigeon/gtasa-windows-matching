# The units of src/ the Linux port replaces as a whole (docs/linux-port.md#inventory). They're left out of the
# port's libraries and kept in gtasa_survey (not built by default), so tools/compile-report.py still measures them.
# A unit leaves this list when it compiles on Linux under PLATFORM_LINUX or has its replacement in platform/.
# PC's audio device units: platform units only in a build without OpenAL (CMakeLists.txt's GTASA_PORT_AUDIO)
set(GTASA_AUDIO_DEVICE_UNITS
  src/Game/Audio/AEAudioHardwarePC.cpp
  src/Game/Audio/AEAudioChannel.cpp
  src/Game/Audio/AEStaticChannel_PC.cpp
  src/Game/Audio/AEStreamingChannel.cpp
  src/Game/Audio/AESmoothFadeThread.cpp
)
set(GTASA_PLATFORM_UNITS
  # the window, messages, registry, DirectInput devices, video modes, movies (DirectShow): the PC platform layer
  src/Game/win/osw.cpp
  # the Windows exes' crash report (#5619): the port's is platform/crash_report.cpp
  src/Game/win/crashreport.cpp
  # overlapped Win32 reads on a CdStream thread: becomes a pthread reader
  src/Game/IOP/cdstream/eecdstream_osw.cpp
  # Winsock, never used by the single-player game
  src/Game/Network/NetworkPC.cpp
  # DirectSound and EAX: compiled as they are on OpenAL (audio/dsound_openal.cpp), unless the port is built without it
  ${GTASA_AUDIO_DEVICE_UNITS}
  # the user track player: compiled as it is with FFmpeg (CMakeLists.txt's GTASA_PORT_USERTRACKS), else the stub
  src/Game/Audio/AEUserRadioTrackManager.cpp
  # Direct3D 9 in the game: its pipelines, rasters, texture dictionaries, texture pool. The three pipelines have their
  # GL ES 2 forms in renderer/pipes/ (#4451); CustomPipelinesCommon.cpp is D3D9 only. (StencilShadows.cpp compiles as
  # it is: its D3D9 is RenderWare's stencil render states and RwD3D9SetStencilClear, #4451). d3d9raster.c and
  # d3d9texdic.c are RenderWare's D3D9 raster driver, whose semantics RWMBR's follows (#4579); TexturePool.cpp pools
  # only their D3D9 textures, so its entry points are render_null.cpp's empty ones (docs/linux-port.md, phase 2)
  src/Game/Pipes/MBR/CustomBuildingDNPipeline.cpp
  src/Game/Pipes/MBR/CustomBuildingPipeline.cpp
  src/Game/Pipes/MBR/CustomCarEnvMapPipeline.cpp
  src/Game/Pipes/MBR/CustomPipelinesCommon.cpp
  src/Game/RwStuff/d3d9raster.c
  src/Game/RwStuff/d3d9texdic.c
  src/Game/RwStuff/TexturePool.cpp
  # RenderWare's Direct3D 9 driver and its plugins' D3D9 pipelines: becomes Android's GL driver (RWMBR driver/mbr,
  # rq/, rq/es2, gl2toes2) under PC's rules
  src/RenderWare/driver/d3d9/D3D9lights.c
  src/RenderWare/driver/d3d9/D3D9pipe.c
  src/RenderWare/driver/d3d9/d3d92drend.c
  src/RenderWare/driver/d3d9/d3d9convrt.c
  src/RenderWare/driver/d3d9/d3d9device.c
  src/RenderWare/driver/d3d9/d3d9dxttex.c
  src/RenderWare/driver/d3d9/d3d9rendst.c
  src/RenderWare/driver/d3d9/d3d9vertexbuffer.c
  src/RenderWare/driver/d3d9/d3d9vertexdeclaration.c
  src/RenderWare/driver/d3d9/d3d9vertexshader.c
  src/RenderWare/driver/d3d9/d3d9vertexshaderutils.c
  src/RenderWare/driver/d3d9/nodeD3D9AtomicAllInOne.c
  src/RenderWare/driver/d3d9/nodeD3D9SubmitNoLight.c
  src/RenderWare/driver/d3d9/nodeD3D9WorldSectorAllInOne.c
  src/RenderWare/plugin/anisot/rpanisot.c
  src/RenderWare/plugin/matfx/d3d9/effectPipesD3D9.c
  src/RenderWare/plugin/skin2/d3d9/skind3d9.c
  src/RenderWare/plugin/skin2/d3d9/skind3d9generic.c
  src/RenderWare/plugin/skin2/d3d9/skind3d9instance.c
  src/RenderWare/plugin/skin2/d3d9/skind3d9pipesshared.c
  src/RenderWare/plugin/skin2/d3d9/ssematbl.c
  src/RenderWare/plugin/skin2/d3d9/x86matbl.c
  src/RenderWare/world/pipe/p2/mbr/native.c
  # x86 __asm (CPUID, SSE matrix maths): C forms or GCC inline asm
  src/RenderWare/driver/common/cpuext.c
  src/RenderWare/driver/common/ssematml.c
)
