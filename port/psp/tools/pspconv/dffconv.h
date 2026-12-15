// The models' geometry (.dff) converted for the PSP:
//   1. GE-native pre-instanced models (port/psp/common/pspmodel.h, rpGEOMETRYNATIVE): rigid and skinned single-morph
//      geometries have their PSP GE vertex buffer (16-bit positions/UVs, 8/16-bit normals, 8888 colours, per-batch
//      8-bit skin weights) and 16-bit/8-bit index buffer built on the PC and stored in rwID_NATIVEDATAPLUGIN (0x510).
//      On the PSP, _rpGeometryNativeRead loads them straight into the RwPspInstance with zero PC float arrays in RAM
//      and zero first-draw CPU conversion; skinned models also drop PC's per-vertex weight/bone arrays from rwID_SKIN.
//   2. Fallback disk-packed models (FORMAT_PACKED / MESH_INDEX16): multi-morph geometries or others that can't be made
//      GE-native fall back to packed-on-disk floats unpacked by bageomet.c/bamesh.c.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace dffconv {

const uint32_t FORMAT_PACKED = 0x40000000u;  // the geometry struct's format (fallback disk-only pack)
const uint32_t MESH_INDEX16 = 0x40000000u;   // the bin mesh header's flags (fallback disk-only pack)

struct Stats {
    int files = 0, kept = 0, geometries = 0, packed = 0;
    int nativeRigid = 0, nativeSkinned = 0;
    int64_t bytesIn = 0, bytesOut = 0;
};

// a .dff with its geometries converted to GE-native (or packed fallback); false when nothing changed or unreadable
bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why);

}  // namespace dffconv
