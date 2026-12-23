// The arch's rim (h2_archrim.h): its clock, its light.
#include "h2_archrim.h"
#include "h2_gauge.h"
#include "h2_hudlook.h"
#include "h2_pattern.h"

#include "../hud2_bars.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
// a hit's burst strength by the share lost (reticle_view.cpp BurstAmp), and a new one into the slot of one that is over, else
// the one with the least time left (BurstSlot, Fire)
float BurstAmpOf(float share)
{
    const RimWakeLook& k = kRimWake;
    const float most = std::max(k.patLeast, std::min(3.0f, k.patMost)), s = holo::Clamp01(share);
    return k.patLeast + (most - k.patLeast) * powf(s, std::max(0.2f, std::min(2.0f, k.patCurve))) + std::max(0.0f, std::min(2.0f, k.patTop)) * s * s * s * s;
}
reticleview::Burst& FireBurst(reticleview::Burst* b, double t, int seed, float amp, float from)
{
    int k = 0;
    float least = 1e9f;
    for (int i = 0; i < reticleview::kBursts; ++i)
    {
        const float left = b[i].Live(t) ? b[i].secs - static_cast<float>(t - b[i].at) : -1.0f;
        if (left < least)
            least = left, k = i;
    }
    reticleview::Burst& o = b[k];
    o = reticleview::Burst();
    o.at = t, o.amp = amp, o.from = from, o.seed = seed;
    o.secs = std::max(1.0f / 3, std::min(1.2f, kRimWake.patBurstS * (0.6f + 0.4f * amp)));
    return o;
}
} // namespace
float BurstEnvOf(float age, float secs)
{
    if (age < 0 || age >= secs)
        return 0;
    const float up = 0.05f, t = (age - up) / std::max(0.05f, secs - up);
    return age < up ? age / up : (1 - t) * (1 - t);
}

int RimMotion(const LifeNow* life) { return !life || life->still ? 2 : life->moves ? 0 : 1; }
float RimFx(const LifeNow* life) { return !life ? 1.0f : life->fx >= 0 && life->fx <= 1 ? life->fx : 0.0f; }

void RimStep(RimWake& w, const Own& o, double t, bool down, bool disrupted, int motion, float fx, float gen, const ArchBeat* beat, bool fresh)
{
    w.fx = fx >= 0 && fx <= 1 ? fx : 0.0f;
    if (w.primed && t == w.t)
        return;
    if (fresh)
        w.newAt = t;
    if (disrupted && !w.dis) // (the disruption's onset: its cycle starts red)
        w.disAt = t;
    w.dis = disrupted;
    w.motion = motion = std::max(0, std::min(2, motion));
    const bool moves = motion == 0, still = motion != 0; // (reticle_view.cpp Build's: bursts and the supercharge only with all
                                                         // motion, the beats steady with any less)
    const float dt = w.primed ? static_cast<float>(std::max(0.0, std::min(0.25, t - w.t))) : 0.0f;
    w.o.c2 = true, w.o.fade = motion == 1;
    w.o.Step(dt), w.hullHeat.Step(dt);
    const float shield = o.shield.Has() && std::isfinite(o.shield.v) ? o.shield.v : -1, hu = o.hull.Has() && std::isfinite(o.hull.v) ? o.hull.v : -1;
    const bool hasShield = shield >= 0;
    float dH = 0;
    if (w.primed)
    {
        const float dS = hasShield && w.prevS >= 0 ? w.prevS - shield : 0.0f;
        dH = hu >= 0 && w.prevH >= 0 ? w.prevH - hu : 0.0f;
        const float on = hud2bars::kOnAt, hit = holofx::HitStrength(holofx::HitShare(dS > 0.002f ? dS : 0.0f, dH > 0.002f ? dH : 0.0f));
        const float lost = holofx::HitShare(dS > kRimWake.lossStep ? dS : 0.0f, dH > kRimWake.lossStep ? dH : 0.0f);
        if (lost > 0) // (RimHit: the recent loss only, so a long fight's chip damage cools as chip damage)
        {
            const float since = static_cast<float>(t - w.hitAt);
            const bool warm = reticleview::RimHeatAt(since, w.k) > 0;
            w.loss = (warm ? w.loss * expf(-since / std::max(0.05f, kRimWake.lossS)) : 0.0f) + lost;
            w.k = reticleview::RimStrength(w.loss), w.hitAt = t;
        }
        const bool known = w.prevS >= 0 && hasShield;
        float S = -1;
        const bool brk = known && down && !w.prevDown;
        if (brk)
            S = 1;
        else if (dS > 0.002f && !down)
            S = w.prevS >= on && shield < on ? 1.0f : hit;
        if (dH > 0.002f)
        {
            S = std::max(S, w.prevH >= on && hu < on ? 1.0f : hit);
            w.hullAt = t, w.hullHeat.Alarm();
        }
        if (S > 0)
            w.o.Alarm(S, brk);
        if (brk)
            w.brkAt = t;
        // (the bursts, as reticle_view.cpp Build: each fall its own, the break's two waves on the shield band and every
        // burst live there taking the break's fade)
        if (dS > kRimWake.lossStep)
            ++w.seed;
        if (moves && dS > 0.002f)
            FireBurst(w.burst[0], t, w.seed * 31 + 101, BurstAmpOf(std::min(dS, kRimWake.burstCap)), std::min(1.0f, (down ? 0.0f : shield) + dS));
        if (moves && dH > 0.002f)
            FireBurst(w.burst[1], t, w.seed * 31 + 103, BurstAmpOf(std::min(dH, kRimWake.burstCap)), std::min(1.0f, hu + dH));
        if (brk && moves)
        {
            const float len = std::max(0.2f, std::min(2.0f, kRimWake.brkLen)), amp = std::max(0.3f, std::min(4.0f, kRimWake.waveAmp));
            const float sweep = std::max(0.0f, std::min(0.5f, kRimWake.waveSweep));
            for (int v = 0; v < 2; ++v)
            {
                reticleview::Burst& b = FireBurst(w.burst[0], t, w.seed * 31 + (v ? 983 : 977), v ? 0.75f * amp : amp, 1.0f);
                b.secs = len + 0.1f, b.at = t + (v ? kRimWake.waveLate : 0.0f), b.sweep = sweep;
            }
            for (reticleview::Burst& b : w.burst[0])
                if (b.Live(t) || b.at > t)
                    b.brk = true, b.secs = std::max(b.secs, static_cast<float>(t - b.at) + len + 0.1f);
        }
        if (dH > kRimWake.lossStep)
            ++w.seed;
        float R = -1;
        if (known && w.prevDown && !down)
            R = 1;
        else if (known && !down && dS <= -0.01f)
            R = 0.6f;
        else if (known && !down && shield >= 0.999f && w.prevS < 0.999f)
            R = 0.6f;
        if (dH < -0.002f)
            R = std::max(R, w.prevH < on ? 1.0f : 0.6f);
        // (the fuel and the weapon energy whole again after a dip under kFullFrom - however the engine stands, so the fuel's
        // refill after a burn shows too, when the inner meter is the throttle's again)
        auto whole = [](const Fact<float>& f, bool& under) {
            if (!f.Has() || !std::isfinite(f.v))
                return under = false;
            const bool back = under && f.v >= 0.999f;
            under = !back && (under || f.v < kFullFrom);
            return back;
        };
        if (whole(o.boost, w.fuelUnder) | whole(o.power, w.powerUnder))
            R = std::max(R, kRefillRestore);
        if (R > 0)
            w.o.RestoreEvent(R);
    }
    const bool hullQuiet = w.hullHeat.heat < 0.15f && t - w.hullAt > 0.375;
    // (the beats steady with less motion, or with the flashes off: RimFx - their motion setting's own steady form)
    const bool steady = still || !(w.fx > 0);
    w.blink.Step(dt, hasShield && down, dH > 0.002f, hullQuiet, steady);
    if (w.blink.beat && down && beat && beat->blinks) // (on the arch's one beat)
        w.blink.on = beat->light, w.blink.level = 0.15f + 0.85f * beat->light;
    if (dH > 0.002f)
        w.downEdge.beatSec = 0;
    w.downA = w.downEdge.Step(dt, hasShield && down, hullQuiet, 1, steady);
    {
        const holo::Look gk;
        w.ghost[0].Step(gk, dt, hasShield && !down ? holo::Clamp01(shield) : 0.0f, motion), w.ghost[1].Step(gk, dt, hu >= 0 ? holo::Clamp01(hu) : 0.0f, motion);
        w.flashH = std::max(0.0f, w.flashH - dt / std::max(0.05f, kRimWake.swellS));
        if (w.primed && dH > kRimWake.lossStep && w.prevH >= 0)
            w.flashH = std::max(w.flashH, holofx::HitStrength(holofx::HitShare(0.0f, dH)));
        if (w.primed && hasShield && w.prevS >= 0 && w.prevS - shield > kRimWake.lossStep)
            w.hitS = t;
    }
    // a shield battery's use (reticle_rules.h 205-232, kind 0): the meter's rise of kBatteryRise or more and a fall in the
    // count aboard, either order, within kUseWindow; a count unknown pairs nothing (fails closed). Then its supercharge
    // (reticle_view.cpp Build): latched at the rise's frame (a shield down before it fills from 0), a further rise within
    // 0.6 s moving its end; on a down shield its clock waits for the shield up, 2 s at most
    {
        const RimWakeLook& k = kRimWake;
        const int bat = o.batteries.Has() ? o.batteries.v : -1;
        bool use = false;
        float uFrom = 0, uTo = 0;
        if (w.primed)
        {
            if (w.fellAt > -1e8 && t - w.fellAt > k.chargePair + 1e-6)
                w.fellAt = -1e9;
            if (w.roseAt > -1e8 && t - w.roseAt > k.chargePair + 1e-6)
                w.roseAt = -1e9;
            if (w.prevBat >= 0 && bat >= 0 && bat < w.prevBat)
                w.fellAt = t;
            if (hasShield && w.prevS >= 0 && shield - w.prevS > 0.002f && shield - w.prevS >= k.chargeRise - 0.002f)
            {
                if (w.roseAt < -1e8)
                    w.roseAt = t, w.useFrom = w.prevS;
                w.useTo = shield;
            }
            if (w.roseAt > -1e8 && w.fellAt > -1e8)
                use = true, uFrom = w.useFrom, uTo = w.useTo, w.roseAt = w.fellAt = -1e9;
        }
        const bool rose = w.primed && hasShield && w.prevS >= 0 && shield - w.prevS >= k.chargeRise - 1e-5f;
        if (rose && (t - w.riseAt > k.chargePair + 1e-6 || w.chargeAt >= w.riseAt))
            w.riseAt = t, w.riseDown = w.prevDown;
        const bool young = t - w.chargeAt < k.chargePair && w.chargeTo > w.chargeFrom;
        if (use && hasShield && moves && young)
            w.chargeTo = std::max(w.chargeTo, holo::Clamp01(uTo));
        else if (use && hasShield && moves && holo::Clamp01(uTo) > holo::Clamp01(uFrom))
        {
            const bool wasDown = w.riseDown && t - w.riseAt <= k.chargePair + 1e-6;
            w.chargeDown = wasDown, w.chargeWait = 0, w.chargeAt = t, ++w.chargeSeed;
            w.chargeFrom = wasDown ? 0.0f : holo::Clamp01(uFrom), w.chargeTo = holo::Clamp01(uTo);
            const float gain = w.chargeTo - w.chargeFrom;
            w.chargeRun = std::max(0.05f, std::min(2.0f, k.chargeLen)) * std::max(0.4f, std::min(1.5f, gain / 0.5f));
        }
        else if (rose && young)
            w.chargeTo = std::max(w.chargeTo, holo::Clamp01(shield));
        if (w.chargeDown && down && t - w.chargeAt < 0.25 && w.chargeWait < 2.0f)
            w.chargeWait += dt, w.chargeAt = t;
        w.prevBat = bat;
    }
    // what the ship does (kRimWake): the engine's changes, the hull going low
    {
        const RimWakeLook& k = kRimWake;
        const int now = o.engine.Has() ? o.engine.v : -1;
        if (w.primed && now != w.engine && now >= 0)
        {
            if (now == kEngBurner)
                w.kickAt = t;
            if (w.engine == kEngCruiseCharge && now == kEngCruise)
                w.cruiseAt = t;
            else if (w.engine == kEngCruiseCharge && now != kEngDisrupted)
                w.offAt = t;
            if (now == kEngCruiseCharge)
                w.dash = 0;
        }
        if (now == kEngCruiseCharge && moves)
            w.dash = fmodf(w.dash + dt * (k.dashFrom + (k.dashTo - k.dashFrom) * (o.cruiseCharge.Has() ? holo::Clamp01(o.cruiseCharge.v) : 0.0f)), 1.0f);
        if (now >= 0)
            w.engine = now;
        const bool low = ShareLow(o.hull, w.low);
        if (low && !w.low)
            w.lowAt = t;
        const bool lit = !beat ? low : beat->low[kRowHull] > 0.5f * w.fx && beat->light > 0.5f; // (its red run goes with its row's beat)
        if (low && lit && (!beat || !w.beatOn) && t - w.runAt >= k.beatEvery - 1e-6)
            w.runAt = t;
        w.low = low, w.hull = hu >= 0 ? hu : 1.0f, w.gen = gen, w.beatOn = lit;
    }
    w.prevS = shield, w.prevH = hu, w.prevDown = down, w.t = t, w.primed = true, w.hasShield = hasShield, w.down = down;
}
// the beats held steady: less motion, or the flashes off
static bool steadyBeat(const RimWake& w) { return w.motion != 0 || !(w.fx > 0); }
RimNow RimNowOf(const RimWake& w)
{
    RimNow n;
    n.motion = w.motion;
    n.heat = w.primed ? reticleview::RimHeatAt(static_cast<float>(w.t - w.hitAt), w.k) : 0.0f;
    n.light = w.motion == 2 ? 0 : w.o.Light(); // (motion 2: the alarm's and the restore's strokes none, reticle_view.cpp)
    n.width = w.o.Width(), n.alarmA = w.o.AlarmA(), n.bloomP = w.o.BloomP(), n.rS = w.o.rS, n.restore = w.o.Restore();
    const bool blinkRim = w.hasShield && (w.down || w.blink.backAge < holofx::kBackSpread19h + holofx::kBackEdge19h);
    n.failed = blinkRim && w.down, n.beat = w.blink.beat, n.level = blinkRim ? w.blink.level : 1.0f;
    n.back = blinkRim && !w.down ? w.blink.backAge : -1.0f;
    const float drop = static_cast<float>(w.t - w.brkAt);
    n.drop = w.primed && w.hasShield && drop >= 0 && drop < std::max(0.2f, std::min(2.0f, kRimWake.brkLen)) ? drop : -1.0f;
    for (const auto& band : w.burst)
        for (const reticleview::Burst& b : band)
            n.bursts = n.bursts || b.Live(w.t) || (b.amp > 0 && b.at > w.t);
    n.ghost[0] = w.ghost[0].v, n.ghost[1] = w.ghost[1].v, n.flashH = w.flashH, n.downA = w.downA, n.on = w.blink.beat ? w.blink.on : 0.0f;
    n.toneFire = holo::Clamp01((kRimWake.toneHoldS + kRimWake.toneFadeS - static_cast<float>(w.t - w.hitS)) / std::max(0.05f, kRimWake.toneFadeS));
    n.lift = w.primed ? holo::Clamp01(1 - static_cast<float>(w.t - w.hitS) / std::max(0.05f, kRimWake.grainLiftS)) : 0.0f;
    // (the flashes' share, RimFx: the hits' lights at it, none at 0 - no alarm stroke, no break, no bursts; the beats steady
    // (RimStep), the disruption's red held and no supercharge crackle below; 1 as approved)
    n.fx = w.fx;
    if (w.fx < 1)
    {
        n.heat *= w.fx, n.toneFire *= w.fx, n.lift *= w.fx, n.flashH *= w.fx;
        if (n.light == 1)
            n.alarmA *= w.fx, n.bloomP *= w.fx, n.light = w.fx > 0 ? 1 : 0;
        if (!(w.fx > 0))
            n.drop = -1, n.bursts = false;
        // (the failed shield's beat at it: its dip toward the steady level Blink19h and DownEdge17 hold, its hot words' share)
        if (n.beat && blinkRim)
            n.level = FlashShare(holofx::kDownLevel17, n.level, w.fx), n.on *= w.fx;
        if (w.down && w.hasShield)
            n.downA = FlashShare(holofx::kDownLevel17, n.downA, w.fx);
    }
    // (the disruption's cycle; with motion 1 or 2 its alarm red HELD, no cycle - lane houses' own choice, 12 Dec: the old arch
    // had no disruption cycle and no word of his covers it; a rate of 0 is none at every setting, as DisruptMix's)
    const bool held = (w.motion != 0 || !(w.fx > 0)) && w.disHz > 0; // (and with the flashes off: RimFx)
    const float cycle = !w.dis || held ? -1.0f : DisruptMix(w.disHz, static_cast<float>(w.t - w.disAt)); // (Soft: toward the held red)
    n.dis = !w.dis ? -1.0f : held ? 1.0f : cycle >= 0 ? FlashShare(1, cycle, w.fx) : cycle;
    {
        // (reticle_view.cpp ChargeAt, EnvCrackle (Env19o), EnvSurge (Env19p), SurgeK, SurgeSettle)
        const RimWakeLook& k = kRimWake;
        const float age = static_cast<float>(w.t - w.chargeAt), run = w.chargeRun, settle = std::max(0.2f, std::min(4.0f, k.surgeSettle));
        n.charging = w.motion == 0 && w.fx > 0 && w.primed && w.hasShield && !w.down && w.chargeTo > w.chargeFrom && age >= 0 && age < run + settle;
        if (n.charging)
        {
            const float x = holo::Clamp01(age / std::max(0.05f, run));
            n.chAge = age, n.chRun = run, n.chFrom = w.chargeFrom, n.chTo = w.chargeTo, n.chSeed = w.chargeSeed;
            n.front = w.chargeFrom + (w.chargeTo - w.chargeFrom) * (1 - (1 - x) * (1 - x));
            n.chK = std::max(0.0f, std::min(2.0f, k.surgeK));
            const float out = 0.75f * run, up = holofx::Smoothstep(0.0f, 0.04f, age);
            n.crackle = age >= run + out ? 0.0f : age <= run ? up : up * (1 - (age - run) / out) * (1 - 0.5f * (age - run) / out);
            const float up2 = holofx::Smoothstep(0.0f, 0.05f, age), strike = 0.3f * (1 - holofx::Smoothstep(0.06f, 0.25f, age)), u = (age - run) / settle;
            const float surge = age <= run ? up2 * (1 + strike) : (1 + strike) * (1 - u) * (1 - u) * (0.7f + 0.3f * cosf(2 * 3.14159265f * 2.5f * u));
            n.surgeE = surge * n.chK;
            if (w.fx < 1) // (its crackle and surge at the flashes' share)
                n.surgeE *= w.fx, n.crackle *= w.fx;
        }
    }
    if (w.primed && w.motion < 2)
    {
        const RimWakeLook& k = kRimWake;
        const bool moves = w.motion == 0;
        auto ago = [&](double at) { return static_cast<float>(w.t - at); };
        auto out = [](float age, float held, float back) { return age < 0 ? 0.0f : age < held ? 1.0f : holo::Clamp01(1 - (age - held) / back); };
        const float kick = ago(w.kickAt), on = ago(w.cruiseAt), off = ago(w.offAt);
        n.kick = (kick < 0 ? 0.0f : kick < k.kickUp ? (moves ? kick / k.kickUp : 1.0f) : out(kick, k.kickUp, k.kickBack)) * w.fx;
        n.ends = on < (moves ? k.runS : 0.0f) ? 0.0f : out(on - (moves ? k.runS : 0.0f), 0, k.endS) * w.fx;
        n.off = out(off, k.offHold, k.offBack) * w.fx;
        n.run = moves && w.fx > 0 && on >= 0 && on < k.runS * (1 + k.runLong) ? on / k.runS : -1.0f;
        n.dash = w.engine == kEngCruiseCharge ? w.dash : -1.0f;
        if (w.low)
        {
            n.beatK = k.beatLeast + (1 - k.beatLeast) * holo::Clamp01(1 - w.hull / hud2bars::kOffAt);
            const float age = ago(w.runAt);
            n.beatRun = !steadyBeat(w) && age >= 0 && age < k.beatRun * (1 + k.runLong) ? age / k.beatRun : -1.0f;
        }
        // (something new: the worst news wins - none while a hit, a failed shield or a disruption has the rim)
        if (moves && n.light != 1 && !n.failed && n.dis < 0 && n.heat < 0.1f)
            n.news = std::min(1.0f, std::max(0.0f, ago(w.newAt)) / 0.05f) * out(ago(w.newAt), k.newHold, k.newBack) * w.fx;
    }
    if (w.motion == 0 && w.primed && w.hull > 0 && w.hull < kRimWake.emberFrom) // (no flash: a small light that rises, at every Hit effects)
    {
        const float stage = holo::Clamp01((kRimWake.emberFrom - w.hull) / (kRimWake.emberFrom - kRimWake.emberAll));
        n.embers = 1 + static_cast<int>(stage * (RimWakeLook::kEmbers - 1) + 0.5f), n.hull = w.hull, n.at = w.t;
    }
    if (w.gen >= 0)
    {
        // (the failed shield's beat gives way to the generator's loss: the rim's own light, RimLineLight)
        const RimWakeLook& k = kRimWake;
        n.gen = true, n.beat = false, n.on = 0, n.failed = true, n.level = 1, n.downA = k.genRow;
        if (!steadyBeat(w))
        {
            const int step = static_cast<int>(w.gen / k.genStep);
            float light = 1;
            if (w.gen < k.genWild) // (red and amber in turn, some of the steps dark)
                n.genAmber = step % 2 != 0, light = holofx::Hash19g(step, 7) < 0.3f ? k.genDark : 1.0f;
            else
                n.genAmber = fmod(w.t, static_cast<double>(k.genEvery)) >= k.genEvery - k.genStep; // (the frame's clock: its age may not be known)
            n.level = FlashShare(1, light, w.fx), n.genTry = n.genAmber && RowGone(w.gen, w.motion) ? w.fx : 0.0f, n.genAge = w.gen, n.at = w.t;
        }
    }
    return n;
}

namespace
{
// the rim's two slots, each keyed by what it draws alone: its line (a failed shield's is the alarm red: its heat and the
// disruption's cycle - eighths, DisruptMix - unseen), the stroke over it
void RimLineHash(Hash& h, const RimNow& n)
{
    h.I(n.failed ? (n.genAmber ? 2 : 1) : 0).F(n.back < 0 ? -1.0f : n.motion ? roundf(holofx::BackBlue19h(n.back, 0, n.motion) * 64) : roundf(n.back * 120));
    if (!n.failed)
        h.F(roundf(n.level * 64)).F(roundf(n.heat * 64)).F(n.dis);
}
// the failed shield's beat on the line and on the alarm's stroke: their slots' light (Slot::light), in neither's key
float RimLineLight(const RimNow& n) { return n.failed ? n.level : 1.0f; }
float RimStrokeLight(const RimNow& n) { return n.light == 1 && n.failed && n.beat ? n.level : 1.0f; }
void RimStrokeHash(Hash& h, const RimNow& n)
{
    h.I(n.light);
    if (n.light == 1)
        h.F(roundf(n.width * 64)).F(roundf(n.alarmA * 64)).F(roundf(n.bloomP * 64));
    if (n.light == 2)
        h.F(roundf(n.rS * 64)).F(roundf(n.restore * 64)).F(n.back >= 0 && n.motion == 0 ? roundf(n.back * 120) : -1.0f);
}

// the rim's light (kRimWake "the rim as an emitter") in two sheets, row 0 the outer edge: its glow from glowIn inside the
// stroke to glowReach outside (0 at both edges), and a stroke across (half its light at kStrokeHalf of the way out to either
// edge, 0 at both); and an ember, a small round light with a hot middle; false: no room in the atlas
enum RimSheetKind : int
{
    kRimGlow = 0,
    kRimStroke,
    kRimEmber,
    kRimSheets
};
constexpr float kStrokeFull = 0.15f, kStrokeHalf = (1 + kStrokeFull) / 2;
bool RimSheet(Atlas& at, RimSheetKind kind, int box[4])
{
    const uint64_t key = 0xFA11 + static_cast<uint64_t>(kind);
    if (at.SheetAt(key, box))
        return true;
    const RimWakeLook& k = kRimWake;
    const int rows = kind == kRimGlow ? 96 : 24, cols = kind == kRimEmber ? rows : 2;
    std::vector<float> s;
    for (int i = 0; kind == kRimEmber && i < rows * cols; ++i)
    {
        const float x = 2.0f * static_cast<float>(i % cols) / (cols - 1) - 1, y = 2.0f * static_cast<float>(i / cols) / (rows - 1) - 1, d = sqrtf(x * x + y * y);
        s.push_back(std::min(1.0f, (0.45f * expf(-5 * d * d) + expf(-40 * d * d)) * holo::Smooth(holo::Clamp01(3 * (1 - d)))));
    }
    if (kind == kRimEmber)
        return at.SheetPlace(key, cols, rows, s, box);
    for (int y = 0; y < rows; ++y)
    {
        const float t = 1 - static_cast<float>(y) / (rows - 1), d = t * (k.glowIn + k.glowReach) - k.glowIn, half = k.glowReach / 2;
        const float out = d < 0 ? 1 + d / k.glowIn : 1 - holo::Clamp01((d - half) / half);
        const float v = kind == kRimGlow ? expf(-std::max(0.0f, d) / k.glowFall) * holo::Smooth(out)
                                         : holo::Smooth(holo::Clamp01((1 - fabsf(2 * t - 1)) / (1 - kStrokeFull)));
        s.insert(s.end(), static_cast<size_t>(cols), v);
    }
    return at.SheetPlace(key, cols, rows, s, box);
}
// a stroke's colour burning hot: a light so bright its other channels fill too
uint32_t HotOf(uint32_t rgb)
{
    uint32_t hot = 0;
    for (int bit = 0; bit < 24; bit += 8)
        hot |= static_cast<uint32_t>(std::min(255.0f, kRimWake.hotGain * static_cast<float>(rgb >> bit & 0xFF))) << bit;
    return Mix(hot, 0xFFFFFF, kRimWake.hotPale);
}
// the rim's colour at its end `e`, warmed by the heat: while cruise is disrupted the ship's cruise colour and the alarm red in
// turn, h2_hudlook.h DisruptMix, its red darker when the cruise colour is too close to the alarm's: DisruptPartner
uint32_t RimWarm(const Look& look, const RimNow& n, int e)
{
    const uint32_t sit = n.dis >= 0 ? Mix(look.cruise, look.cruiseAlarm ? look.cruiseAlarm : kRimWake.alarm, n.dis) : look.fam[kFamCalm][e];
    return Mix(sit, kRimWake.alarm, n.heat);
}
// Dark Mode: the rim at rest is an outline (Look::lines of it stays); what it tells - fire, a failed shield, its return, a disruption -
// brings its own light back, its glow and its heat with it
float RimTold(const Look& look, const RimNow& n)
{
    return !(look.edge > 0) || n.failed || n.back >= 0 || n.dis >= 0 ? 1.0f : holo::Clamp01(n.heat);
}
float AlarmWidth(float line, const RimNow& n) { return std::max(line * (1 + kRimWake.wide * n.width), line + 1); }
// the recharge's blue edge along the rim, in u (holo_fx.h BackBlue19h: kBackEdge19h s of a kBackSpread19h s spread): the
// lights grown from the crown fade over it at their front, no hard edge across them
constexpr float kBackEdgeU = holofx::kBackEdge19h / holofx::kBackSpread19h;

// the rim's light, each over u0 .. u1 of it (-1 .. 1, crown 0) round the radius `r`
struct RimBrush
{
    Ctx& c;
    const RimAt& at;
    const reticleview::Geometry& g = *at.g;
    void Into(Painter& q) const { q.Into({g.cx - at.all, g.cy - at.all, g.cx + at.all, c.H}); }
    // a glow; `fade` > 0: an end cut short of the rim's fades out over that much of u (the recharge's front: kBackEdgeU)
    void Glow(Painter& q, float r, float u0, float u1, int fam, float a, std::vector<V>& into, float fade = 0) const
    {
        int box[4];
        a *= q.GlowNear();
        if (const float r1 = r + kRimWake.glowReach * c.H; a > 0.004f && RimSheet(q.AtlasOf(), kRimGlow, box))
            ArcSheet(q, box, g.cx, g.cy, 0, 0, at.End(r1), r - kRimWake.glowIn * c.H, r1, fam, a, into, kOffSoft, u0, u1, fade);
    }
    // a stroke, its half light `half` px to either side
    void Stroke(Painter& q, float r, float half, float u0, float u1, int fam, float a, std::vector<V>& into, float off) const
    {
        int box[4];
        const float hw = half / kStrokeHalf;
        if (u1 > u0 && a > 0.004f && RimSheet(q.AtlasOf(), kRimStroke, box))
            ArcSheet(q, box, g.cx, g.cy, 0, 0, at.End(r + hw), r - hw, r + hw, fam, a, into, off, u0, u1);
    }
    // that stroke burning, its colours at the rim's two ends given, in four pieces, each painter's gradient running from one
    // heat to the next; `hot`: how much of its heat it has (Dark Mode's rim at rest: none)
    void Burn(Lists& l, const uint32_t ends[2], float r, float half, float u0, float u1, float a, std::vector<V>& into, float hot = 1, float off = kOffLine) const
    {
        constexpr int kFBurn = kFamOwn1; // (this painter's own)
        const float kn[5] = {-1, -kRimWake.hotAt, 0, kRimWake.hotAt, 1}, heat[5] = {kRimWake.hotEven, kRimWake.hotKnee, 1, kRimWake.hotKnee, kRimWake.hotEven};
        for (int s = 0; s < 4; ++s)
        {
            Look wk = c.p.LookOf();
            float x[2];
            for (int e = 0; e < 2; ++e)
            {
                const uint32_t rgb = Mix(ends[0], ends[1], (1 + kn[s + e]) / 2);
                wk.fam[kFBurn][e] = Mix(rgb, HotOf(rgb), heat[s + e] * hot), x[e] = g.cx + r * sinf(kn[s + e] * at.End(r));
            }
            Painter q = c.p.With(l, wk);
            q.Into({x[0], g.cy - at.all, x[1], c.H});
            Stroke(q, r, half, std::max(u0, kn[s]), std::min(u1, kn[s + 1]), kFBurn, a, into, off * c.H);
        }
    }
    // the ship circle's rim, the same light in the colour of the arch's at the crown (`fam`): its glow hubGlow of the arch's
    // size, its stroke as hot as the arch's hotKnee; both into the slot of the arch's rim, so it wakes, beats and comes back
    // with it and sends nothing of its own
    void Hub(Lists& l, const Look& look, int fam, float half, float a, float glowA, std::vector<V>& into, float hot = 1) const
    {
        Look wk = look;
        constexpr int kFHub = kFamRed; // (this painter's own)
        for (int e = 0; e < 2; ++e)
            wk.fam[kFHub][e] = Mix(look.fam[fam][e], HotOf(look.fam[fam][e]), kRimWake.hotKnee * hot);
        Painter q = c.p.With(l, wk);
        Into(q);
        // (its inner edge over the ship stands still however far its light reaches out)
        const float r = g.hubR, hw = half / kStrokeHalf, size = kRimWake.hubGlow * c.H, out = size * sqrtf(at.hubGlow), in = r - size * kRimWake.glowIn;
        constexpr float kAll = 3.14159265f;
        int box[4];
        glowA = std::min(2.0f, glowA * at.hubGlow) * std::min(1.5f, q.GlowK()); // (two coats, three at more glow: more is one flat colour to its edge)
        if (glowA > 0.004f && RimSheet(q.AtlasOf(), kRimGlow, box))
            ArcSheet(q, box, g.hubX, g.hubY, 0, 0, kAll, in, in + out * (kRimWake.glowIn + kRimWake.glowReach), fam, glowA, l.v[kLLight]);
        if (a > 0.004f && RimSheet(q.AtlasOf(), kRimStroke, box))
            ArcSheet(q, box, g.hubX, g.hubY, 0, 0, kAll, r - hw, r + hw, kFHub, a, into, kOffLine * c.H);
    }
};

// its line, in its own slot
void RimLine(Ctx& c, const RimAt& at, const RimNow& n)
{
    Hash hr = at.Key(c, 0x41A3);
    RimLineHash(hr, n);
    Lists* l = c.Own(hr.h, RimLineLight(n));
    if (!l)
        return;
    const RimBrush b{c, at};
    const reticleview::Geometry& g = *at.g;
    // (this painter's own families: the rim's colour now, the colour the recharge brings back, the ice's front)
    constexpr int kFRim = kFamCalm, kFBack = kFamShield, kFFront = kFamIce;
    Look wk = c.p.LookOf();
    const float blue = n.back >= 0 && n.motion != 0 ? holofx::BackBlue19h(n.back, 0, n.motion) : 1.0f; // (less motion: below)
    for (int e = 0; e < 2; ++e)
    {
        const uint32_t warm = RimWarm(wk, n, e);
        wk.fam[kFBack][e] = Mix(kRimWake.alarm, warm, blue), wk.fam[kFRim][e] = n.genAmber ? kAmberRgb : n.failed || n.back >= 0 ? kRimWake.alarm : warm;
        wk.fam[kFFront][e] = kRimWake.ice;
    }
    Painter q = c.p.With(*l, wk);
    b.Into(q);
    const float rr = g.R + at.off - g.rimW / 2, half = g.rimW / 2;
    // (the line: the dark under it - Painter::Line's, its blur a stroke 5 u to either side - its glow and itself; the glow
    // from g0 to g1, its cut ends fading over `fade`)
    const float told = RimTold(wk, n), stands = wk.lines + (1 - wk.lines) * told;
    auto run = [&](float u0, float u1, int fam, float v, float g0, float g1, float fade) {
        v *= stands;
        if (!(u1 > u0) || !(v > 0))
            return;
        b.Stroke(q, rr, 5 * c.u, u0, u1, kColBlack, 0.5f * wk.under * v, l->v[kLDim], kOffSoft);
        b.Glow(q, rr, g0, g1, fam, kRimWake.glowLine * kRimWake.glowCalm * v * told, l->v[kLLight], fade);
        b.Burn(*l, wk.fam[fam], rr, half, u0, u1, v, l->v[kLLight], told);
    };
    if (n.back < 0) // (one colour along it: calm, warm, or the failed shield's red, its beat the slot's light)
        run(-1, 1, kFRim, 0.9f * (n.failed ? 1 : n.level), -1, 1, 0);
    else if (n.motion != 0)
    {
        // (less motion: the blue back on the whole rim at once, from the alarm red - eased over 0.3 s with motion 1, at once
        // with 2 - and no ice front: reticle_view.cpp rimCol / rimGain through BackBlue19h)
        const float v = 0.9f * (n.level + (1 - n.level) * blue);
        run(-1, 1, kFBack, v, -1, 1, 0);
    }
    else
    {
        // (the recharge's front along it: BackBlue19h's blue in to u = age / spread, the glows of the two crossing over its
        // edge - kBackEdgeU behind the front - as the light adds: one fading out as the other comes in)
        const float um = std::min(1.0f, n.back / holofx::kBackSpread19h), e = kBackEdgeU;
        run(-um, um, kFBack, 0.9f, -um, um, e);
        run(-1, -um, kFRim, 0.9f * n.level, -1, std::min(0.0f, e - um), e), run(um, 1, kFRim, 0.9f * n.level, std::max(0.0f, um - e), 1, e);
        const float fw = 0.04f; // (BackFront19h: 0.022 s of a 0.55 s spread each side)
        if (um < 1)
            for (const float u : {-um, um})
                b.Stroke(q, rr, half, std::max(-1.0f, u - fw), std::min(1.0f, u + fw), kFFront, 0.9f * kRimWake.frontMix, l->v[kLLight], kOffLine * c.H);
    }
    if (at.in) // (over the hull's row it would cross the ship circle: it ends there)
        q.CutHole(l->v[kLLight]), q.CutHole(l->v[kLDim]);
    const float hv = 0.9f * stands * (n.failed || n.back >= 0 ? 1 : n.level);
    b.Hub(*l, wk, n.back >= 0 ? kFBack : kFRim, at.hubPx / 2, at.ring ? kRimWake.ringEmpty * hv : hv, kRimWake.glowLine * hv * told, l->v[kLLight], told);
}
// the alarm's or the restore's stroke over it, in its own (reticle_view.cpp's strokes: light 1 the alarm - its width snapped by
// the alarm and held by the heat's floor, beating with the failed shield; light 2 the restore - inside the rim's outer edge,
// swelling with it, grown from the crown with the recharge's blue. No dark line round either: the light runs on from the
// stroke into its glow)
void RimOver(Ctx& c, const RimAt& at, const RimNow& n)
{
    Hash hs = at.Key(c, 0x41A4);
    RimStrokeHash(hs, n);
    Lists* l = c.Own(hs.h, RimStrokeLight(n));
    if (!l)
        return;
    const RimBrush b{c, at};
    const reticleview::Geometry& g = *at.g;
    const bool restore = n.light == 2;
    constexpr int kFBloom = kFamHull, kFInk = kFamShield; // (this painter's own: the glow's colour, the stroke's)
    const uint32_t ink = restore ? kRimWake.ice : kRimWake.alarm, ends[2] = {ink, ink};
    Look wk = c.p.LookOf();
    wk.fam[kFBloom][0] = wk.fam[kFBloom][1] = restore ? kRimWake.iceBloom : ink;
    Painter q = c.p.With(*l, wk);
    b.Into(q);
    // (a hit's stroke on its own line, at.stroke - the rim line's width before 12 Dec; the restore's swells from the rim line)
    const float lw0 = g.rimW, cLine = at.off - at.stroke / 2, inMost = at.off - g.pad + 1;
    float ei = 0, eo = 0, fA = 0, fB = 0, uMax = 1;
    if (n.light == 1 && n.alarmA > 0)
    {
        const float ws = AlarmWidth(at.stroke, n);
        ei = std::max(cLine - ws / 2, inMost), eo = cLine + ws / 2, fA = n.alarmA, fB = kRimWake.glowAlarm * n.bloomP;
    }
    else if (restore && n.restore > 0.002f)
    {
        const float Rs = std::max(0.01f, n.rS), lvR = n.restore / Rs, ws = lw0 * (1 + (0.3f + 0.7f * Rs) * lvR);
        eo = at.off, ei = std::max(at.off - ws, inMost), fA = std::min(1.0f, lvR / 0.5f), fB = kRimWake.restoreBloom * Rs * lvR;
        uMax = n.back >= 0 && n.motion == 0 ? std::min(1.0f, n.back / holofx::kBackSpread19h) : 1.0f; // (less motion: all at once)
    }
    if (fA > 0 && eo > ei && uMax > 0)
    {
        const float mid = g.R + (ei + eo) / 2, half = (eo - ei) / 2;
        b.Glow(q, mid + half * 1.4f, -uMax, uMax, kFBloom, fB, l->v[kLLight], kBackEdgeU); // (its full light a little past the stroke)
        b.Burn(*l, ends, mid, half, -uMax, uMax, fA, l->v[kLInk], 1, kOffAlarm);
        if (at.in)
            q.CutHole(l->v[kLLight]), q.CutHole(l->v[kLInk]);
        wk.fam[kFInk][0] = wk.fam[kFInk][1] = ink;
        // (on the circle its glow: the line is the shield's level, read at the very moment of a hit)
        b.Hub(*l, wk, kFInk, std::min(half, 0.7f * at.hubPx), at.ring ? kRimWake.ringEmpty * fA : fA, fB, l->v[kLInk]);
    }
}
// what the ship does, over them (kRimWake): the kick and the two ends' lights, each painted once and its slot's light; the
// charge's dashes and the runs, each half painted once round (0, 0) and turned round the arch's centre (Slot::pose), so a run
// on its way sends nothing again
void RimEvents(Ctx& c, const RimAt& at, const RimNow& n)
{
    const RimBrush b{c, at};
    const RimWakeLook& k = kRimWake;
    const reticleview::Geometry& g = *at.g;
    const float rr = g.R + at.off - g.rimW / 2, half = std::max(1.0f, g.rimW * 0.75f), end = at.End(rr);
    constexpr int kFEv = kFamCalm; // (this painter's own)
    auto key = [&](int id, bool on) { return at.Key(c, 0x41B0 + id).I(on).h; };
    auto tinted = [&](uint32_t rgb) {
        Look wk = c.p.LookOf();
        wk.fam[kFEv][0] = wk.fam[kFEv][1] = rgb;
        return wk;
    };
    // the kick, in the flame's own colour (the thruster's effect; none read: the burner's word's)
    uint32_t flame = c.p.LookOf().fam[kFamGroup][0];
    if (c.in.patterns && c.in.patterns->meter[kPatThruster].ok && c.in.patterns->meter[kPatThruster].states > 0)
        flame = c.in.patterns->meter[kPatThruster].state[0].ramp[alefx::kRamp / 2] | 0xFF000000u;
    flame &= 0xFFFFFF;
    auto lit = [&](int id, float light, uint32_t rgb, float from, float glow) { // (from: 0 the whole rim, else its ends past that share)
        Lists* l = c.Own(Hash().I(static_cast<int64_t>(key(id, light > 0))).I(light > 0 ? rgb : 0).h, light);
        if (!l || !(light > 0))
            return;
        const Look wk = tinted(rgb);
        Painter q = c.p.With(*l, wk);
        b.Into(q);
        const uint32_t ends[2] = {rgb, rgb};
        for (const float side : {-1.0f, 1.0f})
        {
            if (from <= 0 && side > 0)
                continue;
            const float u0 = from <= 0 ? -1.0f : side < 0 ? -1.0f : from, u1 = from <= 0 ? 1.0f : side < 0 ? -from : 1.0f;
            b.Glow(q, rr, u0, u1, kFEv, glow, l->v[kLLight], from <= 0 ? 0 : 0.3f);
            b.Burn(*l, ends, rr, half, u0, u1, 1, l->v[kLLight]);
        }
        if (at.in)
            q.CutHole(l->v[kLLight]);
        if (from <= 0)
            b.Hub(*l, wk, kFEv, at.hubPx / 2, at.ring ? k.ringEmpty : 1, glow * 0.6f, l->v[kLLight]);
    };
    lit(0, n.kick, flame, 0, k.kickGlow);
    lit(1, n.ends, 0xFFFFFF, k.endFrom, 0.6f);
    lit(2, n.off, k.alarm, k.endFrom, 1.0f);
    lit(3, n.news, k.newRgb, 0, k.newGlow);
    // the generator's alarm waves (OW 903 C): the rim's own line and glow, each wave painted once where the rim stood and
    // grown from the arch's centre (Slot::pose)
    for (int i = 0; i < kWaves; ++i)
    {
        const float a = WaveAt(n.genAge, i), r = g.R + g.out + g.pad, s = 1 + kWaveUp * c.H * (1 - (1 - a) * (1 - a)) / r;
        const uint32_t rgb = i % 2 ? kAmberRgb : k.alarm;
        Pose grown;
        grown.xx = grown.yy = s, grown.x0 = g.cx * (1 - s), grown.y0 = g.cy * (1 - s);
        Lists* l = c.Own(Hash().I(static_cast<int64_t>(key(20 + i, a >= 0))).I(rgb).h, a >= 0 ? powf(1 - a, 1.3f) * n.fx : 0.0f, a >= 0 ? grown : Pose());
        if (!l || !(a >= 0))
            continue;
        // (so long that its ends are past the screen's bottom edge at its widest too)
        const float end = at.End(r + kWaveUp * c.H), hw = half / kStrokeHalf;
        int line[4], soft[4];
        if (!RimSheet(c.p.AtlasOf(), kRimStroke, line) || !RimSheet(c.p.AtlasOf(), kRimGlow, soft))
            continue;
        const Look wk = tinted(rgb), hot = tinted(RimHot(rgb));
        Painter q = c.p.With(*l, wk), qh = c.p.With(*l, hot);
        for (Painter* p : {&q, &qh})
            p->Into({g.cx - 2 * at.all, 0, g.cx + 2 * at.all, 2 * c.H});
        ArcSheet(q, soft, g.cx, g.cy, 0, 0, end, r - kRimWake.glowIn * c.H, r + kRimWake.glowReach * c.H, kFEv, 0.8f * q.GlowNear(), l->v[kLLight]);
        ArcSheet(qh, line, g.cx, g.cy, 0, 0, end, r - hw, r + hw, kFEv, 1, l->v[kLLight], kOffLine * c.H);
    }
    // a light round (0, 0) from the angle a0 to a1 (its light f0 to f1 along it): its glow and its stroke
    auto piece = [&](Painter& q, Lists& l, float a0, float a1, float f0, float f1, float glow) {
        int line[4], soft[4];
        if (!RimSheet(q.AtlasOf(), kRimStroke, line) || !RimSheet(q.AtlasOf(), kRimGlow, soft))
            return;
        glow *= q.GlowNear();
        auto pt = [](float r, float a) { return P{r * sinf(a), -r * cosf(a)}; };
        auto lay = [&](const int (&box)[4], float r0, float r1, float b0, float b1, float g0, float g1, std::vector<V>& into) {
            const int steps = std::max(1, static_cast<int>(ceilf(fabsf(b1 - b0) / 0.04f)));
            for (int i = 0; i < steps; ++i)
            {
                const float t0 = b0 + (b1 - b0) * i / steps, t1 = b0 + (b1 - b0) * (i + 1) / steps;
                const P p[4] = {pt(r1, t0), pt(r1, t1), pt(r0, t1), pt(r0, t0)};
                SheetQuadRamp(q, box, -1, 1, p, kFEv, g0 + (g1 - g0) * i / steps, g0 + (g1 - g0) * (i + 1) / steps, into);
            }
        };
        const float hw = half / kStrokeHalf, in = rr - k.glowIn * c.H, out = rr + 0.6f * k.glowReach * c.H;
        const float fade = (a1 - a0 < 0 ? -1.0f : 1.0f) * 0.02f; // (its glow ends soft, before it and behind it: no edge across the light)
        lay(soft, in, out, a0 - fade, a0, 0, glow * f0, l.v[kLLight]), lay(soft, in, out, a0, a1, glow * f0, glow * f1, l.v[kLLight]);
        lay(soft, in, out, a1, a1 + fade, glow * f1, 0, l.v[kLLight]);
        lay(line, rr - hw, rr + hw, a0, a1, f0, f1, l.v[kLLight]), lay(line, rr - hw, rr + hw, a1, a1 + fade, f1, 0, l.v[kLLight]);
    };
    auto turned = [&](int id, int side, float angle, float light, bool on, uint32_t rgb, auto&& paint) {
        const float a = (side ? 1.0f : -1.0f) * angle;
        Lists* l = c.Own(Hash().I(static_cast<int64_t>(key(id + side, on))).I(on ? rgb : 0).h, light, on ? Pose::Turn({g.cx, g.cy}, {cosf(a), sinf(a)}) : Pose());
        if (!l || !on)
            return;
        const Look wk = tinted(rgb);
        Painter q = c.p.With(*l, wk);
        paint(q, *l, side ? 1.0f : -1.0f);
    };
    const float cell = g.shield.edge.step, whole = std::max(cell, end);
    for (int side = 0; side < 2; ++side)
    {
        // the dashes: a cell apart, the first one faint as it leaves the crown
        turned(4, side, std::max(0.0f, n.dash) * cell, k.dashA, n.dash >= 0 && cell > 0, c.p.LookOf().cruise ? c.p.LookOf().cruise : c.p.LookOf().fam[kFamShield][0] & 0xFFFFFF,
               [&](Painter& q, Lists& l, float sg) {
                   for (int i = 0; i < 64 && i * cell < end; ++i)
                       piece(q, l, sg * i * cell, sg * (i + k.dashLong) * cell, i ? 0.6f : 0.2f, i ? 1.0f : 0.4f, 0.45f);
               });
        auto comet = [&](Painter& q, Lists& l, float sg) { piece(q, l, -sg * k.runLong * whole, 0, 0, 1, 0.9f); };
        turned(6, side, std::max(0.0f, n.run) * whole, n.fx, n.run >= 0, 0xFFFFFF, comet);
        // (over the hull's row it comes out from under the ship circle: no light of it there)
        const float beatAt = std::max(0.0f, n.beatRun) * whole, hidden = at.in ? g.hubR / std::max(1.0f, rr) : 0.0f;
        turned(8, side, beatAt, beatAt < hidden + (at.in ? k.runLong * whole : 0.0f) ? 0.0f : n.beatK * n.fx, n.beatRun >= 0, k.alarm, comet);
    }
    // the embers off the hull's broken ends: each a short soft streak painted once, its place, size and light the slot's
    const float hr = (g.hull.edge.rIn + g.hull.edge.rOut) / 2, hw = std::max(1.0f, g.hull.width), hEnd = g.hull.cells * g.hull.edge.step;
    for (int i = 0; i < RimWakeLook::kEmbers; ++i)
    {
        const bool burns = i < n.embers && g.hull.Solved();
        Pose pose;
        float light = 0;
        uint32_t rgb = 0;
        if (burns)
        {
            const double life = k.emberS * (1 + 0.6 * holofx::Hash19g(i, 41)), run = n.at / life + holofx::Hash19g(i, 43);
            const int born = static_cast<int>(fmod(floor(run), 9973.0));
            const float age = static_cast<float>(run - floor(run)), side = i % 2 ? 1.0f : -1.0f;
            auto h = [&](int salt) { return holofx::Hash19g(born * 13 + i, salt); };
            // (from the last lit cells and the broken one, up and out, bending as it goes)
            const float a = side * (g.hubR / std::max(1.0f, hr) + std::min(hEnd, std::max(0.0f, n.hull * hEnd + (h(51) - 0.5f) * 2 * g.hull.edge.step)) +
                                    age * (0.6f + h(52)) * g.hull.edge.step * 0.5f);
            const float r = hr + hw * k.emberUp * age * (0.55f + 0.45f * h(53)), lean = a + side * 0.5f * (h(54) - 0.3f), size = (0.7f + 0.6f * h(55)) * (1 - 0.6f * age);
            pose = Pose::Turn({g.cx + r * sinf(a), g.cy - r * cosf(a)}, {sinf(lean), -cosf(lean)}, size, size);
            light = std::min(1.0f, age * 8) * (1 - age) * (0.75f + 0.25f * sinf(static_cast<float>(fmod(n.at * (9 + 4 * h(56)), 2 * 3.14159265))));
            rgb = i % 3 == 0 ? 0xFFB040u : i % 3 == 1 ? 0xFF8A28u : 0xFF5214u;
        }
        Lists* l = c.Own(Hash().I(static_cast<int64_t>(key(12 + i, burns))).I(rgb).h, light, pose);
        int box[4];
        if (!l || !burns || !RimSheet(c.p.AtlasOf(), kRimEmber, box))
            continue;
        const Look wk = tinted(rgb);
        Painter q = c.p.With(*l, wk);
        const float len = 1.4f * hw, w = 1.0f * hw; // (along x, the way it flies: a little longer than wide)
        const P p[4] = {{-len, -w}, {len, -w}, {len, w}, {-len, w}};
        SheetQuad(q, box, -1, 1, p, kFEv, 3, l->v[kLLight]);
    }
}
} // namespace

Hash RimAt::Key(const Ctx& c, int id) const
{
    Hash h;
    h.I(id).F(c.W).F(c.H).F(roundf(g->R * 4)).F(roundf(g->cy * 4)).F(roundf(off * 4)).F(roundf(g->rimW * 4)).F(roundf(stroke * 4)).F(hubGlow).I(static_cast<int64_t>(c.lookKey)).I((in ? 1 : 0) + (ring ? 2 : 0));
    return h;
}
float RimAt::End(float r) const { return acosf(std::max(-1.0f, std::min(1.0f, (g->cy - g->edgeY) / std::max(1.0f, r)))); }

static_assert(kStrokeHalfAt == kStrokeHalf);
bool RimStrokeSheet(Atlas& at, int box[4]) { return RimSheet(at, kRimStroke, box); }
bool RimEmberSheet(Atlas& at, int box[4]) { return RimSheet(at, kRimEmber, box); }
uint32_t RimHot(uint32_t rgb) { return Mix(rgb, HotOf(rgb), kRimWake.hotKnee); }

bool RimSheets(Atlas& at)
{
    bool all = true;
    int box[4];
    for (int k = 0; k < kRimSheets; ++k)
        all = RimSheet(at, static_cast<RimSheetKind>(k), box) && all;
    return all;
}
void RimKeys(Hash& l, const RimNow& n)
{
    RimLineHash(l, n);
    RimStrokeHash(l, n);
    l.F(roundf(RimLineLight(n) * 64)).F(roundf(RimStrokeLight(n) * 64));
    l.F(roundf(n.kick * 64)).F(roundf(n.ends * 64)).F(roundf(n.off * 64)).F(roundf(n.news * 64)).F(n.run).F(n.beatRun).F(n.dash);
    l.I(n.gen).I(n.genAmber).I(n.embers).Bytes(&n.at, n.embers ? sizeof n.at : 0);
    // (the waves climb every frame; the sparks alone, for as long as it is gone, kSparkPics a second)
    const double spark = SparkTime(n.at);
    const bool waves = WaveAt(n.genAge, 0) >= 0 || WaveAt(n.genAge, kWaves - 1) >= 0;
    const bool sparks = StumpAt(spark, n.genAge).age >= 0 || StumpAt(spark, n.genAge, 1).age >= 0;
    l.F(waves ? n.genAge : -1.0f).I(sparks).Bytes(&spark, sparks ? sizeof spark : 0);
}
void PaintRim(Ctx& c, const RimAt& at, const RimNow& n)
{
    RimLine(c, at, n);
    RimOver(c, at, n);
    RimEvents(c, at, n);
}

void SheetQuad(Painter& q, const int box[4], float s0, float s1, const P p[4], int fam, float a, std::vector<V>& into)
{
    SheetQuadRamp(q, box, s0, s1, p, fam, a, a, into);
}
void SheetQuadRamp(Painter& q, const int box[4], float s0, float s1, const P p[4], int fam, float a, float a1, std::vector<V>& into)
{
    const Atlas& at = q.AtlasOf();
    auto u = [&](float s) { return at.Uf(box[0] + 0.5f + (box[2] - box[0] - 1) * (0.5f + 0.5f * s)); };
    const float v0 = at.Vf(box[1] + 0.5f), v1 = at.Vf(box[3] - 0.5f), uv[8] = {u(s0), v0, u(s1), v0, u(s1), v1, u(s0), v1};
    for (; a > 0.004f || a1 > 0.004f; a -= 1, a1 -= 1)
    {
        uint32_t col[4];
        for (int k = 0; k < 4; ++k) // (p: outer s0, outer s1, inner s1, inner s0)
            col[k] = Argb(q.Col(fam, p[k].x), std::max(0.0f, std::min(1.0f, k == 1 || k == 2 ? a1 : a)));
        q.TexQuad(p, col, uv, into);
    }
}
int ArcSteps(float turn, float r, float off) { return std::max(1, std::min(64, static_cast<int>(ceilf(turn * sqrtf(r / (4 * off)))))); }
float ArcOut(float turn, int steps) { return 2 / (1 + cosf(turn / static_cast<float>(steps))); }
void ArcSheet(Painter& q, const int box[4], float cx, float cy, float t, float len, float turn, float r0, float r1, int fam, float a, std::vector<V>& into, float off,
              float from, float to, float feather)
{
    const float r[2] = {std::max(1.0f, r1), std::max(1.0f, r0)}, half[2] = {turn > 0 ? turn : len / r[0], turn > 0 ? turn : len / r[1]}, part = (to - from) / 2;
    const int steps = ArcSteps(part * std::max(half[0], half[1]), std::max(r[0], r[1]), off);
    auto pt = [&](float s, int e) {
        const float th = t + s * half[e], rr = r[e] * ArcOut(part * half[e], steps);
        return P{cx + rr * sinf(th), cy - rr * cosf(th)};
    };
    // (the cut ends' fade: the light rising from 0 at a cut end to full `f` in, a step's edge at each knee so the quads'
    // blend draws the ramp itself)
    const float f = std::min(feather, part), fa = from > -1 && f > 0 ? f : 0.0f, fb = to < 1 && f > 0 ? f : 0.0f;
    // (the light at s: 0 .. a, clamped both ways - a step's end may land a rounding past a cut end)
    auto light = [&](float s) { return a * std::max(0.0f, std::min({1.0f, fa > 0 ? (s - from) / fa : 1.0f, fb > 0 ? (to - s) / fb : 1.0f})); };
    // (a knee closer than this to a step's edge is that edge: no sliver quad of a rounding's width)
    constexpr float kKneeSnap = 1e-5f;
    float knee[2] = {from + fa, to - fb};
    for (int i = 0; i < steps; ++i)
    {
        float s0 = from + (to - from) * i / steps;
        const float s1 = from + (to - from) * (i + 1) / steps;
        for (const float k : knee)
            if (k > s0 + kKneeSnap && k < s1 - kKneeSnap) // (a knee inside this step: its own quad up to it)
            {
                const P p[4] = {pt(s0, 0), pt(k, 0), pt(k, 1), pt(s0, 1)};
                SheetQuadRamp(q, box, s0, k, p, fam, light(s0), light(k), into);
                s0 = k;
            }
        const P p[4] = {pt(s0, 0), pt(s1, 0), pt(s1, 1), pt(s0, 1)};
        if (fa > 0 || fb > 0)
            SheetQuadRamp(q, box, s0, s1, p, fam, light(s0), light(s1), into);
        else
            SheetQuad(q, box, s0, s1, p, fam, a, into);
    }
}
} // namespace h2
