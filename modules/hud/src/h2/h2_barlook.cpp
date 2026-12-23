// What a bar wears: the picture of the equipment of the ship it shows (h2_barlook.h)
#include "h2_barlook.h"
#include "../reticle_geometry.h"
#include "h2_arch12.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace h2
{
namespace
{
constexpr const char* kBandNames[2] = {"shield", "hull"};
} // namespace

std::vector<std::pair<int, uint32_t>> BarLooksAsked(const Model& m)
{
    std::vector<std::pair<int, uint32_t>> out;
    auto ask = [&](int band, const Fact<float>& value, const Fact<uint32_t>& arch) {
        if (!value.Has() || !arch.Has() || !arch.v)
            return;
        const std::pair<int, uint32_t> k{band, arch.v};
        if (std::find(out.begin(), out.end(), k) == out.end())
            out.push_back(k);
    };
    ask(0, m.target.shield, m.target.shieldKey), ask(1, m.target.hull, m.target.hullKey);
    EachRow(m, [&](const Contact& c) { ask(0, c.shield, c.shieldKey), ask(1, c.hull, c.arch); });
    ask(1, m.edges.nn.protect, m.edges.nn.protectArch);
    return out;
}

std::shared_ptr<const PatternIn> BarLookFrom(const reticlelook::Look* look, int band, const std::string& why)
{
    auto p = std::make_shared<PatternIn>();
    if (look)
        patterndetail::Band(*look, band ? look->hull : look->shield, *p);
    else
        p->why = why.empty() ? "no look handed" : why;
    if (!p->ok && !p->fallback)
        p->fallback = band ? reticlelook::kPlainHull : reticlelook::kPlainShield;
    return p;
}

std::string BarLooksText(const BarLooks& looks)
{
    std::string s;
    char b[300];
    for (const BarLooks::One& o : looks.all)
    {
        if (!o.look)
            snprintf(b, sizeof b, "bar %s %08X: being read\n", kBandNames[o.band ? 1 : 0], o.arch);
        else if (!o.look->ok)
            snprintf(b, sizeof b, "bar %s %08X: FALLBACK %s (%s%s%s)\n", kBandNames[o.band ? 1 : 0], o.arch, o.look->fallback, o.item.c_str(),
                     o.item.empty() ? "" : ": ", o.look->why.c_str());
        else
            snprintf(b, sizeof b, "bar %s %08X: %s %s, picture %s\n", kBandNames[o.band ? 1 : 0], o.arch, o.item.c_str(), o.look->effect.c_str(),
                     o.look->tile.tex.c_str());
        s += b;
    }
    return s;
}

uint64_t BarKey(const FrameIn& in, int band, const Fact<uint32_t>& arch)
{
    if (!in.barLooks || !arch.Has())
        return 0;
    if (!arch.v) // (none named: BarPattern's own words for it, not those of one nobody asked for)
        return 3;
    const BarLooks::One* o = in.barLooks->Of(band, arch.v);
    if (!o)
        return 4;
    if (!o->look)
        return 1;
    return o->look->ok ? Hash().Bytes(o->look->tile.key.data(), o->look->tile.key.size()).I(o->look->tile.w).I(o->look->tile.h).h : 2;
}

void BarKeys(const Model& m, const Row& row, const FrameIn& in, Hash& kept, Hash& live)
{
    auto k = [&](Hash& h, int band, const Fact<float>& value, const Fact<uint32_t>& arch) {
        h.I(value.Has() ? static_cast<int64_t>(BarKey(in, band, arch)) : 0);
    };
    if (row.kind == kElCard)
        k(kept, 0, m.target.shield, m.target.shieldKey), k(kept, 1, m.target.hull, m.target.hullKey);
    if (row.kind == kElList)
        EachRow(m, [&](const Contact& c) { k(live, 0, c.shield, c.shieldKey), k(live, 1, c.hull, c.arch); });
    if (row.kind == kElEdges && strcmp(row.id, "nn") == 0)
        k(kept, 1, m.edges.nn.protect, m.edges.nn.protectArch);
}

archdress::Motif MotifOfBand(const Ctx& c, int band, const archdress::Row* dr, const std::string& tex)
{
    return c.in.patternMotif[band] ? *c.in.patternMotif[band] : BandMotif(band, dr, tex);
}
float LitAlpha(const archdress::Motif& m) { return std::max(0.0f, std::min(1.0f, m.alpha)); }
float AreaOf(const std::vector<P>& o)
{
    float a = 0;
    for (size_t i = 0; i < o.size(); ++i)
        a += o[i].x * o[(i + 1) % o.size()].y - o[(i + 1) % o.size()].x * o[i].y;
    return fabsf(a) / 2;
}

bool CellTile(Ctx& c, const PatternIn& look, const archdress::Motif& m, const std::vector<float>& mk, int w, int h, float area, const CellAt* cell,
              CellPattern& out, std::string& drawn)
{
    const float scale = c.H / 1080, inset = std::max(1.0f, scale);
    Hash k;
    k.I(w).I(h).F(scale).F(inset).F(roundf(area)).Bytes(look.tile.key.data(), look.tile.key.size()).I(look.tile.w).I(look.tile.h);
    k.Bytes(mk.data(), mk.size() * sizeof(float));
    if (cell)
        k.I(-7).F(cell->len).F(cell->lean);
    Atlas& at = c.p.AtlasOf();
    out.tile = k.h, out.turn = w;
    if (at.PatternUv(k.h, out.uv, out.knock))
        return true;
    // (the house's raster in the one tile every cell shares: along the tile's own axes - across the cell and along the band -
    // not upright on the screen)
    std::vector<Atlas::PatternFace> face(1);
    face[0].cov = PatternTile(look.tile, m, w, h, inset, scale, drawn, cell);
    patterndetail::HoldCover(face[0].cov, area);
    face[0].dark = PatternRaster(m, w, h, scale, 1.0f, 0.0f);
    const std::vector<float> lift = PatternRaster(m, w, h, scale, 1.0f, 0.0f, true); // (the dots' light in the copy)
    for (size_t j = 0; j < lift.size() && lift.size() == face[0].cov.size(); ++j)
        face[0].cov[j] = 1 - (1 - face[0].cov[j]) * (1 - lift[j]);
    if (!face[0].dark.empty() || !lift.empty())
        drawn += ", its raster along the cell";
    return at.PatternPlace(k.h, w, h, face, 0, m.clear, w, out.uv, out.knock);
}

std::string CellInk(const PatternIn& look, const archdress::Motif& m, const std::string& name, int w, int h, const std::string& drawn, CellPattern& out)
{
    const uint32_t col = OwnColour(look.tile.rgb);
    const float al = LitAlpha(m);
    out.lit = Argb(col, al), out.unlit = Argb(col, al * std::max(0.0f, std::min(1.0f, m.unlit)));
    out.knockOut = m.clear > 0 || (m.raster > 0 && m.rasterDark > 0), out.over = true;
    char b[260];
    snprintf(b, sizeof b, " pattern %s, tone #%06X, its picture's own #%06X as #%06X, %d x %d px, alpha %.2f, unlit %.2f, clear %.2f", look.tile.tex.c_str(), look.tone,
             look.tile.rgb, col, w, h, al, m.unlit, m.clear);
    return name + b + " (" + drawn + ")";
}

bool BarPattern(Ctx& c, int band, const Fact<uint32_t>& arch, const std::vector<P>& cell, const std::string& whose, CellPattern& out)
{
    if (!c.in.barLooks) // (as the arch's: said by it)
        return false;
    const std::string name = whose + "'s " + kBandNames[band ? 1 : 0];
    // (its line in the report, the last one said: a slot made again says it again)
    for (std::vector<std::string>* at : {&c.e.drew, &c.e.pending})
        at->erase(std::remove_if(at->begin(), at->end(), [&](const std::string& s) { return s.rfind(name + " bar", 0) == 0; }), at->end());
    auto plain = [&](const std::string& why) { return c.e.pending.push_back(name + " bar: FALLBACK plain (" + why + ")"), false; };
    if (!arch.Has() || !arch.v)
        return plain(band ? "the game names no archetype of it" : "the game names no shield generator of it");
    const BarLooks::One* o = c.in.barLooks->Of(band, arch.v);
    if (!o)
        return plain(kBarLost + std::string("never asked for"));
    if (!o->look)
        return plain("its equipment's picture is being read");
    const PatternIn& look = *o->look;
    if (!look.ok)
        return plain((o->item.empty() ? "" : o->item + ": ") + look.why);
    std::string why;
    if (!LayStraight(c, band, look, cell, name + " bar's", out, why))
        return plain(kBarLost + look.tile.tex + ", " + why); // (it has one, and stands without)
    return true;
}

// a resolved picture laid in a straight bar's cells as the arch lays its band `band`'s (its motif, its pitch for that band's
// height): the bars' and the energy bar's one way
bool LayStraight(Ctx& c, int band, const PatternIn& look, const std::vector<P>& cell, const std::string& name, CellPattern& out, std::string& why)
{
    if (cell.size() != 4)
        return why = "no cells", false;
    const float x0 = std::min(cell[0].x, cell[3].x), x1 = std::max(cell[1].x, cell[2].x), high = cell[3].y - cell[0].y, slant = cell[0].x - cell[3].x;
    const int w = static_cast<int>(ceilf(x1 - x0 - 1e-3f)), h = static_cast<int>(ceilf(high - 1e-3f));
    if (w < 3 || h < 2 || w > 512 || h > 512)
        return why = "its cells " + std::to_string(w) + " x " + std::to_string(h) + " px", false;
    archdress::Motif m = MotifOfBand(c, band, c.in.dress ? c.in.dress->RowOf(band) : nullptr, look.tile.tex);
    // (a picture laid by its pitch, not by its cell - a smoke -: the pitch is set for the arch's own band, reticle_geometry.h's, so a
    // lower cell shows as much of it)
    m.pitchPx *= std::min(1.0f, high / ((band ? reticleview::kHullW : reticleview::kShieldW) * reticleview::kThick * c.H));
    CellAt at;
    at.len = static_cast<float>(w) - fabsf(slant), at.mid = at.half = h / 2.0f, at.r0 = static_cast<float>(h), at.lean = slant / high, at.pivotR = h / 2.0f;
    std::string drawn = "kept";
    if (!CellTile(c, look, m, PatternMotifKey(m), w, h, AreaOf(cell), &at, out, drawn))
        return why = "no room in the atlas", false;
    // (a texel a pixel: the tile's first and last texels' centres w - 1 and h - 1 apart)
    out.straight = true, out.len = static_cast<float>(w - 1), out.rIn = 0, out.rOut = static_cast<float>(h - 1);
    c.e.drew.push_back(CellInk(look, m, name, w, h, drawn, out));
    return true;
}

bool ShotPattern(Ctx& c, const ShotLook* shot, const std::string& gun, const std::vector<P>& cell, CellPattern& out)
{
    const std::string name = "the energy bar";
    for (std::vector<std::string>* at : {&c.e.drew, &c.e.pending})
        at->erase(std::remove_if(at->begin(), at->end(), [&](const std::string& s) { return s.rfind(name + "'s", 0) == 0; }), at->end());
    auto plain = [&](const std::string& why) { return c.e.pending.push_back(name + "'s pattern: FALLBACK plain in POWER's stand-in (" + why + ")"), false; };
    if (!c.in.patterns)
        return plain("no patterns handed");
    if (!shot)
        return plain(gun.empty() ? std::string("no gun mounted") : gun + ": not among the looks resolved");
    if (!shot->look || !shot->look->ok)
        return plain(gun + ": " + (shot->why.empty() ? std::string("no picture") : shot->why));
    std::string why;
    if (!LayStraight(c, kPatShield, *shot->look, cell, name + "'s pattern, " + gun + "'s shot,", out, why))
        return plain(kBarLost + shot->look->tile.tex + ", " + why);
    return true;
}
} // namespace h2
