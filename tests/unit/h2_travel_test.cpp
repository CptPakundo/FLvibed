// modules\hud\src\h2\h2_travel.* (pure): the held target's block over its bracket (OW 2634) - its name with the range at its right, the
// shield's bar, the hull's. Its place: above; at the screen's top or by a panel the nearest free place to that, never on a panel and
// never on the bracket; another one only with room to spare, so a target that trembles on its way along an edge never has it shuttle. In
// a frame: the crosshair laid on the target or led past it never moves the block and never takes its bars, and where the crosshair's rows
// lie under it it is drawn after them, a waypoint's diamond on a panel at the same time or not; a target that speaks on the comm shows it
// (OW 2646), on the screen and at its edge arrow.
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_middle.h"
#include "../../modules/hud/src/h2/h2_situation.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_travel.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cstdio>
#include <string>
#include <vector>

#include <functional>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
h2::KeepOut Box(float x0, float y0, float x1, float y1)
{
    h2::KeepOut k;
    k.x0 = x0, k.y0 = y0, k.x1 = x1, k.y1 = y1;
    return k;
}
bool Read(const char* path, std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, (g_test.fixtures + path).c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    return true;
}
std::string Said(const h2::ElementOut& e)
{
    for (const std::string& s : e.drew)
        if (s.rfind("travel:", 0) == 0)
            return s;
    return {};
}
bool Has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
// a host's worker that takes every job and has not come round to it yet (FrameIn::later: a full PC)
std::vector<std::function<void()>> g_jobs;
bool Later(std::function<void()> job) { return g_jobs.push_back(std::move(job)), true; }
// the edge arrow as the report says it: its anchor
bool ArrowAt(const std::string& said, float& x, float& y)
{
    const size_t at = said.find("the edge arrow at ");
    return at != std::string::npos && sscanf_s(said.c_str() + at, "the edge arrow at %f,%f", &x, &y) == 2;
}
// a block's places on its way: `back` counts the leaps (over `leap` px in a step) that go back, within 20 steps, to where one before went from
struct Walk
{
    struct Leap
    {
        int step;
        float to, down;
    };
    std::vector<Leap> leaps; // (the place each went from)
    int step = 0, back = 0;
    float to = 0, down = 0, leap = 30;
    void Step(float t, float d)
    {
        if (step && hypotf(t - to, d - down) > leap)
        {
            for (const Leap& l : leaps)
                back += step - l.step <= 20 && hypotf(t - l.to, d - l.down) <= 15;
            leaps.push_back({step, to, down});
        }
        ++step, to = t, down = d;
    }
};
// the target's block as the report says it (h2_travel.cpp MeasureTravel), and its mark's pass (h2_frame.h Slot::apart); -1: none
bool BlockBox(const std::string& said, float (&b)[4], std::string& how)
{
    const size_t at = said.find("its block (name and range, bars) "), px = said.find(" px (moved", at);
    const size_t num = px == std::string::npos ? px : said.rfind(", ", px);
    float w = 0, h = 0;
    if (at == std::string::npos || num == std::string::npos || sscanf_s(said.c_str() + num, ", %f,%f %f x %f", &b[0], &b[1], &w, &h) != 4)
        return false;
    how = said.substr(at + 33, num - at - 33), b[2] = b[0] + w, b[3] = b[1] + h;
    return true;
}
int BlockPass(const h2::ElementOut& e)
{
    for (size_t i = 0; i < e.slotsUsed; ++i)
        if (e.slots[i].apart)
            return e.slots[i].pass;
    return -1;
}
} // namespace

void Test_h2_travel()
{
    using namespace h2;
    // ---- the place
    {
        StackAsk a;
        a.x = 960, a.y = 500, a.half = 50, a.w = 200, a.h = 60, a.gap = 10, a.off = 8, a.back = 16, a.W = 1920, a.H = 1080;
        const StackAt none;
        StackAt at = PlaceStack(a, {}, none);
        CHECK(at.side == kStackAbove && at.x0 == 860 && at.y0 == 380 && at.to == 0 && at.down == 0);
        // (a panel over half of it: aside along its row, against the panel's clearance)
        at = PlaceStack(a, {Box(950, 300, 1500, 430)}, none);
        CHECK(at.side == kStackAbove && at.y0 == 380 && at.x0 + a.w <= 942 && at.x0 + a.w >= 940);
        // (a panel in its middle: the side it is on is kept until the other is `back` px nearer)
        const std::vector<KeepOut> post = {Box(945, 300, 965, 430)};
        CHECK(PlaceStack(a, post, none).to > 0);
        a.x = 945, at = PlaceStack(a, post, none);
        CHECK(at.side == kStackAbove && at.to < 0);
        a.x = 960, at = PlaceStack(a, post, at);
        CHECK(at.side == kStackAbove && at.to < 0);
        a.x = 975, at = PlaceStack(a, post, at);
        CHECK(at.side == kStackAbove && at.to > 0);
        a.x = 960;
        // (the arch's disc: off its edge at the row's own height)
        KeepOut disc = Box(960, 300, 1160, 500);
        disc.circle = true, disc.cx = 1060, disc.cy = 400, disc.r = 100;
        at = PlaceStack(a, {disc}, none);
        CHECK(at.side == kStackAbove && at.x0 + a.w <= 952 && at.x0 + a.w >= 950);
        // (a panel over the whole row: under the bracket)
        const StackAt low = at = PlaceStack(a, {Box(300, 200, 1600, 430)}, none);
        CHECK(at.side == kStackUnder && at.x0 == 860 && at.y0 == 560);
        // (over the row free again by 5 px: it stays under, until that is lost; then back above with none to spare)
        CHECK(PlaceStack(a, {Box(300, 200, 1600, 367)}, low).side == kStackUnder);
        CHECK(PlaceStack(a, {Box(300, 200, 1600, 367), Box(300, 540, 1600, 700)}, low).side == kStackAbove);
        CHECK(PlaceStack(a, {Box(300, 200, 1600, 350)}, low).side == kStackAbove);
        // (a panel that reaches a few px into the row: a little higher or lower, not aside nor under)
        at = PlaceStack(a, {Box(300, 420, 1600, 470)}, none);
        CHECK(at.side == kStackFree && at.to == 0 && at.y0 + a.h <= 412 && at.y0 + a.h >= 410);
        // (panels over both rows: the nearest free place, clear of them and of the bracket)
        const std::vector<KeepOut> two = {Box(700, 300, 1220, 430), Box(700, 540, 1220, 700)};
        at = PlaceStack(a, two, none);
        CHECK(at.side == kStackFree);
        for (const KeepOut& k : two)
            CHECK(at.x0 + a.w <= k.x0 - a.off || at.x0 >= k.x1 + a.off || at.y0 + a.h <= k.y0 - a.off || at.y0 >= k.y1 + a.off);
        CHECK(at.x0 + a.w <= a.x - a.half || at.x0 >= a.x + a.half || at.y0 + a.h <= a.y - a.half || at.y0 >= a.y + a.half);
        // (a free place that is still free is kept, the target a little on, though its mirror image is a bit nearer now)
        a.x = 963;
        const StackAt on = PlaceStack(a, two, at);
        CHECK(on.side == kStackFree && on.to == at.to && on.down == at.down);
        a.x = 960;
        // (no room at all: not drawn)
        CHECK(PlaceStack(a, {Box(0, 0, 1920, 1080)}, none).side == kStackNone);
        // (the screen's top: at its edge, nearer the bracket, never on it; then under it; from there back above only with `back` px to spare)
        a.y = 115, at = PlaceStack(a, {}, none);
        CHECK(at.to == 0 && at.y0 == 0 && at.y0 + a.h <= a.y - a.half);
        a.y = 105, at = PlaceStack(a, {}, at);
        CHECK(at.side == kStackUnder && at.to == 0);
        a.y = 115, at = PlaceStack(a, {}, at);
        CHECK(at.side == kStackUnder);
        a.y = 125, at = PlaceStack(a, {}, at);
        CHECK(at.side == kStackUnder && PlaceStack(a, {}, none).side == kStackAbove);
        a.y = 140;
        CHECK(PlaceStack(a, {}, at).side == kStackAbove);
        // (the screen's side: whole on the screen, against its edge; the margin holds there as at the top)
        a.y = 500, a.x = 1900;
        at = PlaceStack(a, {}, none);
        CHECK(at.side == kStackAbove && at.x0 + a.w == 1920);
        // (... and as far in from every edge as it is asked: its last letter whole)
        a.edge = 11;
        for (const P& q : {P{1900, 500}, P{20, 500}, P{960, 90}, P{1900, 90}, P{960, 1060}})
        {
            a.x = q.x, a.y = q.y, at = PlaceStack(a, {}, none);
            CHECK(at.side != kStackNone && at.x0 >= 11 && at.y0 >= 11 && at.x0 + a.w <= 1909 && at.y0 + a.h <= 1069);
        }
        a.edge = 0, a.y = 500;
        for (const bool right : {true, false})
        {
            auto wall = [&](float room) { return std::vector<KeepOut>{right ? Box(300, 200, 1912 - room, 430) : Box(8 + room, 200, 1600, 430)}; }; // (`room` px over the row)
            a.x = right ? 1820.0f : 100.0f;
            at = PlaceStack(a, wall(150), none);
            CHECK(at.side == kStackUnder && PlaceStack(a, wall(204), at).side == kStackUnder && PlaceStack(a, wall(204), none).side == kStackAbove);
            CHECK(PlaceStack(a, wall(240), at).side == kStackAbove);
        }
        // (A TARGET THAT COMES NEAR UNTIL IT FILLS THE SCREEN, and goes by: the block goes to the screen's top - or to the foot of the panel there -
        // and stands there over the bracket's top, no leap; the bracket no larger than two of the block: under it, as above)
        for (const bool panel : {false, true})
        {
            const std::vector<KeepOut> keep = panel ? std::vector<KeepOut>{Box(700, 0, 1300, 60)} : std::vector<KeepOut>();
            StackAt last;
            float leap = 0, y = 0;
            int on = 0;
            for (int i = 0; i <= 600; ++i)
            {
                // (nearer: 50 to 280 px, its middle the screen's; then, as large, up to the screen's top and out)
                a.half = std::min(280.0f, 50.0f + i), a.x = 960, a.y = i < 230 ? 400.0f : 400.0f - (i - 230);
                last = PlaceStack(a, keep, last);
                CHECK(last.side != kStackNone && last.x0 == 860);
                leap = std::max(leap, i ? fabsf(last.y0 - y) : 0.0f), y = last.y0;
                const bool over = OnBracket(a, last.x0, last.y0);
                on += over;
                CHECK(!over || (last.y0 <= (panel ? 69.0f : 0.0f) && a.y + a.half - (last.y0 + a.h) >= 2 * a.h));
                if (a.y < 30)
                    break;
            }
            CHECK(leap <= 1.01f && on > 200);
        }
        // ... and one that trembles by 6 px at the least height it may leave under the block: one change of place at most each way it goes
        {
            StackAt last;
            int hops = 0, seen[2] = {};
            uint32_t seed = 5;
            a.half = 100, a.x = 960; // (twice the block's height under it until its middle is 80 px down, one and a half times until 50)
            for (int i = 0; i < 900; ++i)
            {
                a.y = (i < 450 ? 110.0f - i / 5.0f : 20.0f + (i - 450) / 5.0f) + static_cast<float>((seed = seed * 1103515245 + 12345) >> 16 & 7) * 12 / 7 - 6;
                const StackAt at = PlaceStack(a, {}, last);
                const bool on = OnBracket(a, at.x0, at.y0);
                CHECK(at.side != kStackNone && (!on || a.y + a.half - (at.y0 + a.h) >= 1.5f * a.h - 0.01f));
                hops += i && fabsf(at.y0 - last.y0) > a.half, ++seen[on], last = at;
            }
            CHECK(hops <= 2 && seen[0] > 50 && seen[1] > 50);
            if (hops > 2)
                printf("  the block hopped %d times at its limit on a large bracket\n", hops);
        }
        a.half = 50, a.y = 105, a.x = 960;
        CHECK(PlaceStack(a, {}, none).side == kStackUnder);
        // ---- a target that trembles by 3 px on its way along the screen's four edges and past three panels: no place taken, left and
        // taken again
        // ... and along every row and column of the screen, 40 px apart, past the fight's own panels (fight+edges at 1920 x 1080: the arch's
        // disc, the target's card, the notices under it, the contact list, the weapons, the pad, the Neural Net's)
        KeepOut arch = Box(248, 956, 1672, 1080);
        arch.circle = true, arch.cx = 960, arch.cy = 1668, arch.r = 712;
        const std::vector<KeepOut> three = {Box(600, 0, 900, 160), Box(1400, 300, 1700, 500), Box(200, 700, 500, 1000)},
                                   fight = {arch, Box(1607, 18, 1902, 167), Box(1656, 174, 1902, 331), Box(18, 790, 237, 1062), Box(1658, 928, 1902, 1062), Box(1734, 828, 1902, 915), Box(18, 18, 294, 148)};
        struct Way
        {
            float x0, y0, x1, y1;
        };
        std::vector<Way> ways = {{20, 122, 1900, 122}, {20, 1015, 1900, 1015}, {12, 20, 12, 1060}, {1908, 20, 1908, 1060}, {1390, 100, 1390, 800}, {1710, 100, 1710, 800}, {520, 500, 520, 1060}};
        for (float x = 20; x < 1920; x += 40)
            ways.push_back({x, 20, x, 1060});
        for (float y = 20; y < 1080; y += 40)
            ways.push_back({20, y, 1900, y});
        for (const std::vector<KeepOut>* keep : {&three, &fight})
        {
            int back = 0, on = 0, lost = 0;
            for (const Way& way : ways)
            {
                const int steps = static_cast<int>(hypotf(way.x1 - way.x0, way.y1 - way.y0) / 2);
                Walk walk;
                StackAt last;
                uint32_t seed = 1;
                for (int i = 0; i < steps; ++i)
                {
                    auto tremble = [&] { return static_cast<float>((seed = seed * 1103515245 + 12345) >> 16 & 7) - 3; };
                    const float f = static_cast<float>(i) / static_cast<float>(steps);
                    a.x = way.x0 + (way.x1 - way.x0) * f + tremble(), a.y = way.y0 + (way.y1 - way.y0) * f + tremble();
                    last = PlaceStack(a, *keep, last);
                    lost += last.side == kStackNone;
                    for (const KeepOut& k : *keep)
                        on += k.circle ? hypotf(k.cx - std::min(last.x0 + a.w, std::max(last.x0, k.cx)), k.cy - std::min(last.y0 + a.h, std::max(last.y0, k.cy))) < k.r + a.off
                                       : last.x0 + a.w > k.x0 - a.off && last.x0 < k.x1 + a.off && last.y0 + a.h > k.y0 - a.off && last.y0 < k.y1 + a.off;
                    walk.Step(last.to, last.down);
                }
                if (walk.back)
                    printf("  the block goes back %d times on the way %.0f,%.0f to %.0f,%.0f past %zu outlines\n", walk.back, way.x0, way.y0, way.x1, way.y1, keep->size());
                back += walk.back;
            }
            CHECK(back == 0 && on == 0 && lost == 0);
        }
    }
    // ---- in a frame: the shipped looks over the bench's fight
    std::string text, why;
    TravelLook travel;
    CHECK(Read("\\..\\..\\..\\modules\\hud\\data\\looks\\travel.tsv", text) && ReadLook(text, "", travel, why));
    MiddleLook middle;
    text.clear();
    CHECK(Read("\\..\\..\\..\\modules\\hud\\data\\looks\\middle.tsv", text) && ReadLook(text, "", middle, why));
    Model m;
    text.clear();
    CHECK(Read("\\hud2core\\fight.txt", text) && h2text::Read(text, m, why));
    SitCarry none;
    m.given.situation = SituationOf(m, none);
    CHECK(m.target.shield.Has() && m.target.hull.Has() && m.target.range.Has());
    FrameIn in;
    FontSource fonts;
    fonts.raster = h2test::BoxFace;
    in.fonts = &fonts, in.look = &BaseLook();
    in.archSolve = Solve;
    in.layout = &ShippedLayout();
    in.travel = &travel, in.middle = &middle;
    // the block's place (px) and the frame with the cursor `dy` H off the target
    auto build = [&](Frame& f, float dy) {
        m.aim.tx.Set(0.5f), m.aim.ty.Set(0.45f), m.aim.tr.Set(0.02f), m.aim.x.Set(0.5f), m.aim.y.Set(0.45f + dy);
        CHECK(f.Build(m, in, why));
        const ElementOut* e = f.Find("travel");
        CHECK(e && e->shown && e->ok);
        return e;
    };
    for (const auto& size : {std::pair<int, int>{1280, 800}, {1920, 1080}, {3840, 2160}})
    {
        m.given.W = size.first, m.given.H = size.second;
        std::string on;
        for (float dy = -0.3f; dy <= 0.3f; dy += 0.02f)
        {
            Frame f;
            const ElementOut* e = build(f, dy);
            const std::string said = Said(*e);
            CHECK(Has(said, "above the bracket") && Has(said, "shield shown, hull shown"));
            const size_t at = said.find("above the bracket, ");
            const std::string place = said.substr(at, said.find(" px", at) - at);
            if (on.empty())
                on = place;
            CHECK(place == on); // (the same place wherever the crosshair is)
            const ElementOut* mid = f.Find("middle");
            float x = 0, y = 0, w = 0, h = 0;
            CHECK(mid && !mid->marks.empty() && sscanf_s(place.c_str(), "above the bracket, %f,%f %f x %f", &x, &y, &w, &h) == 4);
            if (!mid || mid->marks.empty())
                continue;
            const ElementOut::Other& b = mid->marks[0];
            if (x < b.x1 && x + w > b.x0 && y < b.y1 && y + h > b.y0)
                CHECK(BlockPass(*e) == kPassAtop); // (over the crosshair's rows)
            else if (y > b.y1 + 0.02f * m.given.H || y + h < b.y0 - 0.02f * m.given.H)
                CHECK(BlockPass(*e) == kPassHud);
        }
    }
    // ---- at the screen's right edge its block stands as far in as the edge arrow does (h2_edge.h EdgeInset)
    for (const auto& size : {std::pair<int, int>{1280, 1024}, {1920, 1080}})
    {
        const Model rest = m;
        const float W = static_cast<float>(size.first), H = static_cast<float>(size.second);
        m.given.W = size.first, m.given.H = size.second;
        m.aim.tx.Set(0.99f), m.aim.ty.Set(0.5f), m.aim.tr.Set(0.05f), m.aim.x.Set(0.5f), m.aim.y.Set(0.5f);
        Frame f;
        CHECK(f.Build(m, in, why));
        float b[4] = {};
        std::string how;
        CHECK(BlockBox(Said(*f.Find("travel")), b, how) && EdgeInset(travel.rule, H / 1080, H) >= 20);
        CHECK(b[2] <= W - EdgeInset(travel.rule, H / 1080, H) + 1.01f); // (rounded to a pixel)
        m = rest;
    }
    // ---- a window over the flight stands on the target (the trade's, its ACCEPT TRADE there): the bracket dims as a panel does under one, eased, and
    // comes back whole
    {
        const Model rest = m;
        m.given.W = 1280, m.given.H = 1024;
        Frame f;
        const auto light = [&](int frames) {
            float at = -1;
            for (int i = 0; i < frames; ++i, m.given.t += 1 / 60.0)
                if (const ElementOut* e = build(f, 0.2f)) // (its bracket alone dims: the dimmest of its blocks)
                {
                    at = 1;
                    for (size_t s = 0; s < e->slotsUsed; ++s)
                        if (std::any_of(std::begin(e->slots[s].v.v), std::end(e->slots[s].v.v), [](const std::vector<V>& l) { return !l.empty(); })) // (the last target's leaving block: empty, its light out)
                            at = std::min(at, e->slots[s].light);
                }
            return at;
        };
        CHECK(light(2) == 1);
        m.given.over = {{0.4f, 0.4f, 0.6f, 0.5f, false}};
        const float first = light(2);
        CHECK(first < 1 && first > 0.15f && fabsf(light(30) - 0.15f) < 0.001f);
        m.given.over[0].solid = true; // (a mod's window, its ground dark: nothing of it, as of a panel)
        CHECK(fabsf(light(30) - 0.15f) < 0.001f); // (half of it shows past the window yet)
        m.given.over[0].y0 = 0.2f, m.given.over[0].y1 = 0.7f;
        CHECK(light(30) == 0);
        m.given.over.clear();
        CHECK(light(2) < 1 && light(30) == 1);
        m = rest;
    }
    // ---- the crosshair's rows come under the block at 60 and at 1000 frames a second: it stands over them from the first such frame on,
    // and goes back once they have left it
    for (const double fps : {60.0, 1000.0})
    {
        const Model rest = m;
        m.given.W = 1920, m.given.H = 1080;
        Frame f;
        auto lies = [&](const ElementOut* e) {
            const ElementOut* mid = f.Find("middle");
            float b[4] = {};
            std::string how;
            CHECK(BlockBox(Said(*e), b, how) && mid && !mid->marks.empty());
            return mid && !mid->marks.empty() && b[0] < mid->marks[0].x1 && b[2] > mid->marks[0].x0 && b[1] < mid->marks[0].y1 && b[3] > mid->marks[0].y0;
        };
        CHECK(!lies(build(f, 0.3f)) && BlockPass(*f.Find("travel")) == kPassHud);
        int under = 0, over = 0;
        for (int i = 0; i < static_cast<int>(fps); ++i) // (a second)
        {
            m.given.t += 1 / fps;
            const ElementOut* e = build(f, -0.12f);
            if (lies(e))
                ++under, over += BlockPass(*e) == kPassAtop;
        }
        if (over != under || under <= fps / 2)
            printf("  at %.0f frames a second: the rows under the block in %d frames, the block over them in %d\n", fps, under, over);
        CHECK(under > fps / 2 && over == under);
        for (int i = 0; i < static_cast<int>(fps); ++i)
            m.given.t += 1 / fps, build(f, 0.3f);
        CHECK(!lies(f.Find("travel")) && BlockPass(*f.Find("travel")) == kPassHud);
        m = rest;
    }
    // ---- A WAYPOINT'S DIAMOND LIES ON THE TARGET'S CARD all the while the target flies along the screen's four edges and past the panels,
    // and across the crosshair's rows: the diamond is drawn under the card (OW 1019), the block over the rows (OW 2634), on no panel, off
    // the screen nowhere, and it never shuttles
    {
        const Model rest = m;
        for (const auto& size : {std::pair<int, int>{1920, 1080}, {3840, 2160}, {1280, 1024}})
        {
            m = rest, m.given.W = size.first, m.given.H = size.second;
            m.aim.x.Set(0.5f), m.aim.y.Set(0.5f), m.aim.tr.Set(0.02f);
            Frame f;
            build(f, 0);
            const ElementOut* card = f.Find("card");
            CHECK(card && card->shown);
            if (!card)
                continue;
            Way w;
            w.kind.Set(kWayWaypoint), w.id.Set(9001), w.range.Set(4200.0f);
            w.x.Set((card->x0 + card->x1) / 2 / m.given.W), w.y.Set((card->y0 + card->y1) / 2 / m.given.H);
            m.travel.ways.assign(1, w);
            // (its words lie on no panel and never on the target's block, wherever it stands on the card or beside it: beside it, under
            // it, or not written; clear of everything they stand over it)
            m.travel.ways[0].name.Set(L"Lane Entry");
            m.aim.tx.Set(card->x0 / m.given.W - 0.1f), m.aim.ty.Set(card->y1 / m.given.H + 0.15f);
            int written = 0, asked = 0;
            for (float x = card->x0 - 0.3f * m.given.W; x < m.given.W - 4; x += 0.02f * m.given.W)
                for (float y = 4; y < card->y1 + 0.3f * m.given.H; y += 0.02f * m.given.H)
                {
                    m.travel.ways[0].x.Set(x / m.given.W), m.travel.ways[0].y.Set(y / m.given.H), m.given.t += 10;
                    Frame fresh;
                    CHECK(fresh.Build(m, in, why));
                    const ElementOut* e = fresh.Find("travel");
                    float b[4] = {}, q[4] = {1e9f, 1e9f, -1e9f, -1e9f};
                    std::string how;
                    CHECK(e && BlockBox(Said(*e), b, how));
                    for (size_t i = 0; e && i < e->slotsUsed; ++i)
                        if (!e->slots[i].apart)
                            for (const V& v : e->slots[i].Shown().v[kLWords])
                                q[0] = std::min(q[0], v.x), q[1] = std::min(q[1], v.y), q[2] = std::max(q[2], v.x), q[3] = std::max(q[3], v.y);
                    ++asked;
                    if (q[2] < q[0])
                        continue;
                    ++written;
                    bool over = q[0] < b[2] && q[2] > b[0] && q[1] < b[3] && q[3] > b[1];
                    for (const ElementOut& o : fresh.els)
                        over = over || (o.row && o.row->home != Home::Screen && o.Drawn() && !o.circle && q[0] < o.x1 && q[2] > o.x0 && q[1] < o.y1 && q[3] > o.y0);
                    if (over)
                        printf("  %d x %d: a waypoint at %.0f,%.0f has its words at %.0f,%.0f to %.0f,%.0f, over others\n", m.given.W, m.given.H, x, y, q[0], q[1], q[2], q[3]);
                    CHECK(!over);
                }
            printf("  %d x %d: a waypoint's words written at %d of %d places\n", m.given.W, m.given.H, written, asked);
            CHECK(written > asked / 2 && written < asked);
            // (as it flies past the card, past the target's block, between both with a window over the flight, and under the card's middle until, halfway, a window takes the whole screen, where it has none: its words lie on none of them but
            // while they fade - a third of a second -, never come or go at once, and stand still or glide)
            m.given.over.clear();
            OverWindow over;
            over.x0 = 0.3f, over.y0 = 0.05f, over.x1 = 0.45f, over.y1 = 0.3f;
            m.given.over.push_back(over);
            {
                Frame fly;
                const float by = m.aim.ty.v;
                int on = 0, longest = 0, pops = 0, drawn = 0;
                float light = -1;
                for (int i = 0; i < 960; ++i)
                {
                    const float at = static_cast<float>(i % 240) / 240;
                    const float y = i < 240 ? card->y1 / m.given.H + 0.01f : i < 480 ? by - 0.04f : i < 720 ? 0.2f : (card->y0 + card->y1) / 2 / m.given.H;
                    m.travel.ways[0].x.Set(0.2f + 0.78f * at), m.travel.ways[0].y.Set(y), m.given.t += 1.0 / 60;
                    if (i == 840)
                        m.given.over[0].x0 = m.given.over[0].y0 = 0, m.given.over[0].x1 = m.given.over[0].y1 = 1;
                    if (i % 240 == 0)
                        m.given.t += 10, light = -1, on = 0; // (another flight past)
                    CHECK(fly.Build(m, in, why));
                    const ElementOut* e = fly.Find("travel");
                    float b[4] = {}, q[4] = {1e9f, 1e9f, -1e9f, -1e9f}, now = 0;
                    std::string how;
                    CHECK(e && BlockBox(Said(*e), b, how));
                    for (size_t s = 0; e && s < e->slotsUsed; ++s)
                        if (!e->slots[s].apart)
                            for (const V& v : e->slots[s].Shown().v[kLWords])
                                q[0] = std::min(q[0], v.x), q[1] = std::min(q[1], v.y), q[2] = std::max(q[2], v.x), q[3] = std::max(q[3], v.y), now = std::max(now, static_cast<float>(v.col >> 24) / 255);
                    auto lies = [&](float x0, float y0, float x1, float y1) { return q[2] >= q[0] && q[0] < x1 - 1 && q[2] > x0 + 1 && q[1] < y1 - 1 && q[3] > y0 + 1; };
                    bool bad = lies(b[0], b[1], b[2], b[3]) || lies(m.given.over[0].x0 * m.given.W, m.given.over[0].y0 * m.given.H, m.given.over[0].x1 * m.given.W, m.given.over[0].y1 * m.given.H);
                    for (const ElementOut& o : fly.els)
                        bad = bad || (o.row && o.row->home != Home::Screen && o.Drawn() && !o.circle && lies(o.x0, o.y0, o.x1, o.y1));
                    on = bad ? on + 1 : 0, longest = std::max(longest, on), drawn += now > 0;
                    pops += light >= 0 && fabsf(now - light) > 0.35f, light = now;
                }
                printf("  %d x %d: a waypoint flies by: words in %d of 960 frames, over others %d frames in a row at most, %d pops\n", m.given.W, m.given.H, drawn, longest, pops);
                CHECK(longest <= 20 && pops == 0 && drawn > 700 && drawn < 960);
            }
            m.given.over.clear();
            m.travel.ways.assign(1, w), m.aim.tr.Set(0.02f);
            struct Path
            {
                float x0, y0, x1, y1;
            };
            int crossed = 0, frames = 0, gone = 0; // (gone: the block not drawn, no room for it)
            for (const Path& way : {Path{0.02f, 0.03f, 0.98f, 0.03f}, {0.98f, 0.03f, 0.98f, 0.97f}, {0.98f, 0.97f, 0.02f, 0.97f}, {0.02f, 0.97f, 0.02f, 0.03f}, {0.05f, 0.3f, 0.95f, 0.3f}, {0.8f, 0.05f, 0.8f, 0.95f},
                                    {0.5f, 0.35f, 0.5f, 0.75f}, {0.2f, 0.05f, 0.2f, 0.95f}, {0.4f, 0.55f, 0.6f, 0.55f}})
            {
                Walk walk;
                walk.leap = 20; // (it glides to a place: the glide's first step)
                uint32_t seed = 7;
                const int steps = 180;
                for (int i = 0; i <= steps; ++i)
                {
                    auto tremble = [&] { return static_cast<float>(static_cast<int>((seed = seed * 1103515245 + 12345) >> 16 & 3) - 1) / static_cast<float>(m.given.H); };
                    const float at = static_cast<float>(i) / steps;
                    m.given.t += 1.0 / 30;
                    m.aim.tx.Set(way.x0 + (way.x1 - way.x0) * at + tremble()), m.aim.ty.Set(way.y0 + (way.y1 - way.y0) * at + tremble());
                    CHECK(f.Build(m, in, why));
                    const ElementOut *e = f.Find("travel"), *mid = f.Find("middle");
                    float b[4] = {};
                    std::string how;
                    if (!e || !BlockBox(Said(*e), b, how))
                    {
                        CHECK(!"no block said");
                        continue;
                    }
                    ++frames;
                    if (Has(how, "NOT DRAWN"))
                    {
                        ++gone;
                        continue;
                    }
                    CHECK(e->pass == kPassUnder); // (the diamond's)
                    CHECK(b[0] >= 0 && b[1] >= 0 && b[2] <= m.given.W && b[3] <= m.given.H);
                    for (const ElementOut& o : f.els)
                        if (o.row && o.row->home != Home::Screen && o.Drawn() && !o.circle)
                        {
                            const bool clear = b[2] <= o.x0 || b[0] >= o.x1 || b[3] <= o.y0 || b[1] >= o.y1;
                            if (!clear)
                                printf("  the block %.1f,%.1f-%.1f,%.1f over %s %.1f,%.1f-%.1f,%.1f (%dx%d)\n", b[0], b[1], b[2], b[3], o.row->id, o.x0, o.y0, o.x1, o.y1, m.given.W, m.given.H);
                            CHECK(clear);
                        }
                    const bool on = mid && !mid->marks.empty() && b[0] < mid->marks[0].x1 && b[2] > mid->marks[0].x0 && b[1] < mid->marks[0].y1 && b[3] > mid->marks[0].y0;
                    crossed += on;
                    if (on)
                        CHECK(BlockPass(*e) == kPassAtop);
                    CHECK(BlockPass(*e) == kPassAtop || BlockPass(*e) == kPassHud);
                    // (as Walk's px at 1080; the first steps are its way there from where the path before ended)
                    const float k = 1080.0f / m.given.H;
                    if (i >= 12)
                        walk.Step((b[0] + b[2] - 2 * m.aim.tx.v * m.given.W) / 2 * k, (b[3] - m.aim.ty.v * m.given.H) * k);
                }
                CHECK(walk.back == 0);
            }
            printf("  %d x %d: the block not drawn in %d of %d frames\n", m.given.W, m.given.H, gone, frames);
            CHECK(crossed > 20 && frames > 1500 && gone == 0); // (there is room everywhere on these ways)
        }
        // a target of no id: another of its name elsewhere has its block at its place at once, not on its way there
        m = rest, m.given.W = 1920, m.given.H = 1080, m.travel.ways.clear();
        m.target.id.SetNone();
        for (const bool named : {true, false})
        {
            Frame f;
            build(f, 0);
            float b[4] = {}, there[4] = {};
            std::string how;
            m.given.t += 1.0 / 30, m.aim.tx.Set(0.3f), m.aim.ty.Set(0.02f);
            if (!named)
                m.target.name.Set(L"Another");
            CHECK(f.Build(m, in, why) && BlockBox(Said(*f.Find("travel")), b, how) && Has(how, "UNDER"));
            Frame fresh;
            CHECK(fresh.Build(m, in, why) && BlockBox(Said(*fresh.Find("travel")), there, how));
            CHECK(b[0] == there[0] && b[1] == there[1]);
        }
        m = rest;
    }
    // ---- it speaks on the comm: on the screen, and at its edge arrow
    m.given.W = 1920, m.given.H = 1080;
    auto light = [](const ElementOut* e) {
        size_t n = 0;
        for (size_t i = 0; i < e->slotsUsed; ++i)
            n += e->slots[i].Shown().v[kLLight].size();
        return n;
    };
    {
        Frame quiet, speaks;
        m.target.speaks.Set(false);
        const size_t a = light(build(quiet, 0));
        m.target.speaks.Set(true);
        const ElementOut* e = build(speaks, 0);
        CHECK(light(e) > a && Has(Said(*e), ", speaking"));
        const size_t b = light(e);
        m.target.speaks.Set(false); // (it stops: its mark goes in the same frame)
        const size_t c = light(build(speaks, 0));
        CHECK(c < b && c == a);
    }
    {
        m.aim.tx.SetNone(), m.aim.ty.SetNone(), m.aim.ta.Set(10);
        Frame quiet, speaks;
        CHECK(quiet.Build(m, in, why));
        m.target.speaks.Set(true);
        CHECK(speaks.Build(m, in, why));
        const ElementOut *a = quiet.Find("travel"), *b = speaks.Find("travel");
        CHECK(a && b && Has(Said(*a), "the edge arrow at") && Has(Said(*b), "the edge arrow at") && light(b) > light(a));
    }
    // ---- A TARGET OFF THE SCREEN ALWAYS HAS ITS ARROW, whole (OW 1328), whatever becomes of its rails: none made yet, for a second; made,
    // then another target of a longer name; with no worker. All round, at three sizes: on the screen, on no panel, its words written, and
    // in one place or gliding - the rails that come at last leap it nowhere
    {
        const Model rest = m;
        for (const auto& size : {std::pair<int, int>{1280, 800}, {1920, 1080}, {3840, 2160}})
            for (int ta = 0; ta < 360; ta += 15)
            {
                m = rest, m.given.W = size.first, m.given.H = size.second, m.given.t = 1000, m.target.speaks.Set(false);
                m.aim.ta.Set(static_cast<float>(ta));
                g_jobs.clear();
                Frame f;
                float x = 0, y = 0, wasX = 0, wasY = 0;
                int stood = 0, without = 0;
                for (int i = 0; i < 120; ++i, m.given.t += 1.0 / 60)
                {
                    in.later = Later;
                    if (i == 60) // (the worker comes round to them, and to those asked after them)
                        for (int n = 0; n < 4 && !g_jobs.empty(); ++n)
                        {
                            std::vector<std::function<void()>> now;
                            now.swap(g_jobs);
                            for (const auto& job : now)
                                job();
                            CHECK(f.Build(m, in, why));
                        }
                    if (i == 90)
                        m.target.id.Set(77), m.target.name.Set(L"Liberty Navy Patriot Wing Commander");
                    CHECK(f.Build(m, in, why));
                    const std::string said = Said(*f.Find("travel"));
                    if (!ArrowAt(said, x, y))
                    {
                        printf("  %dx%d, bearing %d, frame %d: %s\n", size.first, size.second, ta, i, said.c_str());
                        continue;
                    }
                    ++stood, without += Has(said, "WITH NO RAIL");
                    if (i && i != 90) // (at most its speed, 1500 px a second at 1080)
                    {
                        const bool still = hypotf(x - wasX, y - wasY) <= 1500.0f / 60 * size.second / 1080 + 2;
                        if (!still)
                            printf("  %dx%d, bearing %d, frame %d: from %.0f,%.0f to %.0f,%.0f: %s\n", size.first, size.second, ta, i, wasX, wasY, x, y, said.c_str());
                        CHECK(still || i == 60);
                    }
                    wasX = x, wasY = y;
                }
                CHECK(stood == 120 && without >= 60);
            }
        in.later = nullptr;
        // (the place itself: the whole foot on the screen, off every outline by the rule's gap, on the target's half - or none)
        ArrowKit kit;
        kit.Set(1, 3, 24, 12), kit.px = 22;
        const std::vector<KeepOut> keep = {Box(1607, 18, 1902, 167), Box(1656, 174, 1902, 331), Box(18, 790, 237, 1062), Box(1658, 828, 1902, 1062), Box(18, 18, 294, 148), Box(700, 0, 1300, 90)};
        for (int bearing = 0; bearing < 360; bearing += 5)
        {
            const int half = BearingHalf(travel.rule, static_cast<float>(bearing), 1920, 1080, 0);
            EdgeStand s;
            CHECK(StandEdgeArrow(travel.rule, kit, static_cast<float>(bearing), half, 0, 1920, 1080, 1, keep, nullptr, s));
            CHECK(!FootHits(kit.Foot(s.lp, s.sw), s.at, 1920, 1080, keep) && half * (s.at.x - 960) >= -45);
            CHECK(!StandEdgeArrow(travel.rule, kit, static_cast<float>(bearing), half, 0, 1920, 1080, 1, {Box(0, 0, 1920, 1080)}, &s, s));
        }
        m = rest;
    }
}
