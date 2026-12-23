// HUD 2's whole-HUD look (h2_hudlook.h): the frame's colours of the moment.
#include "h2_hudlook.h"

#include "h2_elements.h"
#include "h2_model.h"
#include "h2_pattern.h"
#include "../reticle_view.h"

#include <cmath>

namespace h2
{
namespace
{
int Saturation(uint32_t rgb)
{
    const int r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return std::max(r, std::max(g, b)) - std::min(r, std::min(g, b));
}
// the most saturated colour of a lit state's ramp (0: none lit)
uint32_t RampTone(const PatternIn& m, int s)
{
    if (!m.ok || s >= m.states || !m.state[s].lit)
        return 0;
    uint32_t best = 0;
    int bs = -1;
    for (const uint32_t c : m.state[s].ramp)
        if (c && Saturation(c) > bs)
            best = c, bs = Saturation(c);
    return best;
}
} // namespace

void HudTint(const HudLook& h, const Model& m, const uint32_t (&sitEnds)[kSits][2], uint32_t cruise, HudClock& c, Look& k, HudNow* now)
{
    // R1 a: the rule's danger is the orange, its fight the red (the situation as the rule gave it, h2_situation.h)
    const int s = k.sit >= 0 && k.sit < kSits ? k.sit : kSitCalm;
    const double t = m.given.t;
    if (t < c.t) // (the clock went back: a new run)
        c = HudClock();
    // the hits' clock (reticle_view.cpp RimHit: the recent loss leaks away over kRimLossS, 2 s; its strength RimStrength):
    // the panels' flash restarts at each hit (each hit its own flash, OW 881 / 1073)
    float share = 0;
    for (const Hit& hit : m.situation.hits)
        if (hit.share.Has() && hit.share.v > 0)
            share += hit.share.v;
    if (share > 0)
    {
        const float since = static_cast<float>(t - c.lastHit);
        const bool warm = since >= 0 && reticleview::RimHeatAt(since, c.k) > 0;
        c.loss = (warm ? c.loss * expf(-since / 2.0f) : 0.0f) + share;
        c.k = reticleview::RimStrength(c.loss);
        c.lastHit = t;
    }
    c.t = t;
    const float since = c.lastHit > -1e299 ? static_cast<float>(t - c.lastHit) : -1.0f;
    // the panels' flash (R4 d): the heat of the moment, every frame (no step: it is written into the light map, h2_light.h -
    // nothing is made again for it)
    float hp = 0;
    if (since >= 0)
    {
        if (since <= h.flashHold)
            hp = 1;
        else
        {
            const float x = (since - h.flashHold) / std::max(0.05f, h.flashOut);
            hp = x >= 1 ? 0.0f : (1 - x) * (1 - x);
        }
    }
    // the situation's colour, up or down at once ("At once, no hold"); how it crosses the screen is h2_life.h's
    c.sit = s;
    const uint32_t ends[2] = {sitEnds[s][0], sitEnds[s][1]};
    const uint32_t calm0 = k.fam[kFamCalm][0], calm1 = k.fam[kFamCalm][1];
    // the panels: the situation's colour (their light toward the alarm red by the flash's draw light, not here)
    k.fam[kFamFrame][0] = ends[0], k.fam[kFamFrame][1] = ends[1];
    // the rim (kFamCalm: the arch's rim, h2_arch.cpp): the situation's colour with every panel (R3 a); its heat after hits is
    // the arch's own (RimWake, the approved clock: R4 d "only the arch holds the heat")
    k.fam[kFamCalm][0] = ends[0], k.fam[kFamCalm][1] = ends[1];
    // the words' and icons' glow stays the house's calm, not the frame's colour
    k.glow[0] = calm0, k.glow[1] = calm1;
    // the cruise colour the rim cycles with while disrupted: the ship's engine's (the host's), else the house's travel colour
    k.cruise = cruise ? cruise : sitEnds[kSitTravel][0];
    k.cruiseAlarm = DisruptPartner(k.cruise, kAlarmRed);
    if (now)
        now->sit = s, now->panelHeat = hp, now->since = since;
}

uint32_t HudFlashRgb()
{
    return kAlarmRed;
}

namespace
{
float HueOf(uint32_t c, float& luma)
{
    const float r = ((c >> 16) & 0xFF) / 255.0f, g = ((c >> 8) & 0xFF) / 255.0f, b = (c & 0xFF) / 255.0f;
    luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn;
    if (d <= 0)
        return -1; // (a grey: no hue)
    float h = mx == r ? (g - b) / d : mx == g ? 2 + (b - r) / d : 4 + (r - g) / d;
    h *= 60;
    return h < 0 ? h + 360 : h;
}
} // namespace

uint32_t DisruptPartner(uint32_t cruise, uint32_t alarm)
{
    float lc = 0, la = 0;
    const float hc = HueOf(cruise, lc), ha = HueOf(alarm, la);
    float gap = hc < 0 || ha < 0 ? 180.0f : fabsf(hc - ha);
    gap = std::min(gap, 360 - gap);
    if (gap >= kDisruptHueGap || fabsf(lc - la) >= kDisruptLumaGap)
        return alarm;
    return Mix(0, alarm, 0.5f); // (half its brightness: the cycle reads as light against dark)
}

uint64_t HudLookKey(const HudLook& h)
{
    Hash x;
    x.F(h.flashHold).F(h.flashOut).F(h.disruptHz);
    return x.h;
}

float DisruptMix(float hz, float since)
{
    if (!(hz > 0) || !(since >= 0) || !std::isfinite(since))
        return -1;
    const float ph = since * hz - floorf(since * hz); // (0 .. 1 of a cycle; 0 the onset)
    float v;
    if (ph < 0.4f)
        v = 1; // the alarm red (first: the onset's red flash)
    else if (ph < 0.5f)
        v = 1 - (ph - 0.4f) / 0.1f;
    else if (ph < 0.9f)
        v = 0; // the cruise colour
    else
        v = (ph - 0.9f) / 0.1f;
    return roundf(v * 8) / 8;
}

uint32_t CruiseToneOf(const Patterns* p, uint32_t fallback, const char** from)
{
    const char* said = "none read (no engine effect gives light): the fallback";
    uint32_t c = 0;
    if (p)
    {
        const PatternIn &en = p->meter[kPatEngine], &fl = p->meter[kPatFlame];
        if ((c = RampTone(en, 1)) != 0)
            said = "the engine's cruise effect in cruise";
        else if ((c = RampTone(en, 0)) != 0)
            said = "the engine's cruise effect at the charge";
        else if ((c = RampTone(fl, 0)) != 0)
            said = "the engine's flame at full throttle";
    }
    if (from)
        *from = said;
    return c ? c : fallback;
}
} // namespace h2
