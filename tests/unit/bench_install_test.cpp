// The native bench's install reading (audit 326_ unit E4; tools\bench\classic\layout.*, install.*), with no game and no
// install: HudShift.ini read as HudShift.cpp v2.12 reads it and its values at a screen ratio (the auto shift, a side's sign, a
// position's scale, a named group's shift, a commented header ignored, a group name given twice); HD Edition's patch-list
// grammar and the edit states; the screen mapping between two projections (identity, scale). The classic drawer's sources are
// compiled once, in tests\unit\bench_rich_test.cpp's translation unit (classic_all.cpp); this file uses their headers only.
#include "../../tools/bench/classic/install.h"
#include "../../tools/bench/classic/layout.h"

#include "test.h"

#include <cmath>

void Test_bench_install()
{
    using namespace classic;
    // ---- HudShift.ini: groups, positions, the [HUDShift] entries
    const std::string ini = "[HUDShift]\r\nHorizontal = auto\r\n\r\n"
                            "[;HUDShift]\r\nHorizontal = 0.17\r\n\r\n"
                            "[Group]\r\nnickname = LeftPanel\r\nlocation = bottom, left\r\n"
                            "position = 4cfb69, -0.2670, 4cfb71, -0.2340\t\t; ContactListScroll\r\n"
                            "[Group]\r\nnickname = RightBox\r\nlocation = top, right\r\n"
                            "position = 45b95d,  0.4000, 45b965,  0.3664\t\t; NNBackground (nnbox5)\r\n"
                            "position = 45ba2b,  0.4560, 45ba33,  0.4588, 1.25\r\n"
                            "[Group]\r\nnickname = Bar\r\nlocation = top\r\n"
                            "position =\t ,\t  , 43e32a,  0.2950\t\t; ManeuverTab\r\n"
                            "[Group]\r\nnickname = Twice\r\nlocation = right\r\nposition = 500000, 0.1\r\n"
                            "[Group]\r\nnickname = Twice\r\nlocation = right\r\nposition = 500004, 0.2\r\n"
                            "[HUDShift]\r\nBar = 0.01, 0.02\r\n";
    HudShiftIni hs = ParseHudShift(ini);
    CHECK(hs.read);
    CHECK(hs.directives.size() == 2); // ("[;HUDShift]" is another header)
    CHECK(hs.directives.size() == 2 && hs.directives[0].name == "horizontal" && hs.directives[0].dx == 0);
    CHECK(hs.items.size() == 9);
    CHECK(hs.location["leftpanel"] == (2 | 4));
    CHECK(hs.location["rightbox"] == (1 | 8));
    CHECK(hs.items.size() == 9 && hs.items[2].note == "nnbackground (nnbox5)" && hs.items[2].x && hs.items[3].line == hs.items[2].line);
    CHECK(hs.items.size() == 9 && hs.items[4].scale == 1.25f);
    CHECK(hs.items.size() == 9 && !hs.items[6].x && hs.items[6].addr == 0x43E32A); // (an empty x field: the y alone)
    CHECK(hs.items.size() == 9 && hs.items[7].group == "twice#replaced" && hs.items[8].group == "twice");
    hs.loaded = true;
    std::vector<u32> addrs;
    for (const HudShiftItem& it : hs.items)
        addrs.push_back(it.addr);
    std::map<u32, float> v;
    std::string how;
    LiveValues("C:\\no such install", hs, 1280, 800, addrs, v, how); // (no exe: the ini's addresses only)
    const float dx = (1280.0f / 800 - 4.0f / 3) * 0.3825f;              // 0.102 at 16:10 (HudShift.cpp line 263)
    CHECK_NEAR(dx, 0.102f, 1e-6f);
    CHECK_NEAR(v[0x4CFB69], -0.2670f - dx, 1e-6f);          // left: moved by -dx
    CHECK_NEAR(v[0x4CFB71], -0.2340f, 1e-6f);               // a bottom y: no Vertical entry
    CHECK_NEAR(v[0x45B95D], 0.4000f + dx, 1e-6f);           // right: +dx
    CHECK_NEAR(v[0x45BA2B], 0.4560f + dx * 1.25f, 1e-6f);   // its scale
    CHECK_NEAR(v[0x43E32A], 0.2950f + 0.02f, 1e-6f);        // the named group's dy; a top group's x is not shifted by Horizontal
    CHECK_NEAR(v[0x500000], 0.1f, 1e-6f);                   // the replaced group: written, never shifted
    CHECK_NEAR(v[0x500004], 0.2f + dx, 1e-6f);
    v.clear();
    LiveValues("C:\\no such install", hs, 1024, 768, addrs, v, how); // 4:3: no shift
    CHECK_NEAR(v[0x45B95D], 0.4000f, 1e-6f);
    // ---- HD Edition's patch list (FLDOCS\BinaryEdits.patch's grammar) and the states of its edits
    const std::string doc = "#comment\r\nFreelancer.exe 659be06fbbffd0b6cef48824471b94447ae5f65b. Base: Default No-CD EXE.\r\n"
                            "000004: Hex 0F 85 -> 90 E9 = Removes a limit. ~Someone\r\n"
                            "#000008: Int32 1 -> 2 = An installer option.* ~adoxa\r\n"
                            "00000C: Float32 0.25 -> 0.15 = A width. ~BC46\r\n"
                            "rp8.dll fbf6985e396ab37fe95689dd39f9fbced37b3aad. Base: Default from Freelancer 1.0.\r\n"
                            "000001: Int8 1 -> 2, 4, 8 = Alternatives. ~BC46\r\n";
    const std::vector<PatchEdit> exe = ReadPatchDoc(doc, "freelancer.exe");
    CHECK(exe.size() == 3);
    CHECK(exe.size() == 3 && exe[0].offset == 4 && exe[0].type == "Hex" && exe[0].original == "0F 85" && exe[0].replaced == "90 E9" &&
          exe[0].what == "Removes a limit.");
    CHECK(exe.size() == 3 && exe[1].optional && !exe[0].optional);
    std::vector<u8> bytes(16, 0);
    bytes[4] = 0x90, bytes[5] = 0xE9;                // applied
    const u32 one = 1;
    memcpy(&bytes[8], &one, 4);                       // the original
    const float other = 0.5f;
    memcpy(&bytes[12], &other, 4);                    // neither
    CHECK(exe.size() == 3 && PatchState(bytes, exe[0]) == "applied");
    CHECK(exe.size() == 3 && PatchState(bytes, exe[1]) == "original");
    CHECK(exe.size() == 3 && PatchState(bytes, exe[2]) == "other");
    const std::vector<PatchEdit> rp8 = ReadPatchDoc(doc, "rp8.dll");
    std::vector<u8> r8 = {0, 8};
    CHECK(rp8.size() == 1 && PatchState(r8, rp8[0]) == "applied"); // (any of the alternatives)
    // ---- the screen mapping between two interface projections
    ScreenMap m;
    m.fw = m.tw = 1280, m.fh = m.th = 800;
    m.from = m.to = {};
    m.from[0] = m.to[0] = 1.6f, m.from[5] = m.to[5] = 2.56f;
    float x = 1034.65f, y = 606.37f;
    m.Point(x, y, -1, 0, 0);
    CHECK_NEAR(x, 1034.65f, 1e-3f);
    CHECK_NEAR(y, 606.37f, 1e-3f);
    m.tw = 1920, m.th = 1200; // the same projection on a larger screen of the same ratio: a pure scale
    x = 640, y = 400;
    m.Point(x, y, -1, 0, 0);
    CHECK_NEAR(x, 960.0f, 1e-3f);
    CHECK_NEAR(y, 600.0f, 1e-3f);
    CHECK_NEAR(m.ScaleX(), 1.5f, 1e-6f);
}
