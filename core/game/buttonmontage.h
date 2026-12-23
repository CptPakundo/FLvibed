// The game's rule for a button's picture (docs\game\menus.md "Icon meshes"): a button names a model file; the game draws that
// name's tile of DATA\INTERFACE\ButtonMontage.ini when it has one, cut from a sheet ButtonTextures.ini names, and the model's
// own texture only when it has none. Read here as the game reads it (Freelancer.exe 0x559DB0, read in the disassembly 12 Dec
// 2026; the lookup 0x55A360: the first entry whose key equals the name but for case): a [Montage] section's `size` (32: 8 x 8
// tiles a sheet, 64: 4 x 4; 256 / size a row, 4 for none) starts its tiles at the sheet's corner; every other key is a
// tile, the next to the right, a row further on after the last (a sheet full: its corner again); `texture = 2` puts the
// section's tiles on HUD_targetingelement, `3` on HUD_talkelement with tiles half a side; else size 32 Montage32, 64
// Montage64, any other size no sheet. A key's second value is its scale (0 none). The sheets: ButtonTextures.ini's
// [Texture] `file` and its `tex_shape` names, each a texture of that file by its name. So a mod's renamed files, its own
// sheet and its own montage lines come through as the game shows them. Pure: no file opened (the caller hands the bytes).
#pragma once
#include "ini.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace montage
{
enum Sheet : int
{
    kNoSheet = -1,
    kMontage32 = 0,
    kMontage64,
    kTargeting,
    kTalk,
    kSheets
};
// the names the game looks its four sheets up by (0x559DB0's finds, Decomp nn_montage_draw.cpp:45-50)
constexpr const char* kSheetNames[kSheets] = {"Montage32", "Montage64", "HUD_targetingelement", "HUD_talkelement"};

struct Tile
{
    std::string name;    // the key, as the file writes it (a model's path under DATA, or a mark's name)
    float u = 0, v = 0;  // its corner on the sheet: fractions of the sheet's side, in the order the texture holds its rows
    float step = 0;      // its side, a fraction of the sheet's
    int sheet = kNoSheet;
    float scale = 0;
};

inline bool SameName(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (tolower(static_cast<unsigned char>(a[i])) != tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

// ButtonMontage.ini's tiles in the order the game lays them (its sections as ini::Parse reads them: keys in lower case)
inline std::vector<Tile> Tiles(const std::vector<ini::Section>& sections)
{
    std::vector<Tile> out;
    for (const ini::Section& s : sections)
    {
        if (s.type != "montage")
            continue;
        float u = 0, v = 0, step = 0;
        int size = 0, texture = 0;
        for (const auto& kv : s.kv)
        {
            if (kv.first == "size")
            {
                size = atoi(kv.second.c_str());
                const int across = size > 0 ? 0x100 / size : 4;
                step = across > 0 ? static_cast<float>(1.0 / static_cast<float>(across)) : 0.0f, u = 0, v = 0;
                continue;
            }
            if (kv.first == "texture")
            {
                texture = atoi(kv.second.c_str());
                continue;
            }
            if (kv.first == "num_pages")
                continue;
            Tile t;
            t.name = kv.first;
            if (texture == 2)
                t.sheet = kTargeting;
            else if (texture == 3)
                t.sheet = kTalk, step = 0.5f; // (kept for the section's next tiles too, as the game keeps it)
            else
                t.sheet = size == 0x20 ? kMontage32 : size == 0x40 ? kMontage64 : kNoSheet;
            const std::vector<std::string> f = ini::Fields(kv.second);
            t.scale = f.size() > 1 && !f[1].empty() ? static_cast<float>(atof(f[1].c_str())) : 0.0f;
            t.u = u, t.v = v, t.step = step;
            out.push_back(t);
            // (the sum tested before it is rounded to a float, against 0.99f: Decomp nn_montage_draw.cpp:128-139)
            const double nextU = static_cast<double>(step) + u;
            u = static_cast<float>(nextU);
            if (nextU > static_cast<double>(0.99f))
            {
                u = 0;
                const double nextV = static_cast<double>(step) + v;
                v = static_cast<float>(nextV);
                if (nextV > static_cast<double>(0.99f))
                    v = 0;
            }
        }
    }
    return out;
}

// the tile the game draws for `name` (the first whose key is it but for case); null: none, the model's own picture is drawn
inline const Tile* Find(const std::vector<Tile>& tiles, const std::string& name)
{
    for (const Tile& t : tiles)
        if (SameName(t.name, name))
            return &t;
    return nullptr;
}

// the texture file a sheet is in (ButtonTextures.ini: a [Texture] section's `file` and the `tex_shape` names under it), the
// path under DATA as written; "" none names it
inline std::string SheetFile(const std::vector<ini::Section>& sections, int sheet)
{
    if (sheet < 0 || sheet >= kSheets)
        return {};
    for (const ini::Section& s : sections)
        if (s.type == "texture" && s.Get("file"))
            for (const std::string& shape : s.All("tex_shape"))
                if (SameName(shape, kSheetNames[sheet]))
                    return *s.Get("file");
    return {};
}

// A piece of a texture as the player sees it, top-down, its y counted as the game counts it: in the order the file stores the rows, the
// first stored row at the top (Cut below says how that is known). `argb` the texture decoded top-down, `storedUp` whether its file stores
// the rows from the image's foot. The one rule of every piece a data file names by its place: a montage's tile, mouse.ini's [Shape] (the
// maintainer, 19 Dec 2026, OW 2269: the bar's icons stood upside down, cut from the right place but not turned). False: not on the texture
inline bool Piece(const std::vector<uint32_t>& argb, int w, int h, bool storedUp, int x0, int y0, int pw, int ph, std::vector<uint32_t>& out)
{
    out.clear();
    if (w <= 0 || h <= 0 || argb.size() != static_cast<size_t>(w) * h || x0 < 0 || y0 < 0 || pw <= 0 || ph <= 0 || pw > w - x0 || ph > h - y0)
        return false;
    out.resize(static_cast<size_t>(pw) * ph);
    for (int y = 0; y < ph; ++y)
    {
        const int row = storedUp ? h - 1 - y0 - y : y0 + y; // (the image's row, top-down, of stored row y0 + y)
        memcpy(&out[static_cast<size_t>(y) * pw], &argb[static_cast<size_t>(row) * w + x0], static_cast<size_t>(pw) * sizeof(uint32_t));
    }
    return true;
}

// A tile's square cut from its sheet as the player sees it, top-down: `argb` the sheet decoded top-down (w x h), `storedUp`
// whether the file stores its rows from the image's bottom (a TGA without its top-left bit). The game's texture holds the rows as
// the file stores them and the tile's v counts in that order; the tile shows with its first stored row at the TOP: so on a
// sheet stored from the bottom the tile's rows are the image's, counted from its bottom and turned over, and on one stored from
// the top (DDS) the image's as they stand. (This install's buttontextures.txm and buttontextures_alt.txm hold the one sheet
// HUD_targetingelement as a DDS and as a bottom-up TGA with the same rows in stored order; the Montage32 / Montage64 sheets are
// bottom-up TGAs, and cut so their tiles match the same buttons' own model textures - HUD_contactimportant's "!" and
// HUD_contactship's ship stand as in their .3db, the other way they stood on their heads: flbench core --icon-study's q4,
// 12 Dec 2026. The game's TGA loader and its draw's mirror mode, 0x559AA0, are not read.) False: no square of it on the sheet
inline bool Cut(const std::vector<uint32_t>& argb, int w, int h, bool storedUp, const Tile& t, std::vector<uint32_t>& out, int& n)
{
    out.clear(), n = 0;
    if (w <= 0 || h <= 0 || argb.size() != static_cast<size_t>(w) * h || !(t.step > 0) || t.u < 0 || t.v < 0)
        return false;
    const int x0 = static_cast<int>(t.u * w + 0.5f), y0 = static_cast<int>(t.v * h + 0.5f);
    const int sw = static_cast<int>(t.step * w + 0.5f), sh = static_cast<int>(t.step * h + 0.5f);
    if (sw < 2 || sw != sh || !Piece(argb, w, h, storedUp, x0, y0, sw, sh, out))
        return false;
    return n = sw, true;
}
} // namespace montage
