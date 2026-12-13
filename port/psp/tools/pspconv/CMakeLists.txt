# The SA PSP converter (docs/psp-port.md, "The converter"). Builds on Windows (Visual Studio or MinGW), Linux and
# macOS:
#   cmake -S port/psp/tools/pspconv -B build-pspconv -DCMAKE_BUILD_TYPE=Release && cmake --build build-pspconv
# pspconv: the command line. SAPSPConverter: the window (Windows only).
# Cross-compiling the Windows programs on Linux:
#   cmake -S port/psp/tools/pspconv -B build-pspconv-win -DCMAKE_TOOLCHAIN_FILE=$PWD/port/psp/tools/pspconv/mingw-w64.cmake
cmake_minimum_required(VERSION 3.10)
project(sapspconv C CXX)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  # the C runtime inside the .exe (no Visual C++ redistributable needed)
  foreach(f CMAKE_C_FLAGS CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELEASE CMAKE_C_FLAGS_RELWITHDEBINFO CMAKE_C_FLAGS_MINSIZEREL
            CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_DEBUG CMAKE_CXX_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELWITHDEBINFO CMAKE_CXX_FLAGS_MINSIZEREL)
    string(REPLACE "/MD" "/MT" ${f} "${${f}}")
  endforeach()
endif()
find_package(Threads REQUIRED)

# shine (LGPL 2: thirdparty/shine/COPYING), the MP3 encoder; stb_vorbis (public domain), the Ogg Vorbis decoder
file(GLOB SHINE_SOURCES ${CMAKE_CURRENT_LIST_DIR}/thirdparty/shine/*.c)
add_library(shine STATIC ${SHINE_SOURCES})
target_include_directories(shine PUBLIC ${CMAKE_CURRENT_LIST_DIR}/thirdparty/shine)
if(NOT MSVC)
  target_compile_options(shine PRIVATE -w -fsigned-char)
endif()
add_library(stbvorbis STATIC ${CMAKE_CURRENT_LIST_DIR}/thirdparty/stb_vorbis.c)
if(NOT MSVC)
  target_compile_options(stbvorbis PRIVATE -w)
endif()

add_library(sapspconv STATIC conv.cpp dffconv.cpp ifpconv.cpp txdconv.cpp imgarchive.cpp audioconv.cpp fsutil.cpp deflate.cpp isowrite.cpp)
target_link_libraries(sapspconv PUBLIC shine stbvorbis Threads::Threads)
set_target_properties(sapspconv PROPERTIES CXX_STANDARD 11)
if(MSVC)
  target_compile_options(sapspconv PUBLIC /utf-8)
  target_compile_definitions(sapspconv PUBLIC _CRT_SECURE_NO_WARNINGS)
endif()

add_executable(pspconv pspconv.cpp)
target_link_libraries(pspconv PRIVATE sapspconv)
set_target_properties(pspconv PROPERTIES CXX_STANDARD 11)

if(WIN32)
  add_executable(SAPSPConverter WIN32 gui.cpp gui.rc)
  target_link_libraries(SAPSPConverter PRIVATE sapspconv comctl32 comdlg32 shell32 ole32 uuid)
  set_target_properties(SAPSPConverter PROPERTIES CXX_STANDARD 11)
  target_compile_definitions(SAPSPConverter PRIVATE UNICODE _UNICODE)
  if(MSVC)
    target_link_options(SAPSPConverter PRIVATE /MANIFEST:NO)
  endif()
  if(MINGW)
    # one .exe each, without the MinGW runtime DLLs
    target_link_options(SAPSPConverter PRIVATE -static -municode)
    target_link_options(pspconv PRIVATE -static)
  endif()
endif()
