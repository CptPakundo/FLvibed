// FLvibed - the NeuroNet strip's drawing, pure (bench takeover unit 10; moved unchanged out of nnstrip.cpp Draw): the plate
// along the top, the pad's LB / RB and View badge, the tab words with the open one lit, the mouse's CLOSE chip in the bottom lane,
// laid out by navmap_layout.h Strip and drawn through core\ui\hud2_kit and chiplook as a function of what the host read
// (StripScene). The click box is the host's (a callback: the strip's own, or a recording's tape). nnstrip.cpp is the host; the
// design bench draws it again from a recorded scene (page id "nnstrip", through the pages' scene recorder: StripView).
#pragma once
#include "navmap_layout.h"
#include "pages/page_view.h"
#include "fields.h"

#include <vector>

namespace nnstrip
{
constexpr const char* kSceneId = "nnstrip";

// What the strip is drawn from (pixels unless named).
struct StripScene
{
    float W = 0, H = 0;
    float side = 0, laneTop = 0, laneBottom = 0, floorH = 0; // navmap_layout.h StripIn (fractions)
    int tabs = 5;          // the tabs shown (nntabs::Count): the first `tabs` of nntabs::kTabs
    bool pad = false;      // the pad's form: LB / RB at the ends, no CLOSE chip
    float bumperW = 0;     // one bumper glyph's width (the pad's)
    float closeTop = 0, closeBottom = 0; // the mouse's CLOSE chip's band (the bottom lane, pixels)
    float slide = 1;       // the slide in, after this frame's step: 0 at the top left, 1 in place
    int tab = -1;          // the open tab's index, -1 none
    int hover = -1;        // the click box's hovered slot
    bool docked = false;   // docked: the pad's View badge beside the plate
    std::vector<int> hot;  // a recording's click box answers, in the strip's order (a replay answers from them)
    bool hotOn = false;    // the game's strip had a click box
};
// Where it stood: the plate, the plate with the View badge, the mouse's CLOSE (empty on the pad), each word's box.
struct StripDrawn
{
    navlayout::Rect box, outer, close;
    navlayout::Rect word[navlayout::kMaxTabs];
    int tabs = 0;
};
// The click box: `tab` the word's index, -1 the CLOSE chip; returns its slot, -1 none.
using HotFn = int (*)(void* ctx, const navlayout::Rect& r, int tab);
void DrawStrip(const StripScene& s, HotFn hot, void* ctx, StripDrawn& out);

// A recording's click box: the host's answers, each kept in `answers`.
struct Tape
{
    HotFn hot = nullptr;
    void* ctx = nullptr;
    std::vector<int>* answers = nullptr;
    static int Hot(void* ctx, const navlayout::Rect& r, int tab);
};
// The strip's boxes as the scene's hit boxes (action: the tab's index, -1 CLOSE; arg 0), the game's and the bench's alike.
void ToViewOut(const StripDrawn& d, page::ViewOut& out);
// The strip drawn again from a scene (`model`: a StripScene) as a page view; ViewOut::used -1 when the click box was asked more
// or fewer times than the game's.
void StripView(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);

template <class V> void Fields(V& v, StripScene& x)
{
    v("W", x.W), v("H", x.H), v("side", x.side), v("lane_top", x.laneTop), v("lane_bottom", x.laneBottom), v("floor_h", x.floorH);
    v("tabs", x.tabs), v("pad", x.pad), v("bumper_w", x.bumperW), v("close_top", x.closeTop), v("close_bottom", x.closeBottom);
    v("slide", x.slide), v("tab", x.tab), v("hover", x.hover), v("docked", x.docked), v("hot", x.hot), v("hot_on", x.hotOn);
}
} // namespace nnstrip

FLV_FIELDS_PIN(nnstrip::StripScene, FLV_ARCH_SIZE(76, 96), 17);
