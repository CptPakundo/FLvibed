// HUD 2's data-unknown stand-in (h2_standin.h): the light's life, the numbers by name, the styles' shapes.
#include "h2_standin.h"

#include "h2_elements.h"
#include "h2_life.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace h2
{
namespace
{
float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
float In(const StandIn& s) { return s.style == kStandSweep ? s.sweepDur : s.tIn; }
// the numbers by name (StandSet)
struct Num
{
    const char* name;
    float StandIn::*f;
};
constexpr Num kNums[] = {{"tIn", &StandIn::tIn},           {"flashDur", &StandIn::flashDur}, {"flashLow", &StandIn::flashLow},
                         {"tHold", &StandIn::tHold},       {"tOut", &StandIn::tOut},         {"peak", &StandIn::peak},
                         {"stagger", &StandIn::stagger},   {"staggerMax", &StandIn::staggerMax}, {"rearm", &StandIn::rearm},
                         {"redMix", &StandIn::redMix},     {"nameW", &StandIn::nameW},       {"numDigits", &StandIn::numDigits},
                         {"cut", &StandIn::cut},           {"ghostLit", &StandIn::ghostLit}, {"wordPx", &StandIn::wordPx},
                         {"sweepDur", &StandIn::sweepDur}, {"sweepW", &StandIn::sweepW},     {"sweepLit", &StandIn::sweepLit},
                         {"tick", &StandIn::tick}};
bool Overlaps(const StandBox& a, float x0, float y0, float x1, float y1) { return a.x0 < x1 && x0 < a.x1 && a.y0 < y1 && y0 < a.y1; }
// a path's normal at point i (the mean of its two segments' left normals)
P NormalAt(const std::vector<P>& path, size_t i)
{
    const P a = path[i > 0 ? i - 1 : i], b = path[i + 1 < path.size() ? i + 1 : i];
    const float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy);
    return l > 0 ? P{-dy / l, dx / l} : P{0, -1};
}
// inside a part's keep-out circle (UnknownPart::keepR: the arch's ship circle)
bool Kept(const UnknownPart& g, P p) { return g.keepR > 0 && (p.x - g.keepX) * (p.x - g.keepX) + (p.y - g.keepY) * (p.y - g.keepY) < g.keepR * g.keepR; }
// a smooth line along a part's path, its middle `o` px across it (to the path's left), `w` px wide (Painter::SoftLine: no
// stair steps at any slope, OW 5 Dec 17:21 "Smooth the band"); out of the part's keep-out circle: a segment that comes near
// it is walked in steps of at most 2 px, a step whose middle is inside left out (the line cut there)
void Along(Painter& q, const UnknownPart& g, float o, float w, int fam, float mix, float a, std::vector<V>& into)
{
    const std::vector<P>& path = g.path;
    const float reach = fabsf(o) + w / 2;
    std::vector<P> run;
    auto flush = [&] {
        if (run.size() >= 2)
            q.SoftLine(run, o, w, fam, mix, a, into);
        run.clear();
    };
    for (size_t i = 0; i + 1 < path.size(); ++i)
    {
        const P na = NormalAt(path, i), nb = NormalAt(path, i + 1), pa = path[i], pb = path[i + 1];
        const float len = sqrtf((pb.x - pa.x) * (pb.x - pa.x) + (pb.y - pa.y) * (pb.y - pa.y));
        const P mid{(pa.x + pb.x) / 2, (pa.y + pb.y) / 2};
        const float dm = sqrtf((mid.x - g.keepX) * (mid.x - g.keepX) + (mid.y - g.keepY) * (mid.y - g.keepY));
        const int steps = g.keepR > 0 && dm < g.keepR + reach + len ? std::max(1, static_cast<int>(ceilf(len / 2))) : 1;
        for (int k = 0; k < steps; ++k)
        {
            const float t0 = static_cast<float>(k) / steps, t1 = static_cast<float>(k + 1) / steps, tm = (t0 + t1) / 2;
            const P n{na.x + (nb.x - na.x) * tm, na.y + (nb.y - na.y) * tm};
            if (steps > 1 && Kept(g, {pa.x + (pb.x - pa.x) * tm + n.x * o, pa.y + (pb.y - pa.y) * tm + n.y * o}))
            {
                flush();
                continue;
            }
            if (run.empty())
                run.push_back({pa.x + (pb.x - pa.x) * t0, pa.y + (pb.y - pa.y) * t0});
            run.push_back({pa.x + (pb.x - pa.x) * t1, pa.y + (pb.y - pa.y) * t1});
        }
    }
    flush();
}
// a short smooth bar across a path at point i, `w` px long across it and `len` px thick along it
void Across(Painter& q, const std::vector<P>& path, size_t i, float w, float len, int fam, float mix, float a, std::vector<V>& into)
{
    const P n = NormalAt(path, i), c = path[i];
    const float h = w / 2;
    q.SoftLine({{c.x - n.x * h, c.y - n.y * h}, {c.x + n.x * h, c.y + n.y * h}}, 0, len, fam, mix, a, into);
}
// a point a share `f` of the way along a path from point `from` to point `to` (by length), and its index
size_t AlongAt(const std::vector<P>& path, size_t from, size_t to, float f, P& at)
{
    const int step = to >= from ? 1 : -1;
    float total = 0;
    for (size_t i = from; i != to; i = static_cast<size_t>(static_cast<long>(i) + step))
    {
        const P &a = path[i], &b = path[static_cast<size_t>(static_cast<long>(i) + step)];
        total += sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
    }
    float want = Clamp01(f) * total;
    for (size_t i = from; i != to; i = static_cast<size_t>(static_cast<long>(i) + step))
    {
        const size_t j = static_cast<size_t>(static_cast<long>(i) + step);
        const P &a = path[i], &b = path[j];
        const float l = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        if (want <= l && l > 0)
        {
            at = {a.x + (b.x - a.x) * want / l, a.y + (b.y - a.y) * want / l};
            return i;
        }
        want -= l;
    }
    at = path[to];
    return to;
}
} // namespace

const char* StandStyleName(int style)
{
    static constexpr const char* k[kStandStyles] = {"off", "A ghost", "B tablet", "C sweep"};
    return style >= 0 && style < kStandStyles ? k[style] : "?";
}

int StandDips(const StandIn& s) { return s.style == kStandSweep ? 0 : std::max(0, s.nFlash); }

float StandLife(const StandIn& s, const LifeNow& life)
{
    if (s.style == kStandOff)
        return 0;
    if (life.still)
        return 1.0f;
    if (!life.moves)
        return In(s) + 0.80f + s.tOut;
    return In(s) + StandDips(s) * s.flashDur + s.tHold + s.tOut;
}

float StandLight(const StandIn& s, float t, const LifeNow& now)
{
    const float life = StandLife(s, now);
    if (!(t >= 0) || !(t < life))
        return 0;
    if (now.still) // (none: on at once at its peak, off at once)
        return s.peak;
    const float in = In(s);
    float a = 1;
    if (t < in)
        a = in > 0 ? 1 - (1 - t / in) * (1 - t / in) : 1; // (ease out)
    else
    {
        t -= in;
        const int nf = !now.moves ? 0 : StandDips(s);
        const float hold = !now.moves ? 0.80f : s.tHold;
        if (t < nf * s.flashDur && s.flashDur > 0)
        {
            const float ph = fmodf(t, s.flashDur) / s.flashDur;
            a = FlashShare(1, 1 - (1 - s.flashLow) * 0.5f * (1 - cosf(6.2831853f * ph)), now.fx); // (the dips at the flashes' share; their time kept)
        }
        else
        {
            t -= nf * s.flashDur;
            const float x = s.tOut > 0 ? Clamp01((t - hold) / s.tOut) : 1;
            a = t < hold ? 1 : 1 - x * x; // (the fade: ease in)
        }
    }
    return Clamp01(a) * s.peak;
}

bool StandSet(StandIn& s, const std::string& text, std::string& why)
{
    StandIn o = s;
    for (size_t at = 0; at < text.size();)
    {
        size_t end = text.find(',', at);
        if (end == std::string::npos)
            end = text.size();
        const std::string kv = text.substr(at, end - at);
        at = end + 1;
        if (kv.empty() || kv == "on") // ("on": the defaults, the approved look)
            continue;
        const size_t eq = kv.find('=');
        if (eq == std::string::npos)
            return why = "'" + kv + "': name=value", false;
        const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
        if (k == "style")
        {
            o.style = v == "off" || v == "none" ? kStandOff : v == "A" || v == "ghost" ? kStandGhost : v == "B" || v == "tablet" ? kStandTablet
                      : v == "C" || v == "sweep"                                    ? kStandSweep
                                                                                     : -1;
            if (o.style < 0)
                return why = "style=" + v + ": off, A, B or C", false;
            continue;
        }
        if (k == "room")
        {
            if (v != "fixed" && v != "bump")
                return why = "room=" + v + ": fixed or bump", false;
            o.room = v == "bump" ? kRoomBump : kRoomFixed;
            continue;
        }
        if (k == "env") // (the critic's 0.9 s envelope: the same shape, every phase x 0.75)
        {
            if (v != "short" && v != "long")
                return why = "env=" + v + ": short (0.9 s) or long (the defaults)", false;
            const StandIn d;
            const float x = v == "short" ? 0.75f : 1.0f;
            o.tIn = d.tIn * x, o.flashDur = d.flashDur * x, o.tHold = d.tHold * x, o.tOut = d.tOut * x, o.sweepDur = d.sweepDur * x;
            continue;
        }
        char* stop = nullptr;
        const float f = strtof(v.c_str(), &stop);
        if (v.empty() || !stop || *stop || !std::isfinite(f) || f < 0)
            return why = "'" + kv + "': a number 0 or more", false;
        if (k == "partWord" || k == "panelWord")
        {
            (k == "partWord" ? o.partWord : o.panelWord) = f != 0;
            continue;
        }
        if (k == "nFlash")
        {
            o.nFlash = static_cast<int>(f);
            continue;
        }
        bool found = false;
        for (const Num& n : kNums)
            if (k == n.name)
                o.*(n.f) = f, found = true;
        if (!found)
            return why = "'" + k + "': not a stand-in number (h2_standin.h StandIn)", false;
    }
    s = o;
    return true;
}

std::wstring PendingWord(const std::vector<std::string>& facts)
{
    std::wstring w;
    for (size_t i = 0; i < facts.size() && facts.size() <= 2; ++i)
    {
        if (i)
            w += L" \x00B7 ";
        for (const char* c = facts[i].c_str(); *c; ++c)
            w += static_cast<wchar_t>(static_cast<unsigned char>(*c));
    }
    return (w.empty() ? w : w + L" ") + L"DATA PENDING";
}

std::wstring PanelWord(int elementKind)
{
    const char* fact = elementKind == kElArch      ? "SHIELD / HULL"
                       : elementKind == kElCard    ? "TARGET"
                       : elementKind == kElList    ? "CONTACTS"
                       : elementKind == kElWeapons ? "WEAPONS"
                       : elementKind == kElPad     ? "SUPPLIES"
                                                   : nullptr;
    return fact ? PendingWord({fact}) : PendingWord({});
}

std::wstring PartWord(const std::vector<std::string>& labels) { return PendingWord(labels); }

float StripHeight(Painter& p, const StandIn& s, float u)
{
    RoleAs vo(p, kRoleStatus);
    float it = 0, ib = 0;
    const float px = s.wordPx * u, cap = p.InkRows(L"H", px, it, ib) ? ib - it : p.Px(px) * 0.7f;
    return cap + 2 * p.StatusReach() + 2 * kSpacing.inset * u;
}

void StandMake(Painter& p, const StandIn& s, const std::vector<UnknownPart>& parts, int elementKind, bool all, bool strip, const StandBox& box,
               float u, Lists& out, int& drawn, std::wstring& word, StandBox& tab)
{
    out.Clear();
    drawn = 0;
    word.clear();
    tab = StandBox();
    Painter q = p.With(out);
    q.Into({box.x0, box.y0, box.x1, box.y1});
    const float px = s.wordPx * u, over = Painter::kStatusOver * u;
    RoleAs vo(q, kRoleStatus);
    float it = 0, ib = 0;
    if (!q.InkRows(L"H", px, it, ib))
        it = 0, ib = q.Px(px) * 0.7f;
    // the tablet: a status word between two lines in the neutral key grey (never the hostile tint), centred on its host
    bool hasTab = false;
    auto tablet = [&](const std::wstring& w, float cx, float cy) {
        const float ww = q.Width(w, px);
        q.Status(cx - ww / 2, cy - (it + ib) / 2, w, px, false, NAN, kFamKeyGrey);
        const float reach = q.StatusReach();
        tab = {cx - ww / 2 - over, cy - (ib - it) / 2 - reach, cx + ww / 2 + over, cy + (ib - it) / 2 + reach}, hasTab = true;
        word = w;
    };
    if (strip) // (its outline and the panel's word: nothing of its layout, which would stand where known panels stand)
    {
        q.HousePanel(box.x0, box.y0, box.x1, box.y1);
        if (s.panelWord)
            tablet(PanelWord(elementKind), (box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2);
        return;
    }
    // the host of the tablet: an all-unknown panel's word on its first named part (a name or a number: its top row);
    // a partly unknown panel's word on its widest part (a name, a number or a bar; never an arc); either gives way to the
    // element's slot when its parts name one
    std::vector<std::string> labels;
    for (const UnknownPart& g : parts)
        if (g.label && g.label[0] && std::find(labels.begin(), labels.end(), g.label) == labels.end())
            labels.push_back(g.label);
    const UnknownPart* host = nullptr;
    for (const UnknownPart& g : parts)
    {
        if (all ? (g.kind == kPartName || g.kind == kPartNumber) && !host : g.kind != kPartArc && (!host || g.x1 - g.x0 > host->x1 - host->x0))
            host = &g;
    }
    std::wstring w;
    if (all ? s.panelWord : s.partWord || s.style == kStandTablet)
        w = all ? std::wstring(PanelWord(elementKind)) : PartWord(labels);
    // the element's own place for the word (UnknownPart::slot*: the arch's, over its crown and clear of its outline), whatever
    // its parts: the whole word, else the short form, else none (fails closed). No smaller type: the word's size is the
    // scheme's smallest role, already on HUD 2's floor at every screen (wordPx; Painter::Px)
    const UnknownPart* slot = nullptr;
    for (const UnknownPart& g : parts)
        if (!slot && g.slotW > 0)
            slot = &g;
    if (!w.empty() && slot)
    {
        if (q.Width(w, px) + 2 * over > slot->slotW)
            w = PendingWord({});
        if (q.Width(w, px) + 2 * over <= slot->slotW)
            tablet(w, slot->slotX, slot->slotY - (ib - it) / 2 - q.StatusReach());
    }
    else if (!w.empty() && host) // (arcs alone and no slot: no word - beside its band it crossed the arch's outline)
    {
        float cx = (host->x0 + host->x1) / 2, cy = (host->y0 + host->y1) / 2, room = host->x1 - host->x0;
        if (all) // (an all-unknown panel: its word across the panel's content, on the host's row)
            cx = (box.x0 + box.x1) / 2, room = box.x1 - box.x0;
        if (q.Width(w, px) + 2 * over > 1.25f * room && !all) // (too wide for its part: the shortest form, no fact named)
            w = PendingWord({});
        if (q.Width(w, px) + 2 * over <= 1.25f * room || all) // (not even that: none - fails closed)
            tablet(w, cx, cy);
    }
    if (s.style == kStandTablet) // (B: the tablet alone)
        return;
    const float lit = s.ghostLit;
    for (const UnknownPart& g : parts)
    {
        const float mix = g.fam == kFamHull ? s.redMix : 0;
        if (g.kind != kPartArc && hasTab && Overlaps(tab, g.x0, g.y0, g.x1, g.y1)) // (the tablet stands in for the part under it)
            continue;
        const float bh = g.y1 - g.y0;
        if (g.kind == kPartArc && g.path.size() < 2)
            continue;
        if (s.style == kStandGhost)
        {
            switch (g.kind)
            {
            case kPartName: // a bar one capital tall from where the word starts, its far end cut at the slant
            {
                const float x1 = g.x0 + std::max(bh, s.nameW * (g.x1 - g.x0)), c = std::min(s.cut * u, (x1 - g.x0) / 2);
                q.Ghost({{g.x0, g.y0}, {x1, g.y0}, {x1 - c, g.y1}, {g.x0, g.y1}}, g.fam, mix, lit, out.v[kLLight]);
                break;
            }
            case kPartNumber: // the same bar, a few digits wide, on the number's right edge
            {
                const float x0 = g.x1 - std::min(g.x1 - g.x0, std::max(bh, s.numDigits * 0.8f * bh)), c = std::min(s.cut * u, (g.x1 - x0) / 2);
                q.Ghost({{x0 + c, g.y0}, {g.x1, g.y0}, {g.x1, g.y1}, {x0, g.y1}}, g.fam, mix, lit, out.v[kLLight]);
                break;
            }
            case kPartBar: // the meter's box as one band of rows: no cell shapes, no beds, no outline (the critic: not the removed draft)
                q.Ghost({{g.x0, g.y0}, {g.x1, g.y0}, {g.x1, g.y1}, {g.x0, g.y1}}, g.fam, mix, lit, out.v[kLLight]);
                break;
            case kPartArc: // one continuous band of rows along the arc (each row a strip at the raster's period across it)
            {
                const float pp = static_cast<float>(std::max(2, q.RowPeriod()));
                const int n = std::max(1, static_cast<int>(g.width / pp));
                const float o = -n * pp / 2;
                for (int k = 0; k < n; ++k)
                    Along(q, g, o + k * pp + (pp - 1) / 2, pp - 1, g.fam, mix, lit, out.v[kLLight]);
                break;
            }
            }
        }
        else if (s.style == kStandSweep) // C: plain end ticks and a hair base line in ice (never the frame's family)
        {
            const float lw = std::max(1.0f, 1.2f * u), hl = std::max(1.0f, 0.7f * u), tk = s.tick * u;
            if (g.kind == kPartArc)
            {
                for (size_t end : {static_cast<size_t>(0), g.path.size() - 1}) // (its two ends; one in the keep-out circle: none)
                    if (!Kept(g, g.path[end]))
                        Across(q, g.path, end, g.width + 2 * tk, lw, kFamIce, 0, 0.9f, out.v[kLLight]);
                Along(q, g, -g.width / 2 - hl / 2, hl, kFamIce, 0, 0.5f, out.v[kLLight]);
            }
            else
            {
                q.Fill({{g.x0, g.y1 - tk}, {g.x0 + lw, g.y1 - tk}, {g.x0 + lw, g.y1}, {g.x0, g.y1}}, kFamIce, 0, 0.9f, out.v[kLLight]);
                q.Fill({{g.x1 - lw, g.y1 - tk}, {g.x1, g.y1 - tk}, {g.x1, g.y1}, {g.x1 - lw, g.y1}}, kFamIce, 0, 0.9f, out.v[kLLight]);
                q.Fill({{g.x0 + lw, g.y1 - hl}, {g.x1 - lw, g.y1 - hl}, {g.x1 - lw, g.y1}, {g.x0 + lw, g.y1}}, kFamIce, 0, 0.5f, out.v[kLLight]);
            }
        }
        ++drawn;
    }
    if (!q.ok)
        p.ok = false, p.why = q.why;
}

bool StandSweep(Painter& p, const StandIn& s, const std::vector<UnknownPart>& parts, const StandBox& tab, float t, float u, Lists& out)
{
    const bool hasTab = tab.x1 > tab.x0 && tab.y1 > tab.y0;
    out.Clear();
    if (s.style != kStandSweep || !(t >= 0) || !(t < s.sweepDur) || !(s.sweepDur > 0))
        return false;
    Painter q = p.With(out);
    const float f = t / s.sweepDur, x = f * f * (3 - 2 * f); // (eased both ends)
    const float sw = std::max(1.0f, s.sweepW * u), trail = 6 * sw, a = s.sweepLit;
    for (const UnknownPart& g : parts)
    {
        if (g.kind != kPartArc && hasTab && Overlaps(tab, g.x0, g.y0, g.x1, g.y1)) // (as StandMake: the tablet stands for it)
            continue;
        if (g.kind == kPartArc)
        {
            if (g.path.size() < 2)
                continue;
            const size_t mid = g.path.size() / 2;
            for (size_t to : {static_cast<size_t>(0), g.path.size() - 1}) // (both halves from the middle out)
            {
                P at;
                const size_t i = AlongAt(g.path, mid, to, x, at);
                const P n = NormalAt(g.path, i), h{n.x * g.width / 2, n.y * g.width / 2};
                const P tg = to < mid ? P{-n.y, n.x} : P{n.y, -n.x}; // (along, outward)
                const P back{at.x - tg.x * trail, at.y - tg.y * trail}, front{at.x + tg.x * sw, at.y + tg.y * sw};
                if (Kept(g, at) || Kept(g, {at.x - h.x, at.y - h.y}) || Kept(g, {at.x + h.x, at.y + h.y}) || Kept(g, back))
                    continue; // (in the keep-out circle: this frame's bar not drawn)
                q.Glint(back, at, front, h, kFamIce, a, out.v[kLLight]); // (its light rising along the trail and out to 0 past it, 0 at both sides)
            }
            continue;
        }
        const float X = g.x0 + x * (g.x1 - g.x0), y0 = g.y0 - 2 * u, y1 = g.y1 + 2 * u, ym = (y0 + y1) / 2;
        q.Glint({X - trail, ym}, {X, ym}, {X + sw, ym}, {0, (y1 - y0) / 2}, kFamIce, a, out.v[kLLight]); // (the house's ice: no colour of its own)
    }
    if (!q.ok)
        p.ok = false, p.why = q.why;
    return true;
}
} // namespace h2
