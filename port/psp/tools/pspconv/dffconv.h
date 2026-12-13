// The models' geometry (.dff) made smaller for the PSP. A geometry's arrays are written in the forms the PSP's
// renderer reduces them to anyway (port/psp/renderer/rwpsp_pipes.cpp, "compact vertex formats"), and the PSP's
// RenderWare reads them back into the floats the game expects (src/RenderWare/world/bageomet.c, bamesh.c, under
// PLATFORM_PSP):
//   - positions: 16-bit fixed point within the morph target's box (its centre and a step of half its largest side /
//     32767), when that half is at most 64 units (steps of 2 mm at most), as the renderer packs them; else floats;
//   - texture coordinates: 16-bit within the set's range (offset and range, step range / 32767) when it spans at most
//     16, as the renderer packs them; else floats;
//   - normals: signed bytes (n * 127, as the GE gets them), read back half a step out so the renderer's packing gives
//     the same byte;
//   - the triangles left out: the game draws the meshes (the bin mesh extension, kept), and the triangles are only
//     read to build meshes for a geometry that has none (RpGeometryUnlock) or by code that makes its own geometry
//     (the clothes, the plants, the road signs: none of them from these files). Only when the geometry has meshes;
//   - the meshes' indices: 16-bit (RenderWare's are 16-bit in memory; the file has them as 32).
// The geometry struct's format gets bit 0x40000000; after the usual 16 bytes it holds u32 saved (the bytes the
// packing took off the struct and the meshes: the game's streaming counts a model's memory by its file's size, and
// adds these back), the prelight colours as they are, each texture coordinate set (u32 mode: 1 packed, f32 u0, v0,
// u range, v range, u16 u, v a vertex; 0 floats), each morph target (its sphere and two flags as before; positions:
// u32 mode, 1: f32 centre x, y, z, step, s16 x, y, z a vertex, padded to 4; 0: floats; normals: u32 mode, 1: s8 x, y,
// z a vertex, padded to 4; 0: floats). The bin mesh's flags get bit 0x40000000 and its indices are u16, each mesh's
// padded to 4. A geometry that can't be packed this way (native, older than RenderWare 3.4.0.1, no meshes) is kept.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace dffconv {

const uint32_t FORMAT_PACKED = 0x40000000u;  // the geometry struct's format
const uint32_t MESH_INDEX16 = 0x40000000u;   // the bin mesh header's flags

struct Stats {
    int files = 0, kept = 0, geometries = 0, packed = 0;
    int64_t bytesIn = 0, bytesOut = 0;
};

// a .dff with its geometries packed; false (out untouched, why set) when its chunks can't be read
bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why);

}  // namespace dffconv
