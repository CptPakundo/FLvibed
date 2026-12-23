// The layout sweep's checker (modules\hud\src\hud2_sweep.h): the three layout bugs of 16-17 Nov 2026 planted as made-up item
// sets - the influence legend over the LAYERS card at 1280x800, PAUSED inside the LAYERS card's corner keep-out, the legend's
// first rule cut at 3840x2160 with no RecAllow(kMayCut) - each FAILS with its rule and its elements, and their fixed forms
// PASS; then each other rule once, the declared exceptions (kMayCut, kMayOverlap with its owner, a marquee), same-owner
// nesting; and the draw kit's recorder (core\ui\hud2_kit.cpp, synthetic source) marking cuts, marquees and RecAllow.
#include "../../modules/hud/src/hud2_sweep.h"
#include "../../tools/bench/kitlist.h"

#include "test.h"

#include <limits>

namespace
{
using namespace hud2sweep;

Item It(const char* tag, char kind, float x0, float y0, float x1, float y1, float size = 0, const wchar_t* text = L"")
{
    Item it;
    it.tag = tag, it.kind = kind, it.box = {x0, y0, x1, y1}, it.size = size, it.text = text;
    return it;
}
// the one finding of `rule`, or nullptr (and a failed check) when there is not exactly one
const Finding* One(const Result& r, Rule rule)
{
    const Finding* f = nullptr;
    int n = 0;
    for (const Finding& x : r.findings)
        if (x.rule == rule)
            f = &x, ++n;
    CHECK(n == 1);
    return n == 1 ? f : nullptr;
}
bool HasRule(const Result& r, Rule rule)
{
    for (const Finding& x : r.findings)
        if (x.rule == rule)
            return true;
    return false;
}

// The nav map's corner at 1280x800 (the layout of the bug, in made-up numbers): the LAYERS card bottom right, the
// influence legend above it. `bug` puts the legend's lower rows over the card.
Frame MapCorner(bool bug)
{
    Frame f;
    f.W = 1280, f.H = 800, f.margin = 24;
    f.items.push_back(It("layers.card", 'P', 1010, 560, 1250, 770));
    f.items.push_back(It("layers.title", 'T', 1024, 572, 1120, 592, 20, L"LAYERS"));
    const float dy = bug ? 70.0f : 0.0f; // the bug: the legend laid out without the card's height
    f.items.push_back(It("legend.plate", 'P', 1010, 420 + dy, 1250, 548 + dy));
    f.items.push_back(It("legend.rule", 'T', 1024, 430 + dy, 1236, 450 + dy, 20, L"INFLUENCE OF THE LIBERTY NAVY"));
    f.items.push_back(It("legend.rule", 'T', 1024, 520 + dy, 1236, 540 + dy, 20, L"CONTESTED SPACE"));
    return f;
}
} // namespace

void Test_hud2_sweep()
{
    static_assert(hud2sweep::kMayCut == hud2kit::kMayCut && hud2sweep::kMayOverlap == hud2kit::kMayOverlap,
                  "hud2_sweep.h's flags are hud2_kit.h RecAllow's");

    // a box no rule can judge FAILS by itself (badbox), alone or beside another owner's item, in either order: a NaN, an infinity, an
    // inverted box; the other item draws on unjudged against it (no overlap read through a NaN)
    {
        const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
        const Item bad[4] = {It("a.nan", 'P', nan, 10, 50, 50), It("a.inf", 'P', 10, 10, inf, 50), It("a.flipx", 'P', 50, 10, 10, 50),
                             It("a.flipy", 'P', 10, 50, 50, 10)};
        for (const Item& b : bad)
        {
            Frame alone;
            alone.W = 1280, alone.H = 800;
            alone.items.push_back(b);
            const Result r = Check(alone);
            CHECK(!r.Pass() && One(r, Rule::BadBox) && r.fails == 1);
            for (int order = 0; order < 2; ++order)
            {
                Frame two;
                two.W = 1280, two.H = 800;
                two.items.push_back(order ? It("b.plate", 'P', 0, 0, 100, 100) : b);
                two.items.push_back(order ? b : It("b.plate", 'P', 0, 0, 100, 100));
                const Result r2 = Check(two);
                CHECK(!r2.Pass() && One(r2, Rule::BadBox) && !HasRule(r2, Rule::Overlap));
            }
        }
        CHECK(std::string(RuleName(Rule::BadBox)) == "badbox");
    }
    // plant 1: the legend over the LAYERS card at 1280x800 - overlap, legend against layers
    {
        const Result r = Check(MapCorner(true));
        CHECK(!r.Pass());
        bool legendOverCard = false;
        for (const Finding& x : r.findings)
        {
            CHECK(x.rule == Rule::Overlap); // (nothing else is wrong in the set)
            const std::string a = OwnerOf(MapCorner(true).items[x.a].tag), b = OwnerOf(MapCorner(true).items[x.b].tag);
            legendOverCard |= (a == "layers" && b == "legend") || (a == "legend" && b == "layers");
        }
        CHECK(legendOverCard);
        CHECK(Format(r).find("FAIL overlap") != std::string::npos);
        const Result fixed = Check(MapCorner(false));
        CHECK(fixed.Pass() && fixed.findings.empty());
    }
    // plant 2: PAUSED inside the LAYERS card's corner (its keep-out) - keepout, paused in layers'
    {
        Frame f = MapCorner(false);
        f.keeps.push_back({"layers", {1010, 560, 1250, 770}});
        f.items.push_back(It("paused", 'T', 1160, 740, 1240, 762, 22, L"PAUSED"));
        const Result r = Check(f);
        CHECK(!r.Pass());
        if (const Finding* x = One(r, Rule::KeepOut))
            CHECK(f.items[x->a].tag == "paused" && f.keeps[x->keep].owner == "layers");
        f.items.back().box = {600, 24, 680, 46}; // the fix: PAUSED at the top centre
        CHECK(Check(f).Pass());
        // the card's own items stay inside its own keep-out
        CHECK(!HasRule(Check(f), Rule::KeepOut));
    }
    // plant 3: the legend's first rule cut at 3840x2160 with no RecAllow(kMayCut) - cut, legend.rule
    {
        Frame f;
        f.W = 3840, f.H = 2160, f.margin = 64;
        f.items.push_back(It("legend.plate", 'P', 3000, 1100, 3700, 1500));
        f.items.push_back(It("legend.rule", 'T', 3040, 1130, 3660, 1182, 52, L"INFLUENCE OF THE LIBERTY NA\x2026"));
        f.items.back().cut = 'E';
        const Result r = Check(f);
        CHECK(!r.Pass());
        if (const Finding* x = One(r, Rule::Cut))
            CHECK(x->a == 1 && f.items[x->a].tag == "legend.rule");
        f.items.back().allow = kMayCut; // declared: passes
        CHECK(Check(f).Pass());
        f.items.back().allow = 0, f.items.back().cut = 'M'; // a marquee: an allowed cut
        CHECK(Check(f).Pass());
    }
    // same-owner nesting: a card's plate, its title and its icon inside it
    {
        Frame f;
        f.W = 1920, f.H = 1080;
        f.items.push_back(It("card", 'P', 100, 100, 400, 300));
        f.items.push_back(It("card.title", 'T', 110, 110, 300, 130, 24, L"TARGET"));
        f.items.push_back(It("card.icons", 'I', 110, 140, 150, 180));
        f.items.push_back(It("card.icons", 'I', 140, 140, 180, 180)); // (overlapping each other: hud2_lint's business)
        CHECK(Check(f).Pass() && Check(f).findings.empty());
        // another owner's item over the card fails; its kMayOverlap for "card" lets it
        f.items.push_back(It("alert", 'T', 300, 120, 500, 150, 24, L"MISSILE"));
        CHECK(One(Check(f), Rule::Overlap) != nullptr);
        f.items.back().allow = kMayOverlap, f.items.back().allowOwner = "card";
        CHECK(Check(f).Pass());
        f.items.back().allowOwner = "nav"; // (an allowance for another owner does not count)
        CHECK(!Check(f).Pass());
        f.items.back().alpha = 0.05f; // (a fade under 10 %: not on screen)
        CHECK(Check(f).Pass());
    }
    // the other rules once each
    {
        Frame f;
        f.W = 1280, f.H = 800, f.margin = 24;
        f.items.push_back(It("nav", 'T', 10, 100, 200, 120, 20, L"EDGE")); // in the margin
        CHECK(One(Check(f), Rule::Margin) != nullptr);
        f.items[0].box = {-4, 100, 200, 120}; // off-screen (reported as that, not also as the margin)
        CHECK(One(Check(f), Rule::OffScreen) != nullptr && !HasRule(Check(f), Rule::Margin));
        f.items[0].box = {100, 100, 200, 120}, f.items[0].size = 12; // under the floor
        CHECK(One(Check(f), Rule::Floor) != nullptr);
        f.items[0].size = 20, f.items[0].tag = ""; // untagged: fails closed, even transparent
        f.items[0].alpha = 0;
        CHECK(One(Check(f), Rule::Untagged) != nullptr);
        f.items[0].tag = "nav", f.items[0].alpha = 1, f.margin = -1, f.titleSafe = true;
        f.items[0].box = {10, 100, 200, 120}; // outside title-safe: a WARN, not a fail
        const Result w = Check(f);
        CHECK(w.Pass() && w.warns == 1 && One(w, Rule::TitleSafe) && One(w, Rule::TitleSafe)->warn);
        CHECK(Format(w).find("verdict WARN") != std::string::npos);
    }

    // the kit's recorder: TextFit's ellipsis, TextMarquee's room, RecAllow's flags (synthetic source, no game)
    {
        std::string why;
        CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
        std::vector<hud2kit::Drawn> rec;
        CHECK(hud2kit::Begin(kitlist::Device(), 1280, 800, 21));
        hud2kit::Record(&rec);
        const std::wstring longText = L"A NAME FAR TOO LONG FOR ITS SMALL BOX AT ANY SIZE";
        hud2kit::RecordTag("t.whole");
        hud2kit::TextFit(10, 20, L"OK", 21, 400, 0xFFFFFFFF);
        hud2kit::RecordTag("t.cut");
        hud2kit::TextFit(10, 60, longText, 21, 60, 0xFFFFFFFF);
        {
            const hud2kit::RecAllow allow(hud2kit::kMayCut);
            const hud2kit::RecAllow inner(hud2kit::kMayOverlap, "card");
            hud2kit::RecordTag("t.allowed");
            hud2kit::TextFit(10, 100, longText, 21, 60, 0xFFFFFFFF);
        }
        hud2kit::RecordTag("t.marquee");
        hud2kit::TextMarquee(10, 140, longText, 21, 60, 0xFFFFFFFF);
        hud2kit::RecordTag("t.after");
        hud2kit::Rect(10, 180, 20, 20, 0xFFFFFFFF);
        hud2kit::Record(nullptr);
        hud2kit::End();
        kitlist::Take();
        CHECK(rec.size() == 5);
        if (rec.size() == 5)
        {
            CHECK(rec[0].cut == 0 && rec[0].allow == 0);
            CHECK(rec[1].cut == 'E' && rec[1].allow == 0);
            CHECK(rec[2].cut == 'E' && rec[2].allow == (hud2kit::kMayCut | hud2kit::kMayOverlap) &&
                  std::string(rec[2].allowOwner) == "card");
            CHECK(rec[3].cut == 'M');
            CHECK(rec[4].allow == 0 && std::string(rec[4].allowOwner).empty()); // (the scopes ended)
            Frame f;
            f.W = 1280, f.H = 800;
            for (const hud2kit::Drawn& d : rec)
                f.items.push_back(FromDrawn(d));
            const Result r = Check(f);
            if (const Finding* x = One(r, Rule::Cut))
                CHECK(f.items[x->a].tag == "t.cut");
        }
        // nothing records: a scope changes nothing the next record sees
        {
            const hud2kit::RecAllow off(hud2kit::kMayCut);
        }
        std::vector<hud2kit::Drawn> rec2;
        CHECK(hud2kit::Begin(kitlist::Device(), 1280, 800, 21));
        hud2kit::Record(&rec2);
        hud2kit::RecordTag("t.plain");
        hud2kit::Rect(10, 10, 20, 20, 0xFFFFFFFF);
        hud2kit::Record(nullptr);
        hud2kit::End();
        kitlist::Take();
        CHECK(rec2.size() == 1 && rec2[0].allow == 0);
    }
}
