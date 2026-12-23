// The drawer's device state as the game's device holds it (tools\bench\classic\cmd.h; audit 326_ "PROOFS 2"): one device
// texture per content (TextureContentKey), the texture matrices left standing (Stage::ttSet) and the pass's entry matrices from
// the capture (EntryTransform). The pixels they decide are measured by frame_check.ps1; these are the rules.
#include "test.h"

#include "../../tools/bench/classic/cmd.h"

#include <vector>

void Test_bench_drawstate()
{
    using namespace classic;
    // the same content in two objects (a native texture and the capture's): one key; any level or the format apart: another
    Texture a, b;
    a.w = b.w = 4, a.h = b.h = 4, a.format = b.format = 0x31545844u;
    a.levels = b.levels = {std::vector<u8>(8, 1), std::vector<u8>(8, 2), std::vector<u8>(8, 3)};
    a.id = "HUD_NN_tray", b.id = "8e3c5e1a8bc535c3";
    CHECK(TextureContentKey(a) == TextureContentKey(b));
    b.levels[2][0] = 4; // (a lower level apart, level 0 the same: TextureHash alone would call them equal)
    CHECK(TextureContentKey(a) != TextureContentKey(b));
    b.levels = a.levels, b.format = 0x33545844u;
    CHECK(TextureContentKey(a) != TextureContentKey(b));
    // a stage sets its matrix unless told otherwise (a capture's draw holds the device's)
    CHECK(Stage{}.ttSet);
    // the entry matrix: the first draw's, unless that draw sets its own (TEXTURETRANSFORMFLAGS on)
    std::vector<DrawCmd> d(2);
    d[0].st[1].tt[0] = 3, d[0].st[1].tt[5] = 3;
    d[0].st[0].tss[24] = 2;
    std::array<float, 16> tt{};
    CHECK(!EntryTransform(d, 0, tt));
    CHECK(EntryTransform(d, 1, tt) && tt[0] == 3 && tt[5] == 3);
    std::vector<DrawCmd> none;
    CHECK(!EntryTransform(none, 0, tt));
}
