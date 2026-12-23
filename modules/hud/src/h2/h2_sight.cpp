// The Dark Mode and the colour-blind presets (h2_sight.h): their two tables.
#include "h2_sight.h"

#include "h2_house.h" // (the situations)
#include "h2_model.h" // (the standings)

#include <algorithm>

namespace h2
{
namespace
{
// DARK MODE, one rule for every look: black under the words, one thin line at the share of the look's calm colour that stands this much
// against the black (WCAG 2's contrast), held between two shares; a panel's title in that colour, lighter until it stands kTitle. The
// content - words, pictures, meters, icons, coloured buttons - and the player's glow are as they are without it; a grey key sign's outline
// quieter, its letter not (h2_paint.cpp kQuietKey); the situation's colour, the calm motion and a hit on the line (h2_life.cpp). OW 2402,
// 2431-2433: "A, thin line", "Quieter outlines", "Off and On"
constexpr float kLine = 1.5f, kLineLeast = 0.25f, kLineMost = 0.42f, kTitle = 7.0f;
float Against(uint32_t rgb) { return (SrgbLum(rgb) + 0.05f) / 0.05f; } // (its contrast to black)
// the least share of the way from `a` to `b` whose colour stands `least` against black (1: none does)
float WayTo(uint32_t a, uint32_t b, float least)
{
    float lo = 0, hi = 1;
    if (Against(a) >= least)
        return 0;
    for (int i = 0; i < 10; ++i)
        (Against(Mix(a, b, (lo + hi) / 2)) >= least ? hi : lo) = (lo + hi) / 2;
    return hi;
}

// THE PRESETS. Found by a search for the greatest least difference (CIEDE2000) among the colours that stand for the same kind of thing,
// seen through Machado, Oliveira and Fernandes' simulation (2009, severity 1) of the deficiency and by normal sight
// The least difference, seen so: standings 13 without a preset to 19 (red-green), 16 to 33 (blue-yellow); the fight's frames (danger,
// combat, damage) 6 to 22 and 6 to 18. The calm frame stays the faction's (a scan's beside Liberty's blue: 2 to 5 for red-green): the
// words on the Neural Net's title line tell a situation too, whatever the colours
struct SightRow
{
    uint32_t hostile, friendly, waypoint, tint; // (neutral: white in every one)
    uint32_t danger[2], combat[2], damage[2], good[2], scanned[2];
};
constexpr SightRow kSight[kSights - 1] = {
    {0xF08800, 0x7ED3FC, 0xA936FC, 0xFFC27A, {0xFFC04A, 0xFFA838}, {0xF5708C, 0xEC6C9C}, {0xE0281E, 0xD42018}, {0xD0F4EC, 0xB8ECFF}, {0x8A4DF0, 0x9A58F4}},
    {0xFD450C, 0x1FB233, 0xA15DFF, 0xFF9A80, {0xFFDC50, 0xF8D048}, {0xF08A86, 0xE88498}, {0xE04018, 0xD43A1C}, {0xC8F0E4, 0xD8FFC8}, {0xC573F3, 0xD080F8}},
};
} // namespace

uint32_t SightStanding(int colours, int attitude, uint32_t own)
{
    if (colours <= kSightOwn || colours >= kSights)
        return own;
    const SightRow& r = kSight[colours - 1];
    return attitude == kHostile ? r.hostile : attitude == kFriendly ? r.friendly : attitude == kSightWaypoint ? r.waypoint : 0xFFFFFF;
}

uint32_t GroundRgb(int dark, uint32_t own) { return dark > 0 ? Look().groundRgb : own; }

void Suit(Look& k, int dark, int colours, uint32_t hostile)
{
    if (hostile) // (the game's standing colour, its preset's included: the preset's row below then sets the same)
        k.fam[kFamHostile][0] = k.fam[kFamHostile][1] = hostile & 0xFFFFFFu;
    if (colours > kSightOwn && colours < kSights)
    {
        const SightRow& r = kSight[colours - 1];
        const uint32_t* s = k.sit == kSitDanger ? r.danger : k.sit == kSitCombat ? r.combat : k.sit == kSitDamage ? r.damage : k.sit == kSitGood ? r.good : k.sit == kSitScanned ? r.scanned : nullptr;
        for (int e = 0; e < 2; ++e)
        {
            if (s)
                k.fam[kFamFrame][e] = s[e];
            k.fam[kFamHostile][e] = r.hostile;
        }
        k.tint = r.tint, k.good = r.friendly, k.bad = r.hostile;
    }
    if (dark <= 0)
        return;
    const uint32_t calm = Mix(k.fam[kFamCalm][0], k.fam[kFamCalm][1], 0.5f);
    k.edge = k.lines = std::max(kLineLeast, std::min(kLineMost, WayTo(0, calm, kLine)));
    k.titleRgb = Mix(k.fam[kFamCalm][0], 0xFFFFFF, WayTo(k.fam[kFamCalm][0], 0xFFFFFF, kTitle));
    k.ground = 1, k.dark = k.sep = 0;
    k.second = k.cornerHot = k.emitter = k.topLit = k.raster = 0;
}
} // namespace h2
