# The PSP port's build: GTA San Andreas PC 1.0's decompiled source compiled for the PSP's Allegrex CPU with the pspdev
# toolchain (psp-gcc, https://github.com/pspdev/psptoolchain-allegrex, and the PSPSDK, https://github.com/pspdev/pspsdk),
# drawing with the GE and playing its sound through the PSP's audio hardware and Media Engine (docs/psp-port.md).
#
#   export PSPDEV=/path/to/pspdev PATH=$PSPDEV/bin:$PATH
#   cmake -S port/psp -B build/psp -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/psp -j2                       (build/psp/EBOOT.PBP)
#   cmake ... -DGTASA_PSP_LITE=ON -B build/psp-lite     (the PSP-1000's: 32 MB)
#
# It compiles every unit of src/ that isn't a platform unit (platform-units.cmake), the game's third-party libraries
# (thirdparty/), and the port's own layers: platform/ (the entry point, the PSP's pad, files, threads, the CD stream,
# settings; the POSIX parts shared with sa_modern's Linux port), renderer/ (RenderWare 3.6's device on the GE) and
# audio/ (DirectSound's subset on sceAudio, the streams' MP3 on the Media Engine).
cmake_minimum_required(VERSION 3.16)
project(gtasa-psp C CXX)

if(NOT PSP)
  message(FATAL_ERROR "Configure with the pspdev toolchain file: -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake")
endif()

get_filename_component(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
set(PORT ${CMAKE_CURRENT_SOURCE_DIR})

option(GTASA_PSP_LITE "Build for the PSP-1000 (32 MB): smaller pools, streaming and caches" OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(GTASA_RW_INCLUDE "${ROOT}/src/RenderWare/include")
if(NOT EXISTS "${GTASA_RW_INCLUDE}/rwcore.h")
  message(FATAL_ERROR "No rwcore.h in ${GTASA_RW_INCLUDE}")
endif()

include(${PORT}/platform-units.cmake)
# PC's DirectSound units are compiled as they are, on audio/dsound_psp.cpp's DirectSound
list(REMOVE_ITEM GTASA_PLATFORM_UNITS ${GTASA_AUDIO_DEVICE_UNITS})

file(GLOB_RECURSE GAME_SOURCES RELATIVE ${ROOT} CONFIGURE_DEPENDS ${ROOT}/src/Game/*.cpp ${ROOT}/src/Game/*.c)
file(GLOB_RECURSE RW_SOURCES RELATIVE ${ROOT} CONFIGURE_DEPENDS ${ROOT}/src/RenderWare/*.c)
foreach(list GAME_SOURCES RW_SOURCES)
  set(kept)
  foreach(source ${${list}})
    list(FIND GTASA_PLATFORM_UNITS ${source} index)
    if(index EQUAL -1)
      list(APPEND kept ${ROOT}/${source})
    endif()
  endforeach()
  set(${list} ${kept})
endforeach()

set(PORT_INCLUDE ${PORT}/include)
add_library(gtasa_psp_flags INTERFACE)
# PLATFORM_LINUX: src/'s switch for "a port, with no DirectX SDK" (the POSIX layer the PSP shares with the Linux
# port); PLATFORM_PSP: the PSP's own. GTASA_PSP_LITE: the PSP-1000's budgets (platform/psptune.h)
target_compile_definitions(gtasa_psp_flags INTERFACE PLATFORM_LINUX PLATFORM_PSP NOASM _GNU_SOURCE
                           # DirectSound without Creative's EAX (audio/dsound_psp.cpp has no reverb)
                           GTASA_PORT_NO_EAX)
if(GTASA_PSP_LITE)
  target_compile_definitions(gtasa_psp_flags INTERFACE GTASA_PSP_LITE)
endif()
target_compile_options(gtasa_psp_flags INTERFACE
  # -G0: no small data section (the game's .bss is far past the gp-relative 64 KB)
  -G0 -O2
  # single-precision float maths, as on the PC's x87 in its 24-bit mode: the Allegrex FPU has no doubles, so every
  # double constant (1.0, 0.5 ...) in the game's float code would otherwise be a software double operation; finite
  # maths stays off, as the game tests for NaN (CWorld's line tests)
  -ffast-math -fno-finite-math-only -fsingle-precision-constant -ffp-contract=off
  -fno-strict-aliasing -fsigned-char
  "SHELL:-isystem ${PORT_INCLUDE}" "SHELL:-include ${PORT_INCLUDE}/gtasa_psp_compat.h"
  # -fcheck-new: a pool's operator new returns NULL when the pool is full (CPool::New), and without it GCC ran the
  # constructor on that NULL first (a full building pool: CBuilding's constructor wrote its vtable to address 0
  # before LoadObjectInstance's check of the NULL could skip the building)
  $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++98 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fcheck-new
                            -Wno-narrowing -Wno-template-body>
  $<$<COMPILE_LANGUAGE:C>:-std=gnu99>
  -Wno-format-security)
target_include_directories(gtasa_psp_flags INTERFACE ${ROOT}/src)
target_include_directories(gtasa_psp_flags SYSTEM INTERFACE ${GTASA_RW_INCLUDE})

function(gtasa_quote_folders)
  foreach(source ${ARGN})
    get_filename_component(folder ${source} DIRECTORY)
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS "-iquote${folder}")
  endforeach()
endfunction()
gtasa_quote_folders(${GAME_SOURCES} ${RW_SOURCES})

# the game's C++ is char-unsigned (build.py's /J) and gets the precompiled header's text forced in, as cl's /FI
foreach(source ${GAME_SOURCES})
  if(source MATCHES "\\.cpp$")
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -funsigned-char -include ${ROOT}/src/Game/precompiled.h)
  else()
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -funsigned-char)
  endif()
endforeach()

add_library(gtasa_game OBJECT ${GAME_SOURCES})
target_link_libraries(gtasa_game PRIVATE gtasa_psp_flags)
target_compile_options(gtasa_game PRIVATE -w)
add_library(gtasa_renderware OBJECT ${RW_SOURCES})
target_link_libraries(gtasa_renderware PRIVATE gtasa_psp_flags)
target_compile_options(gtasa_renderware PRIVATE -w)

# The game's third-party libraries, as the other builds compile them: thirdparty/prepared's libjpeg and libpng (with
# the game's patches), zlib as it is; libpng's pngrwreal.h (MSVC inline asm) is the port's own
set(THIRDPARTY_OUT ${CMAKE_CURRENT_BINARY_DIR}/thirdparty)
# (pngrwreal.h left out of the copy and written on its own: file(COPY) skips a file whose copy has the same time, which
# a fresh checkout's two pngrwreal.h can have, and the MSVC one stayed)
file(COPY ${ROOT}/thirdparty/prepared/libpng-1.0.12 DESTINATION ${THIRDPARTY_OUT} PATTERN pngrwreal.h EXCLUDE)
configure_file(${PORT}/thirdparty/pngrwreal.h ${THIRDPARTY_OUT}/libpng-1.0.12/pngrwreal.h COPYONLY)
file(GLOB JPEG_SOURCES ${ROOT}/thirdparty/prepared/jpeg-6b/j*.c)
list(FILTER JPEG_SOURCES EXCLUDE REGEX "/(jmemansi|jmemdos|jmemmac|jmemname|jpegtran)\\.c$")
file(GLOB ZLIB_SOURCES ${ROOT}/thirdparty/zlib-1.1.3/*.c)
list(FILTER ZLIB_SOURCES EXCLUDE REGEX "/(example|minigzip)\\.c$")
file(GLOB PNG_SOURCES ${THIRDPARTY_OUT}/libpng-1.0.12/png*.c)
set_source_files_properties(${JPEG_SOURCES} PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-funsigned-char")
add_library(gtasa_thirdparty OBJECT ${JPEG_SOURCES} ${ZLIB_SOURCES} ${PNG_SOURCES})
target_link_libraries(gtasa_thirdparty PRIVATE gtasa_psp_flags)
target_include_directories(gtasa_thirdparty PRIVATE ${ROOT}/thirdparty/zlib-1.1.3)
target_compile_definitions(gtasa_thirdparty PRIVATE PNG_USER_MEM_SUPPORTED PNG_NO_STDIO PNG_NO_PROGRESSIVE_READ
                           PNG_NO_WRITE_tIME)
target_compile_options(gtasa_thirdparty PRIVATE -w)
target_include_directories(gtasa_game BEFORE PRIVATE ${ROOT}/thirdparty/prepared/jpeg-6b)
target_compile_definitions(gtasa_game PRIVATE GTASA_PORT_IJG_JPEGLIB)

# The port's own layers
file(GLOB PLATFORM_SOURCES ${PORT}/platform/*.cpp ${PORT}/platform/*.c)
file(GLOB RENDERER_SOURCES ${PORT}/renderer/*.cpp ${PORT}/renderer/pipes/*.cpp)
file(GLOB AUDIO_SOURCES ${PORT}/audio/*.cpp ${PORT}/audio/*.c)
if(NOT AUDIO_SOURCES)
  set(AUDIO_SOURCES ${PORT}/stubs/audio_null.cpp)
endif()
set(STUB_SOURCES ${PORT}/stubs/movie_null.cpp ${PORT}/stubs/usertracks_null.cpp)
add_library(gtasa_port OBJECT ${PLATFORM_SOURCES} ${RENDERER_SOURCES} ${AUDIO_SOURCES} ${STUB_SOURCES})
target_link_libraries(gtasa_port PRIVATE gtasa_psp_flags)
target_include_directories(gtasa_port PRIVATE ${ROOT}/src/Game ${ROOT}/src/RenderWare ${PORT})
# the platform units that use the game's headers get its precompiled header and char-unsignedness, as the game's do
foreach(source ${PLATFORM_SOURCES} ${RENDERER_SOURCES} ${AUDIO_SOURCES} ${STUB_SOURCES})
  if(source MATCHES "\\.cpp$")
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -funsigned-char)
  endif()
endforeach()

# The crash catcher (crashprx/, reVC-psp's): a kernel PRX built with pspsdk's build_prx.mak, made a C array
# (gtasacrash_prx.h) and kept inside the EBOOT, which writes it out and loads it at start (platform/pspcrash.cpp)
set(CRASH_DIR ${CMAKE_CURRENT_BINARY_DIR}/crashprx)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/gtasacrash_prx.h
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${PORT}/crashprx ${CRASH_DIR}
  COMMAND make -C ${CRASH_DIR} --no-print-directory
  COMMAND ${CMAKE_COMMAND} -DIN=${CRASH_DIR}/gtasacrash.prx -DOUT=${CMAKE_CURRENT_BINARY_DIR}/gtasacrash_prx.h
          -P ${PORT}/crashprx/bin2h.cmake
  DEPENDS ${PORT}/crashprx/main.c ${PORT}/crashprx/exception_asm.S ${PORT}/crashprx/as_reg_compat.h
          ${PORT}/crashprx/Makefile ${PORT}/crashprx/bin2h.cmake
  COMMENT "the crash catcher (crashprx)")
add_custom_target(gtasa_crashprx DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/gtasacrash_prx.h)
add_dependencies(gtasa_port gtasa_crashprx)
target_include_directories(gtasa_port PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

# the build, for the log and the crash reports (port/psp/tools/crash2line.sh matches it with the ELF)
execute_process(COMMAND git rev-parse --short=10 HEAD WORKING_DIRECTORY ${ROOT} OUTPUT_VARIABLE GTASA_GIT_SHA
                OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT GTASA_GIT_SHA)
  set(GTASA_GIT_SHA unknown)
endif()
# (configured again after a commit, so a local build's log names its own commit)
foreach(gitfile .git/HEAD .git/logs/HEAD)
  if(EXISTS ${ROOT}/${gitfile})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ROOT}/${gitfile})
  endif()
endforeach()
set_property(SOURCE ${PORT}/platform/pspcrash.cpp APPEND PROPERTY COMPILE_DEFINITIONS GTASA_GIT_SHA="${GTASA_GIT_SHA}")

# GTASA_PSP_SIZE (the PSP-1000's default): the code that isn't run every frame at length (the peds' tasks and the
# scripts' commands, the menus, events, interiors, saving, clothes, text, weapons, objects, the game's sound entities,
# the third-party libraries) compiled for size (-Os), and the functions and data nothing calls or reads left out of the
# link (--gc-sections). The program's code is the largest single thing in the PSP-1000's memory (5.4 MB of 24, 4.4 with this); the
# renderer, streaming, collision, animation, vehicles, peds, world, RenderWare and the port's layers stay at -O2
if(GTASA_PSP_LITE)
  option(GTASA_PSP_SIZE "Cold code at -Os and unused sections dropped (smaller program, more heap)" ON)
else()
  option(GTASA_PSP_SIZE "Cold code at -Os and unused sections dropped (smaller program, more heap)" OFF)
endif()
if(GTASA_PSP_SIZE)
  set(SIZE_DIRS Task Control FrontEnd Event EventHandler Interiors SaveLoad Clothes Text Weapons Objects Ragdoll
                Bugstar win skeleton Network jpeg Audio)
  string(JOIN "|" SIZE_DIRS_RE ${SIZE_DIRS})
  # (of those, what every ped runs each frame stays at -O2: the task manager and the tasks' base, walking and standing,
  # collision responses, the event groups each ped's intelligence goes through)
  set(SPEED_FILES Task/Task Task/TaskManager Task/TaskBasic Task/TaskGoTo Task/TaskCollisionResponse Event/EventGroup)
  string(JOIN "|" SPEED_FILES_RE ${SPEED_FILES})
  foreach(source ${GAME_SOURCES})
    if(source MATCHES "/src/Game/(${SIZE_DIRS_RE})/" AND NOT source MATCHES "/src/Game/(${SPEED_FILES_RE})\\.cpp$")
      set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -Os)
    endif()
  endforeach()
  foreach(source ${JPEG_SOURCES} ${ZLIB_SOURCES} ${PNG_SOURCES})
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -Os)
  endforeach()
  target_compile_options(gtasa_psp_flags INTERFACE -ffunction-sections -fdata-sections)
endif()

add_executable(gta_sa $<TARGET_OBJECTS:gtasa_game> $<TARGET_OBJECTS:gtasa_renderware>
               $<TARGET_OBJECTS:gtasa_thirdparty> $<TARGET_OBJECTS:gtasa_port>)
target_link_libraries(gta_sa PRIVATE gtasa_psp_flags
  pspgum_vfpu pspvfpu pspgu pspge pspdisplay pspctrl psppower psprtc pspvram pspfpu psputility pspaudio
  pspaudiocodec pspmp3 pspdebug vorbisfile vorbis ogg pthread stdc++ m)
# the memory guard and the fast angle reduction (platform/main_psp.cpp), and the cached display list's write-back
# (renderer/rwpsp_device.cpp), as reVC-psp does them
target_link_options(gta_sa PRIVATE
  -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=memalign -Wl,--wrap=free
  -Wl,--wrap=sinf -Wl,--wrap=cosf -Wl,--wrap=sceGeListUpdateStallAddr
  -Wl,--wrap=sceIoOpen -Wl,--wrap=sceIoClose -Wl,--wrap=sceIoDclose -Wl,--wrap=sceIoGetstat -Wl,--wrap=sceIoDopen -Wl,--wrap=sceIoChdir -Wl,--wrap=sceIoWrite
  -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/gta_sa.map)

if(GTASA_PSP_LITE)
  set(PSP_TITLE "GTA San Andreas - PSP-1000")
  set(PSP_MEMSIZE 0)
else()
  set(PSP_TITLE "GTA San Andreas")
  set(PSP_MEMSIZE 1)
endif()
create_pbp_file(
  TARGET gta_sa
  TITLE "${PSP_TITLE}"
  MEMSIZE ${PSP_MEMSIZE}
  ICON_PATH "${PORT}/res/ICON0.PNG"
  BACKGROUND_PATH "${PORT}/res/PIC1.PNG"
  PREVIEW_PATH NULL
  BUILD_PRX
)

# --gc-sections drops every section nothing reaches, and pspsdk's linkfile.prx doesn't KEEP the module's export table
# (.lib.ent, which holds module_start and module_info: without it the PSP can't start the PRX), its stub table or
# .rodata.sceResident. So the size build links with a copy of it that keeps them, in place of the one create_pbp_file
# put in
if(GTASA_PSP_SIZE)
  file(READ ${PSPDEV}/psp/sdk/lib/linkfile.prx LINKFILE)
  foreach(sec .lib.ent.top .lib.ent .lib.ent.btm .lib.stub.top .lib.stub .lib.stub.btm .rodata.sceResident)
    string(REPLACE "{ *(${sec}) }" "{ KEEP (*(${sec})) }" LINKFILE "${LINKFILE}")
  endforeach()
  string(REPLACE "{ *(.rodata.sceVstub) *(SORT(.rodata.sceVstub.*)) }"
                 "{ KEEP (*(.rodata.sceVstub)) KEEP (*(SORT(.rodata.sceVstub.*))) }" LINKFILE "${LINKFILE}")
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/linkfile_gc.prx "${LINKFILE}")
  get_target_property(GTA_LINK_OPTIONS gta_sa LINK_OPTIONS)
  string(REPLACE "-T${PSPDEV}/psp/sdk/lib/linkfile.prx" "-T${CMAKE_CURRENT_BINARY_DIR}/linkfile_gc.prx"
         GTA_LINK_OPTIONS "${GTA_LINK_OPTIONS}")
  set_target_properties(gta_sa PROPERTIES LINK_OPTIONS "${GTA_LINK_OPTIONS}")
  target_link_options(gta_sa PRIVATE -Wl,--gc-sections)
  set_property(TARGET gta_sa APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/linkfile_gc.prx)
endif()
