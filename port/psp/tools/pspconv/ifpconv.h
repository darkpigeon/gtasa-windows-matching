// The cutscenes' animations (anim/cuts.img's .ifp files) made half the size. PC's are the old ANPK format, every key
// in 32-bit floats; the game (CAnimManager::LoadAnimFile) loads a cutscene's into its 16-bit compressed keys as it
// reads them, all but those its .cut file's "uncompress" section names. The converter does that conversion once and
// writes the result as an ANP3 file (the format of anim.img's, which LoadAnimFile reads straight into its keys), so
// what the game ends up with in memory is the same, key for key, as before:
//   - a compressed animation: each key's quaternion inverted (CQuaternion::Invert) then CompressQuaternion'd (1/4096),
//     its translation CompressAnimTranslationVector'd (1/1024, the low 16 bits of PC's __ftol2), its time
//     CompressKeyframeTimeFloat'd (1/60 s); types 3 (KR00) and 4 (KRT0), 10 and 16 bytes a key;
//   - an animation the .cut names "uncompress": the inverted quaternion, the translation and the time as floats,
//     types 1 and 2 (LoadAnimFile removes its quaternion flips and works out its times as it did from ANPK).
// ANP3: "ANP3", u32 size, char block name[24], i32 animations; each: char name[24], i32 nodes, i32 key bytes, i32
// flags (1: compressed); each node: char name[24], i32 type, i32 keys, i32 bone tag (-1: none), then its keys.
// A file this can't write the same (a name of 24 characters or more, a node with no keys, scale keys) is kept as it is.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace ifpconv {

struct Stats {
    int files = 0, kept = 0;
    int64_t bytesIn = 0, bytesOut = 0;
};

// the animation names a .cut file's "uncompress" section lists (as the game reads them: its lines, the first word of
// each), upper case
std::vector<std::string> UncompressedNames(const uint8_t *cut, size_t n);

// an ANPK .ifp as ANP3 with the game's compressed keys; false (out untouched, why set) when it can't be
bool convert(const uint8_t *data, size_t n, const std::vector<std::string> &uncompressed, std::vector<uint8_t> &out,
             std::string &why);

}  // namespace ifpconv
