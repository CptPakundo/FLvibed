// FLvibed design bench - the draw kit's list back end (kitlist.h).
#include "kitlist.h"

#include "game/flhash.h"
#include "game/flicons_decode.h"
#include "game/fontraster.h"
#include "game/gamefont.h"

namespace kitlist
{
static Source g_source = Source::Synthetic;
static Inputs g_in;
static bool g_gameFont = false;
static std::vector<std::unique_ptr<Texture>> g_textures;
static std::vector<Pass> g_passes;
static Texture* g_icons[2] = {}; // big, small
static int g_device = 0;

Source Current() { return g_source; }
Inputs& In() { return g_in; }
void* Device() { return &g_device; }
const std::vector<std::unique_ptr<Texture>>& Textures() { return g_textures; }
std::vector<Pass> Take() { return std::move(g_passes); }
size_t DropLetGoPixels()
{
    size_t freed = 0;
    for (const auto& t : g_textures)
        if (t->font && t->fonts <= 0 && !t->argb.empty())
        {
            freed += t->argb.size() * sizeof(u32);
            std::vector<u32>().swap(t->argb);
        }
    return freed;
}

static std::string Hex4(wchar_t c)
{
    char b[16];
    snprintf(b, sizeof b, "U+%04X", static_cast<unsigned>(c));
    return b;
}

// A set's name from what makes it: the face (letters and digits), px and weight; a later set of the same three (the kit
// rebuilds a set when a character is added) gets .2, .3, ... so a name always means one texture.
static std::string SetName(const std::wstring& face, int px, int weight)
{
    const std::string b = fldl::SetName(face, px, weight);
    int same = 0;
    for (const auto& t : g_textures)
        if (t->font && (t->set == b || t->set.rfind(std::string(b) + ".", 0) == 0))
            ++same;
    if (!same)
        return b;
    return std::string(b) + "." + std::to_string(same + 1);
}

// ---------------------------------------------------------------- the synthetic source
// Block glyphs: every character a solid box the width of its advance and the height of the line (so text reads as bars
// and a probe anywhere inside a run's box lands on ink), a space none; packed in rows after the 4 x 4 white block as
// fontraster packs (6 texels in, 2 between boxes, the first shelf at row 1, later shelves at column 1). No font file, no real
// metric.
static bool SynthRaster(render::Raster& out, int px, const std::wstring& chars)
{
    const int adv = std::max(1, static_cast<int>(px * 0.55f + 0.5f)), line = std::max(1, static_cast<int>(px * 1.2f + 0.5f));
    out.metrics = true;
    out.ascent = static_cast<int>(px * 0.95f + 0.5f), out.lineHeight = line;
    std::wstring cs;
    for (wchar_t c : chars + L"?")
        if (cs.find(c) == std::wstring::npos)
            cs += c;
    const int texW = px > 100 ? 4096 : px > 40 ? 2048 : 1024;
    int x = 6, y = 1, rowH = 4;
    struct At
    {
        wchar_t c;
        int x, y, w, h;
    };
    std::vector<At> at;
    for (wchar_t c : cs)
    {
        const int w = c == L' ' ? 0 : adv, h = c == L' ' ? 0 : line;
        if (x + w + 2 > texW)
            x = 1, y += rowH + 2, rowH = 0;
        at.push_back({c, x, y, w, h});
        x += w + 2;
        rowH = std::max(rowH, h);
    }
    int texH = 64;
    while (texH < y + rowH + 2)
        texH *= 2;
    if (texH > 4096)
        return false;
    out.texW = texW, out.texH = texH;
    out.coverage.assign(static_cast<size_t>(texW) * texH, 0);
    for (const At& a : at)
    {
        render::RasterGlyph r;
        r.c = a.c, r.x = a.x, r.y = a.y;
        r.g.w = a.w, r.g.h = a.h, r.g.ox = 0, r.g.oy = 0, r.g.advance = adv;
        r.g.u0 = a.x / static_cast<float>(texW), r.g.v0 = a.y / static_cast<float>(texH);
        r.g.u1 = (a.x + a.w) / static_cast<float>(texW), r.g.v1 = (a.y + a.h) / static_cast<float>(texH);
        for (int yy = 0; yy < a.h; ++yy)
            memset(&out.coverage[static_cast<size_t>(a.y + yy) * texW + a.x], 255, static_cast<size_t>(a.w));
        out.glyphs.push_back(r);
    }
    return true;
}

// Disc icons: every cell an opaque white disc (radius 0.45 of the cell) on transparent, in the layout of
// flicons_decode's atlases (icon i at cell (i % kCols, i / kCols)).
static void SynthIcons(int cell, std::vector<u32>& px)
{
    const int w = flicons::kCols * cell, h = flicons::kRows * cell;
    px.assign(static_cast<size_t>(w) * h, 0);
    const float r = cell * 0.45f;
    for (int i = 0; i < flicons::Count; ++i)
    {
        const int cx = (i % flicons::kCols) * cell, cy = (i / flicons::kCols) * cell;
        for (int yy = 0; yy < cell; ++yy)
            for (int xx = 0; xx < cell; ++xx)
            {
                const float dx = xx + 0.5f - cell * 0.5f, dy = yy + 0.5f - cell * 0.5f;
                if (dx * dx + dy * dy <= r * r)
                    px[static_cast<size_t>(cy + yy) * w + cx + xx] = 0xFFFFFFFF;
            }
    }
}

static void MakeIcons(const std::vector<u32>& bigPx, const std::vector<u32>& smallPx)
{
    for (int k = 0; k < 2; ++k)
    {
        const int cell = k ? flicons::kSmall : flicons::kBig;
        auto t = std::make_unique<Texture>();
        fldl::IconAtlas(cell, *t);
        t->argb = k ? smallPx : bigPx;
        g_icons[k] = t.get();
        g_textures.push_back(std::move(t));
    }
}

// ---------------------------------------------------------------- the looks, from the install's own files
// The install's files by their path under its folder (reticle_look.h Files), read whole.
struct InstallFiles : reticlelook::Files
{
    std::wstring root; // the install's folder, ending in a backslash
    bool Read(const std::string& installPath, std::vector<uint8_t>& out) const override
    {
        const int n = MultiByteToWideChar(CP_ACP, 0, installPath.c_str(), -1, nullptr, 0);
        if (n <= 1 || root.empty())
            return false;
        std::wstring p(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_ACP, 0, installPath.c_str(), -1, &p[0], n);
        p.resize(static_cast<size_t>(n - 1));
        const HANDLE h = CreateFileW((root + p).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER size{};
        bool ok = GetFileSizeEx(h, &size) && size.QuadPart >= 0 && size.QuadPart < (1ll << 30);
        if (ok)
        {
            out.resize(static_cast<size_t>(size.QuadPart));
            DWORD got = 0;
            ok = out.empty() || (ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size());
        }
        CloseHandle(h);
        return ok;
    }
};
struct Resolved
{
    reticlelook::Key key;
    std::unique_ptr<reticlelook::Look> look;
    std::vector<const Texture*> pictures; // per Look::tiles entry (null: a picture with no pixels)
};
struct Looks
{
    bool read = false, ok = false;
    InstallFiles files;
    reticlelook::Data data;
    reticlelook::Cache cache;
    std::vector<Resolved> resolved;
    std::vector<std::unique_ptr<reticlelook::Look>> bands; // (BandsFor)
    bool Tables(std::string& why) // (the install's tables read once)
    {
        if (!read)
            read = true, ok = reticlelook::ReadData(files, reticlelook::Inputs(), data);
        if (!ok)
            why = std::string("the install's tables do not read (") + reticlelook::WhyName(data.why) + (data.detail.empty() ? std::string() : ": " + data.detail) + ")";
        return ok;
    }
};
static std::unique_ptr<Looks> g_looks;
const reticlelook::Files* Files() { return g_source == Source::Install && g_looks ? &g_looks->files : nullptr; }

const reticlelook::Look* LookFor(const reticlelook::Key& key, std::string& why)
{
    if (g_source != Source::Install || !g_looks)
        return why = "the synthetic source holds no game data: no looks", nullptr;
    Looks& L = *g_looks;
    for (const Resolved& r : L.resolved)
        if (r.key == key)
            return r.look.get();
    if (!L.Tables(why))
        return nullptr;
    Resolved r;
    r.key = key;
    r.look = std::make_unique<reticlelook::Look>(reticlelook::Resolve(L.data, L.files, key, alefx::Rules(), L.cache));
    for (const reticlelook::Tile& t : r.look->tiles)
    {
        if (t.w <= 0 || t.h <= 0 || t.argb.size() != static_cast<size_t>(t.w) * t.h)
        {
            r.pictures.push_back(nullptr);
            continue;
        }
        auto tex = std::make_unique<Texture>();
        fldl::PictureTexture(t.key, t.w, t.h, reticlelook::TilePrint(t), *tex);
        const Texture* same = nullptr; // (a picture another look holds too: one texture)
        for (const auto& k : g_textures)
            if (k->picture && k->set == tex->set && k->print == tex->print && k->w == tex->w && k->h == tex->h)
                same = k.get();
        if (same)
        {
            r.pictures.push_back(same);
            continue;
        }
        tex->argb.assign(t.argb.begin(), t.argb.end());
        r.pictures.push_back(tex.get());
        g_textures.push_back(std::move(tex));
    }
    L.resolved.push_back(std::move(r));
    return L.resolved.back().look.get();
}

const reticlelook::Look* BandsFor(uint32_t shield, uint32_t hull, std::string& why)
{
    if (g_source != Source::Install || !g_looks)
        return why = "the synthetic source holds no game data: no looks", nullptr;
    reticlelook::Key key;
    key.shield = shield, key.ship = hull;
    for (const auto& l : g_looks->bands)
        if (l->key == key)
            return l.get();
    if (!g_looks->Tables(why))
        return nullptr;
    g_looks->bands.push_back(std::make_unique<reticlelook::Look>(reticlelook::ResolveBands(g_looks->data, g_looks->files, key, g_looks->cache)));
    return g_looks->bands.back().get();
}

const Texture* PictureOf(const reticlelook::Look& look, int tile)
{
    if (!g_looks || tile < 0)
        return nullptr;
    for (const Resolved& r : g_looks->resolved)
        if (r.look.get() == &look)
            return tile < static_cast<int>(r.pictures.size()) ? r.pictures[static_cast<size_t>(tile)] : nullptr;
    return nullptr;
}

const std::vector<LookName>& LookNames()
{
    // (build\package\centre_rnd\phase2\holo_rnd\personas_r2\houses\README.md section 3: HD Edition 0.7.1's five shield
    // effects by shield class, read by build\looks\flreticlelooks.exe; docs\data\hit_effects.md)
    static const std::vector<LookName> k = {
        {"A", "gf_li_shield01", "shield classes 1-2"}, {"B", "gf_br_shield01", "shield classes 3-4"},
        {"C", "gf_ku_shield01", "shield classes 5-6 and the Order's"}, {"D", "gf_rh_shield01", "shield classes 7-8"},
        {"E", "gf_pi_shield01", "shield classes 9-10"}};
    return k;
}

namespace
{
std::string Lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string BandSaid(const char* name, const reticlelook::Band& b)
{
    if (!b.ok)
        return std::string(name) + " " + (b.item.empty() ? "" : b.item + ": ") + (b.fallback ? b.fallback : "plain") + " (" +
               reticlelook::WhyName(b.why) + (b.detail.empty() ? "" : ": " + b.detail) + ")";
    char tone[16];
    snprintf(tone, sizeof tone, "#%06X", b.tone & 0xFFFFFFu);
    std::string pic = "no pattern picture";
    if (b.look >= 0 && b.look < static_cast<int>(b.tiers.size()) && b.pattern >= 0 &&
        b.pattern < static_cast<int>(b.tiers[static_cast<size_t>(b.look)].fx.layers.size()))
        pic = "pattern " + b.tiers[static_cast<size_t>(b.look)].fx.layers[static_cast<size_t>(b.pattern)].tex;
    return std::string(name) + " " + b.item + ": " + b.tiers[static_cast<size_t>(b.look)].fx.nick + ", tone " + tone + ", " + pic;
}
} // namespace

int TileInto(reticlelook::Look& look, const std::string& lib, const std::string& tex, std::string& why)
{
    if (g_source != Source::Install || !g_looks)
        return why = "the synthetic source holds no game data", -1;
    return reticlelook::TileFrom(g_looks->files, lib, tex, g_looks->cache, look, why);
}

bool MotifPictures(std::vector<MotifPicture>& out, std::string& why)
{
    out.clear();
    if (g_source != Source::Install || !g_looks)
        return why = "the synthetic source holds no game data", false;
    Looks& L = *g_looks;
    if (!L.read)
        L.read = true, L.ok = reticlelook::ReadData(L.files, reticlelook::Inputs(), L.data);
    if (!L.ok)
        return why = std::string("the install's tables do not read (") + reticlelook::WhyName(L.data.why) + ")", false;
    auto take = [&](const reticlelook::Look& look, const reticlelook::Band& b, bool ship, const std::string& nick) {
        if (!b.ok || b.tile < 0 || b.tile >= static_cast<int>(look.tiles.size()))
            return;
        const reticlelook::Tile& t = look.tiles[static_cast<size_t>(b.tile)];
        MotifPicture* at = nullptr;
        for (MotifPicture& m : out)
            if (m.tile.key == t.key)
                at = &m;
        if (!at)
            out.push_back({t, 0, 0, nick}), at = &out.back();
        ++(ship ? at->ships : at->shields);
        if (Lower(nick) < Lower(at->first))
            at->first = nick;
    };
    for (const auto& it : L.data.items)
        if (it.second.kind == "shieldgenerator")
        {
            reticlelook::Key key;
            key.shield = it.first;
            const reticlelook::Look look = reticlelook::Resolve(L.data, L.files, key, alefx::Rules(), L.cache);
            take(look, look.shield, false, it.second.nick);
        }
    for (const auto& it : L.data.ships)
    {
        reticlelook::Key key;
        key.ship = it.first;
        const reticlelook::Look look = reticlelook::Resolve(L.data, L.files, key, alefx::Rules(), L.cache);
        take(look, look.hull, true, it.second.nick);
    }
    std::stable_sort(out.begin(), out.end(), [](const MotifPicture& a, const MotifPicture& b) { return a.shields + a.ships > b.shields + b.ships; });
    return true;
}

const reticlelook::Look* LookAsked(const LookAsk& ask, std::string& said, std::string& why)
{
    said.clear();
    if (g_source != Source::Install || !g_looks)
        return why = "a look needs an install's data (the synthetic source holds none)", nullptr;
    if (!ask.look.empty() && !ask.shield.empty())
        return why = "look and shield both name the shield generator: one of them", nullptr;
    Looks& L = *g_looks;
    if (!L.read)
        L.read = true, L.ok = reticlelook::ReadData(L.files, reticlelook::Inputs(), L.data);
    if (!L.ok)
        return why = std::string("the install's tables do not read (") + reticlelook::WhyName(L.data.why) + ")", nullptr;
    reticlelook::Key key;
    std::string what;
    if (!ask.look.empty())
    {
        const LookName* n = nullptr;
        for (const LookName& x : LookNames())
            if (_stricmp(x.letter, ask.look.c_str()) == 0)
                n = &x;
        if (!n)
            return why = "look " + ask.look + ": one of A, B, C, D, E", nullptr;
        // the generators whose lowest tier names this effect; the first by nickname (a fixed choice, named in the report)
        const reticlelook::Data::Item* pick = nullptr;
        for (const auto& it : L.data.items)
        {
            const reticlelook::Data::Item& x = it.second;
            if (x.kind != "shieldgenerator" || x.tiers.empty())
                continue;
            const reticlelook::Data::Tier* low = &x.tiers[0];
            for (const reticlelook::Data::Tier& t : x.tiers)
                if (t.damage < low->damage)
                    low = &t;
            if (Lower(low->effect) == n->effect && (!pick || Lower(x.nick) < Lower(pick->nick)))
                pick = &x;
        }
        if (!pick)
            return why = "look " + std::string(n->letter) + ": no shield generator of this install names " + n->effect +
                         " first in its shield_hit_effects",
                   nullptr;
        key.shield = flhash::CreateId(pick->nick);
        what = "look " + std::string(n->letter) + " (" + n->effect + ", " + n->about + ")";
    }
    if (!ask.shield.empty())
    {
        key.shield = flhash::CreateId(ask.shield);
        const auto it = L.data.items.find(key.shield);
        if (it == L.data.items.end() || it->second.kind != "shieldgenerator")
            return why = "shield " + ask.shield + ": no [ShieldGenerator] of that nickname in the install's [Data] files", nullptr;
        what = "shield " + ask.shield;
    }
    if (!ask.ship.empty())
    {
        key.ship = flhash::CreateId(ask.ship);
        if (!L.data.ships.count(key.ship))
            return why = "ship " + ask.ship + ": no [Ship] of that nickname in the install's [Data] files", nullptr;
        what += std::string(what.empty() ? "" : ", ") + "ship " + ask.ship;
    }
    const reticlelook::Look* look = LookFor(key, why);
    if (!look)
        return nullptr;
    if (key.shield && !look->shield.ok)
        return why = "the shield band does not resolve: " + BandSaid("shield", look->shield), nullptr;
    if (key.ship && !look->hull.ok)
        return why = "the hull band does not resolve: " + BandSaid("hull", look->hull), nullptr;
    said = "the equipment look (" + what + "): " + (key.shield ? BandSaid("shield", look->shield) : std::string("shield: none asked, plain")) +
           "; " + (key.ship ? BandSaid("hull", look->hull) : std::string("hull: no ship asked, ") + reticlelook::kPlainHull) +
           "; print " + reticlelook::Print(*look);
    return look;
}

int Open(Source source, const std::wstring& install, std::string& why)
{
    // another source than the last one opened: the kit's fonts built from that one go (it keys its font sets by size and
    // device, and the device is this program's one: a synthetic set kept drew an install's text at its widths - the unit
    // run in one process, navmap_sweep after the synthetic tests, 5 Dec 2026); the same source again keeps them
    static bool opened = false;
    static std::wstring openedFrom;
    const std::wstring from = source == Source::Synthetic ? std::wstring() : L"i" + install;
    if (opened && from != openedFrom)
        hud2kit::Shutdown();
    opened = true, openedFrom = from;
    g_source = source;
    g_looks.reset();
    if (source == Source::Synthetic)
    {
        g_gameFont = true;
        std::vector<u32> bigPx, smallPx;
        SynthIcons(flicons::kBig, bigPx), SynthIcons(flicons::kSmall, smallPx);
        MakeIcons(bigPx, smallPx);
        return 0;
    }
    std::wstring dir = install;
    if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/')
        dir += L'\\';
    const std::wstring data = dir + L"DATA\\";
    if (GetFileAttributesW((data + L"FONTS\\fonts.ini").c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        why = "no DATA\\FONTS\\fonts.ini under the install: not a Freelancer install";
        return 2;
    }
    g_gameFont = gamefont::LoadFrom(data);
    if (!g_gameFont || gamefont::LabelSource() == 0)
    {
        why = "the game's label face is missing (neither the install's font files nor Windows hold it): the game would "
              "draw with Segoe UI, the bench refuses";
        return 2;
    }
    flicons::Atlas a;
    bool icons = false;
    for (const wchar_t* f : flicons::kSheetFiles)
        if (flicons::ReadAtlas(data + L"INTERFACE\\" + f, a))
        {
            icons = true;
            break;
        }
    if (!icons)
    {
        why = "no flat icon sheet under DATA\\INTERFACE could be read";
        return 2;
    }
    MakeIcons(a.bigPx, a.smallPx);
    g_looks = std::make_unique<Looks>();
    g_looks->files.root = dir;
    return 0;
}
} // namespace kitlist

// ---------------------------------------------------------------- the kit's back end (hud2_kit_backend.h)
namespace hud2kit
{
namespace backend
{
using kitlist::Texture;

bool GameFont() { return kitlist::g_gameFont; }
const wchar_t* LabelFace() { return kitlist::g_source == kitlist::Source::Synthetic ? L"synthetic" : gamefont::LabelFace(); }

void FreeFont(render::Font& font)
{
    // the texture stays (Textures(): a recorded pass names it); the font forgets it, as render::FreeFont (one holder less:
    // DropLetGoPixels)
    if (font.texture)
        for (const auto& t : kitlist::g_textures)
            if (t.get() == font.texture)
            {
                t->fonts = std::max(0, t->fonts - 1);
                break;
            }
    font.texture = nullptr;
    font.glyphs.clear();
    font.coverage.clear();
}

bool BuildFont(render::Font& font, const wchar_t* face, int px, int weight, const std::wstring& chars)
{
    // render::BuildFont's steps, the upload replaced by an image in memory
    backend::FreeFont(font);
    if (px < 4)
        return false;
    font.face = face;
    font.px = px;
    font.weight = weight;
    font.chars = chars;
    render::Raster ras;
    const bool ok = kitlist::g_source == kitlist::Source::Synthetic ? kitlist::SynthRaster(ras, px, chars)
                                                                     : render::RasterizeFont(ras, face, px, weight, chars);
    if (ras.metrics)
        font.ascent = ras.ascent, font.lineHeight = ras.lineHeight;
    if (!ok)
        return false;
    auto t = std::make_unique<Texture>();
    t->font = true;
    t->set = kitlist::SetName(face, px, weight);
    t->w = ras.texW, t->h = ras.texH;
    t->argb.assign(static_cast<size_t>(t->w) * t->h, 0);
    render::AtlasArgb(ras, t->argb.data(), static_cast<size_t>(t->w));
    for (const render::RasterGlyph& r : ras.glyphs)
        if (r.g.w > 0 && r.g.h > 0)
            t->boxes.push_back({"glyph:" + t->set + ":" + kitlist::Hex4(r.c), r.x, r.y, r.g.w, r.g.h});
    render::FillFont(font, ras);
    t->face = face, t->px = px, t->weight = weight, t->ascent = font.ascent, t->lineHeight = font.lineHeight;
    t->source = kitlist::g_source == kitlist::Source::Synthetic ? 0 : gamefont::LabelSource();
    t->print = render::FontPrint(font, render::Fnv(t->argb.data(), t->argb.size() * 4));
    t->chars = chars;
    t->fonts = 1;
    font.grows = true; // (Letters)
    font.texture = t.get();
    kitlist::g_textures.push_back(std::move(t));
    return true;
}

bool Letters(render::Font* const* fonts, int n)
{
    bool any = false;
    for (int i = 0; i < n; ++i)
        if (render::Font& f = *fonts[i]; f.texture && !f.asks.empty() && f.grows)
            any |= backend::BuildFont(f, std::wstring(f.face).c_str(), f.px, f.weight, f.chars + f.asks);
    return any;
}

bool BuildFaces(render::Font* const* fonts, const render::FaceAsk* asks, int n, const std::wstring& chars)
{
    // (U4, the type roles: a scheme's faces in one atlas; the synthetic source has no faces to ask - refused)
    if (n <= 0 || kitlist::g_source == kitlist::Source::Synthetic)
        return false;
    for (int i = 0; i < n; ++i)
        backend::FreeFont(*fonts[i]);
    std::vector<render::Raster> parts;
    render::Raster atlas;
    if (!render::RasterizeFaces(parts, atlas, asks, static_cast<size_t>(n), chars))
        return false;
    auto t = std::make_unique<Texture>();
    t->font = true;
    // (a later build of the same scheme gets .2, .3, ... on the whole name and on its voices' box names: a name, one texture)
    const std::string whole = fldl::SetName(asks[0].face, asks[0].px, asks[0].weight, asks[0].italic) + "+" + std::to_string(n - 1);
    int same = 0;
    for (const auto& k : kitlist::g_textures)
        if (k->font && (k->set == whole || k->set.rfind(whole + ".", 0) == 0))
            ++same;
    const std::string again = same ? "." + std::to_string(same + 1) : "";
    t->set = whole + again;
    t->w = atlas.texW, t->h = atlas.texH;
    t->argb.assign(static_cast<size_t>(t->w) * t->h, 0);
    atlas.glyphs.clear();
    for (const render::Raster& p : parts) // (AtlasArgb draws the glyphs a Raster lists over its coverage: all parts' here)
        atlas.glyphs.insert(atlas.glyphs.end(), p.glyphs.begin(), p.glyphs.end());
    render::AtlasArgb(atlas, t->argb.data(), static_cast<size_t>(t->w));
    const unsigned long long texHash = render::Fnv(t->argb.data(), t->argb.size() * 4);
    for (int i = 0; i < n; ++i)
    {
        render::Font& font = *fonts[i];
        render::Raster& r = parts[static_cast<size_t>(i)];
        const std::string set = fldl::SetName(asks[i].face, asks[i].px, asks[i].weight, asks[i].italic) + again;
        for (const render::RasterGlyph& g : r.glyphs)
            if (g.g.w > 0 && g.g.h > 0)
                t->boxes.push_back({"glyph:" + set + ":" + kitlist::Hex4(g.c), g.x, g.y, g.g.w, g.g.h});
        font.face = asks[i].face, font.px = asks[i].px, font.weight = asks[i].weight, font.italic = asks[i].italic;
        font.chars = chars;
        font.ascent = r.ascent, font.lineHeight = r.lineHeight;
        r.coverage = atlas.coverage; // (each font's CPU copy: the shared atlas)
        render::FillFont(font, r);
        font.texture = t.get();
        t->print += render::FontPrint(font, texHash);
    }
    t->face = asks[0].face, t->px = asks[0].px, t->weight = asks[0].weight, t->ascent = fonts[0]->ascent, t->lineHeight = fonts[0]->lineHeight;
    t->source = 2; // (the scheme's faces: Windows' GDI from the bench's private folder, never the install's)
    t->chars = chars;
    t->fonts = n; // (one atlas, n fonts)
    kitlist::g_textures.push_back(std::move(t));
    return true;
}

bool IconUv(flicons::Icon icon, float sizePx, void** texture, float uv[4])
{
    if (icon < 0 || icon >= flicons::Count || !kitlist::g_icons[0] || !kitlist::g_in.icons)
        return false;
    const bool smallAtlas = flicons::SmallFor(sizePx);
    flicons::CellUv(icon, smallAtlas, uv);
    *texture = kitlist::g_icons[smallAtlas ? 1 : 0];
    return true;
}

bool Describe(const void* texture, fldl::Texture& out)
{
    for (const auto& t : kitlist::g_textures)
        if (t.get() == texture)
            return out = *t, true; // (the description only: the pixels stay)
    return false;
}

void Bind(void*) {}

void Submit(const Layer* layers, int count, int sw, int sh, bool keepDestAlpha, u32& calls)
{
    kitlist::Pass p;
    p.sw = sw, p.sh = sh, p.keepDestAlpha = keepDestAlpha;
    for (int li = 0; li < count && li < LCount; ++li)
    {
        const Layer& l = layers[li];
        if (l.v.empty() || !l.tex)
            continue; // (as the game: a layer without a texture is not drawn)
        p.v[li] = l.v;
        p.tex[li] = static_cast<const Texture*>(l.tex);
        ++calls;
    }
    p.marks = Marks();
    kitlist::g_passes.push_back(std::move(p));
}
} // namespace backend
} // namespace hud2kit

// ---------------------------------------------------------------- the host reads the kit makes, as inputs
namespace glyphs
{
Family Current() { return kitlist::g_in.family; }
Look LookFor(bool hud2Surface) { return LookOf(kitlist::g_in.glyphLook, hud2Surface); }
bool FaceColours(Family f) { return FaceColoursOf(kitlist::g_in.glyphLook, f); }
} // namespace glyphs
