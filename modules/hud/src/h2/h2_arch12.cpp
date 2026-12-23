// HUD 2's arch finish (h2_arch12.h): the look's fields, the slot's words, the meter's source by the engine's state,
// the end flash. The arch's paint (h2_arch.cpp PaintArch) calls the hooks only with a look handed in (FrameIn::archFin).
#include "h2_arch12.h"

#include "h2_gauge.h"
#include "h2_kinds.h"
#include "h2_lookfile.h"
#include "str.h"

#include "../reticle_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwctype>

namespace h2
{
namespace
{
// ---- the file's rows (h2_lookfile.h)
namespace lf = lookfile;
constexpr const char* kStateNames[kEngines] = {"normal", "kill", "reverse", "burner", "charge", "cruise", "disrupted"};
constexpr const char* kValueNames[] = {"none", "throttle", "fuel", "tenths", "whole"};
constexpr const char* kSrcNames[] = {"throttle", "fuel", "charge", "full", "run_down", "empty"};
constexpr const char* kPlaceNames[] = {"row_left", "row_right", "rim"};
// a state's cells after its name, in their order
constexpr lf::Field<ArchSlotState> kStateCells[] = {
    lf::Text<&ArchSlotState::word>("word"),
    lf::Word<&ArchSlotState::fam>("fam", kFamNames),
    lf::Word<&ArchSlotState::value>("value", kValueNames),
    lf::Word<&ArchSlotState::meterSrc>("meter_source", kSrcNames),
    lf::Word<&ArchSlotState::meterFam>("meter_fam", kFamNames),
};
// (a name in _k is a factor of another size of the arch, which the screen scales: a third to three times it at most)
constexpr lf::Field<ArchFinLook> kSets[] = {
    lf::Word<&ArchFinLook::place>("place", kPlaceNames),
    lf::Number<&ArchFinLook::rimDeg>("rim_deg", "deg", -80, 80), // (from the crown: the rim runs to its ends at 90)
    lf::Number<&ArchFinLook::wordPx>("word_px", "px", 0, lf::kSize).Floor<&ArchFinLook::wordFloor>(),
    lf::Number<&ArchFinLook::valueK>("value_k", "", 0.3f, 3),
    lf::Number<&ArchFinLook::gapPx>("gap_px", "px", 0, lf::kSize),
    lf::Number<&ArchFinLook::roomPx>("room_px", "px", 10, lf::kWide).Floor<&ArchFinLook::roomFloor>(),
    lf::Number<&ArchFinLook::wrapK>("wrap_k", "", 0.3f, 1.5f),
    lf::Number<&ArchFinLook::rowGapK>("row_gap_k", "", 0, 2),
    lf::Number<&ArchFinLook::sideGapPx>("side_gap_px", "px", 0, lf::kSize),
    lf::Number<&ArchFinLook::tier>("tier", "", 0, 1),
    lf::Flag<&ArchFinLook::meterOn>("meter"),
    lf::Flag<&ArchFinLook::flashCruise>("flash_cruise"),
    lf::Flag<&ArchFinLook::flashBlock>("flash_block"),
    lf::Number<&ArchFinLook::flashS>("flash_s", "s", 0.05f, lf::kEaseS),
    lf::Number<&ArchFinLook::flashLen>("flash_len", "", 0.05f, 1), // (a share of a half)
    lf::Number<&ArchFinLook::flashAlpha>("flash_alpha", "", 0, 1),
    lf::Word<&ArchFinLook::flashFam>("flash_fam", kFamNames),
    lf::Flag<&ArchFinLook::energy>("energy"),
    lf::Number<&ArchFinLook::bandRim>("band_rim", "", 1, 2),
    lf::Number<&ArchFinLook::bandK>("band_k", "", 0.1f, 2),
    lf::Number<&ArchFinLook::bandGapK>("band_gap_k", "", 0, 2),
    lf::Number<&ArchFinLook::settleS>("settle_s", "s", 0, lf::kEaseS),
    lf::Number<&ArchFinLook::settleK>("settle_k", "", 0, 1),
    lf::Flag<&ArchFinLook::ladder>("ladder"),
    lf::Number<&ArchFinLook::figGap>("fig_gap", "", 0, 3), // (a share of the figure's size)
    lf::Number<&ArchFinLook::floorPx>("floor_px", "px", 0, lf::kFloorPx),
    lf::Number<&ArchFinLook::floorDeckPx>("floor_deck_px", "px", 0, lf::kFloorPx),
    lf::Number<&ArchFinLook::floorLines>("floor_lines", "", 0, 16384), // (a screen's height in lines: the largest picture a card draws)
    lf::Number<&ArchFinLook::floorDeckLines>("floor_deck_lines", "", 0, 16384),
    lf::Number<&ArchFinLook::figK>("fig_k", "", 0.5f, 3),
    lf::Flag<&ArchFinLook::wordAtFloor>("word_at_floor"),
    lf::Number<&ArchFinLook::blinkS>("blink_s", "s", 0, 0.5f), // (out of each second: half)
    lf::Number<&ArchFinLook::lostS>("lost_s", "s", 0, lf::kHoldS),
    lf::Word<&ArchFinLook::lostFam>("lost_fam", kFamNames),
    lf::Number<&ArchFinLook::circleGlow>("circle_glow", "", 0, 4),
    lf::Number<&ArchFinLook::glass>("glass", "", 0, 1),
    lf::Number<&ArchFinLook::glassLight>("glass_light", "", 0, 2),
    lf::Number<&ArchFinLook::rimPx>("rim_px", "px", 0.5f, lf::kSize),
};
constexpr lf::Words kStates(kStateNames);
bool ReadState(ArchFinLook& k, const lf::Cells& c, std::string& why)
{
    int s = 0;
    if (!kStates.Of(c[2], s))
        return why = c[2] + " is not " + kStates.All(), false;
    return lf::Place(kStateCells, k.st[s], c, 3, why);
}
bool ReadSet(ArchFinLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<ArchFinLook> kLookRows[] = {{"state", "state key state word fam value meter_source meter_fam", 8, 8, 3, ReadState},
                                              {"set", "set key name value [floor]", 4, 5, 3, ReadSet}};
float Clamp01(float x) { return !(x == x) ? 0 : x < 0 ? 0 : x > 1 ? 1 : x; }
} // namespace

// (the words of OW 1232 12c, 1244, 1234)
ArchFinLook::ArchFinLook()
{
    st[kEngNormal] = {L"THROTTLE", kFamIce, kValThrottle, kSrcThrottle, kFamThrottle};
    st[kEngKill] = {L"ENGINE KILL", kFamIce, kValNone, kSrcEmpty, kFamThrottle};
    st[kEngReverse] = {L"REVERSE THRUST", kFamIce, kValThrottle, kSrcThrottle, kFamThrottle};
    st[kEngBurner] = {L"AFTERBURNER", kFamGroup, kValFuel, kSrcFuel, kFamGroup};
    st[kEngCruiseCharge] = {L"CRUISE", kFamShield, kValTenths, kSrcCharge, kFamShield};
    st[kEngCruise] = {L"CRUISE", kFamShield, kValNone, kSrcFull, kFamShield};
    st[kEngDisrupted] = {L"DISRUPTED", kFamHostile, kValWhole, kSrcRunDown, kFamHostile};
}

uint64_t ArchFinLookKey(const ArchFinLook& k)
{
    Hash h;
    lf::Stamp(h, kSets, k);
    for (const ArchSlotState& s : k.st)
        lf::Stamp(h, kStateCells, s);
    return h.h;
}

float ArchRimLine(const ArchFinLook& k, float H) { return reticleview::RimLine(k.rimPx * H / 1080); }

// ---- the file
bool ReadLook(const std::string& text, const std::string& key, ArchFinLook& out, std::string& why, Drafts drafts)
{
    ArchFinLook k;
    if (!lf::Read(text, key, kLookRows, k, why, drafts))
        return false;
    if (k.rimPx < 0) // (no width of its own: the rim line has no other)
        return why = "look " + (key.empty() ? std::string("(the first)") : key) + " has no rim_px (set key rim_px <px>: the rim line's width at 1080)", false;
    return out = k, true;
}

// ---- the hooks
bool ArchFinBlink(const ArchFinLook& k, const Model& m, float fx)
{
    const Own& o = m.own;
    // (the flashes' share, LifeNow::fx - the setting Hit effects: none with them off, the meter steady; Soft its dark part
    // half as long)
    if (!(fx > 0) || k.blinkS <= 0 || !o.engine.Has() || o.engine.v < 0 || o.engine.v >= kEngines || k.st[o.engine.v].meterSrc != kSrcRunDown ||
        !o.cruiseSeconds.Has() || !(o.cruiseSeconds.v > 0))
        return false;
    const float s = o.cruiseSeconds.v;
    return ceilf(s) - s < (fx < 1 ? k.blinkS * fx : k.blinkS);
}

bool ArchFinMeter(const ArchFinLook& k, const Model& m, Fact<float>& value, int& fam, int half, float fx)
{
    const bool done = ArchFinMeterOf(k, m, value, fam);
    // (contender B: just after each whole second of the block, its outermost lit cell out)
    if (done && half > 0 && value.Has() && ArchFinBlink(k, m, fx))
        value.v = std::max(0.0f, ceilf(value.v * half - 1e-3f) - 1) / static_cast<float>(half);
    return done;
}

bool ArchFinMeterOf(const ArchFinLook& k, const Model& m, Fact<float>& value, int& fam)
{
    const Own& o = m.own;
    if (!k.meterOn || !o.engine.Has() || o.engine.v < 0 || o.engine.v >= kEngines)
        return false;
    const ArchSlotState& s = k.st[o.engine.v];
    fam = s.meterFam;
    switch (s.meterSrc)
    {
    case kSrcThrottle:
        value = o.throttle;
        if (value.Has())
            value.v = fabsf(value.v);
        break;
    case kSrcFuel:
        value = o.boost;
        break;
    case kSrcCharge:
        value = o.cruiseCharge;
        break;
    case kSrcFull:
        value.Set(1);
        break;
    case kSrcRunDown:
        value = m.fin.disrupt;
        if (value.IsNone()) // (the state says disrupted, the share none: the block just ended - empty)
            value.Set(0);
        break;
    default:
        value.Set(0);
        break;
    }
    if (value.Has())
        value.v = Clamp01(value.v);
    return true;
}

float ArchFinFlashAge(const ArchFinLook& k, const ArchFinCarry& c, double t)
{
    const double a = t - c.flashAt;
    return a >= 0 && a < k.flashS + k.settleS ? static_cast<float>(a) : -1.0f; // (the sweep, then its settle)
}

namespace
{
// the widest figure a state's value shows
const wchar_t* WidestFigure(int value)
{
    switch (value)
    {
    case kValThrottle:
    case kValFuel:
        return L"100%";
    case kValTenths:
        return L"9.9s";
    case kValWhole:
        return L"5";
    default:
        return L"";
    }
}
} // namespace

SlotWords ArchSlotWords(const ArchFinLook& k, const Model& m)
{
    SlotWords w;
    const Own& o = m.own;
    // a lost thruster or engine first in the order for lostS (contenders.md 1.7): "<NAME> LOST", unnamed its kind's word -
    // after DISRUPTED (the warnings at each gauge, his pick A of 9 Dec 11:29, lane_scratch\gaugewarn\design.md section 3: a
    // disruption stops the escape now and lasts 5 s; the LOST word keeps what is left of its lostS)
    if (!(o.engine.Has() && o.engine.v == kEngDisrupted))
    {
        const Gear* lost = nullptr;
        for (const Gear& it : m.fin.items)
            if (it.lost.Has() && it.lost.v && it.kind.Has() && (it.kind.v == kItemThruster || it.kind.v == kItemEngine) && it.lostAge.Has() &&
                it.lostAge.v >= 0 && it.lostAge.v < k.lostS && (!lost || it.lostAge.v < lost->lostAge.v))
                lost = &it;
        if (lost)
        {
            std::wstring name = lost->name.Has() && !lost->name.v.empty() ? lost->name.v : lost->kind.v == kItemEngine ? L"ENGINE" : L"THRUSTER";
            name = str::Upper(name);
            const size_t sp = name.find(L' ');
            w.row[0] = sp == std::wstring::npos ? name : name.substr(0, sp);
            w.row[1] = (sp == std::wstring::npos ? std::wstring() : name.substr(sp + 1) + L" ") + L"LOST";
            w.known = true, w.fam = k.lostFam, w.lost = true;
            return w;
        }
    }
    if (!o.engine.Has() || o.engine.v < 0 || o.engine.v >= kEngines)
        return w;
    w.known = true;
    const ArchSlotState& s = k.st[o.engine.v];
    w.fam = s.fam;
    const size_t sp = s.word.find(L' ');
    w.row[0] = sp == std::wstring::npos ? s.word : s.word.substr(0, sp);
    w.row[1] = sp == std::wstring::npos ? std::wstring() : s.word.substr(sp + 1);
    w.widest = WidestFigure(s.value);
    wchar_t b[32] = {};
    switch (s.value)
    {
    case kValThrottle:
        if (o.throttle.Has())
            w.value = Pct(fabsf(o.throttle.v));
        break;
    case kValFuel:
        if (o.boost.Has())
            w.value = Pct(o.boost.v);
        break;
    case kValTenths:
        if (o.cruiseSeconds.Has() && std::isfinite(o.cruiseSeconds.v))
            swprintf(b, 32, L"%.1fs", std::max(0.0f, o.cruiseSeconds.v)), w.value = b;
        break;
    case kValWhole:
        if (o.cruiseSeconds.Has() && std::isfinite(o.cruiseSeconds.v))
            w.value = std::to_wstring(static_cast<int>(ceilf(std::max(0.0f, o.cruiseSeconds.v) - 1e-4f)));
        break;
    default:
        break;
    }
    return w;
}

void ArchFinKeys(const ArchFinLook& k, const ArchFinCarry& c, const Model& m, Hash& kept, Hash& live, float fx)
{
    kept.I(static_cast<int64_t>(ArchFinLookKey(k)));
    Fact<float> v;
    int fam = -1;
    const bool own = ArchFinMeter(k, m, v, fam);
    // (the meter's cells stay the throttle's in the kept block: a state of another family lights its cells in a live slot
    // over them - ArchFinMeterLight - so a state change re-sends only the lit cells, never the arch)
    kept.I(own ? static_cast<int>(v.k) : -1);
    live.Fact(v).I(own ? fam : -1).I(ArchFinBlink(k, m, fx) ? 1 : 0);
    if (fx < 1) // (the flashes' share: the blink's and the end flash's, ArchFinBlink and the paint)
        live.F(fx);
    const SlotWords w = ArchSlotWords(k, m);
    live.S(w.row[0]).S(w.row[1]).S(w.value).I(w.fam).I(m.own.engine.Has() ? m.own.engine.v : -1);
    live.F(roundf(ArchFinSlow(c, m) * 64)).I(c.slowing ? 1 : 0); // (the slowing cue's light on the speed, and its end)
    const float a = ArchFinFlashAge(k, c, m.given.t);
    live.I(a < 0 ? -1 : static_cast<int>(a * 60));
    if (k.energy)
        kept.I(static_cast<int>(m.own.power.k)), live.Fact(m.own.power);
}

std::vector<std::vector<P>> ArchFinBandCells(const ArchFinLook& k, const reticleview::Geometry& g, float lift)
{
    std::vector<std::vector<P>> out;
    const reticleview::Band& b = g.shield;
    if (!k.energy || !b.Solved())
        return out;
    // (off the path: the shield band's outer edge at `out`, then the gap between two bands, then the band; the glass's rim
    // grows round it - ArchFinBandReach - so the rim stays the arch's outermost line, his word 9 Dec; over a house's dressed
    // cells that grow past the shield band, the gap from their tops)
    const float lo = g.out + std::max(0.0f, lift) + k.bandGapK * g.gap, hi = lo + k.bandK * b.width;
    // (plain ring segments round the path's centre, the shield's count a side from the shield's first angle - the shield's
    // first cell hugs the ship circle with its own shape, which offset outward would cross itself over the crown - and down
    // to the screen's bottom edge like every band of the arch (his word, 9 Dec: "each meter on the arch to touch the bottom
    // of the screen"): the last cell's far end meets the bottom row on the band's outer edge, so the screen's edge cuts it)
    const holo::EdgeBand& e = b.edge;
    const float r0 = g.R + lo, r1 = g.R + hi;
    const float D = g.cy - g.edgeY, thEnd = acosf(std::max(-1.0f, std::min(1.0f, D / r1)));
    const int n = b.cells;
    const float step = (thEnd - e.start) / (static_cast<float>(n) - e.gap / 2);
    if (!(step > 0))
        return out;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < n; ++i)
        {
            const float sg = side ? 1.0f : -1.0f;
            std::vector<P> q;
            for (int j = 0; j < reticleview::kPer; ++j)
            {
                const float a = e.start + (i + e.gap / 2 + (1 - e.gap) * j / (reticleview::kPer - 1)) * step;
                q.push_back({e.cx + sg * r0 * sinf(a), e.cy - r0 * cosf(a)});
            }
            for (int j = reticleview::kPer - 1; j >= 0; --j)
            {
                const float a = e.start + (i + e.gap / 2 + (1 - e.gap) * j / (reticleview::kPer - 1)) * step;
                q.push_back({e.cx + sg * r1 * sinf(a), e.cy - r1 * cosf(a)});
            }
            out.push_back(q); // (the same winding as BandCells: the stations' own order)
        }
    return out;
}

float ArchFinBandReach(const ArchFinLook& k, const reticleview::Geometry& g, float lift)
{
    return k.energy && k.bandRim == 2 && g.shield.Solved() ? std::max(0.0f, lift) + k.bandGapK * g.gap + k.bandK * g.shield.width : 0.0f;
}

// the meter's lit run in the state's family (a live slot over the throttle's kept cells, which the caller leaves unlit):
// each half from the crown out, the boundary cell by its share
void ArchFinMeterLight(Ctx& c, const std::vector<std::vector<P>>& cells, const Fact<float>& v, int fam)
{
    const int q = v.Has() ? static_cast<int>(Clamp01(v.v) * 64 + 0.5f) : -1;
    Hash h;
    h.I(7200).I(fam).I(q).I(static_cast<int64_t>(cells.size())).I(static_cast<int64_t>(c.lookKey));
    Lists* out = c.Own(q > 0 ? h.h : 1);
    if (!out || q <= 0 || cells.empty())
        return;
    const size_t half = cells.size() / 2;
    const float lit = q / 64.0f * static_cast<float>(half);
    for (size_t i = 0; i < cells.size(); ++i)
    {
        const size_t j = i < half ? i : i - half;
        const float a = Clamp01(lit - static_cast<float>(j));
        if (a > 0)
            c.p.CellOf({cells[i]}, cells[i], fam, true, out->v[kLCells], a);
    }
}

void ArchFinStep(const ArchFinLook& k, ArchFinCarry& c, const Model& m, int motion)
{
    const int now = m.own.engine.Has() ? m.own.engine.v : -1;
    if (c.primed && now != c.engineWas && motion == 0)
    {
        const bool reached = c.engineWas == kEngCruiseCharge && now == kEngCruise;
        const bool ended = c.engineWas == kEngDisrupted && now != kEngDisrupted;
        if ((reached && k.flashCruise) || (ended && k.flashBlock))
            c.flashAt = m.given.t;
    }
    // cruise ends (any motion setting: the cue is a colour that eases, no flash): cruise left for normal flight, the burner, the
    // engine kill or reverse - a disruption has its own cycle on the rim and the slot (DISRUPTED)
    const float speed = m.own.speed.Has() && std::isfinite(m.own.speed.v) ? fabsf(m.own.speed.v) : -1.0f;
    if (c.primed && c.engineWas == kEngCruise && now != kEngCruise && now != kEngDisrupted && now >= 0 && speed > 0)
        c.slowAt = c.fellAt = m.given.t, c.slowFrom = speed, c.slowing = true;
    if (c.slowing)
    {
        if (now == kEngCruise || now == kEngCruiseCharge || now == kEngDisrupted || speed < 0 || m.given.t < c.slowAt)
            c.slowing = false;
        else if (c.speedWas >= 0 && speed < c.speedWas - 0.05f)
            c.fellAt = m.given.t;
    }
    c.speedWas = speed;
    c.engineWas = now, c.primed = true;
}

float ArchFinSlow(const ArchFinCarry& c, const Model& m)
{
    if (!c.slowing || !(c.slowFrom > 0) || !m.own.speed.Has())
        return 0;
    const double t = m.given.t, age = t - c.slowAt, still = t - c.fellAt;
    if (age < 0 || age >= kSlowMost)
        return 0;
    // (its share of the cruise speed left, never under kSlowLeast while it falls, so the cue stays legible to the end)
    const float share = kSlowLeast + (1 - kSlowLeast) * Clamp01(fabsf(m.own.speed.v) / c.slowFrom);
    const float out = still <= 0.25 ? 1.0f : Clamp01(1 - static_cast<float>(still - 0.25) / kSlowOut);
    return share * out;
}

namespace
{
// the slot's own room left of its right end (ArchRow::wordRight), `gap` off what bounds it: on the row's line, under the
// meter, to the arch's inner edge (the hull band's); on the line over it, between that edge and the meter's outer end, so
// no word of it ever stands over the meter's cells. `yLow`, `yUp`: the two lines' tops (the edge leans in going up)
struct SlotRoom
{
    float row = 0, up = 0, xUp = 0; // (xUp: the upper line's right end)
};
SlotRoom SlotRoomOf(const reticleview::Geometry& g, const ArchRow& row, float yLow, float yUp, float gap)
{
    auto inner = [&](float y) {
        const float r = g.R - g.inn, dy = g.cy - y;
        return r > fabsf(dy) ? g.cx - sqrtf(r * r - dy * dy) : g.cx;
    };
    SlotRoom s;
    s.xUp = std::min(row.wordRight, g.cx - fabsf(g.meterEndX) - gap);
    s.row = row.wordRight - (inner(yLow) + gap), s.up = s.xUp - (inner(yUp) + gap);
    return s;
}
// the slot's sizes without the ladder: the words', the gap before their figure, the text floor's share of the words'
struct SlotSize
{
    float word = 0, gap = 0, least = 1;
};
SlotSize SlotSizeOf(Painter& p, const ArchRow& row, const ArchFinLook& k, float H)
{
    SlotSize z;
    z.word = k.wordPx > 0 ? std::max(k.wordFloor, k.wordPx * H / 1080) : row.lab, z.gap = k.gapPx * H / 1080;
    z.least = std::min(1.0f, std::max(k.wordFloor, p.Px(0)) / z.word);
    return z;
}
// the room left of the row's speed for words of those sizes
SlotRoom SlotRoomFor(const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, const SlotSize& z)
{
    constexpr float kCap = 0.36f; // (a capital's half height over its line, a share of its size)
    return SlotRoomOf(g, row, row.y - kCap * z.word, row.y - z.word * k.wrapK * (1 + k.rowGapK + kCap), z.gap);
}
// the words cut at `room` (the one cut allowed: an item's name, contenders.md 1.7)
std::wstring CutTo(Painter& p, std::wstring s, float px, float room)
{
    while (s.size() > 1 && p.Width(s, px) > room)
        s.pop_back();
    return s;
}
// the cruise disruption as a warning at its gauge (h2_gauge.h): this slot IS the CRUISE DISRUPTED warning, so its words are
// the alarm red ("The warning is alarm red as usual", OW 9 Dec 11:23), the state word between two lit lines ("Word between
// lit lines"), beating while it is new; with no edges look handed in (the warnings' own) the state's own family
bool SlotAlarm(const Ctx& c, const SlotWords& w)
{
    return c.in.edges && !w.lost && c.m.own.engine.Has() && c.m.own.engine.v == kEngDisrupted;
}
// a word of the slot: a live word in its state's family, or the alarm's in the alarm red (a slot of its own); `count` 0 or
// more: the state word, its two lit lines (with the chrome) reaching over its count this far right of it
void SlotWord(Ctx& c, bool alarm, float x, float y, const std::wstring& s, float px, const char* anchor, float tier, int tone, float count = -1)
{
    if (!alarm)
        return c.Live(x, y, s, px, anchor, tier, tone);
    const Look al = GaugeAlarm(c.p);
    Hash h;
    h.I(0x4453).S(s).F(x).F(y).F(px).Bytes(anchor, 2).I(static_cast<int64_t>(c.lookKey));
    if (Lists* out = c.Own(h.h))
    {
        Painter q = c.p.With(*out, al);
        q.Into({0, 0, c.W, c.H});
        q.Word(x, y, s, px, anchor, 1.0f, 10 + kFamFrame);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    if (count < 0 || !c.chrome)
        return;
    const float wd = c.p.Width(s, px), x0 = anchor[0] == 'r' ? x - wd : x, over = Painter::kStatusOver * 0.6f * c.u;
    const bool fresh = GaugeNowOf(c.m, c.in.edges).fresh[kGaugeDisrupted];
    for (float yy : {y - 0.60f * px, y + 0.60f * px})
        BeatLine(c, al, {{x0 - over, yy}, {x0 + wd + count + over, yy}}, false, 1.4f, 1.0f, fresh, *c.in.edges);
}
// a count's room right of its word (every digit a 0's width: the lines stand still while it runs)
float CountRoom(Painter& p, std::wstring v, float px, float gap)
{
    for (wchar_t& ch : v)
        ch = ch >= L'0' && ch <= L'9' ? L'0' : ch;
    return v.empty() ? 0.0f : gap + p.Width(v, px);
}
// the slot by the ladder (contenders.md 1.3): the step taken for ALL seven states at this screen, the fit said with the chrome
void LadderSlot(Ctx& c, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, const SlotWords& w)
{
    const ArchFit f = ArchFinFit(c.p, g, row, k, c.H, c.chrome);
    const float fig = f.fig, unit = f.unit, gap = f.gap, xr = row.wordRight, xrUp = f.xrUp, yLow = row.y, yUp = f.yUp;
    const float roomRow = f.roomRow, roomUp = f.roomUp;
    const int step = f.step;
    if (c.chrome)
    {
        char b[240];
        snprintf(b, sizeof b, "arch12 fit %.0fx%.0f (arch at %.2f%s): figure %.1f px, unit %.1f px (floor %.0f), gap %.1f; room: row %.0f px, wedge %.0f px; step %d%s",
                 c.W, c.H, g.fit, g.fit > 1.001f ? ": made room" : "", fig, unit, f.floor, gap, roomRow, roomUp, step,
                 step == 3 ? " (still short at the arch's most: two rows drawn)" : "");
        c.e.drew.push_back(std::string(b) + "; needs one row (upper / lower)" + f.table);
    }
    if (!w.known)
        return;
    const int tone = 10 + w.fam;
    if (w.lost) // (the item's name and LOST on the row; the NAME cut at the room left of " LOST" - the one cut allowed)
    {
        const std::wstring lost = L" LOST";
        std::wstring name = w.row[0] + L" " + w.row[1];
        name = name.substr(0, name.size() - lost.size()); // (row[1] ends in LOST)
        const float rest = roomRow - c.p.Width(lost, unit);
        c.Live(xr, yLow, CutTo(c.p, name, unit, rest) + lost, unit, "rm", k.tier, tone);
        (void)xrUp, (void)yUp, (void)roomUp;
        return;
    }
    const bool al = SlotAlarm(c, w);
    const float wf = w.value.empty() ? 0.0f : c.p.Width(w.value, fig);
    if (!w.value.empty())
        SlotWord(c, al, xr, row.yFig, w.value, fig, "rm", k.tier, tone);
    const float xw = w.value.empty() ? xr : xr - wf - gap; // (the word's right end)
    if (step == 1 || (w.row[1].empty() && w.value.empty()))
        SlotWord(c, al, xw, yLow, w.row[1].empty() ? w.row[0] : w.row[0] + L" " + w.row[1], unit, "rm", k.tier, tone, CountRoom(c.p, w.value, fig, gap));
    else
    {
        SlotWord(c, al, xrUp, yUp, w.row[0], unit, "rm", k.tier, tone, 0);
        if (!w.row[1].empty())
            c.Live(xw, yLow, w.row[1], unit, "rm", k.tier, tone);
    }
}
} // namespace

ArchRoom ArchRowRoom(Painter& p, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, float H)
{
    ArchRoom out;
    if (k.place != kSlotRowLeft)
        return out;
    const SlotSize z = SlotSizeOf(p, row, k, H);
    float need = 0;
    for (const ArchSlotState& st : k.st)
    {
        const std::wstring fig = WidestFigure(st.value);
        need = std::max(need, p.Width(st.word, z.word) + (fig.empty() ? 0.0f : p.Width(fig, z.word * k.valueK) + z.gap));
    }
    need = need * z.least - SlotRoomFor(g, row, k, z).row;
    if (need <= 0)
        return out;
    holofx::Crown18Geo at; // (the meter's lower edge over the moved speed: the arch's round 19f, holo_fx.h RowMove18)
    at.ycen = g.cy, at.meterLowY = g.meterLow, at.meterEndX = g.meterEndX, at.meterEndY = g.meterEndY;
    constexpr float kUnder = 0.0012f; // (H: the speed's own gap under the meter, 1.3 px at 1080)
    const float top = g.crown.base - g.crown.cap * row.sz - kUnder * H, r = g.R - g.inn, dy = g.cy - (g.crown.base - 0.72f * row.lab);
    float unit;
    {
        VoiceAs vo(p, kQuiet);
        unit = p.Width(L"m/s", row.lab); // (the game's unit; another tool's is as short)
    }
    const float right = (r > dy ? g.cx + sqrtf(r * r - dy * dy) : g.cx) - z.gap - (row.unitX + unit);
    out.move = std::min(ceilf(need), floorf(std::max(0.0f, right)));
    while (out.move > 0 && holofx::MeterYOver18(row.x0 - g.cx + out.move, row.x1 - g.cx + out.move, at) > top)
        --out.move;
    out.shortPx = std::max(0.0f, need - out.move);
    return out;
}

ArchFit ArchFinFit(Painter& p, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, float H, bool table)
{
    ArchFit f;
    f.floor = H <= k.floorLines ? k.floorPx : H <= k.floorDeckLines ? k.floorDeckPx : 0.0f;
    f.fig = std::max(f.floor, row.sz * k.figK), f.unit = k.wordAtFloor && f.floor > 0 ? f.floor : std::max(f.floor, row.lab);
    f.gap = k.figGap * f.fig;
    f.yUp = row.y - f.unit * (1 + k.rowGapK);
    const SlotRoom room = SlotRoomOf(g, row, row.y, f.yUp, f.gap);
    f.xrUp = room.xUp, f.roomRow = room.row, f.roomUp = room.up;
    // each state's needs: one row; two rows (upper, lower)
    float worst1 = -1e9f, worstUp = -1e9f, worstLow = -1e9f;
    for (int s = 0; s < kEngines; ++s)
    {
        const ArchSlotState& st = k.st[s];
        const std::wstring fg = WidestFigure(st.value);
        const float wf = fg.empty() ? 0.0f : p.Width(fg, f.fig);
        const size_t sp = st.word.find(L' ');
        const std::wstring a = sp == std::wstring::npos ? st.word : st.word.substr(0, sp), b = sp == std::wstring::npos ? L"" : st.word.substr(sp + 1);
        const float need1 = p.Width(st.word, f.unit) + (fg.empty() ? 0.0f : f.gap + wf);
        const bool two = !b.empty() || !fg.empty();
        const float up = two ? p.Width(a, f.unit) : 0.0f;
        const float low = two ? (b.empty() ? 0.0f : p.Width(b, f.unit) + (fg.empty() ? 0.0f : f.gap)) + wf : p.Width(a, f.unit);
        worst1 = std::max(worst1, need1 - f.roomRow), worstUp = std::max(worstUp, up - f.roomUp), worstLow = std::max(worstLow, low - f.roomRow);
        f.need1[s] = need1, f.needUp[s] = up, f.needLow[s] = low;
        if (table)
        {
            char b2[96];
            snprintf(b2, sizeof b2, "; %s %.0f (%.0f / %.0f)", kStateNames[s], need1, up, low);
            f.table += b2;
        }
    }
    f.step = worst1 <= 0 ? 1 : worstUp <= 0 && worstLow <= 0 ? 2 : 3;
    f.shortPx = f.step == 3 ? std::min(worst1, std::max(worstUp, worstLow)) : 0.0f;
    return f;
}

void ArchFinPaint(Ctx& c, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, ArchFinCarry& carry,
                  const std::vector<std::vector<P>>* meterCells)
{
    const Model& m = c.m;
    // ---- the slot (live words: a change of state or value re-sends only its slots)
    SlotWords w = ArchSlotWords(k, m);
    if (k.ladder)
        LadderSlot(c, g, row, k, w);
    else if (w.known)
    {
        std::wstring one = w.row[0] + (w.row[1].empty() ? L"" : L" " + w.row[1]);
        // the fit, the same for every look, face and value (no word over the meter's cells or the hull's): one row under the
        // meter, smaller where its room is short, down to the text floor - the row and the arch made the room for every state
        // at it (ArchRowRoom); else (a place with a room of its own, an arch that cannot grow) two small rows, the upper one
        // left of the meter's end (SlotRoomOf), where both fit; else one without the figure: the meter shows the same share
        const SlotSize z = SlotSizeOf(c.p, row, k, c.H);
        const float s0 = z.word, gap0 = z.gap, least = z.least;
        const bool left = k.place == kSlotRowLeft; // (the words end at x: right-aligned; else they start at x)
        SlotRoom room;
        room.row = room.up = std::max(k.roomFloor, k.roomPx * c.H / 1080);
        if (left)
            room = SlotRoomFor(g, row, k, z);
        const float wv = w.widest[0] ? c.p.Width(w.widest, s0 * k.valueK) + gap0 : 0.0f;
        auto fit = [&](float in, float wide) { return std::min(1.0f, in / std::max(1.0f, wide)); };
        float scale = fit(room.row, c.p.Width(one, s0) + wv);
        bool wrap = false;
        if (scale < least && (!w.row[1].empty() || w.widest[0]))
        {
            const float low = (w.row[1].empty() ? 0.0f : c.p.Width(w.row[1], s0)) + wv;
            const float two = std::min(fit(room.up, c.p.Width(w.row[0], s0)), fit(room.row, low));
            wrap = two >= least;
            scale = wrap ? std::min(std::max(k.wrapK, least), two) : fit(room.row, c.p.Width(one, s0));
            if (!wrap)
                w.value.clear();
        }
        if (scale < least && w.lost) // (an item's name: cut left of its LOST - the one cut allowed, contenders.md 1.7)
        {
            const std::wstring lost = L" LOST";
            one = CutTo(c.p, one.substr(0, one.size() - lost.size()), s0 * least, room.row - c.p.Width(lost, s0 * least)) + lost;
        }
        scale = std::max(least, scale);
        const float s = s0 * scale, sv = s * k.valueK, gap = gap0 * scale;
        // where it stands: its anchor point
        float x = row.wordRight, y = row.y;
        if (k.place == kSlotRowRight)
        {
            x = row.unitX + (m.own.speedUnit.Has() ? c.p.Width(m.own.speedUnit.v, row.lab) : 0.0f) + k.sideGapPx * c.H / 1080;
        }
        else if (k.place == kSlotRim)
        {
            const float rr = g.R + g.out + g.pad + 0.7f * s, t = k.rimDeg * 3.14159265f / 180;
            x = g.cx + rr * sinf(t), y = g.cy - rr * cosf(t);
        }
        const int tone = 10 + w.fam;
        const bool al = SlotAlarm(c, w);
        if (!wrap)
        {
            if (left)
            {
                if (!w.value.empty())
                    SlotWord(c, al, x, y, w.value, sv, "rm", k.tier, tone), x -= c.p.Width(w.value, sv) + gap;
                SlotWord(c, al, x, y, one, s, "rm", k.tier, tone, CountRoom(c.p, w.value, sv, gap));
            }
            else
            {
                SlotWord(c, al, x, y, one, s, "lm", k.tier, tone, CountRoom(c.p, w.value, sv, gap));
                if (!w.value.empty())
                    SlotWord(c, al, x + c.p.Width(one, s) + gap, y, w.value, sv, "lm", k.tier, tone);
            }
        }
        else // (two small rows: the first word over the rest and the value - 1232 12c "word wrap this into two small rows"; the
             // lower row on the row's own line, the upper one over it: the row stands near the screen's bottom edge)
        {
            const std::wstring second = w.row[1];
            SlotWord(c, al, left ? room.xUp : x, y - s * (1 + k.rowGapK), w.row[0], s, left ? "rm" : "lm", k.tier, tone, 0);
            float x2 = x;
            if (left)
            {
                if (!w.value.empty())
                    SlotWord(c, al, x2, y, w.value, sv, "rm", k.tier, tone), x2 -= c.p.Width(w.value, sv) + gap;
                if (!second.empty())
                    c.Live(x2, y, second, s, "rm", k.tier, tone);
            }
            else
            {
                if (!second.empty())
                    c.Live(x2, y, second, s, "lm", k.tier, tone), x2 += c.p.Width(second, s) + gap;
                if (!w.value.empty())
                    SlotWord(c, al, x2, y, w.value, sv, "lm", k.tier, tone);
            }
        }
    }
    else if (c.chrome)
        c.Unknown("own.engine");
    // ---- the end flash: a stretch of light running along the meter's cells from the crown out, both halves together
    // (at the flashes' share, LifeNow::fx - the setting Hit effects: none with them off)
    const float fx = c.e.life ? c.e.life->fx : 1.0f;
    const float age = fx > 0 ? ArchFinFlashAge(k, carry, m.given.t) : -1.0f;
    Hash h;
    h.I(7100).I(age < 0 ? -1 : static_cast<int>(age * 60));
    if (age >= 0 && fx < 1)
        h.F(fx);
    Lists* out = c.Own(age < 0 ? 1 : h.h);
    if (out && age >= 0 && meterCells && !meterCells->empty())
    {
        const size_t n = meterCells->size(), half = n / 2;
        const float head = age / k.flashS * (1 + k.flashLen); // (its front from 0 to past the end)
        // the settle (contenders.md 1.3: the next state's lit cells brightened by settleK, easing to rest)
        Fact<float> v;
        int fam = kFamThrottle;
        ArchFinMeter(k, m, v, fam);
        const float lit = v.Has() ? v.v * static_cast<float>(half) : 0.0f;
        const float settle = (age >= k.flashS && k.settleS > 0 ? k.settleK * (1 - (age - k.flashS) / k.settleS) : 0.0f) * fx;
        for (size_t i = 0; i < n; ++i)
        {
            const size_t j = i < half ? i : i - half; // (each half from the crown out)
            if (age >= k.flashS)
            {
                const float a = settle * Clamp01(lit - static_cast<float>(j));
                if (a > 0)
                    c.p.CellOf({(*meterCells)[i]}, (*meterCells)[i], k.flashFam, true, out->v[kLCells], a);
                continue;
            }
            const float ci = (static_cast<float>(j) + 0.5f) / static_cast<float>(std::max<size_t>(1, half));
            const float d = head - ci;
            if (d < 0 || d > k.flashLen)
                continue;
            const float a = k.flashAlpha * (1 - d / k.flashLen) * fx; // (bright at the front, fading behind it)
            c.p.CellOf({(*meterCells)[i]}, (*meterCells)[i], k.flashFam, true, out->v[kLCells], a);
        }
    }
    if (c.chrome)
    {
        char b[160];
        snprintf(b, sizeof b, "arch12 look %s: slot %s, meter by the engine's state %s, end flash %s%s, energy band %s", k.key.c_str(),
                 kPlaceNames[k.place >= 0 && k.place < 3 ? k.place : 0], k.meterOn ? "on" : "off", k.flashCruise ? "cruise" : "",
                 k.flashBlock ? " block" : "", k.energy ? "on" : "off");
        c.e.drew.push_back(b);
    }
}
} // namespace h2
