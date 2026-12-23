// What HUD 2's renderer takes from its host, on the bench (host.h).
#include "host.h"

#include "program.h"

#include "../../../core/game/fontcache.h"
#include "../../../core/game/fontraster.h"
#include "../../../core/game/gamefont.h"
#include "../../../core/game/ini.h"
#include "../../../modules/hud/src/h2_picread.h"
#include "../kitlist.h"
#include "../typescheme.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h> // (GetEnvironmentVariableA)

namespace flight
{
std::string ExeDir()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}
std::string Root()
{
    std::string root = ExeDir(); // build\bench\ -> the FLvibed folder
    root = root.substr(0, root.size() - 1);
    root = root.substr(0, root.find_last_of("\\/"));
    return root.substr(0, root.find_last_of("\\/") + 1);
}
bool ReadText(const std::string& path, std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    const bool whole = !ferror(f);
    fclose(f);
    return whole;
}

namespace
{
std::wstring Chars()
{
    std::wstring s;
    for (wchar_t c = 0x20; c < 0x7F; ++c)
        s += c;
    for (wchar_t c = 0xA0; c <= 0xFF; ++c)
        s += c;
    return s;
}

// the font rasters' files (core\game\fontcache.h): build\bench\fontcache beside this program; off: none (the measure's coldgdi)
bool g_fontFiles = true;
std::wstring FontDir()
{
    wchar_t exe[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring d(exe, n);
    return n ? d.substr(0, d.find_last_of(L"\\/") + 1) + L"fontcache" : std::wstring();
}
bool RasterFace(void*, int px, render::Raster& out)
{
    static const std::wstring chars = Chars(), dir = FontDir();
    // built once (fontcache: in memory, and its file)
    return fontcache::Rasterize(out, gamefont::LabelFace(), px, gamefont::LabelWeight(), chars, false, g_fontFiles ? dir : std::wstring());
}

// The houses' type (h2::FontSource::voice / share): a voice of a type mapped to its face by tools\bench\type_scheme.tsv (read by
// typeroles.cpp's reader; "" the BASE rows), the faces loaded privately from the files the game ships (modules\hud\data\typefaces,
// as `flbench type`); a face GDI does not answer by name is refused (fontraster's check), so the frame draws the base face, said
struct HostType
{
    benchtype::Table table;
    TypesRead read;
};
HostType& Types()
{
    static HostType t;
    return t;
}
const benchtype::Faction* FactionOf(const HostType& t, const char* type)
{
    const std::string key = type && type[0] ? type : "BASE";
    for (const benchtype::Faction& f : t.table.factions)
        if (f.key == key)
            return &f;
    return nullptr;
}
bool RasterVoice(void* ctx, const char* type, int voice, int px, render::Raster& out)
{
    static const std::wstring chars = Chars(), dir = FontDir();
    if (!(type && type[0]) && voice == h2::kItalic) // (the base's Italic as the game makes it: h2_game.cpp RasterVoice)
        return fontcache::Rasterize(out, gamefont::LabelFace(), px, gamefont::LabelWeight(), chars, true, g_fontFiles ? dir : std::wstring());
    const HostType* t = static_cast<const HostType*>(ctx);
    const benchtype::Faction* f = t && t->read.ok ? FactionOf(*t, type) : nullptr;
    if (!f || voice < 0 || voice >= hud2kit::kVoices || !f->has[voice])
        return false;
    const benchtype::Style& s = f->v[voice];
    // (built once, as the base face: fontcache, in memory and its file)
    return fontcache::Rasterize(out, s.face.c_str(), px, s.weight, chars, s.italic, g_fontFiles ? dir : std::wstring());
}
// ... and its letters past those, made by use (the game's: h2_game.cpp LettersOf)
bool LettersOf(void* ctx, const char* type, int voice, int px, const std::vector<std::wstring>& words, letters::Set& out)
{
    static const std::wstring dir = FontDir();
    const std::wstring to = g_fontFiles ? dir : std::wstring();
    if (!(type && type[0]))
        return fontcache::Letters(out, gamefont::LabelFace(), px, gamefont::LabelWeight(), voice == h2::kItalic, words, to);
    const HostType* t = static_cast<const HostType*>(ctx);
    const benchtype::Faction* f = t && t->read.ok ? FactionOf(*t, type) : nullptr;
    return f && voice >= 0 && voice < hud2kit::kVoices && f->has[voice] && fontcache::Letters(out, f->v[voice].face.c_str(), px, f->v[voice].weight, f->v[voice].italic, words, to);
}
// the types for the letters another face lacks (the scheme's `letters` and `barred` rows, h2_housetype.cpp ScriptFaces)
std::vector<letters::Type> ScriptFaces()
{
    std::vector<letters::Type> out;
    const HostType& t = Types();
    for (const h2::TypeLetters& l : t.table.letters)
        if (const benchtype::Faction* f = t.read.ok ? FactionOf(t, l.key.c_str()) : nullptr)
            out.push_back(h2::LettersOf(t.table.letters, l, [&](int v) { return letters::Face{f->v[v].face, f->v[v].weight, f->v[v].italic, {}, {}}; }));
    return out;
}
float ShareOf(void* ctx, const char* type)
{
    const HostType* t = static_cast<const HostType*>(ctx);
    const benchtype::Faction* f = t && t->read.ok ? FactionOf(*t, type) : nullptr;
    return f ? f->share / 100.0f : 1.0f;
}
} // namespace

void FontsCold(bool files)
{
    fontcache::Forget();
    g_fontFiles = files;
}
const TypesRead& OpenTypes()
{
    HostType& t = Types();
    if (!t.read.said.empty())
        return t.read;
    const std::string root = Root();
    std::string why;
    if (!benchtype::LoadTable(root + "tools\\bench\\type_scheme.tsv", t.table, why))
    {
        t.read.said = "type: the scheme refused (" + why + "): every voice draws the base face's Body\n";
        return t.read;
    }
    const int n = benchtype::LoadFaces(root + "modules\\hud\\data\\typefaces", why);
    t.read.ok = true;
    letters::SetScripts(&ScriptFaces);
    t.read.said = n < 0 ? "type: no house faces loaded (" + why + "): the houses' voices draw the base face\n"
                        : "type: " + std::to_string(n) + " font files loaded privately; the scheme's " + std::to_string(t.table.factions.size()) + " types\n";
    return t.read;
}
bool RoleVoice(const char* role, int& voice)
{
    bool found = false;
    for (const benchtype::Role& x : Types().table.roles)
        if (x.name == role)
            voice = x.voice, found = true;
    return found;
}
int VoiceNamed(const std::string& voice) { return benchtype::VoiceOf(voice); }
h2::FontSource Fonts()
{
    h2::FontSource f;
    f.raster = RasterFace, f.voice = RasterVoice, f.share = ShareOf, f.letters = LettersOf, f.ctx = &Types();
    return f;
}

// The houses (tools\bench\houses\*.json, h2_house.h HouseRead), read once, in their files' names' order; a file that does
// not read is left out and said (its house then draws the base, said by the frame)
const h2::HouseSet& Houses(std::string& said)
{
    static h2::HouseSet set;
    static bool read = false;
    if (read)
        return set;
    read = true;
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(Root() + "tools\\bench\\houses", ec))
        if (e.is_regular_file() && e.path().extension() == ".json")
            files.push_back(e.path().string());
    if (ec)
        said += "houses: tools\\bench\\houses\\ not read (" + ec.message() + "): every house draws the base\n";
    std::sort(files.begin(), files.end());
    for (const std::string& f : files)
    {
        std::string text;
        if (!ReadText(f, text))
        {
            said += "houses: " + f + ": cannot read it\n";
            continue;
        }
        h2::HouseAdd(f.substr(f.find_last_of('\\') + 1), text, set, said); // (one left out: said, its house draws the base)
    }
    return set;
}
// The house's arch dress (its row's file in tools\bench\dresses\), read once per house; none: HUD 2's own cells, said
const archdress::Dress* DressOf(const std::string& house, std::string& said)
{
    static std::vector<std::pair<std::string, std::unique_ptr<archdress::Dress>>> kept;
    for (const auto& k : kept)
        if (k.first == house)
            return k.second.get();
    const h2::HouseRow* r = h2::HouseById(&Houses(said), house);
    std::unique_ptr<archdress::Dress> d;
    if (r && !r->dress.empty())
    {
        d = std::make_unique<archdress::Dress>();
        std::string why;
        if (!benchsit::DressReadFor(Root() + "tools\\bench\\dresses\\" + r->dress, *d, why))
            said += "dress: " + why + " (HUD 2's own cells drawn)\n", d.reset();
        else
            d->file = r->dress;
    }
    kept.push_back({house, std::move(d)});
    return kept.back().second.get();
}

bool ArchSolveAt(float W, float H, float fit, bool band, reticleview::Geometry& g)
{
    reticlemodel::Model m; // (flying with a hull read: Build solves only then, reticle_view.cpp Build)
    m.flying = true, m.hull = 1;
    reticleview::Size sz;
    sz.W = W, sz.H = H, sz.fit = fit;
    reticleview::Settings set;
    set.energyBand = band;
    reticleview::Clock clk;
    reticleview::State st;
    reticleview::Out out;
    reticleview::Build(m, nullptr, sz, set, clk, 1.0f, st, out);
    if (!st.geo.ok)
        return false;
    g = st.geo;
    return true;
}
bool ArchSolve(float W, float H, reticleview::Geometry& g) { return ArchSolveAt(W, H, 1, reticleview::Settings().energyBand, g); }

// A supply's picture file when the saved model names none: its kind's first archetype among the [Data] equipment files of
// EXE\freelancer.ini (the supplies themselves, not their droppers), then the [Good] of the [Data] goods files that sells it:
// its item_icon, the model the game's own lists show for it (docs\game\bases.md "item_icon"). Empty: `why`. A fixture's
// choice: a model holds the counts, not which mine or countermeasure is aboard (the game names the one mounted)
namespace
{
constexpr int kSupplyKinds = h2::kPicSupply.last - h2::kPicSupply.first + 1;
struct SupplyFile
{
    std::string file, why;
};
std::array<SupplyFile, kSupplyKinds> SupplyFiles(const std::string& install)
{
    static constexpr const char* kKind[] = {"repairkit", "shieldbattery", "countermeasure", "mine"}; // (the slot's order)
    static_assert(std::size(kKind) == kSupplyKinds);
    std::array<SupplyFile, kSupplyKinds> out;
    std::string nick[kSupplyKinds];
    const std::string data = install + "\\DATA\\";
    std::vector<std::string> equip, goods;
    for (const ini::Section& s : ini::Read(install + "\\EXE\\freelancer.ini"))
        if (s.type == "data")
            equip = s.All("equipment"), goods = s.All("goods");
    for (const std::string& f : equip)
        for (const ini::Section& s : ini::Read(data + f))
            for (int k = 0; k < kSupplyKinds; ++k)
                if (nick[k].empty() && s.type == kKind[k] && s.Get("nickname"))
                    nick[k] = *s.Get("nickname");
    for (const std::string& f : goods)
        for (const ini::Section& s : ini::Read(data + f))
            if (s.type == "good" && s.Get("equipment") && s.Get("item_icon"))
                for (int k = 0; k < kSupplyKinds; ++k)
                    if (out[k].file.empty() && !nick[k].empty() && !_stricmp(s.Get("equipment")->c_str(), nick[k].c_str()))
                        out[k].file = *s.Get("item_icon");
    for (int k = 0; k < kSupplyKinds; ++k)
        if (out[k].file.empty())
            out[k].why = nick[k].empty() ? std::string("no [") + kKind[k] + "] in the install's equipment files" : "no good with an item_icon sells " + nick[k];
    return out;
}
} // namespace

void InstallPictures(const std::string& install, uint32_t ship, const std::vector<h2::ArtFile>& art, const std::vector<h2::Contact>& contacts, const h2::Model& model,
                     h2::PictureList& list, std::string& said)
{
    const reticlelook::Files* files = kitlist::Files();
    if (!files)
        return void(said += "no picture: the install's files do not open\n");
    // (FLBENCH_PICTURES_GREY=1: every picture read as one of one colour, as before OW 2421 - the comparison's "before"; each one with colours
    // of its own is said: h2_gauge.h AlertPicture's rule)
    char grey[4] = {};
    const bool asGrey = GetEnvironmentVariableA("FLBENCH_PICTURES_GREY", grey, sizeof grey) && grey[0] == '1';
    auto put = [&](int id, auto read) {
        h2::Picture p;
        std::string none;
        const bool ok = read(p, none);
        const bool hued = ok && p.hued;
        if (asGrey)
            p.hued = false;
        if (!ok || !list.Put(id, std::move(p)))
            said += "picture " + std::to_string(id) + " none: " + none + "\n";
        else if (hued)
            said += "picture " + std::to_string(id) + ": colours of its own" + (asGrey ? " (drawn grey: FLBENCH_PICTURES_GREY)" : "") + "\n";
    };
    const std::array<SupplyFile, kSupplyKinds> supplies = SupplyFiles(install);
    for (int i = 0; i < kSupplyKinds; ++i)
        put(h2::PicId(h2::kPicSupply, i), [&](h2::Picture& p, std::string& none) {
            const SupplyFile& s = supplies[static_cast<size_t>(i)];
            return s.file.empty() ? (none = s.why, false) : h2picread::Item(*files, s.file, p, none);
        });
    h2picread::IconSheets sheets; // (the montage and a sheet read once for all the buttons)
    auto button = [&](int id, const std::string& path) {
        put(id, [&](h2::Picture& p, std::string& none) {
            std::string from;
            return h2picread::GameIcon(*files, sheets, path, p, none, from);
        });
    };
    h2picread::EachFixedPicture([&](const h2picread::FixedPicture& w) { button(w.id, w.Path()); }); // (the warnings', the list's filter tabs': the game's one walk)
    if (ship)
        put(h2::PicId(h2::kPicShip), [&](h2::Picture& p, std::string& none) { return h2picread::Ship(*files, InstallModels(), ship, p, none); });
    auto shape = [&](int id, int thing, uint32_t arch) {
        h2picread::ShapeRead r;
        r.thing = thing, r.arch = arch;
        while (!h2picread::ShapeJob(*files, InstallModels(), r)) {}
        put(id, [&](h2::Picture& p, std::string& none) { return p = std::move(r.pic), none = r.said, r.said.empty(); });
    };
    for (int k = 0; k < h2::kThingKinds; ++k)
        shape(h2::PicId(h2::kPicShape, k), k, 0);
    for (const h2::Contact& c : contacts)
        if (bool fresh = false; c.arch.Has() && c.kind.Has())
            if (const int id = list.ShapeId(c.arch.v, &fresh); fresh)
                shape(id, c.kind.v, c.arch.v);
    for (const h2::ArtFile& a : art)
        put(a.id, [&](h2::Picture& p, std::string& none) { return h2picread::Item(*files, a.file, p, none); });
    h2::EachIconPath(model, [&](const std::string& path) {
        if (bool fresh = false; list.IconId(path, &fresh) && fresh)
            button(list.IconId(path), path);
    });
}

h2picread::ModelStore& InstallModels()
{
    static h2picread::ModelStore store;
    return store;
}

int BakeModels(h2::ModelPics& store)
{
    const reticlelook::Files* files = kitlist::Files();
    int n = 0;
    for (h2::ModelAsk ask; store.Next(ask); ++n)
    {
        if (!files)
        {
            h2::ModelPic none;
            none.ask = ask, none.why = "the install's files do not open";
            store.Put(std::move(none));
            continue;
        }
        h2picread::ModelRead r;
        r.ask = ask, r.rows = store.Rows();
        while (!h2picread::ModelJob(*files, InstallModels(), r))
            ;
        store.Put(std::move(r.bake->pic));
    }
    return n;
}
} // namespace flight
