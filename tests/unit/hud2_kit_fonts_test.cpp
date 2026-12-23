// The kit's font sets (core\ui\hud2_kit.cpp Fonts, kFontSets): the passes of one frame ask up to four text sizes (PX4's
// panels at the floor, HUD 2's KitTextPx, the strip and chat line's 0.026 H, the prompt bar's x hud_scale x text_size): each
// size's atlas is built once and the sets swap after that, the least recently used given up first; a set taken back draws
// what a fresh build of its size draws (its widths the same). Synthetic source (kitlist), no game, no device.
#include "test.h"

#include "../../tools/bench/kitlist.h"

#include <string>

static unsigned Builds()
{
    const std::string s = hud2kit::Status();
    const size_t at = s.find("builds=");
    return at == std::string::npos ? 0u : static_cast<unsigned>(strtoul(s.c_str() + at + 7, nullptr, 10));
}

void Test_hud2_kit_fonts()
{
    std::string why;
    CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
    void* dev = kitlist::Device();
    const int W = 1280, H = 800;
    const std::wstring s = L"RANGE 427 M";
    // four sizes in one frame, as at 1280x800 with hud_scale 130 (PX4 20, HUD 2 24, the strip 21, the prompt bar 27): each
    // built at most once over ten frames (two sets rebuilt one on every switch: ~40 builds)
    const int sizes[4] = {20, 24, 21, 27};
    float first[4] = {}, last[4] = {};
    const unsigned b0 = Builds();
    for (int frame = 0; frame < 10; ++frame)
        for (int i = 0; i < 4; ++i)
        {
            CHECK(hud2kit::Begin(dev, W, H, sizes[i]));
            CHECK(hud2kit::TextPx() == sizes[i]);
            const float w = hud2kit::TextWidth(s, static_cast<float>(sizes[i]), 0);
            (frame == 0 ? first : last)[i] = w;
            hud2kit::End();
            kitlist::Take();
        }
    CHECK(Builds() - b0 <= 4);
    for (int i = 0; i < 4; ++i) // (a set taken back measures as it was built)
        CHECK(first[i] > 0 && first[i] == last[i]);

    // a fifth size gives up the least recently used (20 here): the three most recent stay, 20 is built again
    const unsigned b1 = Builds();
    CHECK(hud2kit::Begin(dev, W, H, 31));
    hud2kit::End();
    kitlist::Take();
    CHECK(Builds() - b1 == 1);
    for (int px : {27, 21, 24})
    {
        CHECK(hud2kit::Begin(dev, W, H, px));
        hud2kit::End();
        kitlist::Take();
    }
    CHECK(Builds() - b1 == 1);
    CHECK(hud2kit::Begin(dev, W, H, 20));
    CHECK(hud2kit::TextWidth(s, 20.0f, 0) == first[0]); // (built again: the same widths)
    hud2kit::End();
    kitlist::Take();
    CHECK(Builds() - b1 == 2);
}
