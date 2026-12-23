// HUD 2's marks on the objects in view: h2_marks.h. And the travel kind's strokes and colours, the one set of them.
#include "h2_marks.h"

#include "h2_house.h"
#include "h2_kinds.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace travelkit
{
// r10's palette the look's families lack (README_r10.md:83-91; h2_house.cpp kSitEnds' travel, good) and the alarm red: painted
// through three of the painter's family slots this kind does not use, in its own copy of the look
constexpr int kSlotTravel = kFamTrim, kSlotGood = kFamThrottle;
// the game's own colours through the glyph families' slots (this kind draws no key glyph)
constexpr int kSlotFriendly = kFamOwn1, kSlotHostile = kFamRed, kSlotNeutral = kFamOwn3, kSlotWaypoint = kFamOwn4;
// the game's colour, 0xRRGGBB: the install's (Travel::colours), else the vanilla value Freelancer.exe sets at its start
// (bytes R, G, B, A: 0x561C40 hostile BF 1D 1D, 0x561C20 friendly 3B BF 1D, 0x561D60 neutral FF FF FF, 0x561D80 waypoint
// CE 5A FF; read with the disassembler 9 Dec, tools\research\ghidra\gq.js)
// - one function, h2_model.h StandingRgb, the player's preset over them
void Palette(Look& k, const GameColours& g)
{
    k.fam[kSlotTravel][0] = 0x28D6FF, k.fam[kSlotTravel][1] = 0x2496FF;
    k.fam[kSlotGroup][0] = k.fam[kSlotGroup][1] = GroupRgbOf(g); // (the group's pink: OW 2449)
    k.fam[kSlotGood][0] = 0x46FF78, k.fam[kSlotGood][1] = 0xB0FF54;
    k.fam[kSlotDamage][0] = k.fam[kSlotDamage][1] = kAlarmRed;
    const uint32_t c[4] = {StandingRgb(g, kFriendly), StandingRgb(g, kHostile), StandingRgb(g, kNeutral), StandingRgb(g, kSightWaypoint)};
    const int s[4] = {kSlotFriendly, kSlotHostile, kSlotNeutral, kSlotWaypoint};
    for (int i = 0; i < 4; ++i)
        k.fam[s[i]][0] = k.fam[s[i]][1] = c[i];
}
int ColourOf(int t)
{
    switch (t)
    {
    case kTFamFrame: return kFamFrame;
    case kTFamIce: return kFamIce;
    case kTFamHostile: return kFamHostile;
    case kTFamGroup: return kFamGroup;
    case kTFamShield: return kFamShield;
    case kTFamHull: return kFamHull;
    case kTFamGameFriendly: return kSlotFriendly;
    case kTFamGameHostile: return kSlotHostile;
    case kTFamGameNeutral: return kSlotNeutral;
    case kTFamGameWaypoint: return kSlotWaypoint;
    case kTFamPower: return kFamPower;
    case kTFamCalm: return kFamCalm;
    case kTFamWhite: return kColWhite;
    case kTFamTravel: return kSlotTravel;
    case kTFamGood: return kSlotGood;
    case kTFamDamage: return kSlotDamage;
    case kTFamPaint: return kFamPaint;
    default: return kFamFrame;
    }
}
float Len(float v, float floorPx, float u) { return std::max(floorPx, v * u); }

// A line (or a ring: closed on its first point) wPx wide: the band alone, its edges soft (Painter::SoftLine, added, a little
// toward white), and a line's near glow (Painter::LineGlow) - unit 8's mark line (h2_middle.cpp Stroke1)
void Stroke(Painter& q, std::vector<P> pts, bool closed, float wPx, int fam, float v, Lists& into)
{
    if (closed && pts.size() > 2)
        pts.push_back(pts[0]);
    const float px = std::max(1.0f, wPx);
    q.LineGlow(pts, false, -px / 2, px / 2, fam, v, into.v[kLLight], kGlow.mark, false);
    q.SoftLine(pts, 0, px, fam, 0.35f, v, into.v[kLLight]);
}
void SoundArcs(Painter& q, P at, float size, float bearing, float wPx, int fam, float v, Lists& into)
{
    for (int i = 1; i <= 2; ++i)
    {
        std::vector<P> arc;
        for (int j = -2; j <= 2; ++j)
        {
            const float g = (bearing + 17.5f * j) * 3.14159265f / 180, o = size * 0.8f * i;
            arc.push_back({at.x + o * sinf(g), at.y - o * cosf(g)});
        }
        Stroke(q, std::move(arc), false, wPx, fam, v, into);
    }
}
} // namespace travelkit

using namespace travelkit;

std::vector<MarkDraw> MeasureMarks(const Model& m, const TravelLook& k, bool sensed, float W, float H, float u)
{
    std::vector<MarkDraw> out;
    for (const SeenMark& s : m.travel.spots)
    {
        if (!s.kind.Has() || !s.x.Has() || !s.y.Has() || !std::isfinite(s.x.v) || !std::isfinite(s.y.v) || IsTarget(m, s.id) ||
            (sensed && s.id.Has() && m.sense.id.Has() && s.id.v == m.sense.id.v))
            continue;
        const MarkLook& a = k.mark;
        MarkDraw d;
        const bool loot = s.kind.v == kSpotLoot;
        const int att = s.att.Has() ? s.att.v : kNeutral;
        d.form = loot ? kMarkLoot : att;
        d.fam = ColourOf(loot ? k.famLoot : att == kHostile ? k.famHostile : att == kFriendly ? k.famFriendly : k.famNeutral);
        d.hot = s.hot.Has() && s.hot.v, d.speaks = s.speaks.Has() && s.speaks.v;
        d.watched = s.watched.Has() && s.watched.v, d.player = s.player.Has() && s.player.v;
        // (the game's fade, 0x4EC171: gone at `gone`, loot at half its light; what the mouse is on, what speaks and what the
        // mission watches keep theirs)
        const float range = s.range.Has() && std::isfinite(s.range.v) ? s.range.v : 0;
        const float fade = std::min(1.0f, std::max(0.0f, (a.gone - range) / std::max(1.0f, a.gone - a.full))) * (loot ? a.loot : 1);
        d.light = d.hot ? 1.0f : d.speaks || d.watched ? std::max(fade, a.kept) : fade;
        if (d.light * a.light < 0.02f)
            continue;
        const float r = s.r.Has() && std::isfinite(s.r.v) ? s.r.v * H * a.body : 0;
        d.r = loot ? std::max(a.lootMin * u, std::min(a.lootMax * u, r + a.pad * u)) : std::max(a.least * u, std::min(k.bracketMax * u, r + a.pad * u));
        d.x = s.x.v * W, d.y = s.y.v * H;
        d.id = s.id.Has() ? s.id.v : 0;
        if (s.name.Has())
            d.name = Upper(s.name.v);
        out.push_back(std::move(d));
    }
    return out;
}

uint32_t HeatRgb(uint32_t from, float heat)
{
    const uint32_t stops[4] = {from & 0xFFFFFF, kAlarmRed, SitEnds(kSitDanger)[0] & 0xFFFFFF, 0xFFFFFF};
    const float at = std::min(1.0f, std::max(0.0f, heat)) * 3;
    const int i = std::min(2, static_cast<int>(at));
    const float f = at - static_cast<float>(i);
    uint32_t rgb = 0;
    for (int bits = 16; bits >= 0; bits -= 8) // (each channel: red, green, blue)
    {
        const float a = static_cast<float>(stops[i] >> bits & 0xFF), b = static_cast<float>(stops[i + 1] >> bits & 0xFF);
        rgb |= static_cast<uint32_t>(lroundf(a + (b - a) * f)) << bits;
    }
    return rgb;
}

void FireMarks(const Model& m, const MarkLook& a, std::vector<MarkFire>& carry, float dt, bool motion, std::vector<MarkDraw>& marks)
{
    for (MarkFire& c : carry)
        c.live = false;
    // every threat the fight has a fact of, whatever marks it (HeatOf): the threat of an id says whether it fires on the player
    // (not read, or none: as ever)
    for (const ThreatBody& body : m.threats.bodies)
    {
        if (!body.id.Has() || !body.id.v || body.gone.Has() || !body.firing.Has())
            continue;
        const uint32_t id = body.id.v;
        MarkFire* c = nullptr;
        for (MarkFire& x : carry)
            if (x.id == id)
                c = &x;
        const bool fresh = !c;
        if (fresh)
            carry.push_back({id}), c = &carry.back();
        if (c->live) // (one body of an id a frame)
            continue;
        c->live = true;
        int newest = c->serial;
        for (const ThreatShot& s : m.threats.shots)
            if (s.owner.Has() && s.owner.v == id && s.serial.Has())
                newest = std::max(newest, s.serial.v);
        const bool shot = !fresh && newest > c->serial; // (its shots in the air when it is first seen are no new shot)
        c->serial = newest;
        if (!motion) // (nothing flashes: lit while it fires)
            c->heat = body.firing.v ? 1.0f : 0.0f;
        else
            c->heat = shot ? 1.0f : std::max(0.0f, c->heat - dt / a.fireFlash);
    }
    carry.erase(std::remove_if(carry.begin(), carry.end(), [](const MarkFire& c) { return !c.live; }), carry.end());
    for (MarkDraw& d : marks)
        if (d.form == kHostile && d.id)
            d.heat = HeatOf(carry, d.id, &d.fires);
}

float HeatOf(const std::vector<MarkFire>& carry, uint32_t id, bool* fires)
{
    for (const MarkFire& c : carry)
        if (id && c.id == id)
        {
            if (fires)
                *fires = true;
            return c.heat;
        }
    if (fires)
        *fires = false;
    return 0;
}

uint64_t MarksKey(const std::vector<MarkDraw>& marks, bool lit)
{
    Hash h;
    h.I(lit);
    if (lit) // (the wedges of those the fight says fire or not: where each stands and its colour's step, a 16th)
    {
        for (const MarkDraw& d : marks)
            if (d.fires)
                h.F(roundf(d.x)).F(roundf(d.y)).F(roundf(d.r)).I(d.fam).F(roundf(d.light * 32)).I(d.hot).I(lroundf(d.heat * 16));
        return h.h;
    }
    h.I(static_cast<int64_t>(marks.size()));
    for (const MarkDraw& d : marks)
        h.F(roundf(d.x)).F(roundf(d.y)).F(roundf(d.r)).I(d.form).I(d.fam).F(roundf(d.light * 32)).I(d.hot | d.speaks << 1 | d.watched << 2 | d.player << 3 | d.fires << 4).S(d.name);
    return h.h;
}

void PaintMarks(Painter& q, const TravelLook& k, const std::vector<MarkDraw>& marks, float u, Lists& l, bool lit)
{
    const MarkLook& a = k.mark;
    const float lw = Len(a.line, a.lineFloor, u);
    for (const MarkDraw& d : marks)
    {
        if (lit && !d.fires)
            continue;
        const float x = roundf(d.x), y = roundf(d.y), r = roundf(d.r), v = roundf(d.light * 32) / 32 * (d.hot ? 1.0f : a.light);
        const float arm = std::max(3.0f, std::min(a.arm * r, a.armMost * u));
        auto line = [&](std::vector<P> pts, bool closed = false) { Stroke(q, std::move(pts), closed, lw, d.fam, v, l); };
        if (d.form == kMarkLoot)
            line({{x - r, y - r}, {x + r, y - r}, {x + r, y + r}, {x - r, y + r}}, true);
        else if (d.form == kFriendly) // (an arc to a side, as long as a neutral corner's two arms, 60 degrees at most, 40 at least: the
        {                                // corners stay open, and round a big ship it is still seen to bend)
            const float half = std::clamp(arm / std::max(1.0f, r), 0.35f, 0.52f);
            const int n = std::clamp(static_cast<int>(ceilf(2 * half * r / 4)), 4, 16);
            for (int side = 0; side < 4; ++side)
            {
                std::vector<P> arc;
                for (int i = 0; i <= n; ++i)
                {
                    const float g = side * 1.57079633f + half * (2.0f * i / n - 1);
                    arc.push_back({x + r * sinf(g), y - r * cosf(g)});
                }
                line(std::move(arc));
            }
        }
        else if (d.form == kHostile) // (four filled wedges, each a square's corner cut off and pointing at the ship; only the cut is stroked:
        {                            // the two short sides' acute ends would spike the glow)
            // the wedges of one the fight says fires or not stand in the lit marks' block (`lit`), in the colour of its heat (a
            // shot's flash, in 16ths as stamped); the rest of its mark with all the others
            const float heat = roundf(d.heat * 16) / 16;
            auto wedges = [&](Painter& w) {
                for (const P c : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
                {
                    const P at{x + c.x * r, y + c.y * r};
                    const std::vector<P> wedge{{at.x - c.x * arm, at.y}, {at.x, at.y - c.y * arm}, {at.x - c.x * arm * 0.95f, at.y - c.y * arm * 0.95f}};
                    Stroke(w, {wedge[0], wedge[1]}, false, lw, d.fam, v, l);
                    w.Fill(wedge, d.fam, 0.2f, 0.9f * v, l.v[kLInk]);
                }
            };
            if (lit != d.fires)
                ;
            else if (heat > 0 && d.fam >= 0 && d.fam < kFams)
            {
                Look one = q.LookOf();
                one.fam[d.fam][0] = one.fam[d.fam][1] = HeatRgb(one.fam[d.fam][0], heat);
                Painter hq = q.With(one);
                wedges(hq);
                if (!hq.ok)
                    q.ok = false, q.why = hq.why;
            }
            else
                wedges(q);
        }
        else
            for (const P c : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
            {
                const P at{x + c.x * r, y + c.y * r};
                const P along{at.x - c.x * arm, at.y}, up{at.x, at.y - c.y * arm};
                line({along, at, up});
            }
        if (lit) // (its signs, its frame and its name: with all the others)
            continue;
        const float out = r + a.sign * u, s = a.sign * u; // (the signs stand clear of the corners)
        for (const float side : {-1.0f, 1.0f})
        {
            if (d.player)
                line({{x + side * out, y - r * 0.5f}, {x + side * out, y + r * 0.5f}});
            if (d.watched)
            {
                const float at = x + side * (out + (d.player ? s : 0));
                q.Fill({{at, y}, {at + side * s, y - s * 0.7f}, {at + side * s, y + s * 0.7f}}, d.fam, 0.2f, 0.9f * v, l.v[kLInk]);
            }
        }
        if (d.hot)
        {
            const float f = r + 0.5f * a.sign * u;
            Stroke(q, {{x - f, y - f}, {x + f, y - f}, {x + f, y + f}, {x - f, y + f}}, true, lw, d.fam, 0.75f, l);
        }
        if (d.speaks) // (from its upper right corner: a friendly's is on its circle, unless the cursor's frame stands round it)
        {
            const float c = d.form == kFriendly && !d.hot ? 0.70710678f * r : r;
            SoundArcs(q, {x + c, y - c}, s, 45, lw, d.fam, v, l);
        }
        if (!d.name.empty())
            q.Word(x, y - r - (d.hot || d.speaks ? 2 : 1) * a.sign * u - 0.5f * q.LineHeight(k.wayPx * u), d.name, k.wayPx * u, "mm", d.hot ? 1.0f : 0.86f);
    }
}
} // namespace h2
