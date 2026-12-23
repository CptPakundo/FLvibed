// The game's button pictures (modules\hud\src\h2_picread.h GameIcon, core\game\buttonmontage.h): the montage laid as the game
// lays it (a row's wrap, a section's restart, texture 2 and 3, a size with no sheet), the lookup by name but for case, a tile over
// the model, no tile the model's own picture, a sheet stored from the bottom and one from the top cut alike, and what is refused
// (a broken model, a compound model, a sheet the ini does not name, a tile on no sheet). Made-up files only.
#include "../../modules/hud/src/h2_picread.h"
#include "../../modules/hud/src/h2/h2_buttonnames.h"
#include "../../modules/hud/src/h2/h2_iconcell.h"

#include "test.h"

#include <map>
#include <string>
#include <vector>

namespace
{
void Put32(std::vector<uint8_t>& b, uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
// a UTF file with one texture: \Texture library\<name>\MIP0 (h2_items_test.cpp's layout)
std::vector<uint8_t> Utf(const std::string& name, const std::vector<uint8_t>& texture)
{
    std::string names("\0Texture library\0", 17);
    names += name + std::string(1, '\0') + "MIP0" + std::string(1, '\0');
    const uint32_t node = 44, nodes = 56, strings = nodes + 4 * node, data = strings + static_cast<uint32_t>(names.size());
    const uint32_t mip = 17 + static_cast<uint32_t>(name.size()) + 1;
    const uint32_t rows[4][4] = {{0, 0x10, node, 0}, {1, 0x10, 2 * node, 0}, {17, 0x10, 3 * node, 0}, {mip, 0x80, 0, static_cast<uint32_t>(texture.size())}};
    std::vector<uint8_t> b = {'U', 'T', 'F', ' '};
    for (const uint32_t v : {0x101u, nodes, 4 * node, 0u, node, strings, static_cast<uint32_t>(names.size()), static_cast<uint32_t>(names.size()), data})
        Put32(b, v);
    b.resize(nodes);
    for (const uint32_t(&r)[4] : rows)
    {
        for (const uint32_t v : {0u, r[0], r[1], 0u, r[2], 0u, r[3]})
            Put32(b, v);
        b.resize(b.size() + node - 28);
    }
    b.insert(b.end(), names.begin(), names.end());
    b.insert(b.end(), texture.begin(), texture.end());
    return b;
}
// a 32-bit TGA, n x n, its pixel at image row y (top-down) and column x `at(x, y)` (light in all three channels, alpha full);
// `top` stores its rows from the top (descriptor bit 5), else from the bottom as the game's sheets do
template <class F> std::vector<uint8_t> Tga(int n, bool top, F at)
{
    std::vector<uint8_t> t(18, 0);
    t[2] = 2, t[12] = static_cast<uint8_t>(n), t[13] = static_cast<uint8_t>(n >> 8), t[14] = t[12], t[15] = t[13], t[16] = 32, t[17] = top ? 0x28 : 0x08;
    for (int r = 0; r < n; ++r)
    {
        const int y = top ? r : n - 1 - r;
        for (int x = 0; x < n; ++x)
        {
            const uint8_t v = static_cast<uint8_t>(at(x, y));
            t.insert(t.end(), {v, v, v, 255});
        }
    }
    return t;
}
struct Made : reticlelook::Files
{
    std::map<std::string, std::vector<uint8_t>> files; // by the path in lower case
    mutable int reads = 0;
    bool Read(const std::string& path, std::vector<uint8_t>& out) const override
    {
        ++reads;
        const auto it = files.find(h2picread::IconLower(path));
        return it != files.end() ? (out = it->second, true) : false;
    }
    void Put(const std::string& path, const std::string& text) { files[h2picread::IconLower(path)] = std::vector<uint8_t>(text.begin(), text.end()); }
};
// a sheet of 8 x 8 tiles of 8 texels: the tile `k` (the game's order: U across, V rows from the stored first row) lit in its
// top-left quarter as the player sees it, the rest dark; `top`: stored from the top, the image then turned over as the game shows it
std::vector<uint8_t> Sheet(int k, bool top)
{
    const int col = k % 8, row = k / 8;
    return Tga(64, top, [&](int x, int y) {
        // the stored row of image row y: from the bottom (y counts down from the top) or from the top
        const int stored = top ? y : 63 - y;
        if (x / 8 != col || stored / 8 != row)
            return 0;
        // as shown: the tile's first stored row at the top
        const int shownY = stored % 8, shownX = x % 8;
        return shownX < 4 && shownY < 4 ? 255 : 0;
    });
}
} // namespace

void Test_h2_icons()
{
    // ---- the montage as the game lays it
    const std::string ini = "[Montage]\nsize = 32\nnum_pages = 1\n"
                            "a.3db = x.tga, 0.018\nb.3db = x.tga\nc.3db = x.tga\nd.3db = x.tga\ne.3db = x.tga\nf.3db = x.tga\ng.3db = x.tga\nh.3db = x.tga\n"
                            "Interface\\HUD\\Nine.3db = x.tga, 0.02\n"
                            "[Montage]\nsize = 64\nfirst64.3db = y.tga\n"
                            "[Montage]\nsize = 64\ntexture = 2\nCorner = 0\n"
                            "[Montage]\ntexture = 3\nTalk = 0\nTalk2 = 0\n"
                            "[Montage]\nsize = 48\nodd.3db = z.tga\n";
    const std::vector<montage::Tile> tiles = montage::Tiles(ini::Parse(std::vector<char>(ini.begin(), ini.end())));
    CHECK(tiles.size() == 14);
    const montage::Tile* nine = montage::Find(tiles, "INTERFACE\\hud\\nine.3db");
    CHECK(nine && nine == &tiles[8] && nine->u == 0 && nine->v == 0.125f && nine->sheet == montage::kMontage32);
    CHECK_NEAR(nine->scale, 0.02, 1e-6);
    CHECK(tiles[7].u == 0.875f && tiles[7].v == 0 && tiles[1].scale == 0);
    CHECK(tiles[9].sheet == montage::kMontage64 && tiles[9].u == 0 && tiles[9].v == 0 && tiles[9].step == 0.25f); // (a section starts at the corner)
    CHECK(tiles[10].sheet == montage::kTargeting);
    CHECK(tiles[11].sheet == montage::kTalk && tiles[11].step == 0.5f && tiles[12].u == 0.5f); // (texture 3: half a side)
    CHECK(tiles[13].sheet == montage::kNoSheet);
    CHECK(!montage::Find(tiles, "nine.3db"));

    // ---- a tile over the model; no tile the model; the refusals
    for (const bool top : {false, true})
    {
        Made f;
        f.Put("DATA\\INTERFACE\\ButtonMontage.ini", ini);
        f.Put("DATA\\INTERFACE\\ButtonTextures.ini", "[Texture]\nfile = interface\\Sheets.txm\ntex_shape = Montage32\n");
        f.files["data\\interface\\sheets.txm"] = Utf("Montage32", Sheet(8, top));
        // the model of the tile's name: a picture of its own, all lit (drawn only were there no tile)
        f.files["data\\interface\\hud\\nine.3db"] = Utf("own.tga", Tga(16, false, [](int, int) { return 255; }));
        f.files["data\\other.3db"] = Utf("own.tga", Tga(16, false, [](int x, int) { return x < 8 ? 255 : 0; }));
        f.files["data\\broken.3db"] = std::vector<uint8_t>(64, 7);
        h2picread::IconSheets s;
        h2::Picture tile, model, alone;
        std::string said, from;
        CHECK(h2picread::GameIcon(f, s, "DATA\\Interface\\HUD\\Nine.3db", tile, said, from));
        CHECK(from.rfind("tile 8 ", 0) == 0);
        CHECK(h2picread::GameIcon(f, s, "DATA\\other.3db", model, said, from) && from == "its model");
        // the tile's lit quarter is its top-left as shown: the picture's lit part, centred; the all-lit model would fill it
        std::vector<uint32_t> quarter(16, 0);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                quarter[static_cast<size_t>(y) * 4 + x] = 0xFFFFFFFFu;
        h2::Picture want;
        CHECK(h2::AlertPicture(quarter, 4, 4, want) && tile.n == want.n && tile.argb == want.argb);
        // the cut itself: the lit texels at the tile's top-left, as shown, from a sheet stored either way
        std::vector<uint32_t> cell;
        int n = 0;
        CHECK(montage::Cut(s.sheets[montage::kMontage32].argb, 64, 64, s.sheets[montage::kMontage32].up, *nine, cell, n) && n == 8);
        CHECK(s.sheets[montage::kMontage32].up == !top);
        CHECK((cell[0] & 0xFF) == 255 && (cell[3 * 8 + 3] & 0xFF) == 255 && (cell[4 * 8] & 0xFF) == 0 && (cell[7 * 8 + 7] & 0xFF) == 0);
        // the sheet read once for every tile on it: a second icon reads its own model alone (whether the draw's colour reaches it, e21c2ed3a)
        const int reads = f.reads;
        CHECK(h2picread::GameIcon(f, s, "data\\interface\\hud\\NINE.3db", alone, said, from) && alone.argb == tile.argb && f.reads == reads + 1);
        // refused, each with its reason
        CHECK(!h2picread::GameIcon(f, s, "DATA\\broken.3db", alone, said, from) && said.find("no picture in it") != std::string::npos);
        CHECK(!h2picread::GameIcon(f, s, "DATA\\gone.3db", alone, said, from) && said.find("missing") != std::string::npos);
        CHECK(!h2picread::GameIcon(f, s, "DATA\\NavMap\\zoom.cmp", alone, said, from) && said.find("compound") != std::string::npos);
        CHECK(!h2picread::GameIcon(f, s, "DATA\\first64.3db", alone, said, from) && said.find("ButtonTextures.ini names no file for Montage64") != std::string::npos);
        CHECK(!h2picread::GameIcon(f, s, "DATA\\odd.3db", alone, said, from) && said.find("on no sheet") != std::string::npos);
        // a file outside DATA has no tile: its model (ours under EXE)
        f.files["exe\\flvibed\\autopilot.3db"] = f.files["data\\other.3db"];
        CHECK(h2picread::GameIcon(f, s, "EXE\\FLvibed\\autopilot.3db", alone, said, from) && from == "its model" && alone.argb == model.argb);
    }
    // ---- a piece of a texture by its place (mouse.ini's [Shape], TextureKey's "@x,y,w,h"): not square, the first stored row at its top
    // whichever way the file stores them (OW 2269: the bar's icons stood upside down); one off the texture refused
    for (const bool top : {false, true})
    {
        std::vector<uint32_t> argb(16 * 16), cut;
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                argb[static_cast<size_t>(y) * 16 + x] = static_cast<uint32_t>((top ? y : 15 - y) * 16 + x); // (each texel its stored row and column)
        CHECK(montage::Piece(argb, 16, 16, !top, 3, 5, 4, 2, cut) && cut.size() == 8);
        CHECK(cut[0] == 5 * 16 + 3 && cut[3] == 5 * 16 + 6 && cut[4] == 6 * 16 + 3);
        CHECK(!montage::Piece(argb, 16, 16, !top, 13, 0, 4, 2, cut) && !montage::Piece(argb, 16, 16, !top, 0, 15, 4, 2, cut) && !montage::Piece(argb, 16, 16, !top, -1, 0, 4, 2, cut));
    }
    CHECK(h2picread::StoredUp(Tga(2, false, [](int, int) { return 0; })) && !h2picread::StoredUp(Tga(2, true, [](int, int) { return 0; })));
    std::vector<uint8_t> dds(128, 0);
    dds[0] = 'D', dds[1] = 'D', dds[2] = 'S', dds[3] = ' ';
    CHECK(!h2picread::StoredUp(dds));
    // no montage at all: every path its model's picture, the reason kept
    Made bare;
    bare.files["data\\interface\\hud\\nine.3db"] = Utf("own.tga", Tga(16, false, [](int, int) { return 255; }));
    h2picread::IconSheets s;
    h2::Picture p;
    std::string said, from;
    CHECK(h2picread::GameIcon(bare, s, "DATA\\Interface\\HUD\\Nine.3db", p, said, from) && from == "its model" && s.said.find("ButtonMontage.ini missing") != std::string::npos);

    // ---- the slot: an id a path, given once
    h2::PictureList list;
    bool fresh = false;
    const int id = list.IconId("DATA\\a.3db", &fresh);
    CHECK(id == h2::kPicIcon.first && fresh && list.IconId("DATA\\a.3db", &fresh) == id && !fresh && list.IconOf(id) == "DATA\\a.3db");
    CHECK(list.IconId("DATA\\b.3db") == id + 1 && h2::PicSlotOf(id) && h2::PicSlotOf(id)->first == h2::kPicIcon.first);

    // ---- the icon cell's one measure (h2\h2_iconcell.h): as wide as its picture or its name, as tall as the picture, the gap,
    // the name's capital, the bar's drop and the bar - the bar's room kept in every state, so a row's cells stand level
    const h2::IconExtent narrow = h2::IconCellExtent(40, 25, 5, 17, 4, 3), wide = h2::IconCellExtent(40, 90, 5, 17, 4, 3);
    CHECK(narrow.w == 40 && wide.w == 90 && narrow.h == 69 && wide.h == narrow.h);
    CHECK(h2::IconCellExtent(40, 0, 5, 17, 4, 3).w == 40); // (no name: the picture's width)
    // its key (12 Dec 22:42 "Either to the left of the name, or below it"): beside the name the line widens by the chip and its
    // gap, the name's gap grows so a chip taller than the capital clears the picture; under it the cell grows by the gap and chip
    const h2::IconExtent left = h2::IconCellExtent(40, 30, 5, 17, 4, 3, 20, 25, h2::kKeyLeft, 4);
    CHECK(left.w == 54 && left.nameGap == 6 && left.h == 70);
    const h2::IconExtent under = h2::IconCellExtent(40, 30, 5, 17, 4, 3, 50, 25, h2::kKeyUnder, 4);
    CHECK(under.w == 50 && under.h == 98 && under.nameGap == 5);
    CHECK(h2::IconCellExtent(40, 30, 5, 17, 4, 3, 50, 25, h2::kKeyNone, 4).h == 69); // (no key place: as without one)
    // ---- the names table: the filters' and the Neural Net's in their orders (h2\h2_buttonnames.h, the one table)
    CHECK(std::wstring(h2::kFilterWords[h2::kFilterStations]) == L"SOLARS" && std::wstring(h2::NnTabWord(1)) == L"MAP" && h2::NnTabWord(7) == nullptr);
}
