// modules\hud\src\h2\h2_standin.* and its life in h2_frame.cpp (pure): HUD 2's data-unknown stand-in. The light's life
// keeps the flash rule (at most two opposing pairs of 10 % changes in any second by default; two flashes only with the
// fade outside that second; C none) and is 0 before and after; the numbers by name refuse what they do not know. On the
// fight model with the target's range, its rate and its shield unknown: off (no StandIn, or style off) the frame is
// today's to the vertex; style A starts on the show edge, its shapes made once - a frame inside the life sends nothing and
// draws them in a light under 1, after the life the plan and the lists are today's again; C's sweep alone is sent while it
// moves; a target that is none starts nothing; an all-unknown card shows for its life (room bump) or as a strip, never
// placed (room fixed), hidden after; every unhide starts a life (rearm 0), a rearm keeps a second one back.
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_house.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
const h2::HouseSet& Houses(); // (h2_house_test.cpp: the house files)
}

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
bool Load(const char* name, h2::Model& m)
{
    const std::string path = g_test.fixtures + "\\hud2core\\" + name + ".txt";
    FILE* f = nullptr;
    std::string text;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    std::string err;
    return h2text::Read(text, m, err);
}
// the light's moment at a motion setting (0 full, 1 fades only, 2 none), as h2_life.cpp LifeStep makes it
h2::LifeNow At(int motion)
{
    h2::LifeNow n;
    n.moves = motion == 0, n.still = motion >= 2;
    return n;
}
// the most flashes inside any one second: pairs of light changes of 10 % or more, up and down
int PairsPerSecond(const h2::StandIn& s, int motion)
{
    std::vector<std::pair<float, int>> turns; // (when, +1 up / -1 down) each swing of 0.1 or more
    float ref = 0, t = 0;
    int dir = 0;
    for (; t < 3; t += 0.001f)
    {
        const float a = h2::StandLight(s, t, At(motion));
        const int d = a > ref ? 1 : -1;
        if (fabsf(a - ref) >= 0.1f && d != dir)
            turns.push_back({t, d}), dir = d, ref = a;
        else if ((dir > 0 && a > ref) || (dir < 0 && a < ref))
            ref = a;
    }
    int most = 0;
    for (size_t i = 0; i < turns.size(); ++i)
    {
        int n = 0;
        for (size_t j = i; j < turns.size() && turns[j].first - turns[i].first < 1.0f; ++j)
            ++n;
        most = std::max(most, n / 2);
    }
    return most;
}
size_t StandVerts(const h2::Frame& f)
{
    size_t n = 0;
    for (const h2::ElementOut& e : f.els)
        n += e.stand.lists.Count() + e.stand.sweep.Count();
    return n;
}
bool SamePlan(const h2::Frame& a, const h2::Frame& b)
{
    if (a.plan.size() != b.plan.size())
        return false;
    for (size_t i = 0; i < a.plan.size(); ++i)
        if (a.plan[i].layer != b.plan[i].layer || a.plan[i].first != b.plan[i].first || a.plan[i].count != b.plan[i].count || a.plan[i].light != b.plan[i].light)
            return false;
    return true;
}
} // namespace

void Test_h2_standin()
{
    // the light's life
    {
        h2::StandIn s;
        s.style = h2::kStandGhost;
        CHECK(fabsf(h2::StandLife(s, At(0)) - 1.20f) < 1e-4f);
        CHECK(h2::StandLight(s, -0.01f, At(0)) == 0 && h2::StandLight(s, 1.21f, At(0)) == 0 && h2::StandLight(s, 0.5f, At(0)) == s.peak);
        float most = 0;
        for (float t = 0; t < 1.3f; t += 0.002f)
            most = std::max(most, h2::StandLight(s, t, At(0)));
        CHECK(most <= s.peak + 1e-6f);
        CHECK(PairsPerSecond(s, 0) <= 2 && PairsPerSecond(s, 1) <= 1 && PairsPerSecond(s, 2) <= 1);
        h2::StandIn two = s;
        two.nFlash = 2;
        CHECK(h2::StandDips(two) == 2 && PairsPerSecond(two, 0) == 2); // (the appearing and two dips; the fade's fall, 1.09 s after it, is outside its second)
        h2::StandIn c = s; // (C: its sweep is its flash, nFlash makes no dips)
        c.style = h2::kStandSweep;
        CHECK(h2::StandDips(c) == 0 &&PairsPerSecond(c, 0) <= 1 && fabsf(h2::StandLife(c, At(0)) - 1.20f) < 1e-4f);
        // the defaults: the approved look, C (OW 5 Dec 17:21)
        const h2::StandIn d;
        CHECK(d.style == h2::kStandSweep && h2::StandDips(d) == 0);
        h2::StandIn off;
        off.style = h2::kStandOff;
        CHECK(h2::StandLife(off, At(0)) == 0 && h2::StandLight(off, 0.5f, At(0)) == 0);
        // the numbers by name
        h2::StandIn n;
        std::string why;
        CHECK(h2::StandSet(n, "style=A,env=short,nFlash=2,tHold=0.8,room=bump", why) && n.style == h2::kStandGhost && n.nFlash == 2 && n.room == h2::kRoomBump);
        h2::StandIn sh;
        CHECK(h2::StandSet(sh, "style=A,env=short", why) && fabsf(h2::StandLife(sh, At(0)) - 0.90f) < 1e-4f);
        const h2::StandIn kept = n;
        CHECK(!h2::StandSet(n, "style=Q", why) &&!h2::StandSet(n, "bogus=1", why) && n.style == kept.style &&
              n.nFlash == kept.nFlash);
        CHECK(h2::StandSet(n, "style=C", why) && h2::StandDips(n) == 0);
        h2::StandIn on;
        CHECK(h2::StandSet(on, "on", why) && on.style == h2::kStandSweep);
        // the words: one rule, "<FACT> DATA PENDING", no NO (OW 5 Dec 17:21)
        CHECK(h2::PartWord({"RANGE"}) == L"RANGE DATA PENDING" && h2::PartWord({"SHIELD", "SPEED"}) == L"SHIELD \x00B7 SPEED DATA PENDING" &&
              h2::PartWord({"RANGE", "SHIELD", "HULL"}) == L"DATA PENDING" && h2::PanelWord(h2::kElCard) == L"TARGET DATA PENDING" &&
              h2::PendingWord({}) == L"DATA PENDING");
        for (int k = 0; k < 8; ++k)
            CHECK(h2::PanelWord(k).find(L"NO ") == std::wstring::npos);
    }

    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.layout = &ShippedLayout();
    std::string why;
    h2::Model m;
    CHECK(Load("fight", m));
    m.target.range.Clear(), m.target.closing.Clear(), m.target.shield.Clear(); // (the partial model: lane_scratch unit4g partial.txt's card)
    const double t0 = m.given.t;
    auto before = [&](h2::Frame& f, const h2::FrameIn& fi) { // (the faked edge: a frame with nothing standing)
        h2::Model z = m;
        z.given.scene = h2::kSceneNone, z.given.t = t0 - 1.0 / 60;
        return f.Build(z, fi, why);
    };
    auto at = [&](h2::Frame& f, const h2::FrameIn& fi, double dt, const h2::Model* mm = nullptr) {
        h2::Model x = mm ? *mm : m;
        x.given.t = t0 + dt;
        return f.Build(x, fi, why);
    };
    // off: today's frame to the vertex (no StandIn, or its style off)
    h2::Frame today, offF;
    h2::StandIn offS;
    offS.style = h2::kStandOff;
    h2::FrameIn offIn = in;
    offIn.dataUnknown = &offS;
    CHECK(before(today, in) && at(today, in, 0) && at(today, in, 0.4));
    CHECK(before(offF, offIn) && at(offF, offIn, 0) && at(offF, offIn, 0.4));
    CHECK(SamePlan(today, offF) && StandVerts(offF) == 0 && today.cost.kept == offF.cost.kept);

    // A: made once on the edge, only its light through the life, today's after it
    h2::StandIn a;
    a.style = h2::kStandGhost;
    h2::FrameIn aIn = in;
    aIn.dataUnknown = &a;
    {
        h2::Frame f;
        CHECK(before(f, aIn) && at(f, aIn, 0));
        const h2::ElementOut* card = f.Find("card");
        CHECK(card && card->stand.live && card->stand.lists.Count() > 0 && !card->gaps.empty() && !card->stand.word.empty());
        // (past the panels' own coming, kFadeIn: at its end they take their guard against a bright scene, its list made once)
        CHECK(at(f, aIn, 1.0 / 60) && at(f, aIn, h2::kFadeIn + 0.05) && at(f, aIn, 0.4));
        bool lit = false;
        for (const h2::Draw& d : f.plan)
            lit = lit || (d.light > 0 && d.light < 1);
        CHECK(f.cost.sent == 0 && lit && fabsf(f.Find("card")->stand.light - a.peak) < 1e-4f);
        CHECK(f.cost.draws <= h2::CostBar::draws);
        printf("%s", f.Report().c_str());
        // (today's at the same moment: the rim's light for the fight that begins, h2_archrim.cpp RimEvents, is out by then)
        CHECK(at(today, in, 1.30) && at(f, aIn, 1.30) && StandVerts(f) == 0 && SamePlan(f, today) && f.cost.kept == today.cost.kept);
        // a target that is none (no target): the card starts nothing (None is no unknown)
        h2::Model nt = m;
        nt.target = h2::Target();
        nt.target.id.SetNone();
        h2::Frame g;
        h2::Model z = nt;
        z.given.scene = h2::kSceneNone;
        CHECK(g.Build(z, aIn, why) && at(g, aIn, 0.2, &nt) && g.Find("card")->stand.lists.Count() == 0);
    }
    // the arch's ghost (own shield unknown) stays out of the ship circle (its parts' keep-out circle, the hub's own geometry)
    {
        h2::Model s = m;
        s.own.shield.Clear();
        h2::Frame f;
        h2::Model z = s;
        z.given.scene = h2::kSceneNone, z.given.t = t0 - 1.0 / 60;
        CHECK(f.Build(z, aIn, why) && at(f, aIn, 0.4, &s));
        const h2::ElementOut* arch = f.Find("arch");
        CHECK(arch && arch->stand.lists.Count() > 0 && !arch->gaps.empty() && arch->gaps[0].keepR > 0);
        if (arch && !arch->gaps.empty())
        {
            const h2::UnknownPart& g = arch->gaps[0];
            int inside = 0, outside = 0;
            const std::vector<h2::V>& v = arch->stand.lists.v[h2::kLLight];
            for (size_t i = 0; i + 3 <= v.size(); i += 3)
            {
                const float cx = (v[i].x + v[i + 1].x + v[i + 2].x) / 3, cy = (v[i].y + v[i + 1].y + v[i + 2].y) / 3;
                const float d = sqrtf((cx - g.keepX) * (cx - g.keepX) + (cy - g.keepY) * (cy - g.keepY));
                (d < g.keepR - 3 ? inside : outside) += 1;
            }
            CHECK(inside == 0 && outside > 0);
        }
    }
    // C: the sweep's bars alone sent while they move, nothing once they have passed
    {
        h2::StandIn c;
        CHECK(h2::StandSet(c, "style=C", why));
        h2::FrameIn cIn = in;
        cIn.dataUnknown = &c;
        h2::Frame f;
        CHECK(before(f, cIn) && at(f, cIn, 0) && at(f, cIn, 0.05) && at(f, cIn, 0.1)); // (the rim's light for the fight that begins: sent in the frame after its first)
        size_t sweep = 0;
        for (const h2::ElementOut& e : f.els)
            sweep += e.stand.sweep.Count();
        CHECK(sweep > 0 && f.cost.sent == sweep);
        CHECK(at(f, cIn, 0.6) && at(f, cIn, 0.6 + 1.0 / 60) && f.cost.sent == 0);
    }
    // the all-unknown card: shown for its life (bump), a strip never placed (fixed); hidden after
    {
        h2::Model u;
        CHECK(Load("unknown", u)); // (every fact unknown: the card hidden whole today)
        h2::StandIn bump = a, fixedS = a;
        bump.room = h2::kRoomBump;
        for (const h2::StandIn* s : {&bump, &fixedS})
        {
            h2::FrameIn fi = in;
            fi.dataUnknown = s;
            h2::Frame f;
            h2::Model z = u;
            z.given.scene = h2::kSceneNone;
            CHECK(f.Build(z, fi, why) && at(f, fi, 0, &u) && at(f, fi, 0.4, &u));
            const h2::ElementOut* card = f.Find("card");
            CHECK(card->allUnknown && card->stand.lists.Count() > 0 && card->stand.word == "TARGET DATA PENDING");
            CHECK(s->room == h2::kRoomBump ? card->shown && card->stand.all : !card->shown && card->stand.strip);
            CHECK(at(f, fi, 1.4, &u) && !f.Find("card")->shown && StandVerts(f) == 0);
        }
        // under the bars (a flight's first frame, a scene's end) the Neural Net panel, a marked row, does not come up empty with that word
        // (Save4396 loaded, 22 Dec 2026); its life starts with the flight
        h2::EdgesLook edges;
        h2::FrameIn fi = in;
        fi.dataUnknown = &bump, fi.edges = &edges;
        h2::Frame f;
        h2::Model z = u, bars = u;
        z.given.scene = h2::kSceneNone, bars.given.bars = true;
        CHECK(f.Build(z, fi, why) && at(f, fi, 0, &bars) && at(f, fi, 0.1, &bars));
        CHECK(!f.Find("nn")->shown && StandVerts(f) == 0);
        CHECK(at(f, fi, 0.2, &u) && at(f, fi, 0.6, &u) && f.Find("nn")->shown && f.Find("nn")->stand.all);
        CHECK(at(f, fi, 0.7, &bars) && !f.Find("nn")->shown && StandVerts(f) == 0);
    }
    // every unhide starts a life (rearm 0); a rearm of 5 s keeps the second one back
    {
        for (float rearm : {0.0f, 5.0f})
        {
            h2::StandIn r = a;
            r.rearm = rearm;
            h2::FrameIn fi = in;
            fi.dataUnknown = &r;
            h2::Frame f;
            h2::Model z = m;
            CHECK(before(f, fi) && at(f, fi, 0) && at(f, fi, 1.5) && StandVerts(f) == 0);
            z.given.scene = h2::kSceneNone, z.given.t = t0 + 2.0;
            CHECK(f.Build(z, fi, why) && at(f, fi, 2.5));
            CHECK((f.Find("card")->stand.lists.Count() > 0) == (rearm == 0));
        }
    }
    // the dial's word (the maintainer's card, 5 Dec 18:06: "Approve, move the word"): in its slot over the crown, its lower line
    // a margin over the arch's outline - the rim, the ship circle's ring, the plate when it shows - and over every vertex the
    // arch draws, at every size, in every house, for each part that can be unknown (before: the speed's slot or an arc's side)
    {
        h2::StandIn c; // (the defaults: C)
        h2::FrameIn fi = in;
        fi.dataUnknown = &c;
        fi.houses = &h2test::Houses();
        std::vector<std::string> houses = {""};
        for (const h2::HouseRow& r : fi.houses->rows)
            houses.push_back(r.id);
        const int sizes[][2] = {{1024, 768}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
        int placed = 0, cases = 0;
        for (const auto& wh : sizes)
            for (const std::string& house : houses)
                for (int k = 0; k < 7; ++k) // shield, hull, throttle, speed, shield + speed, shield with the hull low (the plate), all four
                {
                    h2::Model s = m;
                    s.given.W = wh[0], s.given.H = wh[1], s.given.house = house;
                    if (k == 0 || k == 4 || k == 5 || k == 6)
                        s.own.shield.Clear();
                    if (k == 1 || k == 6)
                        s.own.hull.Clear();
                    if (k == 2 || k == 6)
                        s.own.throttle.Clear();
                    if (k == 3 || k == 4 || k == 6)
                        s.own.speed.Clear();
                    if (k == 5)
                        s.own.hull.Set(0.1f);
                    h2::Model z = s;
                    z.given.scene = h2::kSceneNone, z.given.t = t0 - 1.0 / 60;
                    h2::Frame f;
                    ++cases;
                    if (!(f.Build(z, fi, why) && at(f, fi, 0.4, &s)))
                    {
                        CHECK(!"the frame builds");
                        continue;
                    }
                    const h2::ElementOut* arch = f.Find("arch");
                    const auto* g = arch ? static_cast<const reticleview::Geometry*>(arch->kindState.get()) : nullptr;
                    if (!(arch && arch->shown && g && arch->stand.live && !arch->stand.word.empty()))
                    {
                        printf("  arch's word: none at %dx%d house '%s' case %d\n", wh[0], wh[1], house.c_str(), k);
                        CHECK(!"the arch's word drawn");
                        continue;
                    }
                    const h2::StandBox& t = arch->stand.tab;
                    // (h2_arch.cpp kArch.wordGap 0.010 H; at least 0.0095 H asked here)
                    const float u = wh[1] / 1080.0f, gap = 0.0095f * wh[1], top = std::min(g->crownY, g->hubY - g->hubR - 0.8f * u);
                    // the highest vertex the arch draws over the word's width: its lines' dark under them (their extent: the
                    // glows' strips run on, added, to where they fall under half a level, ~0.05 H, Painter::Neon), the glass,
                    // the plate's glass and its words; not the added layers (light, cells, glow: halos)
                    float ink = 1e30f;
                    for (const h2::Lists* l : {&arch->kept, &arch->words})
                        for (int ly = 0; ly < h2::kLayers; ++ly)
                            if (ly == h2::kLDim || ly == h2::kLBed || ly == h2::kLInk || ly == h2::kLStroke || ly == h2::kLWords)
                                for (const h2::V& v : l->v[ly])
                                    if (v.x >= t.x0 && v.x <= t.x1)
                                        ink = std::min(ink, v.y);
                    const bool ok = t.y1 <= top - gap && t.y1 <= ink && t.y0 >= 0 && t.x0 >= 0 && t.x1 <= wh[0] && fabsf((t.x0 + t.x1) / 2 - g->cx) < 0.5f;
                    if (!ok)
                        printf("  arch's word at %dx%d house '%s' case %d: box %g,%g-%g,%g, the outline's top %g, the highest ink %g\n", wh[0], wh[1], house.c_str(), k, t.x0,
                               t.y0, t.x1, t.y1, top, ink);
                    CHECK(ok);
                    placed += ok;
                }
        printf("  the arch's word clear of its outline: %d of %d cases (%zu houses, 4 sizes)\n", placed, cases, houses.size());
    }
}
