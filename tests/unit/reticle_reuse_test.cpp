// modules\hud\src\reticle_view.* (pure): the arch's kept list (Out::reuse, lane archmesh). A scripted flight - calm, a hit, a
// burst of hits, a hull hit, the shield's break and its rebuild from 0, a battery's supercharge, a throttle run, the afterburner
// draining, the engine killed, a cruise charge and cruise, HUD 2's fade dipping, the speed moving every frame, the weapon energy
// moving - built twice side by side, fresh and kept, under each setting that changes what the drawing reads (motion 0 / 1 / 2,
// the numbers, the energy band, a look's tones, another screen): every frame's whole Out (lists, texts, cuts, pictures and
// readbacks) equal byte for byte; the kept build keeps lists in its calm stretches (a moving speed alone keeps them: the texts
// are made again each frame); a dress is never kept; reuse off keeps nothing.
// Then the throttle moving under each state word (KeyOf's throttle rule: the meter's cells, or the throttle itself while the
// word shows its value, the hairline's place): REV (kept inside a cell, made across one), REV fading out, KILL (the throttle
// is 0 to the drawing: all kept), BOOST, and BOOST's word fading out with its value while the throttle moves, with one frame
// on the last frame's clock (nothing eases) whose throttle goes 100 % -> 99 % inside one cell: made anew, its hairline moved.
#include "../../modules/hud/src/reticle_view.h"

#include "test.h"

#include <cmath>
#include <cstring>
#include <memory>

namespace
{
float Width(const std::wstring& s, float size, float track) { return 0.56f * size * static_cast<float>(s.size()) * (1 + track); }
bool Ink(const std::wstring&, float size, float& t, float& b)
{
    t = -0.35f * size, b = 0.35f * size;
    return true;
}
bool SameVtx(const std::vector<holo::Vtx>& x, const std::vector<holo::Vtx>& y)
{
    return x.size() == y.size() && (x.empty() || memcmp(x.data(), y.data(), x.size() * sizeof(holo::Vtx)) == 0);
}
bool SameOut(const reticleview::Out& a, const reticleview::Out& b)
{
    const reticleview::List &p = a.list, &q = b.list;
    if (!SameVtx(p.dark, q.dark) || !SameVtx(p.light, q.light) || !SameVtx(p.over, q.over) || p.tris != q.tris)
        return false;
    if (p.texts.size() != q.texts.size() || p.cuts.size() != q.cuts.size() || p.pictures.size() != q.pictures.size())
        return false;
    for (size_t i = 0; i < p.texts.size(); ++i)
    {
        const reticleview::Text &s = p.texts[i], &t = q.texts[i];
        if (s.s != t.s || s.x != t.x || s.y != t.y || s.size != t.size || s.argb != t.argb || s.align != t.align || s.track != t.track ||
            s.plate != t.plate || s.r != t.r || s.angle != t.angle || strcmp(s.tag, t.tag) != 0)
            return false;
    }
    for (size_t i = 0; i < p.cuts.size(); ++i)
        if (strcmp(p.cuts[i].part, q.cuts[i].part) != 0 || p.cuts[i].dark != q.cuts[i].dark || p.cuts[i].light != q.cuts[i].light ||
            p.cuts[i].over != q.cuts[i].over)
            return false;
    for (size_t i = 0; i < p.pictures.size(); ++i)
        if (p.pictures[i].tile != q.pictures[i].tile || p.pictures[i].clear != q.pictures[i].clear || p.pictures[i].gain != q.pictures[i].gain ||
            p.pictures[i].floor != q.pictures[i].floor || !SameVtx(p.pictures[i].tris, q.pictures[i].tris))
            return false;
    return a.drawn == b.drawn && a.speedY == b.speedY && a.speedSize == b.speedSize && a.wordX == b.wordX && a.wordSize == b.wordSize &&
           a.markX0 == b.markX0 && a.markX1 == b.markX1 && a.areaS == b.areaS && a.areaH == b.areaH && a.brkAge == b.brkAge && a.env == b.env &&
           a.flash == b.flash && a.chargeAge == b.chargeAge && a.chargeRun == b.chargeRun && a.chargeFrom == b.chargeFrom && a.chargeTo == b.chargeTo &&
           a.chargeFront == b.chargeFront && a.surge == b.surge && a.chargeDrawn == b.chargeDrawn && a.chargeDown == b.chargeDown &&
           memcmp(a.plate, b.plate, sizeof a.plate) == 0 && memcmp(a.motifCells, b.motifCells, sizeof a.motifCells) == 0 &&
           memcmp(a.motifDrawn, b.motifDrawn, sizeof a.motifDrawn) == 0 && memcmp(a.motifSaid, b.motifSaid, sizeof a.motifSaid) == 0;
}
constexpr int kFrames = 960;
constexpr int kHeld = 893; // (this frame on the last one's clock: dt 0)
double ClockAt(int i) { return 5 + (i >= kHeld ? i - 1 : i) / 60.0; }
// frame i of the flight (60 a second)
reticlemodel::Model At(int i, bool energy, float& fade)
{
    reticlemodel::Model m;
    m.flying = true, m.hull = i >= 200 ? 0.85f : 0.9f, m.shield = 0.8f, m.shieldUp = true, m.speed = 80 + 0.37f * i, m.throttle = 0.5f, m.boost = 1;
    m.power = energy ? 0.5f + 0.3f * sinf((i / 40) * 0.9f) : 0.8f; // (the weapons' energy in steps: the band moves, then stands)
    m.hullMax = 2000, m.shieldMax = 1000, m.key.ship = 101, m.key.shield = 202;
    if (i >= 60)
        m.shield = 0.74f;
    for (int k = 0; k < 10; ++k)
        if (i >= 100 + 8 * k)
            m.shield -= 0.05f;
    if (i >= 260 && i < 330)
        m.shield = 0, m.shieldUp = false;
    else if (i >= 330 && i < 390)
        m.shield = 0.3f * (i - 330) / 60.0f;
    else if (i >= 390)
        m.shield = 0.8f;
    if (i == 390)
        m.nUses = 1, m.uses[0].kind = 0, m.uses[0].from = 0.3f, m.uses[0].to = 0.8f;
    if (i >= 420 && i < 480)
        m.throttle = 0.5f + 0.5f * (i - 420) / 60.0f;
    if (i >= 480 && i < 540)
        m.burner = true, m.boost = 1 - 0.005f * (i - 480), m.throttle = 1;
    if (i >= 540 && i < 570)
        m.kill = true;
    if (i >= 570 && i < 600)
        m.cruise = 1, m.charge = (i - 570) / 30.0f;
    if (i >= 600 && i < 640)
        m.cruise = 2;
    fade = i >= 650 && i < 680 ? 0.5f : 1.0f;
    // the throttle moving under the state words
    if (i >= 720 && i < 780)
        m.reverse = true, m.throttle = -(0.2f + 0.4f * (i - 720) / 60.0f); // REV
    if (i >= 780 && i < 800)
        m.throttle = 0.6f - 0.1f * (i - 780) / 20.0f; // REV's word fading out
    if (i >= 800 && i < 860)
        m.kill = true, m.throttle = 0.5f + 0.4f * sinf(0.2f * (i - 800)); // KILL
    if (i >= 860 && i < 890)
        m.burner = true, m.boost = 0.8f - 0.004f * (i - 860), m.throttle = 1; // BOOST
    if (i >= 890)
        m.throttle = i < kHeld ? 1.0f : 0.99f - 0.004f * (i - kHeld); // BOOST's word fading out with its value
    return m;
}
struct Config
{
    const char* name;
    int motion, numbers;
    bool energy, look;
    float W, H;
};
} // namespace

void Test_reticle_reuse()
{
    reticleview::Metrics mt;
    mt.width = Width, mt.ink = Ink, mt.unit = L"m/s";
    reticlelook::Look lk; // (made-up tones: the toned rims, the toned band under fire, the restore's ice)
    lk.shield.ok = true, lk.shield.tone = 0x40A0FF, lk.hull.ok = true, lk.hull.pattern = 0, lk.hull.tone = 0xFF8040;
    const Config configs[] = {
        {"plain", 0, 0, false, false, 1280, 800}, {"motion 1", 1, 0, false, false, 1280, 800}, {"motion 2", 2, 0, false, false, 1280, 800},
        {"numbers 1", 0, 1, false, false, 1280, 800}, {"energy band", 0, 0, true, false, 1280, 800}, {"look", 0, 0, false, true, 1280, 800},
        {"1920x1080", 0, 0, false, false, 1920, 1080},
    };
    for (const Config& c : configs)
    {
        auto sa = std::make_unique<reticleview::State>(), sb = std::make_unique<reticleview::State>();
        reticleview::Out a, b;
        b.reuse = true;
        reticleview::Settings set;
        set.numbers = c.numbers, set.motion = c.motion, set.energyBand = c.energy;
        int drawn = 0, kept = 0, apart = 0, first = -1, keptCalm = 0, made = 0, renumbered = 0;
        int keptRev = 0, madeRev = 0, madeKill = 0, drawnKill = 0;
        bool heldMade = false;
        float markHeld[2] = {0, 0};
        uint32_t lastVersion = 0;
        for (int i = 0; i < kFrames; ++i)
        {
            float fade = 1;
            const reticlemodel::Model m = At(i, c.energy, fade);
            const reticleview::Size size{c.W, c.H, 1, &mt};
            reticleview::Build(m, c.look ? &lk : nullptr, size, set, {ClockAt(i)}, fade, *sa, a);
            reticleview::Build(m, c.look ? &lk : nullptr, size, set, {ClockAt(i)}, fade, *sb, b);
            if (!SameOut(a, b))
                ++apart, first = first < 0 ? i : first;
            drawn += a.drawn, kept += b.kept, made += b.drawn && !b.kept;
            renumbered += b.drawn && (b.kept ? b.version != lastVersion : b.version == lastVersion); // (a new number exactly when made)
            lastVersion = b.drawn ? b.version : lastVersion;
            keptCalm += b.kept && i >= 30 && i < 60; // (the calm before the first hit: only the speed moves)
            if (i >= 735 && i < 780) // (REV past its word's fade-in: the throttle moving through cells)
                keptRev += b.kept, madeRev += b.drawn && !b.kept;
            if (i >= 815 && i < 860) // (KILL past its word's fade-in)
                drawnKill += b.drawn, madeKill += b.drawn && !b.kept;
            if (i == kHeld - 1 || i == kHeld)
                markHeld[i - kHeld + 1] = b.markX0;
            if (i == kHeld)
                heldMade = b.drawn && !b.kept;
            CHECK(!a.kept && a.version == 0 && a.key.empty()); // (reuse off: nothing kept)
        }
        if (apart || kept <= kFrames / 5)
            fprintf(stderr, "reticle_reuse %s: %d frames apart (the first %d), %d of %d kept\n", c.name, apart, first, kept, drawn);
        CHECK(apart == 0);
        CHECK(drawn > kFrames - 30);
        CHECK(kept > kFrames / 5);
        CHECK(made + kept == drawn && renumbered == 0); // (each drawn frame kept its list under its number, or made one under a new one)
        if (c.motion == 0 && !c.energy)
        {
            CHECK(keptCalm >= 28);
            if (keptRev == 0 || madeRev == 0 || madeKill || drawnKill != 45 || !heldMade)
                fprintf(stderr, "reticle_reuse %s: REV %d kept %d made, KILL %d made of %d, the held frame %s\n", c.name, keptRev, madeRev, madeKill,
                        drawnKill, heldMade ? "made" : "kept");
            CHECK(keptRev > 0 && madeRev > 0); // (inside a cell kept, across one made)
            CHECK(drawnKill == 45 && madeKill == 0); // (KILL: the throttle is 0 to the drawing)
            CHECK(heldMade && markHeld[1] != markHeld[0]); // (100 % -> 99 % on one clock: the number's width moved, the list made anew)
        }
    }
    // reuse off and on again: the numbers go on (a buffer holding one never takes another list for it)
    {
        auto st = std::make_unique<reticleview::State>();
        reticleview::Out o;
        uint32_t most = 0;
        int repeated = 0;
        for (int i = 0; i < 240; ++i)
        {
            o.reuse = (i / 60) % 2 == 0;
            float fade = 1;
            reticleview::Build(At(i + 60, false, fade), nullptr, {1280, 800, 1, &mt}, {}, {6 + i / 60.0}, fade, *st, o);
            if (o.reuse && o.drawn && !o.kept)
                repeated += o.version <= most, most = o.version > most ? o.version : most;
        }
        CHECK(repeated == 0 && most > 1);
    }
    // a dress is never kept
    {
        archdress::Dress dz;
        reticleview::Settings set;
        set.dress = &dz;
        auto st = std::make_unique<reticleview::State>();
        reticleview::Out o;
        o.reuse = true;
        int kept = 0;
        for (int i = 0; i < 60; ++i)
        {
            float fade = 1;
            reticleview::Build(At(i, false, fade), nullptr, {1280, 800, 1, &mt}, set, {5 + i / 60.0}, fade, *st, o);
            kept += o.kept;
        }
        CHECK(kept == 0);
    }
}
