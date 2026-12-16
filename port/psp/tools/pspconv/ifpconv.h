// Animation converter: encodes GTA SA's .ifp files (ANP3, ANP2, and ANPK — anim/ped.ifp, anim/cuts.img,
// models/gta3.img, models/gta_int.img) into spherical-quaternion delta-compressed "ANPV" format (ported from
// reVC-psp / dca3-game) so the PSP runtime keeps all animations permanently delta-compressed with zero
// uncompressed animation cache and ~65-75% less RAM/disk usage than ANP3.
//
// ANPV binary layout (little-endian, matches CAnimManager::LoadAnimFile's ANPV branch):
//   char     magic[4]       // "ANPV"
//   uint32   bodySize       // bytes following this 8-byte header
//   char     blockName[24]  // null-terminated
//   int32    numAnims
//   per animation:
//     char   animName[24]
//     int32  numNodes
//     uint32 allocBytes     // sum of payloadSize across all nodes (one contiguous heap allocation)
//     per node:
//       char   nodeName[24]
//       int32  numKeys
//       int32  boneTag      // -1 if none
//       uint16 flags        // ABS_FLAG_HASROTATION | ABS_FLAG_HASTRANSLATION | ABS_DELTA_* (bits 8..15)
//       uint16 pad          // 0
//       uint32 payloadSize  // 0 when numKeys == 0
//       uint8  payload[payloadSize]
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace ifpconv {

struct Stats {
    int files = 0, kept = 0;
    int64_t bytesIn = 0, bytesOut = 0;
    int64_t keysIn = 0, keysOut = 0;  // the keyframes before and after ReduceKeys
};

// The keyframes the game gets back within these of the original by its own interpolation (slerp, lerp) between the
// ones kept are left out (ReduceKeys): a bone's turn, in degrees, and a translation's, in metres. 0 keeps every key
extern float reduceRotDeg, reduceTransM;

// Converts an ANPK, ANP2, or ANP3 .ifp buffer into ANPV spherical-quaternion delta-compressed format.
// Returns false (out untouched, why set) if the file cannot be converted or is already ANPV.
bool convert(const uint8_t *data, size_t n, std::vector<uint8_t> &out, Stats &stats, std::string &why);

}  // namespace ifpconv
