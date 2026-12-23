// modules\hud\src\navmap_layout.h (pure): the strip and the map's solver over the display matrix: nothing leaves the screen, nothing meets.
#include "test.h"

#include "../../modules/hud/src/navmap_layout.h"

#include <cwchar>

using namespace navlayout;

namespace
{
// Agency FB's capitals run about 0.46 em; the tab words of the design.
const int kChars[kMaxTabs] = {3, 9, 3, 6, 4, 4, 5};
struct Measure
{
    float operator()(int i, float size) const { return kChars[i] * 0.46f * size; }
};
struct Display
{
    float W, H;
    float side, laneTop, laneBottom;
};
// Normal's margins; Large's where the row says so
const Display kMatrix[] = {
    {3840, 2160, 0.05f, 0.91f, 0.95f},     {1920, 1080, 0.05f, 0.91f, 0.95f},  {2560, 1440, 0.05f, 0.91f, 0.95f},
    {1280, 800, 0.05f, 0.91f, 0.95f},      {1280, 800, 0.0125f, 0.945f, 0.985f}, {1920, 1200, 0.05f, 0.91f, 0.95f},
    {2560, 1080, 0.05f, 0.91f, 0.95f},     {3440, 1440, 0.05f, 0.91f, 0.95f},  {5120, 1440, 0.05f, 0.91f, 0.95f},
    {1024, 768, 0.05f, 0.91f, 0.95f},      {1600, 1200, 0.05f, 0.91f, 0.95f},  {1280, 1024, 0.05f, 0.91f, 0.95f},
};
} // namespace

void Test_navmap_layout()
{
    // the ruled numbers: 16:9 keeps 0.785 H between panels of about 0.39 H; 16:10 is 0.764 H with panels of 0.38 H
    {
        const MapOut o = Solve(3840, 2160, 0.05f);
        CHECK_NEAR(o.size, 0.785, 1e-4);
        CHECK_NEAR(o.panel, 0.39, 0.002);
        CHECK_NEAR(o.map.y0 / 2160, 0.115, 1e-4);
        CHECK_NEAR(o.map.y1 / 2160, 0.900, 1e-4);
        CHECK(!o.column);
    }
    {
        const MapOut o = Solve(1280, 800, 0.05f);
        CHECK_NEAR(o.size, 0.764, 1e-3);
        CHECK_NEAR(o.panel, 0.38, 1e-4);
        CHECK_NEAR(o.side, kGutterW, 1e-4);
    }
    // 21:9: the panels gain, the map keeps its height
    {
        const MapOut o = Solve(3440, 1440, 0.05f);
        CHECK_NEAR(o.size, 0.785, 1e-4);
        CHECK(o.panel > 0.40f);
    }
    // 4:3: the map at 0.70 H, one column of tabs for the left panel
    {
        const MapOut o = Solve(1024, 768, 0.05f);
        CHECK(o.column);
        CHECK_NEAR(o.size, kColumnMapH, 1e-4);
        CHECK(o.left.W() / 768 >= kColumnMin - 1e-4);
    }
    for (const Display& d : kMatrix)
    {
        // the map: on the screen, square, clear of both panels, above the lane
        const MapOut o = Solve(d.W, d.H, d.side);
        CHECK_NEAR(o.map.W(), o.map.H(), 0.5);
        CHECK(o.size <= kMapH + 1e-4f);
        CHECK(o.left.x0 >= -0.5f && o.right.x1 <= d.W + 0.5f);
        CHECK(!o.map.Overlaps(o.left) && !o.map.Overlaps(o.right));
        CHECK(o.map.y1 <= d.laneTop * d.H);
        CHECK(o.panel >= kPanelMin - 1e-4f);

        // the panels beside the game's own 0.49 H map, wherever it stands
        const float s = 0.49f * d.H, cx = d.W / 2, top = 0.30f * d.H;
        const MapOut a = Around(d.W, d.H, d.side, {cx - s / 2, top, cx + s / 2, top + s});
        CHECK(a.left.x0 >= -0.5f && a.right.x1 <= d.W + 0.5f);
        CHECK(!a.map.Overlaps(a.left) && !a.map.Overlaps(a.right));

        // a panel's chips stay in the panel; a tall panel moves up, it never runs into the lane
        Rect chip[8];
        const float bottom = Grid(a.right, d.H, a.right.y0, 8, 2, chip);
        for (int i = 0; i < 8; ++i)
            CHECK(chip[i].x0 >= a.right.x0 && chip[i].x1 <= a.right.x1 + 0.5f);
        CHECK(!chip[0].Overlaps(chip[1]) && !chip[0].Overlaps(chip[2]));
        const float height = bottom - a.right.y0;
        CHECK(PanelTop(a.right.y0, height, d.laneTop * d.H) + height <= d.laneTop * d.H + 0.5f);

        // the strip, five words and seven, K&M and pad
        for (int tabs : {5, 7})
            for (bool pad : {false, true})
            {
                StripIn in;
                in.W = d.W, in.H = d.H, in.side = d.side, in.laneTop = d.laneTop, in.laneBottom = d.laneBottom, in.tabs = tabs, in.bumpers = pad;
                in.bumperW = 0.05f * d.H;
                const StripOut st = Strip(in, Measure(), 5 * 0.46f * kWordH * d.H);
                // (5:4 in multiplayer alone runs past the middle: the words stand whole and the pills yield to the keep-out)
                if (tabs == 5 || d.W / d.H > 1.3f)
                {
                    CHECK(st.fits);
                    CHECK(st.box.x1 <= d.W * 0.5f + 0.5f);
                }
                CHECK_NEAR(st.box.x0, d.side * d.W, 0.5);
                CHECK(st.size >= in.floorH * d.H - 0.01f);
                for (int i = 0; i + 1 < tabs; ++i)
                    CHECK(st.word[i].x1 <= st.word[i + 1].x0 + 0.5f);
                CHECK(st.word[0].x0 >= st.box.x0 - 0.5f && st.word[tabs - 1].x1 <= st.box.x1 + 0.5f);
                CHECK(st.close.x1 <= d.W && !st.close.Overlaps(st.box));
            }
    }
    // a screen too narrow for its words: the size stops at the floor and says so; a word is never cut
    {
        StripIn in;
        in.W = 500, in.H = 800, in.tabs = 7;
        const StripOut st = Strip(in, Measure(), 40);
        CHECK(!st.fits);
        CHECK_NEAR(st.size, in.floorH * in.H, 0.01);
    }
    // StripFoot (the docked strip): under the game's room bar and the NeuroNet's icons as measured; where the bar lies above the screen's top (vanilla 1.1 at
    // 1280x800: its buttons end at y -19, base_pages 20261117_142555 010_, the strip's hot areas at 0..-3) the row of words still stands whole on the screen
    {
        const float H = 800, size = kWordH * H, pad = kStripPad * H;
        CHECK_NEAR(StripFoot(51 + 0.020f * H, 44 + 0.023f * H, size, pad), 67, 0.01); // HD Edition's (hot.strip ends at 67): unchanged
        const float foot = StripFoot(-19 + 0.020f * H, -20 + 0.023f * H, size, pad);
        CHECK(foot >= size * 1.7f + 2 * pad - 0.01f);
        CHECK(foot - pad - size * 1.7f >= 0); // the chips' top on the screen
        CHECK(StripFoot(-19 + 0.020f * H, -20 + 0.023f * H, size, pad) < 67); // never lower than HD Edition's place needs
        CHECK_NEAR(StripFoot(2160 * 0.0638f + 0.020f * 2160, 0, kWordH * 2160, kStripPad * 2160), 2160 * 0.0838f, 0.5); // 3840x2160: the bar's place stands
    }
    // ClearTop (GitHub 94): a box gives way below every keep-out it would meet, chained; one beside it or empty does not move it
    {
        const Rect column = {960, 300, 1240, 720};
        CHECK_NEAR(ClearTop(column, 180, 14, nullptr, 0), 300, 0.01);
        const Rect layers[1] = {{960, 103, 1240, 480}}; // the open LAYERS card at 1280x800 (the tester's frame)
        CHECK_NEAR(ClearTop(column, 180, 14, layers, 1), 494, 0.01);
        const Rect chain[3] = {{0, 0, 0, 0}, {960, 103, 1240, 480}, {1000, 500, 1100, 560}}; // an empty rect, then a card the first move lands on
        CHECK_NEAR(ClearTop(column, 180, 14, chain, 3), 574, 0.01);
        const Rect beside[2] = {{100, 300, 900, 700}, {960, 100, 1240, 290}}; // left of the column; above it, past the gap
        CHECK_NEAR(ClearTop(column, 180, 14, beside, 2), 300, 0.01);
    }
    // GrowOrWrap (GitHub 94): the box grows rightwards just enough; the edge caps it; a keep-out in the grown part or no room below makes it wrap at the
    // column's width; a box that already fits keeps the column's width
    {
        const Rect column = {960, 300, 1240, 720};
        Rect b = GrowOrWrap(column, 320, 1264, 180, 230, 14, nullptr, 0); // wants 1280: capped at the edge
        CHECK_NEAR(b.x1, 1264, 0.01);
        CHECK_NEAR(b.y0, 300, 0.01);
        CHECK_NEAR(b.y1, 480, 0.01);
        b = GrowOrWrap(column, 300, 1264, 180, 230, 14, nullptr, 0); // just enough
        CHECK_NEAR(b.x1, 1260, 0.01);
        b = GrowOrWrap(column, 250, 1264, 180, 180, 14, nullptr, 0); // fits: the column's width
        CHECK_NEAR(b.x1, 1240, 0.01);
        CHECK_NEAR(b.y1, 480, 0.01);
        const Rect margin[1] = {{1245, 250, 1280, 600}}; // a keep-out only the grown part meets: wrap where it stands
        b = GrowOrWrap(column, 300, 1264, 180, 230, 14, margin, 1);
        CHECK_NEAR(b.x1, 1240, 0.01);
        CHECK_NEAR(b.y0, 300, 0.01);
        CHECK_NEAR(b.y1, 530, 0.01);
        const Rect layers[1] = {{960, 103, 1240, 480}}; // the open LAYERS card meets both: the grown box under it
        b = GrowOrWrap(column, 300, 1264, 180, 230, 14, layers, 1);
        CHECK_NEAR(b.x1, 1260, 0.01);
        CHECK_NEAR(b.y0, 494, 0.01);
        const Rect low[1] = {{960, 103, 1240, 560}}; // no room for the grown box below the card: the wrapped one does not fit either (the caller hides it)
        b = GrowOrWrap(column, 300, 1264, 180, 230, 14, low, 1);
        CHECK_NEAR(b.x1, 1240, 0.01);
        CHECK(b.y1 > column.y1);
    }
}
