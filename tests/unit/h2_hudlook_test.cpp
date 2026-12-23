// modules\hud\src\h2\h2_hudlook.*: the whole-HUD look as the maintainer decided it (9 Dec colour review). The frames and the
// arch's rim wear the situation's colour together (danger orange, at once); a hit flashes the panels (held, then out) and
// by its heat alone (HudNow::panelHeat, the flash lists' draw light: the frame colour never moves for a hit, so no block is
// made again) and never heats the rim here (the arch's own clock does); a step down or up is at once; the cruise
// colour falls back from the engine's cruise state to its charge, to the flame, to the house's travel colour; the
// disruption's cycle starts red, holds each colour, stays within his rate.
#include "../../modules/hud/src/h2/h2_hudlook.h"
#include "../../modules/hud/src/h2/h2_model.h"
#include "../../modules/hud/src/h2/h2_pattern.h"

#include "test.h"

#include <string>

void Test_h2_hudlook()
{
    using namespace h2;
    uint32_t ends[kSits][2] = {};
    for (int s = 0; s < kSits; ++s)
        ends[s][0] = 0x101010u * static_cast<uint32_t>(s + 1), ends[s][1] = 0x010101u * static_cast<uint32_t>(s + 1);
    const HudLook h;
    CHECK(h.flashHold == 0.5f && h.flashOut == 1.0f && h.disruptHz == 2.0f && h.disruptHz <= 3.0f);
    CHECK(HudFlashRgb() == kAlarmRed);
    auto tint = [&](HudClock& c, Model& m, double t, int sit, HudNow& n, uint32_t cruise = 0) {
        m.given.t = t;
        Look k;
        k.sit = sit;
        HudTint(h, m, ends, cruise, c, k, &n);
        return k;
    };
    // ---- danger: frames and rim the danger's colour at once; the cruise colour the travel's when none given
    {
        Model m;
        HudClock c;
        HudNow n;
        Look k = tint(c, m, 1, kSitCalm, n);
        CHECK(k.fam[kFamFrame][0] == ends[kSitCalm][0] && k.fam[kFamCalm][0] == ends[kSitCalm][0]);
        CHECK(k.cruise == ends[kSitTravel][0]);
        k = tint(c, m, 1.02, kSitDanger, n);
        CHECK(k.fam[kFamFrame][0] == ends[kSitDanger][0] && k.fam[kFamFrame][1] == ends[kSitDanger][1]);
        CHECK(k.fam[kFamCalm][0] == ends[kSitDanger][0] && n.sit == kSitDanger);
        // back to calm: at once, no hold, no fade
        k = tint(c, m, 2.0, kSitCalm, n);
        CHECK(k.fam[kFamFrame][0] == ends[kSitCalm][0] && k.fam[kFamFrame][1] == ends[kSitCalm][1] && k.fam[kFamCalm][0] == ends[kSitCalm][0]);
        // a fight, calm, a fight: each at once
        tint(c, m, 3.0, kSitCombat, n);
        k = tint(c, m, 3.1, kSitCalm, n);
        CHECK(k.fam[kFamFrame][0] == ends[kSitCalm][0]);
        k = tint(c, m, 3.2, kSitCombat, n);
        CHECK(k.fam[kFamFrame][0] == ends[kSitCombat][0]);
        // the host's cruise colour
        k = tint(c, m, 3.3, kSitCombat, n, 0x22AAFF);
        CHECK(k.cruise == 0x22AAFF);
    }
    // ---- a hit: the panels flash (held 0.5 s, out over 1 s), the rim keeps the situation's colour
    {
        Model m;
        HudClock c;
        HudNow n;
        tint(c, m, 10, kSitCombat, n);
        m.situation.hits[0].share.Set(0.3f);
        Look k = tint(c, m, 10.5, kSitCombat, n);
        CHECK(n.panelHeat == 1 && n.since == 0 && k.fam[kFamFrame][0] == ends[kSitCombat][0]); // (the flash: its lists' light)
        CHECK(k.fam[kFamCalm][0] == ends[kSitCombat][0]);
        m.situation.hits[0].share.SetNone();
        tint(c, m, 10.9, kSitCombat, n);
        CHECK(n.panelHeat == 1);
        tint(c, m, 11.5, kSitCombat, n);
        CHECK(n.panelHeat > 0 && n.panelHeat < 1);
        k = tint(c, m, 12.1, kSitCombat, n);
        CHECK(n.panelHeat == 0 && k.fam[kFamFrame][0] == ends[kSitCombat][0]);
        // a clock gone back forgets
        tint(c, m, 1, kSitCalm, n);
        CHECK(n.since < 0 && n.panelHeat == 0);
    }
    // ---- the cost (the maintainer's rule of 3 Dec): a hit, then a step down, frame by frame at 60 a second - the panels'
    // colour (in every kept block's key) never moves through the flash, its heat eases every frame, and the step down
    // changes it once
    {
        Model m;
        HudClock c;
        HudNow n;
        uint32_t last = tint(c, m, 1, kSitCombat, n).fam[kFamFrame][0];
        m.situation.hits[0].share.Set(0.5f);
        tint(c, m, 1 + 1 / 60.0, kSitCombat, n);
        m.situation.hits[0].share.SetNone();
        int changes = 0, heats = 0;
        float heat = n.panelHeat;
        for (int f = 2; f < 150; ++f)
        {
            const uint32_t now = tint(c, m, 1 + f / 60.0, kSitCombat, n).fam[kFamFrame][0];
            changes += now != last, last = now, heats += n.panelHeat != heat, heat = n.panelHeat;
        }
        CHECK(changes == 0 && heats >= 55 && n.panelHeat == 0); // (out over 1 s: a new heat each of its 60 frames)
        for (int f = 150; f < 200; ++f)
        {
            const uint32_t now = tint(c, m, 1 + f / 60.0, kSitCalm, n).fam[kFamFrame][0];
            changes += now != last, last = now;
        }
        CHECK(changes == 1 && last == ends[kSitCalm][0]);
    }
    // ---- the disruption's cycle: starts red, each colour held, two cycles a second, eighths
    {
        // (the red partner: C702's yellow keeps the alarm red; C706's pink, too close, a darker red; a grey keeps it)
        CHECK(DisruptPartner(0xFFEF3A, kAlarmRed) == kAlarmRed);
        CHECK(DisruptPartner(0xFF8DBB, kAlarmRed) != kAlarmRed && DisruptPartner(0xFF8DBB, kAlarmRed) == Mix(0, kAlarmRed, 0.5f));
        CHECK(DisruptPartner(0x808080, kAlarmRed) == kAlarmRed);
        CHECK(DisruptMix(0, 1) < 0 && DisruptMix(2, -0.1f) < 0);
        CHECK(DisruptMix(2, 0) == 1 && DisruptMix(2, 0.19f) == 1);
        CHECK(DisruptMix(2, 0.225f) > 0 && DisruptMix(2, 0.225f) < 1); // (the ease)
        CHECK(DisruptMix(2, 0.26f) == 0 && DisruptMix(2, 0.44f) == 0);
        CHECK(DisruptMix(2, 0.5f) == 1 && DisruptMix(2, 0.7f) == 1);
        for (float s = 0; s < 3; s += 0.01f)
        {
            const float v = DisruptMix(2, s);
            CHECK(v >= 0 && v <= 1 && v * 8 == static_cast<float>(static_cast<int>(v * 8)));
        }
    }
    // ---- the cruise colour: the cruise state, the charge, the flame, the fallback
    {
        const char* from = nullptr;
        CHECK(CruiseToneOf(nullptr, 0x123456, &from) == 0x123456 && std::string(from).find("fallback") != std::string::npos);
        Patterns p;
        CHECK(CruiseToneOf(&p, 0x123456) == 0x123456);
        PatternIn& en = p.meter[kPatEngine];
        en.ok = true, en.states = 2;
        en.state[0].lit = true;
        en.state[0].ramp[0] = 0xFFFFFF, en.state[0].ramp[1] = 0xFF8020; // (the charge: white head, orange)
        CHECK(CruiseToneOf(&p, 0, &from) == 0xFF8020 && std::string(from) == "the engine's cruise effect at the charge");
        en.state[1].lit = true;
        en.state[1].ramp[0] = 0xF0F8FF, en.state[1].ramp[2] = 0x2060FF, en.state[1].ramp[4] = 0x203060; // (the most saturated)
        CHECK(CruiseToneOf(&p, 0, &from) == 0x2060FF && std::string(from) == "the engine's cruise effect in cruise");
        en.ok = false;
        PatternIn& fl = p.meter[kPatFlame];
        fl.ok = true, fl.states = 1, fl.state[0].lit = true, fl.state[0].ramp[0] = 0x40FF40;
        CHECK(CruiseToneOf(&p, 0, &from) == 0x40FF40 && std::string(from) == "the engine's flame at full throttle");
    }
}
