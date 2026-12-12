// A small raw deflate encoder (RFC 1951) for the CSO output: each 2 KB
// block of the image is compressed on its own, and the PSP's firmware
// (sceKernelDeflateDecompress, as ARK's and PRO's ISO drivers use it)
// inflates it. LZ77 with hash chains and one step of lazy matching, then
// whichever is smaller of fixed and dynamic Huffman codes.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace deflate {

// in -> one final deflate block (no zlib header); returns false when the
// result isn't smaller than the input (the block is then stored as it is)
bool compress(const uint8_t *in, size_t n, std::vector<uint8_t> &out);

}
