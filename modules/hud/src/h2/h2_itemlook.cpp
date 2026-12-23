// The items' pictures (h2_itemlook.h): their look file's fields by the one reader (h2_lookfile.h), their tiles and their drawing.
#include "h2_itemlook.h"

#include "game/itemicon.h"
#include "h2_lookfile.h"
#include "h2_shipcard.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace h2
{
namespace
{
namespace lf = lookfile;
constexpr float kShare = 0.16f; // (a line or an edge: a sixth of the picture's side at most)
constexpr lf::Field<ItemLook> kSets[] = {
    lf::Above<&ItemLook::pic, &ItemPic::ramp>("ramp", "", 0, 2),
    lf::Number<&ItemLook::pic, &ItemPic::line>("line", "", 0, kShare),
    lf::Number<&ItemLook::pic, &ItemPic::key>("key", "", 0, kShare),
    lf::Number<&ItemLook::pic, &ItemPic::least>("least", "px", 0, 4),
    lf::Number<&ItemLook::pic, &ItemPic::white>("white", "", 0, 1),
    lf::Number<&ItemLook::pic, &ItemPic::glowU>("glow_u", "u", 0, lf::kThick),
    lf::Number<&ItemLook::pic, &ItemPic::glow>("glow", "", 0, 2),
};
bool ReadSet(ItemLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<ItemLook> kLookRows[] = {{"set", "set <key> <field> <value>", 4, 4, 3, ReadSet}};
} // namespace

bool ReadLook(const std::string& text, const std::string& key, ItemLook& out, std::string& why, Drafts drafts)
{
    ItemLook k;
    if (!lf::Read(text, key, kLookRows, k, why, drafts))
        return false;
    if (!(k.pic.ramp > 0))
        return why = "the look " + k.key + " sets no ramp", false; // (0 is an ItemPic no file has filled)
    out = k;
    return true;
}

// ---- a picture's tile: the picture itself `n` texels a side, in the middle of `m`; round it the line, `line` texels wide, the
// dark edge outside that, `key`, and one texel of nothing: within the room the reader left round the picture (itemicon.h), of
// which `cut` each way is left out
namespace
{
struct ItemCut
{
    int n = 0, m = 0, cut = 0, line = 0, key = 0;
    float ramp = 0;
    uint64_t form = 0;
};
bool CutOf(const Picture* pic, float size, const ItemPic& look, ItemCut& c)
{
    constexpr int kMost = Atlas::kW / 2 - 2; // (it and what lies under it side by side: PlacePic below)
    static_assert(itemicon::kMostWhole <= kMost && kShipCardMost + 20 <= kMost, "the largest item's, the largest ship's picture fits the texture's width");
    if (!pic || pic->n <= 0 || pic->n > kMost ||!(pic->lit > 0 && pic->lit <= 1) || pic->argb.size() != static_cast<size_t>(pic->n) * pic->n)
        return false;
    if (!(std::isfinite(look.ramp) && look.ramp > 0 && std::isfinite(look.line) && std::isfinite(look.key) && std::isfinite(look.least) && std::isfinite(size) && size > 0))
        return false;
    c.n = static_cast<int>(lroundf(pic->lit * static_cast<float>(pic->n)));
    const int left = (pic->n - c.n) / 2;
    if (c.n <= 0 || left <= 0)
        return false;
    c.line = std::min(std::max(0, static_cast<int>(lroundf(std::max(look.line, look.least / size) * static_cast<float>(c.n)))), left - 1);
    c.key = std::min(std::max(0, static_cast<int>(lroundf(look.key * static_cast<float>(c.n)))), left - 1 - c.line);
    const int room = c.line + c.key + 1;
    c.m = c.n + 2 * room, c.cut = left - room, c.ramp = pic->asIs ? 1 : look.ramp;
    uint32_t ramp = 0;
    memcpy(&ramp, &c.ramp, sizeof ramp);
    c.form = 14695981039346656037ull;
    for (const uint64_t v : {pic->key, static_cast<uint64_t>(ramp), static_cast<uint64_t>(c.line), static_cast<uint64_t>(c.key)})
        c.form = (c.form ^ v) * 1099511628211ull;
    return true;
}
// (`px`: the picture's texels, `side` a row)
void MakeTile(const std::vector<uint32_t>& px, int side, const ItemCut& c, ItemTile& t)
{
    const size_t all = static_cast<size_t>(c.m) * c.m;
    float lift[256] = {}; // (by a texel's brightest channel: what makes it that ^ ramp)
    for (int v = 1; v < 256; ++v)
        lift[v] = std::pow(v / 255.0f, c.ramp) / (v / 255.0f);
    std::vector<float> opaque(all); // (0..255)
    t.m = c.m, t.form = c.form, t.own.resize(all), t.under.resize(all);
    for (int y = 0; y < c.m; ++y)
        for (int x = 0; x < c.m; ++x)
        {
            const uint32_t p = px[static_cast<size_t>(y + c.cut) * side + x + c.cut], r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
            const float k = lift[std::max(r, std::max(g, b))];
            const auto up = [k](uint32_t v) { return static_cast<uint32_t>(std::min(255.0f, static_cast<float>(v) * k) + 0.5f); };
            const size_t i = static_cast<size_t>(y) * c.m + x;
            t.own[i] = (p & 0xFF000000u) | up(r) << 16 | up(g) << 8 | up(b), opaque[i] = static_cast<float>(p >> 24);
        }
    // (under it the line white, the edge black, each as opaque as the texel it lies round)
    DiscSpread d;
    d.Run(opaque.data(), c.m, c.m, 0, c.line + c.key, c.m, c.m);
    for (size_t i = 0; i < all; ++i)
        t.under[i] = static_cast<uint32_t>(d.most[i] + 0.5f) << 24;
    d.Run(opaque.data(), c.m, c.m, 0, c.line, c.m, c.m);
    for (size_t i = 0; i < all; ++i)
        t.under[i] |= static_cast<uint32_t>(d.most[i] + 0.5f) * 0x010101u;
}
} // namespace

struct Atlas::TileAsked
{
    int id = 0;
    uint64_t form = 0;
    std::vector<uint32_t> px; // (a copy: the host may let its picture go meanwhile)
    ItemTile tile;
    std::atomic<bool> done{false}; // set last: until then only the worker touches the rest
};

void Atlas::ItemsBack()
{
    for (size_t i = 0; i < tilesAsked_.size();)
    {
        if (!tilesAsked_[i]->done)
        {
            ++i;
            continue;
        }
        ItemTile t = std::move(tilesAsked_[i]->tile);
        t.id = tilesAsked_[i]->id;
        tilesAsked_.erase(tilesAsked_.begin() + static_cast<std::ptrdiff_t>(i));
        auto made = std::find_if(tilesMade_.begin(), tilesMade_.end(), [&](const std::pair<int, int>& k) { return k.first == t.id; });
        if (made == tilesMade_.end())
            made = tilesMade_.insert(made, {t.id, 0});
        ++made->second, t.asked = false, tiles_.push_back(std::move(t));
    }
}

int Atlas::ItemsMade(int id) const
{
    for (const auto& k : tilesMade_)
        if (k.first == id)
            return k.second;
    return 0;
}

bool Atlas::ItemUv(int id, const Picture* pic, float size, const ItemPic& look, float uv[4], float under[4], float& grow)
{
    ItemCut c;
    if (!CutOf(pic, size, look, c))
        return false;
    grow = static_cast<float>(c.m) / static_cast<float>(c.n);
    for (const Pic& p : pics_)
        if (p.id == id && p.form == c.form)
            return PairUv(p, uv, under), true;
    const auto same = [&](const ItemTile& t) { return t.id == id && t.form == c.form; };
    auto tile = std::find_if(tiles_.begin(), tiles_.end(), same);
    if (tile == tiles_.end() && later)
    {
        if (std::any_of(tilesAsked_.begin(), tilesAsked_.end(), [&](const std::shared_ptr<TileAsked>& a) { return a->id == id && a->form == c.form; }))
            return false;
        auto a = std::make_shared<TileAsked>();
        a->px = pic->argb, a->id = id, a->form = c.form;
        if (later([a, c, side = pic->n] { MakeTile(a->px, side, c, a->tile), a->done = true; }))
            tilesAsked_.push_back(std::move(a));
        return false; // (a worker that takes none: no picture, never made here)
    }
    if (tile == tiles_.end())
    {
        ItemTile t;
        t.id = id, MakeTile(pic->argb, pic->n, c, t);
        tile = tiles_.insert(tiles_.end(), std::move(t));
    }
    tile->asked = true;
    int x = 0, y = 0;
    const int m = tile->m;
    if (!PlacePic(id, 2 * (m + 2), m + 2, x, y))
        return false;
    for (int row = 0; row < m; ++row)
    {
        uint32_t* to = &argb_[static_cast<size_t>(y + 1 + row) * kW + x + 1];
        std::copy_n(tile->own.begin() + static_cast<std::ptrdiff_t>(row) * m, m, to);
        std::copy_n(tile->under.begin() + static_cast<std::ptrdiff_t>(row) * m, m, to + m + 2);
    }
    pics_.push_back({id, x, y, m, c.form});
    Wrote(x, y, x + 2 * (m + 2), y + m + 2);
    return PairUv(pics_.back(), uv, under), true;
}

bool Painter::ReadyItem(int id, const Picture* pic, float size)
{
    float uv[4], under[4], grow = 1;
    return at_.ItemUv(id, pic, size, k_.item, uv, under, grow);
}

bool Painter::Item(int id, const Picture* pic, float cx, float cy, float size, int fam)
{
    const ItemPic& f = k_.item;
    float uv[4], under[4], grow = 1;
    if (!at_.ItemUv(id, pic, size, f, uv, under, grow))
        return false;
    const float h = size / 2, g = grow * h;
    if (f.glow > 0)
        SoftBox(cx - 0.4f * h, cy - 0.4f * h, cx + 0.4f * h, cy + 0.4f * h, f.glowU * u_, GlowFam(), kGlow.pic * f.glow * k_.wordGlow,
                o_.v[kLGlow]);
    const P q[4] = {{cx - g, cy - g}, {cx + g, cy - g}, {cx + g, cy + g}, {cx - g, cy + g}};
    const uint32_t line = Argb(Mix(Col(fam, cx), k_.white, f.white * k_.glyMix), 1);
    const uint32_t cu[4] = {line, line, line, line}, ci[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
    const float uvU[8] = {under[0], under[1], under[2], under[1], under[2], under[3], under[0], under[3]};
    const float uvI[8] = {uv[0], uv[1], uv[2], uv[1], uv[2], uv[3], uv[0], uv[3]};
    Quad(o_.v[kLStroke], q, cu, uvU);
    Quad(o_.v[kLWords], q, ci, uvI);
    return true;
}
bool Painter::ItemFoot(int id, const Picture* pic, float cx, float cy, float size, float y0, float y1, float dark)
{
    const ItemPic& f = k_.item;
    float uv[4], under[4], grow = 1;
    if (!at_.ItemUv(id, pic, size, f, uv, under, grow))
        return false;
    const float g = grow * size / 2, top = cy - g, foot = cy + g;
    // (the picture in bands: whole over y0, shading between y0 and y1, `dark` under y1 - each band's uv the picture's at its edges)
    const float d = std::min(1.0f, std::max(0.0f, dark));
    auto ink = [&](float y) {
        const float s = y <= y0 ? 1.0f : y >= y1 ? d : 1.0f + (d - 1.0f) * (y - y0) / std::max(1e-3f, y1 - y0);
        const uint32_t v = static_cast<uint32_t>(std::lround(255 * s));
        return 0xFF000000u | v << 16 | v << 8 | v;
    };
    float cuts[4] = {top, std::min(std::max(y0, top), foot), std::min(std::max(y1, top), foot), foot};
    for (int i = 0; i < 3; ++i)
    {
        const float a = cuts[i], b = cuts[i + 1];
        if (!(b > a))
            continue;
        const float va = uv[1] + (uv[3] - uv[1]) * (a - top) / (foot - top), vb = uv[1] + (uv[3] - uv[1]) * (b - top) / (foot - top);
        const P band[4] = {{cx - g, a}, {cx + g, a}, {cx + g, b}, {cx - g, b}};
        const uint32_t ca = ink(a), cb = ink(b), ci[4] = {ca, ca, cb, cb};
        const float uvI[8] = {uv[0], va, uv[2], va, uv[2], vb, uv[0], vb};
        Quad(o_.v[kLWords], band, ci, uvI);
    }
    return true;
}
} // namespace h2
