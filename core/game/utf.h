// Freelancer UTF files (DATA\FX\*.txm texture libraries, models, voice banks) and the uncompressed TGA images inside
// texture libraries (Texture library\<name>\MIP0). Format: docs\game\README.md / tools\research\utf-list.ps1.
#pragma once
#include "common.h"

#include <functional>
#include <string>
#include <vector>

namespace utf
{
using u64 = uint64_t; // (a library's offsets: NewsVendor.txm is 82 MB, a mod's may pass 4 GB)
struct Leaf
{
    std::string path; // "\Texture library\kioncanring\MIP0"
    std::vector<u8> data;
};

// Every leaf of a UTF file (empty when the file is missing or not UTF).
std::vector<Leaf> Leaves(const std::wstring& file);
// The same from the file's bytes (tests\unit\fuzz_readers_test.cpp feeds it broken ones).
std::vector<Leaf> LeavesOf(const std::vector<u8>& bytes);
// Only the leaves whose path, in lower case, holds `within` ("\\texture library\\montage32\\": one texture of a sheet file of
// some MB, the rest not copied); the same walk and bounds
std::vector<Leaf> LeavesOf(const std::vector<u8>& bytes, const std::string& within);
// A file read in parts (the seeking reader): its size and a read of `n` bytes at `at` into `out`. The
// vector above and an open file are its two sources; the walk is the one above, its bounds the file's size.
struct Source
{
    u64 size = 0;
    std::function<bool(u64 at, size_t n, std::vector<u8>& out)> read;
};
// The leaves whose path holds `within` (lower case, as above), from a source: its index first (the header's node and string
// blocks, the file's first bytes: NewsVendor.txm's 8,284 of 82 MB), then each wanted leaf by one read. Empty `within`: every
// leaf. Empty when the source is no UTF file or its index is over 16 MB.
std::vector<Leaf> LeavesOf(const Source& s, const std::string& within);

// Decodes an uncompressed TGA (type 2; 24 or 32 bit, or 16 bit with no alpha bit: the descriptor's low nibble 0, X1R5G5B5, each
// channel widened rounded) to top-down 0xAARRGGBB pixels. False for other formats.
bool DecodeTga(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb);
// Decodes an uncompressed colour-mapped TGA (type 1: 8-bit indices into a 24 or 32 bit palette - the equipment icons'
// pictures, DATA\EQUIPMENT\MODELS\COMMODITIES\NN_ICONS\*.3db) to top-down 0xAARRGGBB pixels. False for other formats, a
// file shorter than its header claims, or an index past its palette.
bool DecodeTgaMapped(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb);
// Decodes a DDS (DXT1 / DXT3 / DXT5, or 32-bit uncompressed; a texture's MIPS leaf) to top-down 0xAARRGGBB pixels: its
// first level. False for other formats or a file shorter than its header claims.
bool DecodeDds(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb);
// The picture a model file shows (an icon's .3db: a square with one texture): the first level of its material's texture
// (Dt_name), else of the file's first texture; null: no texture in it. `Decode...` any of the three forms above.
const Leaf* ModelTexture(const std::vector<Leaf>& leaves);
// The sides its header claims, nothing decoded (a reader that bounds its work asks first). False: too short for a header.
bool ImageSides(const std::vector<u8>& d, int& w, int& h);
// The low 5 bits of `c`, a channel of a 16-bit pixel, as 8, rounded
inline u32 Widen5(u32 c) { return ((c & 31) * 255 + 15) / 31; }
bool DecodeImage(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb);
} // namespace utf
