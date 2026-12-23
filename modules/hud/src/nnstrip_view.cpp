// The NeuroNet strip's drawing, pure: nnstrip_view.h.
#include "nnstrip_view.h"

#include "chiplook.h"
#include "game/nntabs.h"
#include "h2/h2_buttonnames.h" // the tabs' names
#include "ui/glyphs.h"
#include "ui/hud2_kit.h"

#include <algorithm>

namespace nnstrip
{
using namespace hud2kit;

void DrawStrip(const StripScene& s, HotFn hot, void* ctx, StripDrawn& d)
{
    using namespace navlayout;
    const float W = s.W, H = s.H;
    // along the top of the screen, centred: the bottom lane is the prompts' (the maintainer, 7 Nov 2026). It slides in from the flight HUD's NEURAL NET at the top left, its words fading up
    StripIn in;
    in.W = W, in.H = H, in.side = s.side, in.laneTop = s.laneTop, in.laneBottom = s.laneBottom;
    in.floorH = s.floorH, in.tabs = s.tabs, in.bumpers = s.pad;
    const float glyphH = s.pad ? s.bumperW / GlyphWidth(glyphs::LB, 1.0f) : 0; // (as high as the bumper whose width it was laid out for)
    in.bumperW = s.bumperW;
    auto measure = [](int i, float size) { return TextWidth(h2::NnTabWord(i), size); };
    const float closeW = TextWidth(L"CLOSE", kWordH * H);
    StripOut o = Strip(in, measure, closeW);
    const float shift = (W - o.box.W()) / 2 - o.box.x0;
    o.box.x0 += shift, o.box.x1 += shift, o.lbX += shift, o.rbX += shift;
    for (int i = 0; i < in.tabs; ++i)
        o.word[i].x0 += shift, o.word[i].x1 += shift;
    o.close.y0 = s.closeTop, o.close.y1 = s.closeBottom;
    d.box = d.outer = o.box;
    d.close = {};
    d.tabs = std::min(in.tabs, kMaxTabs);
    for (int i = 0; i < d.tabs; ++i)
        d.word[i] = o.word[i];
    const float rest = 1 - s.slide, eased = 1 - rest * rest * rest;
    SetOffset(-shift * (1 - eased), 0);
    SetAlpha(eased);
    Plate(o.box.x0, o.box.y0, o.box.x1, o.box.y1, 0.008f * H, kTL | kBR, 0.80f, kChrome, 0.45f);
    if (s.pad)
    {
        const float cy = (o.box.y0 + o.box.y1) / 2;
        Glyph(glyphs::LB, o.lbX, cy, glyphH, Argb(kChrome, 1));
        Glyph(glyphs::RB, o.rbX, cy, glyphH, Argb(kChrome, 1));
        if (s.docked) // View closes the NeuroNet docked as in flight: its badge just left of the strip (the maintainer's yes to Shockwave, 7 Nov 2026)
        {
            Glyph(glyphs::VIEW, o.box.x0 - 0.010f * H - GlyphWidth(glyphs::VIEW, glyphH) / 2, cy, glyphH, Argb(kChrome, 1));
            d.outer.x0 = o.box.x0 - 0.010f * H - GlyphWidth(glyphs::VIEW, glyphH);
        }
    }
    for (int i = 0; i < in.tabs; ++i)
    {
        const int slot = hot ? hot(ctx, o.word[i], i) : -1;
        skinchip::Tab(o.word[i], h2::NnTabWord(i), o.size, i == s.tab, slot >= 0 && slot == s.hover);
    }
    SetOffset(0, 0), SetAlpha(1);
    if (!s.pad) // (the pad has its B pill there; the open chat line shares the lane left of it: chatline.h Share)
    {
        const int slot = hot ? hot(ctx, o.close, -1) : -1;
        skinchip::Chip(o.close, L"CLOSE", o.size, slot >= 0 && slot == s.hover ? skinchip::Look::Hover : skinchip::Look::Plain);
        d.close = o.close;
    }
}

int Tape::Hot(void* ctx, const navlayout::Rect& r, int tab)
{
    Tape& t = *static_cast<Tape*>(ctx);
    const int slot = t.hot ? t.hot(t.ctx, r, tab) : -1;
    if (t.answers)
        t.answers->push_back(slot);
    return slot;
}

void ToViewOut(const StripDrawn& d, page::ViewOut& out)
{
    out.nHits = 0;
    auto add = [&](const navlayout::Rect& r, int action)
    {
        if (out.nHits < page::ViewOut::kHits)
            out.hits[out.nHits++] = {r.x0, r.y0, r.x1, r.y1, action, 0};
    };
    for (int i = 0; i < d.tabs; ++i)
        add(d.word[i], i);
    add(d.box, -2);
    add(d.outer, -3);
    if (d.close.x1 > d.close.x0)
        add(d.close, -1);
}

namespace
{
struct Replay
{
    const std::vector<int>* answers = nullptr;
    size_t at = 0;
    bool over = false;
    static int Hot(void* ctx, const navlayout::Rect&, int)
    {
        Replay& r = *static_cast<Replay*>(ctx);
        if (r.at >= r.answers->size())
            return r.over = true, -1;
        return (*r.answers)[r.at++];
    }
};
} // namespace

void StripView(const page::ViewIn&, const void* model, page::PageState&, page::ViewOut& out)
{
    const StripScene& s = *static_cast<const StripScene*>(model);
    Replay tape;
    tape.answers = &s.hot;
    StripDrawn d;
    DrawStrip(s, s.hotOn ? Replay::Hot : nullptr, &tape, d);
    ToViewOut(d, out);
    out.used = tape.over || tape.at != s.hot.size() ? -1.0f : 0.0f;
}
} // namespace nnstrip
