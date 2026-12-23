// The contact list's foot (modules\hud\src\h2\h2_allies.h: who fights the player's foes, in which order, how many have a row) and its
// waking in calm flight (h2_wake.h: a crossing of our weapons' range).
#include "../../modules/hud/src/h2/h2_allies.h"
#include "../../modules/hud/src/h2/h2_wake.h"

#include "test.h"

using namespace h2;

static void Allies()
{
    const uint32_t me = 1;
    const std::vector<uint32_t> foes = {10, 11};
    AllyCarry c;
    // (2 fights a foe; 3 flies along; 4 hostile, on another foe; 5 a neutral on something of no foe; 6 dead; 1 the player's own)
    std::vector<AllyShip> s = {{1, 10}, {2, 10}, {3, 0}, {4, 11, true}, {5, 99}, {6, 10, false, true}, {10, 2, true}, {11, 1, true}};
    std::vector<AllyFight> f = AlliesStep(0, me, s, foes, c);
    CHECK(f.size() == 1 && f[0].id == 2 && f[0].foe == 10);
    // (who comes later stands under him; one of the formation over both)
    s[4].target = 11;
    f = AlliesStep(1, me, s, foes, c);
    CHECK(f.size() == 2 && f[0].id == 2 && f[1].id == 5);
    s[2].target = 11, s[2].mate = true;
    f = AlliesStep(2, me, s, foes, c);
    CHECK(f.size() == 3 && f[0].id == 3 && f[1].id == 2 && f[2].id == 5);
    // (between two foes he stays, with none named, for the hold and no longer)
    s[1].target = 0;
    f = AlliesStep(3, me, s, {11}, c);
    CHECK(f.size() == 3 && f[1].id == 2 && f[1].foe == 0);
    f = AlliesStep(2 + kAllyHoldS + 0.1, me, s, {11}, c);
    CHECK(f.size() == 2 && f[0].id == 3 && f[1].id == 5);
    // (turned on the player, gone, or no foe left: at once)
    s[2].hostile = true;
    CHECK(AlliesStep(6, me, s, {11}, c).size() == 1);
    s.erase(s.begin() + 4);
    CHECK(AlliesStep(6.1, me, s, {11}, c).empty());
    s[1].target = 10;
    CHECK(AlliesStep(7, me, s, foes, c).size() == 1 && AlliesStep(7.1, me, s, {}, c).empty());
    // the rows: the ships as many as with no ally, the allies what is left, one at least
    const auto rows = [](int n, int allies, float cap) {
        AllyRows(n, allies, std::min(n, 2), [&](int a, int b) { return a + b + (b ? 0.9f : 0.0f) <= (b == 1 ? std::max(cap, 7.0f) : cap); });
        return n * 10 + allies;
    };
    CHECK(rows(3, 1, 8) == 31 && rows(8, 0, 8) == 80 && rows(8, 6, 8) == 61 && rows(8, 6, 7) == 51 && rows(5, 6, 5) == 51 && rows(5, 6, 8) == 52 && rows(2, 6, 7) == 23 && rows(8, 6, 4) == 41 && rows(0, 6, 8) == 3);
    // his row's one line (10 a letter): his foe beside him, else his whole name alone, else its end; whole words, never dots
    const auto line = [](const wchar_t* name, float room, float foe, bool& beside) { return AllyWords(name, room, foe, beside, [](const std::wstring& s) { return 10.0f * s.size(); }); };
    bool beside = false;
    CHECK(line(L"King", 100, 60, beside) == L"King" && beside && line(L"King", 100, 0, beside) == L"King" && !beside);
    CHECK(line(L"Rookie Helen Dettweiler", 230, 60, beside) == L"Rookie Helen Dettweiler" && !beside);
    CHECK(line(L"Rookie Helen Dettweiler", 200, 10, beside) == L"Helen Dettweiler" && !beside);
    CHECK(line(L"Rookie Helen Dettweiler", 120, 10, beside) == L"Dettweiler" && line(L"Dettweiler", 50, 10, beside) == L"Dettweiler");
}

static void Wakes()
{
    const WakeRule k;
    WakeCarry c;
    std::vector<uint32_t> near;
    auto step = [&](double t, float a, float b, float reach = 600, bool calm = true, bool travel = false) {
        WakeIn in;
        in.t = t, in.fades = in.flying = true, in.calm = calm, in.travel = travel, in.reach = reach;
        if (a >= 0)
            in.objs.push_back({7, a});
        if (b >= 0)
            in.objs.push_back({8, b});
        return WakeStep(in, k, c, &near);
    };
    // (what is near at the start is known; nothing crosses: asleep)
    CHECK(!step(0, 100, 5000) && !step(1, 100, 5000) && !step(5, 100, 5000) && c.crossings == 0 && near.size() == 1);
    // (8 comes in: awake at once, the nearest first; asleep `hold` s after, though both are still there)
    CHECK(step(6, 100, 590) && near.size() == 2 && near[0] == 7 && c.lastId == 8 && c.lastIn);
    CHECK(step(9.9, 100, 90) && near[0] == 8 && !step(10.1, 100, 590) && c.wakes == 1);
    // (resting on the edge it does not cross again; out past the margin it has left)
    CHECK(!step(11, 100, 610) && !step(12, 100, 590) && !step(13, 100, 655) && c.crossings == 1);
    CHECK(step(14, 100, 670) && !c.lastIn && near.size() == 1);
    // (another weapon group: learned, no crossing)
    CHECK(!step(20, 100, 670, 900) && near.size() == 2 && !step(21, 100, 670, 900) && c.crossings == 2);
    // (one shot or docked is gone a second later; the last one gone leaves nothing to show)
    CHECK(!step(22, 100, -1, 900) && step(22.5, 100, -1, 900) && near.size() == 1);
    CHECK(!step(30, -1, -1, 900) && c.crossings == 4 && near.empty());
    // (a fight only teaches; a lane and the first seconds after it do not wake)
    CHECK(!step(31, 100, -1, 900, false) && !step(32, 100, -1, 900) && !step(33, 100, 50, 900, true, true) && !step(34, 100, 50, 900) && c.crossings == 4);
    // (the pointer on the awake list: its rows and their order stand, it stays awake, one that is gone leaves; `hold` s after the pointer
    // left it sleeps)
    {
        WakeCarry h;
        std::vector<uint32_t> at;
        auto on = [&](double t, std::vector<WakeObj> objs, bool pointer, int filter = 1) {
            WakeIn in;
            in.t = t, in.fades = in.flying = in.calm = true, in.reach = 600, in.objs = std::move(objs), in.pointer = pointer, in.filter = filter;
            return WakeStep(in, k, h, &at);
        };
        CHECK(!on(0, {{7, 100}}, false) && on(5, {{7, 100}, {8, 590}}, false) && at == std::vector<uint32_t>({7, 8}));
        CHECK(on(6, {{7, 300}, {8, 200}, {9, 50}}, true) && at == std::vector<uint32_t>({7, 8}));
        CHECK(on(9.5, {{7, 900}, {8, 200}, {9, 50}}, true) && at == std::vector<uint32_t>({7, 8}));
        CHECK(on(10, {{8, 200}, {9, 50}}, true) && at.size() == 2 && on(11, {{8, 200}, {9, 50}}, true) && at == std::vector<uint32_t>({8}));
        CHECK(on(11.5, {{8, 200}, {9, 50}}, false) && at == std::vector<uint32_t>({9, 8}) && !on(15.1, {{8, 200}, {9, 50}}, false));
        // (one hold for the whole list: the foot's rows stand with those over it, whoever joins or leaves the fight; one that is gone
        // leaves; the pointer off, or a filter picked, the foot as it is)
        {
            const std::vector<WakeObj> all = {{7, 100}, {8, 200}, {9, 300}};
            WakeCarry f;
            const auto foot = [&](double t, std::vector<WakeObj> objs, std::vector<uint32_t> fight, bool pointer, int filter = 1) {
                WakeIn in;
                in.t = t, in.fades = in.flying = in.calm = true, in.reach = 600, in.objs = std::move(objs), in.foot = std::move(fight), in.pointer = pointer, in.filter = filter;
                WakeStep(in, k, f);
                return f.foot;
            };
            using Ids = std::vector<uint32_t>;
            CHECK(foot(0, {{7, 100}, {8, 200}}, {7}, false) == Ids({7}) && foot(5, all, {7, 8}, false) == Ids({7, 8}) && f.shown == Ids({7, 8, 9}));
            CHECK(foot(6, all, {9, 7, 8}, true) == Ids({7, 8}) && foot(7, all, {8}, true) == Ids({7, 8}) && foot(8, all, {}, true) == Ids({7, 8}) && f.shown == Ids({7, 8, 9}));
            CHECK(foot(8.5, {{8, 200}, {9, 300}}, {9}, true) == Ids({7, 8}) && foot(9.6, {{8, 200}, {9, 300}}, {9}, true) == Ids({8}) && f.shown == Ids({8, 9}));
            CHECK(foot(10, {{8, 200}, {9, 300}}, {9}, false) == Ids({9}) && foot(10.1, all, {8}, true) == Ids({9}) && foot(10.2, all, {8}, true, 4) == Ids({8}));
            // (asleep, or no weapon to wake it by: the foot is the fight's)
            CHECK(foot(30, all, {7, 9}, true, 4) == Ids({7, 9}));
            WakeIn bare;
            bare.t = 31, bare.flying = true, bare.foot = {8};
            CHECK(!WakeStep(bare, k, f) && f.foot == Ids({8}));
        }
        // (one the pointer opened does not wake; a filter picked ends it)
        CHECK(!on(26, {{8, 200}, {9, 50}, {7, 90}}, true) && !on(27, {{8, 200}, {9, 50}, {7, 90}}, false));
        CHECK(on(28, {{8, 200}, {9, 50}}, false) == false && on(29.1, {{8, 200}, {9, 50}}, false) && on(29.2, {{8, 200}, {9, 50}}, true) && !on(29.3, {{8, 200}, {9, 50}}, true, 4));
    }
    // (awake, a row trades places only where the other is clearly nearer - a tenth of its range, 10 m at least: two ships that cross and
    // cross back by a few metres for 20 s never swap, near or far; one that comes clearly nearer does, once, whoever stands between, and
    // stays there as it goes back a little. Nothing kept from before the list woke: the nearest first then)
    for (const float far : {30.0f, 500.0f})
    {
        WakeCarry h;
        std::vector<uint32_t> at, was;
        auto on = [&](double t, std::vector<WakeObj> objs) {
            WakeIn in;
            in.t = t, in.fades = in.flying = in.calm = true, in.reach = 600, in.objs = std::move(objs);
            return WakeStep(in, k, h, &at);
        };
        CHECK(!on(0, {{7, far}, {8, far + 4}}) && !on(4, {{7, far + 4}, {8, far}}) && at == std::vector<uint32_t>({8, 7}));
        int swaps = 0;
        double t = 5;
        for (int i = 0; i < 200; ++i, t += 0.1) // (a third crosses the range's edge every 2 s: the list stays awake)
        {
            const bool in = i % 40 < 20;
            CHECK(on(t, {{7, far + 4 * std::sin(0.9f * static_cast<float>(i))}, {8, far}, {9, in ? 590.0f : 700.0f}}) && at.size() == (in ? 3u : 2u) && (!in || at.back() == 9));
            if (at.size() == 3)
                at.pop_back();
            swaps += i > 0 && at != was;
            was = at;
        }
        CHECK(swaps == 0);
        const uint32_t up = was.back(), down = was.front();
        CHECK(on(t, {{up, far * 0.6f}, {down, far}, {9, 590}}) && at == std::vector<uint32_t>({up, down, 9}));
        CHECK(on(t + 0.1, {{up, far * 0.6f + 9}, {down, far * 0.6f + 1}, {9, 590}}) && at == std::vector<uint32_t>({up, down, 9}));
        CHECK(on(t + 0.2, {{up, 400}, {down, 380}, {9, 300}}) && at == std::vector<uint32_t>({9, up, down}));
        // (one that comes in stands by its range among them)
        CHECK(on(t + 0.3, {{up, 400}, {down, 380}, {9, 300}, {10, 350}}) && at == std::vector<uint32_t>({9, 10, up, down}));
    }
    // (the setting off, no weapon, the clock gone back: none, and all forgotten)
    WakeIn off;
    off.t = 40, off.flying = off.calm = true, off.reach = 900, off.objs = {{7, 1}};
    CHECK(!WakeStep(off, k, c) && c.all.empty());
    CHECK(!step(41, 100, 50, 0) && c.all.empty());
    // our range: the longest of the guns and of a loaded launcher that is whole; a mine is none
    Weapons w;
    CHECK(WeaponsReach(w) == 0);
    w.reach.Set(700);
    Launcher l;
    l.reach.Set(1500), l.rounds.Set(3), l.kind.Set(kLaunchMine);
    w.launchers.push_back(l);
    CHECK(WeaponsReach(w) == 700);
    w.launchers[0].kind.SetNone();
    CHECK(WeaponsReach(w) == 1500);
    w.launchers[0].rounds.Set(0);
    CHECK(WeaponsReach(w) == 700);
}

void Test_h2_foot() { Allies(), Wakes(); }
