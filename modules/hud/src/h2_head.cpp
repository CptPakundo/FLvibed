// The head of who speaks to the player: h2_head.h.
#include "h2_head.h"

#include "clock.h"
#include "game/commwin.h"
#include "game/prof.h"
#include "game/render.h"
#include "game/render_picture.h"
#include "h2/h2_pictures.h"
#include "modelslot.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace h2head
{
namespace
{
struct State
{
    struct Kept
    {
        renderpicture::Picture pic;
        uint64_t whose = 0; // whom it is of
        uint32_t asked = 0; // when it was last drawn or shown (State::asks)
    } kept[3];              // (who speaks, who spoke before on his way out, and one for whoever comes meanwhile)
    int at = 0;             // the last one drawn
    uint32_t asks = 0;
    bool live = false;   // the game's window shows a head this frame
    bool going = false;  // ... no more, and the last picture of it fades away
    uint32_t face = 0;   // whose it is, while it was last live (commwin::Face)
    double since = 0, until = 0; // the given's clock when it came, and when the window closed or its line ended after that
    std::wstring who, words; // the line it says, while it was last live: its speaker's name (a station's has no object to go by), its words
    double us = 0, gameUs = 0; // the last picture's time on the CPU, the game's own draw's share of it
    h2::HeadOwner owner;
} g;
State::Kept* Of(uint64_t whose)
{
    for (State::Kept& k : g.kept)
        if (k.whose == whose && k.pic.shown)
            return k.asked = ++g.asks, &k;
    return nullptr;
}
void Lost()
{
    for (State::Kept& k : g.kept)
        renderpicture::Release(k.pic);
}
} // namespace

void Fill(h2::Model& m, bool on)
{
    const u32 recv = on ? commwin::Receiver() : 0;
    const bool was = g.live;
    // (the game's window goes on with a voice another speaker's line has taken the place of: that face is not his)
    const h2::ChatLine* const line = m.edges.spoken.empty() ? nullptr : &m.edges.spoken.front();
    g.live = g.owner.Shows(recv && commwin::HeadStands(recv), line, commwin::Face(recv));
    if (g.live)
        g.face = g.owner.face;
    if (g.live && !was)
        g.since = m.given.t;
    if (was && !g.live)
        g.until = m.given.t, g.going = !g.owner.lost; // (taken over: it goes with its drawer, no fade of its own under the other's)
    // THE HEAD STANDS AS LONG AS ITS LINE: the game closes its window with the voice, the words stand a reading time longer and their
    // drawer goes back after that - the head as it last was with them, never an empty place beside words still read
    const bool said = line && line->who.Has() && line->portrait.Has() && line->portrait.v && line->text.Has() && line->age.Has() && line->live.Has() && line->age.v < line->live.v;
    if (g.live)
        g.who = said ? line->who.v : std::wstring(), g.words = said ? line->text.v : std::wstring();
    else if (g.going && said && g.who == line->who.v && g.words == line->text.v)
        g.until = m.given.t;
    m.comm.gone.SetNone();
    if (g.going)
        m.comm.gone.Set(static_cast<float>(m.given.t - g.until));
    // (kept for the fade's length whatever the motion: its light is the light's moment's, h2_comm.h HeadLight, and the
    // elements hide a head whose light is 0)
    g.going = g.going && on && !g.live && g.kept[g.at].pic.shown && static_cast<float>(m.given.t - g.until) < h2::kTalkOutS;
    if (!g.going)
        m.comm.gone.SetNone();
    if (!g.live && !g.going)
        return m.comm.head.SetNone(), m.comm.face.SetNone(), m.comm.t.SetNone();
    m.comm.head.Set(h2::kHostHead), m.comm.face.Set(g.face), m.comm.t.Set(static_cast<float>(m.given.t - g.since));
}

void* Draw(void* device, int px, const h2::HeadLook& k, uint64_t whose, std::string& why)
{
    State::Kept* of = Of(whose);
    if (!g.live)
        return of ? of->pic.shown : nullptr; // (as it last was)
    if (!of)
        of = std::min_element(std::begin(g.kept), std::end(g.kept), [](const State::Kept& a, const State::Kept& b) { return a.asked < b.asked; }), of->whose = whose, of->asked = ++g.asks;
    g.at = static_cast<int>(of - g.kept);
    renderpicture::Picture& pic = of->pic;
    pic.shown = nullptr; // (until it is made)
    perf::Scope ps("hud2.core.head");
    const long long t0 = flclock::CostTicks();
    int sw = 0, sh = 0;
    modelslot::View view;
    render::AtDeviceLost(Lost);
    if (!render::ScreenSize(sw, sh) || !modelslot::ViewNow(view))
        return why = "the game's viewport does not read", nullptr;
    if (!renderpicture::Begin(pic, device, px, px))
        return why = std::string("the head's picture: ") + pic.why, nullptr;
    const long long t1 = flclock::CostTicks();
    const bool drew = commwin::DrawHead(commwin::Receiver(), px, px, sw, sh);
    g.gameUs = flclock::CostUs(t1, flclock::CostTicks());
    renderpicture::Form form;
    form.hologram = k.Light(), form.gain = k.gain, form.core = k.core;
    const bool made = renderpicture::End(pic, form, drew), back = modelslot::ViewBack(view);
    g.us = flclock::CostUs(t0, flclock::CostTicks());
    why = !drew ? "the game's draw of the head failed" : !made ? std::string("the head's picture: ") + pic.why : !back ? "the game's states after the head" : "";
    return why.empty() ? pic.shown : nullptr;
}

void* Last(uint64_t whose)
{
    const State::Kept* const of = Of(whose);
    return of ? of->pic.shown : nullptr;
}
void Forget() { g.live = g.going = false; }
void GiveBack() { Lost(), Forget(); }

std::string Status()
{
    char b[240];
    const renderpicture::Picture& pic = g.kept[g.at].pic;
    snprintf(b, sizeof b, "head: %s, %dx%d, pictures %u, surfaces made %u, our draws in the last %u, %.1f us (the game's draw %.1f), faults %u%s%s\n",
             g.live ? "live" : g.going ? "going" : "none", pic.w, pic.h, pic.drawn, pic.made, pic.draws, g.us, g.gameUs, commwin::HeadFaults(), *pic.why ? ", refused: " : "",
             pic.why);
    return b;
}
} // namespace h2head
