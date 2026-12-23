// THE ALLIES AT THE CONTACT LIST'S FOOT: who stands there, and how many (the maintainer, 22 Dec 2026, OW 2665: "It should
// specifically only display targets that are engaging targets that are currently hostile/engaging us ... Make this bottom part of the
// target list clear").
// - AN ALLY is a ship not hostile to the player that has one of the player's foes as its own target (the game's own:
//   CShip::get_target, space.h Contact::targetId). A FOE is what the threat facts list: hostile to the player, or attacking him whatever
//   its side (threat_rules.h) - the ships the list's upper rows show. So a friend who flies along, docks or hauls is not there, and
//   a neutral who shoots at our foe is.
// - He stays kAllyHoldS after his last foe (a pilot picks his next one), while any foe is left; with none left the foot goes at once.
// - THEIR ORDER is the player's own formation first, then who came into the fight first: no row swaps with another as ships fly.
// - HE IS NEAR: within the range the threat facts list ships in (threat_rules.h ListRange; the caller's: one beyond it is given no target).
// - HOW MANY ROWS (AllyRows): THE ENEMIES FIRST, as many as the list has room for with one ally under them; the allies take the
//   room left, one row at least, kAllyRowsMost at most. The heading says how many fight, not how many have a row. An ally with none
//   there stands over the foot where the picked filter lists him, as any contact (h2_panels_list.cpp PlanRows).
// - ONE LINE A ROW (AllyWords): his name and whom he fights side by side; where they do not fit, his name alone; where that does not, the
//   end of his name ("Rookie Helen Dettweiler": "Helen Dettweiler", "Dettweiler"), whole words, never dots (OW 2226).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static; the caller keeps the carry.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
constexpr double kAllyHoldS = 3.0;
constexpr int kAllyRowsMost = 3;

// a ship as the game holds it now
struct AllyShip
{
    uint32_t id = 0, target = 0;
    bool hostile = false; // its attitude was read and is hostile
    bool dead = false;
    bool mate = false;    // in the player's formation
};
struct AllyFight
{
    uint32_t id = 0, foe = 0; // (foe 0: between two)
};
struct AllyCarry
{
    struct One
    {
        uint32_t id = 0, foe = 0;
        double since = 0, last = 0;
        bool mate = false;
    };
    std::vector<One> all; // in the foot's order
    double t = -1e300;
};

// `foes`: the player's, by id. The allies fighting them now, in the foot's order
inline std::vector<AllyFight> AlliesStep(double t, uint32_t player, const std::vector<AllyShip>& ships, const std::vector<uint32_t>& foes, AllyCarry& c)
{
    if (!(t >= c.t) || foes.empty())
        c.all.clear();
    c.t = t;
    const auto isFoe = [&](uint32_t id) { return id && std::find(foes.begin(), foes.end(), id) != foes.end(); };
    const auto shipOf = [&](uint32_t id) { return std::find_if(ships.begin(), ships.end(), [&](const AllyShip& s) { return s.id == id; }); };
    const auto friendly = [&](const AllyShip& s) { return s.id && s.id != player && !s.hostile && !s.dead && !isFoe(s.id); };
    for (const AllyShip& s : ships)
    {
        if (!friendly(s) || !isFoe(s.target))
            continue;
        auto o = std::find_if(c.all.begin(), c.all.end(), [&](const AllyCarry::One& x) { return x.id == s.id; });
        if (o == c.all.end())
            c.all.push_back({s.id, 0, t, t, false}), o = c.all.end() - 1;
        o->foe = s.target, o->last = t, o->mate = s.mate;
    }
    c.all.erase(std::remove_if(c.all.begin(), c.all.end(),
                               [&](const AllyCarry::One& o) {
                                   const auto s = shipOf(o.id);
                                   return s == ships.end() || !friendly(*s) || t - o.last > kAllyHoldS;
                               }),
                c.all.end());
    std::stable_sort(c.all.begin(), c.all.end(), [](const AllyCarry::One& a, const AllyCarry::One& b) { return a.mate != b.mate ? a.mate : a.since < b.since; });
    std::vector<AllyFight> out;
    for (const AllyCarry::One& o : c.all)
        out.push_back({o.id, isFoe(o.foe) ? o.foe : 0});
    return out;
}

// the rows the list's room holds: `n` ships and `allies` under them, both as asked: the ships cut (never under `least`) until they fit
// alone and with one ally, then the allies until both do. `fits(n, allies)`: the caller's room, which may be more with one ally than with
// none (FootCap)
template <class F> void AllyRows(int& n, int& allies, int least, F&& fits)
{
    allies = std::max(0, std::min(allies, kAllyRowsMost));
    while (n > least && !(fits(n, 0) && (allies == 0 || fits(n, 1))))
        --n;
    while (allies > 1 && !fits(n, allies))
        --allies;
}
// an ally's name on his row's one line, `room` wide (`wide(words)`: how wide words are), with `foe` beside it (its width, the gap and the
// mark in it; 0: none named), and whether that stands
template <class F> std::wstring AllyWords(std::wstring name, float room, float foe, bool& beside, F&& wide)
{
    beside = foe > 0 && wide(name) + foe <= room;
    for (size_t at; !beside && wide(name) > room && (at = name.find(L' ')) != std::wstring::npos;)
        name.erase(0, at + 1);
    return name;
}
} // namespace h2
