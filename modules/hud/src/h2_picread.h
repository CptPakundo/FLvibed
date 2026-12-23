// The install's files as HUD 2's pictures (h2\h2_pictures.h), one reader for the game (h2_pics.cpp, on its worker) and the
// bench (tools\bench\flight\host.cpp): bytes in through reticlelook::Files, a painter's Picture out; no game call, no state.
// False: no picture of it, `said` why.
#pragma once
#include "clock.h"
#include "game/buttonmontage.h"
#include "game/itemicon.h"
#include "game/screens/reticle_look.h"
#include "game/shipshape.h"
#include "game/utf.h"
#include "h2/h2_gauge.h"
#include "h2/h2_modelpics.h"
#include "h2/h2_pictures.h"
#include "h2/h2_shipwire.h"
#include "h2/h2_wire.h"
#include "npcicons_rules.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace h2picread
{
// (a picture's model file is some tens of KB; the largest one read: kAbsurd texels a side of 4 bytes, its smaller copies beside it)
inline constexpr size_t kMostBytes = size_t{6} * itemicon::kAbsurd * itemicon::kAbsurd;

// THE FIXED PICTURES: those the HUD always shows, by the model files the game's own code names under DATA\INTERFACE\HUD (no
// .ini names them), each read as the game draws it (GameIcon: the maintainer, 12 Dec 19:22, "the original icons from the game")
struct FixedPicture
{
    int id;
    const char* file;
    std::string Path() const { return std::string("DATA\\INTERFACE\\HUD\\") + file; }
};
// The warnings' (h2\h2_gauge.h AlertArt): the missile and radiation alerts, the shield gauge, the repair button
inline constexpr FixedPicture kWarnings[] = {{h2::kArtMissile, "hud_missilealert.3db"}, {h2::kArtRadiation, "hud_radiationalert.3db"},
                                             {h2::kArtShield, "hud_shieldgaugeicon.3db"}, {h2::kArtHull, "hud_repairactivate.3db"}};
static_assert(h2::PicSlotOf(h2::kArtMissile)->first == h2::kPicWarning.first && h2::PicSlotOf(h2::kArtHull)->first == h2::kPicWarning.first,
              "the warnings' pictures stand in their slot");
// The contact list's filter buttons': the files the game's HUD_ContactList Create names beside each button (Freelancer.exe
// 0x4CF930 ImportantFilterButton + interface\HUD\HUD_contactimportant.3db, 0x4CF997 Ships + HUD_contactship, 0x4CFA0A Solar +
// HUD_contactstation, 0x4CFA8F Loot + HUD_contactloot, 0x4CFADE All + HUD_contactall)
inline constexpr FixedPicture kFilterIcons[] = {{h2::PicId(h2::kPicFilter, h2::kFilterImportant), "hud_contactimportant.3db"},
                                                {h2::PicId(h2::kPicFilter, h2::kFilterShips), "hud_contactship.3db"},
                                                {h2::PicId(h2::kPicFilter, h2::kFilterStations), "hud_contactstation.3db"},
                                                {h2::PicId(h2::kPicFilter, h2::kFilterLoot), "hud_contactloot.3db"},
                                                {h2::PicId(h2::kPicFilter, h2::kFilterAll), "hud_contactall.3db"}};
static_assert(std::size(kFilterIcons) == h2::kFilters && h2::kPicFilter.last - h2::kPicFilter.first + 1 == h2::kFilters, "an icon for each filter, in its slot");
// `f(w)` for every fixed picture: ONE walk for the game's worker (h2_pics.cpp), the bench's host (tools\bench\flight\host.cpp
// InstallPictures) and the bench's icons report
template <class F> void EachFixedPicture(F f)
{
    for (const FixedPicture& w : kWarnings)
        f(w);
    for (const FixedPicture& w : kFilterIcons)
        f(w);
}
// Whether a model's materials take the colour its control's draw adds: each one a ui_ material, as both installs' EXE\dacom.ini
// [MaterialMap] `name = ^ui_.* = HUDIconMaterial` makes it (docs\game\hud.md "Which materials take the holder's colour"); none listed, or one
// of another name: false (its own colours alone, as before)
inline bool ModelTakesTint(const std::vector<utf::Leaf>& leaves)
{
    static const std::string lib = "\\material library\\";
    bool any = false;
    for (const utf::Leaf& l : leaves)
    {
        std::string p;
        for (char c : l.path)
            p += static_cast<char>(tolower(static_cast<unsigned char>(c)));
        const size_t at = p.find(lib);
        if (at == std::string::npos || p.find('\\', at + lib.size()) == std::string::npos) // (the library's count, beside its materials)
            continue;
        if (p.compare(at + lib.size(), 3, "ui_") != 0)
            return false;
        any = true;
    }
    return any;
}
// A picture in a model file's own texture (one image in it): GameIcon's second way, for a button with no tile
inline bool ModelIcon(const reticlelook::Files& files, const std::string& path, h2::Picture& out, std::string& said)
{
    std::vector<uint8_t> b;
    if (path.empty() || !files.Read(path, b))
        return said = path + " missing", false;
    if (b.size() >= kMostBytes)
        return said = path + " is " + std::to_string(b.size() >> 20) + " MB: not a picture's file", false;
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(b);
    const utf::Leaf* image = utf::ModelTexture(leaves);
    int tw = 0, th = 0;
    std::vector<uint32_t> px;
    if (!image || !utf::DecodeImage(image->data, tw, th, px) || !h2::AlertPicture(px, tw, th, out))
        return said = path + ": no picture in it", false;
    out.tinted = ModelTakesTint(leaves);
    return true;
}
// THE GAME'S BUTTON PICTURES (the mode bar's, the Neural Net's, a dealer's: h2\h2_pictures.h kPicIcon; the fixed ones), as the game
// draws a button that names a model file (core\game\buttonmontage.h the rule): the tile ButtonMontage.ini has for its name, cut
// from its sheet; none, or one whose sheet does not read: the model's own texture. A mod's renamed files, its own sheet and its
// own montage lines come through as the game shows them; nothing of ours is drawn in their place. The picture is the art's lit
// part, as a warning's (h2\h2_gauge.h AlertPicture), for the painter's HoloHUD form. A button's path is the file under the install's folder as Files reads it
// ("DATA\INTERFACE\HUD\MNVR_goto.3db"; ours "EXE\FLvibed\autopilot.3db"): the montage names the game's under DATA, so only those
// have a tile. The two inis and each sheet are read once, at their first ask (IconSheets, the reader's alone)
constexpr size_t kMostSheetBytes = size_t{24} * itemicon::kAbsurd * itemicon::kAbsurd; // (four 2048-texel sheets and their smaller copies)
struct IconSheets
{
    bool read = false;
    std::string said;                         // the inis gave no tile: why (every path then its model's picture)
    std::vector<montage::Tile> tiles;
    std::string files[montage::kSheets];      // each sheet's file under DATA ("" none named)
    struct Sheet
    {
        bool tried = false;
        int w = 0, h = 0;
        bool up = false;                      // its rows stored from the image's bottom (montage::Cut)
        std::vector<uint32_t> argb;           // (empty: not read, `said` why)
        std::string said;
    } sheets[montage::kSheets];
};
inline std::string IconLower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
// the montage's name of an icon's path: its path under DATA ("" a file outside DATA: no tile)
inline std::string MontageName(const std::string& path)
{
    return path.size() > 5 && IconLower(path.substr(0, 5)) == "data\\" ? path.substr(5) : std::string();
}
inline void IconInis(const reticlelook::Files& files, IconSheets& s)
{
    if (s.read)
        return;
    s.read = true;
    std::vector<uint8_t> b;
    if (!files.Read("DATA\\INTERFACE\\ButtonMontage.ini", b) || b.empty())
        return void(s.said = "DATA\\INTERFACE\\ButtonMontage.ini missing");
    s.tiles = montage::Tiles(ini::Parse(std::vector<char>(b.begin(), b.end())));
    if (!files.Read("DATA\\INTERFACE\\ButtonTextures.ini", b) || b.empty())
        return void(s.said = "DATA\\INTERFACE\\ButtonTextures.ini missing");
    const std::vector<ini::Section> textures = ini::Parse(std::vector<char>(b.begin(), b.end()));
    for (int i = 0; i < montage::kSheets; ++i)
        s.files[i] = montage::SheetFile(textures, i);
}
// whether a texture's file stores its rows from the image's foot (a TGA without its top-left bit; a DDS stores them from the top): what
// montage::Piece cuts by, read of the file each time - the game's own are TGAs from the foot, a mod's may be any
inline bool StoredUp(const std::vector<uint8_t>& d) { return d.size() >= 18 && memcmp(d.data(), "DDS ", 4) != 0 && (d[17] & 0x20) == 0; }
inline const IconSheets::Sheet& IconSheet(const reticlelook::Files& files, IconSheets& s, int sheet)
{
    IconSheets::Sheet& sh = s.sheets[sheet];
    if (sh.tried)
        return sh;
    sh.tried = true;
    const std::string& file = s.files[sheet];
    if (file.empty())
        return sh.said = std::string("ButtonTextures.ini names no file for ") + montage::kSheetNames[sheet], sh;
    std::vector<uint8_t> b;
    if (!files.Read("DATA\\" + file, b))
        return sh.said = "DATA\\" + file + " missing", sh;
    if (b.size() >= kMostSheetBytes)
        return sh.said = "DATA\\" + file + " is " + std::to_string(b.size() >> 20) + " MB: no sheet's file", sh;
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(b, "\\texture library\\" + IconLower(montage::kSheetNames[sheet]) + "\\");
    const utf::Leaf* image = utf::ModelTexture(leaves);
    int w = 0, h = 0;
    if (!image || !utf::ImageSides(image->data, w, h) || w <= 0 || h <= 0 || w > itemicon::kAbsurd || h > itemicon::kAbsurd ||
        !utf::DecodeImage(image->data, sh.w, sh.h, sh.argb))
        return sh.argb.clear(), sh.said = "DATA\\" + file + ": no " + montage::kSheetNames[sheet] + " picture in it", sh;
    sh.up = StoredUp(image->data);
    return sh;
}
// (GameIcon's reading)
inline bool IconRead(const reticlelook::Files& files, IconSheets& s, const std::string& path, h2::Picture& out, std::string& said, std::string& from)
{
    out = h2::Picture(), from.clear();
    IconInis(files, s);
    const std::string name = MontageName(path);
    std::string noSheet;
    if (const montage::Tile* t = name.empty() ? nullptr : montage::Find(s.tiles, name))
    {
        const int i = static_cast<int>(t - s.tiles.data());
        from = "tile " + std::to_string(i) + " of ButtonMontage.ini on " + (t->sheet >= 0 ? montage::kSheetNames[t->sheet] : "no sheet");
        if (t->sheet < 0)
            return said = path + ": its tile is on no sheet (a [Montage] of size 32 or 64, or texture 2 or 3, has one)", false;
        const IconSheets::Sheet& sh = IconSheet(files, s, t->sheet);
        std::vector<uint32_t> cell;
        int n = 0;
        if (!sh.argb.empty())
        {
            if (!montage::Cut(sh.argb, sh.w, sh.h, sh.up, *t, cell, n))
                return said = path + ": its tile lies off its sheet", false;
            if (!h2::AlertPicture(cell, n, n, out))
                return said = path + ": its tile has no light in it", false;
            // (the tile is the model's art; whether a draw's colour reaches it is the model's materials' to say)
            std::vector<uint8_t> model;
            out.tinted = files.Read(path, model) && model.size() < kMostBytes && ModelTakesTint(utf::LeavesOf(model));
            return true;
        }
        noSheet = " (its tile's sheet: " + sh.said + ")";
    }
    from = "its model" + noSheet;
    if (path.size() > 4 && IconLower(path.substr(path.size() - 4)) == ".cmp")
        return said = path + ": a compound model (.cmp): its parts are not read yet" + noSheet, false;
    if (ModelIcon(files, path, out, said))
        return true;
    return said += noSheet, false;
}
// An icon's picture by the game's rule, saying whose it is (Picture::of: h2_pictures.h IconKey of its path, as a drawer finds
// it: h2_frame.h IconPicture); `from` where it came from (its tile, or its model); false: none, `said` why
inline bool GameIcon(const reticlelook::Files& files, IconSheets& s, const std::string& path, h2::Picture& out, std::string& said, std::string& from)
{
    const bool ok = IconRead(files, s, path, out, said, from);
    return out.of = ok ? h2::IconKey(path) : 0, ok;
}

// THE INSTALL'S MODELS for whoever draws one small: the threats' pictures (ModelJob), the held target's lines (WireJob) and the
// outlines from above (Outline). One place, so a ship that is more than one of them is read once; read with its lines, and the last
// ones asked for kept, up to kModelsKept
constexpr size_t kModelsKept = 12u << 20; // (bytes; the largest of the four installs' is half a MB)
struct ModelStore
{
    shipshape::Tables tables;
    int reads = 0; // the files read
    std::shared_ptr<const shipshape::Model> Of(const reticlelook::Files& files, shipshape::Kind kind, uint32_t arch)
    {
        for (auto it = kept_.begin(); it != kept_.end(); ++it)
            if (it->kind == kind && it->arch == arch)
                return kept_.splice(kept_.begin(), kept_, it), kept_.front().m;
        Kept k{kind, arch, std::make_shared<const shipshape::Model>(shipshape::ModelOf(tables, files, kind, arch, shipshape::Lines::Too)), 0};
        const shipshape::Model& m = *k.m;
        k.bytes = sizeof m + (m.points.size() + m.wirePoints.size()) * sizeof(shipshape::P3) + (m.tris.size() + m.wire.size()) * sizeof(uint32_t) +
                  m.mounts.size() * sizeof(shipshape::Mount) + m.parts.size() * sizeof(shipshape::Part);
        bytes_ += k.bytes, ++reads;
        kept_.push_front(std::move(k));
        for (; bytes_ > kModelsKept && kept_.size() > 1; kept_.pop_back())
            bytes_ -= kept_.back().bytes;
        return kept_.front().m;
    }

  private:
    struct Kept
    {
        shipshape::Kind kind;
        uint32_t arch;
        std::shared_ptr<const shipshape::Model> m;
        size_t bytes;
    };
    std::list<Kept> kept_; // the last asked first
    size_t bytes_ = 0;
};
// An outline from above, from its own model file (its DA_archetype in any [Data] file of its kind, so a mod's is its own;
// npcicons_rules.h the shape): the shape of it, then its picture - white on nothing, `n` texels square, the drawing on the inner
// `in`: the border is the painter's fade's (Picture::lit). The arch's circle (the player's own ship: drawn at some 40 px on a
// 1080 px screen) and the target list's rows (ShapeJob)
inline bool OutlineMask(const shipshape::Model& model, uint32_t arch, npcicons::Mask& m, std::string& said)
{
    if (!npcicons::Silhouette(npcicons::TopDown(model), 256, npcicons::WidthFloor(model.type), m))
        return said = "archetype " + std::to_string(arch) + ": " + shipshape::WhyName(model.why) + " " + model.detail, false;
    return true;
}
inline void OutlinePicture(const npcicons::Mask& m, uint32_t arch, int n, int in, h2::Picture& out)
{
    const std::vector<uint8_t> a = npcicons::Bake(m, in);
    out = h2::Picture(), out.n = n, out.lit = static_cast<float>(in) / static_cast<float>(n), out.of = arch, out.argb.assign(static_cast<size_t>(n) * n, 0xFF000000u);
    for (int y = 0; y < in; ++y)
        for (int x = 0; x < in; ++x)
            out.argb[static_cast<size_t>(y + (n - in) / 2) * n + x + (n - in) / 2] = 0xFF000000u | a[static_cast<size_t>(y) * in + x] * 0x010101u;
}
inline bool Ship(const reticlelook::Files& files, ModelStore& store, uint32_t arch, h2::Picture& out, std::string& said)
{
    npcicons::Mask m;
    if (!OutlineMask(*store.Of(files, shipshape::Kind::Ship, arch), arch, m, said))
        return false;
    return OutlinePicture(m, arch, 124, 92, out), true;
}

// Drawing one is as many short jobs as it takes, the looks worker's (archlook.h: all the flight HUD waits in its line, and a job over
// kStuckS is taken for one that hangs). A job does one step - a file of the install's lists, a model's, a view, a picture - and more while it has
// been at it for less than kModelJobMs: at most that and its last step, which is never cut (a file off a busy disk is the longest)
constexpr double kModelJobMs = 40;
struct JobTime
{
    double ms = 0, most = 0; // all its jobs, the longest
    // `step` until it says it is done (true) or the job has lasted long enough
    template <class F> bool Steps(F step)
    {
        const long long t0 = flclock::CostTicks();
        double took = 0;
        bool done = false;
        while (!done && took < kModelJobMs)
            done = step(), took = 1000.0 * (flclock::CostTicks() - t0) / flclock::CostTicksPerSec();
        ms += took, most = std::max(most, took);
        return done;
    }
};

// A threat's own model from all round (h2\h2_modelpics.h)
struct ModelRead
{
    h2::ModelAsk ask;
    int rows = 0; // (ModelPics::Rows)
    std::unique_ptr<h2::ModelBake> bake;
    JobTime time;
};
// one job of it; true: the last, r.bake->pic is what came of it (none: its why)
inline bool ModelJob(const reticlelook::Files& files, ModelStore& store, ModelRead& r)
{
    const bool done = r.time.Steps([&] {
        if (r.bake)
            return !r.bake->Step();
        const shipshape::Kind kind = r.ask.ship ? shipshape::Kind::Ship : shipshape::Kind::Solar;
        if (store.tables.read[static_cast<size_t>(kind)])
            r.bake = std::make_unique<h2::ModelBake>(store.Of(files, kind, r.ask.arch), r.ask, r.rows);
        else
            (void)shipshape::TableStep(store.tables, files, kind);
        return false;
    });
    if (r.bake)
        r.bake->pic.ms = static_cast<float>(r.time.ms), r.bake->pic.job = static_cast<float>(r.time.most);
    return done;
}

// A contact's icon in the target list (h2\h2_model.h Contact): the outline of its own ship or solar, or the mark of its kind
struct ShapeRead
{
    int id = 0;        // the picture's (h2\h2_pictures.h kPicShape)
    int thing = 0;     // h2::ThingKind
    uint32_t arch = 0; // 0: the mark of `thing`
    h2::Picture pic;
    std::string said;  // not empty: `pic` is none to draw (no mesh; an outline too thin: kShapeLeast), and why
    JobTime time;
    // ---- between its jobs
    std::shared_ptr<const shipshape::Model> model;
    npcicons::Mask mask;
};
// (the least of its square an outline covers to read as one in a row: a trade lane's ring seen from above is two specks, 3.4 % - of the
// install's 390 ships and solars the thinnest ship covers 10 %, six of the lane's rings and three frail solars under 7)
constexpr double kShapeLeast = 0.07;
// one job of it; true: the last
inline bool ShapeJob(const reticlelook::Files& files, ModelStore& store, ShapeRead& r)
{
    const shipshape::Kind kind = r.thing == h2::kThingShip ? shipshape::Kind::Ship : shipshape::Kind::Solar;
    return r.time.Steps([&] {
        if (!r.arch)
        {
            if (!h2::ThingPicture(r.thing, r.pic))
                r.said = "no mark of kind " + std::to_string(r.thing);
            return true;
        }
        if (!store.tables.read[static_cast<size_t>(kind)])
            return (void)shipshape::TableStep(store.tables, files, kind), false;
        if (!r.model)
            return r.model = store.Of(files, kind, r.arch), false;
        if (r.mask.n <= 0)
            return !OutlineMask(*r.model, r.arch, r.mask, r.said);
        constexpr int kIn = 48;
        OutlinePicture(r.mask, r.arch, 64, kIn, r.pic);
        double lit = 0;
        for (const uint32_t t : r.pic.argb)
            lit += (t & 0xFF) / 255.0;
        if (lit < kShapeLeast * kIn * kIn)
            r.said = "archetype " + std::to_string(r.arch) + " (" + r.model->nick + "): its outline from above covers " + std::to_string(lit * 100 / (kIn * kIn)) + " % of its square";
        return true;
    });
}

// The held target's lines (h2\h2_wire.h): its own model's and those of what is mounted on it, made whole once, then a picture for
// every view the card asks
struct WireTarget
{
    h2::WireAsk of; // the target it is of, by its shape, archetype and mounts
    h2::WireModel m; // (not ok: no line to draw, `said` why)
    std::string said;
    bool Fits(const h2::WireAsk& ask) const { return !said.empty() && of.shape == ask.shape && of.arch == ask.arch && h2::WireFits(of.mounts, ask.mounts); }
};
struct WireRead
{
    h2::WireAsk ask;
    h2::WireShot shot; // (its serial the host's)
    std::string said;
    JobTime time;
    // ---- between its jobs: the lines of each archetype on it, the hull's first
    std::vector<std::pair<uint32_t, h2::WireModel>> lines;
};
// one job of it, the target as it was made whole last in `whole`; true: the last, r.shot is the picture (none: r.said why)
inline bool WireJob(const reticlelook::Files& files, ModelStore& store, WireTarget& whole, WireRead& r)
{
    const h2::WireAsk& ask = r.ask;
    const bool ball = ask.shape == h2::kShapeBall;
    auto lines = [&](shipshape::Kind kind, uint32_t arch) { // one step: of the kind's list, or the model
        if (!store.tables.read[static_cast<size_t>(kind)])
            return void(shipshape::TableStep(store.tables, files, kind));
        const std::shared_ptr<const shipshape::Model> m = store.Of(files, kind, arch);
        const bool hull = kind != shipshape::Kind::Mounted;
        r.lines.push_back({arch, m->ok() ? h2::WireModelOf(*m, hull) : h2::WireModel()});
        const h2::WireModel& w = r.lines.back().second;
        if (hull)
            r.said = m->nick + " " + (m->ok() ? m->file : std::string(shipshape::WhyName(m->why)) + " " + m->detail) + ": " + std::to_string(w.partOf.size()) +
                     (w.ownLines ? " lines of its own" : " hard edges");
    };
    auto mounted = [&](const h2::TargetMount& t) -> const h2::WireModel* { // (null: not read yet, or no archetype)
        for (size_t i = 1; i < r.lines.size() && t.arch.Has(); ++i)
            if (r.lines[i].first == t.arch.v)
                return &r.lines[i].second;
        return nullptr;
    };
    return r.time.Steps([&] {
        if (whole.Fits(ask))
        {
            r.shot.none = !h2::BakeWire(whole.m, ask, r.shot), r.said = whole.said, r.lines.clear();
            return true;
        }
        if (!ball && r.lines.empty())
            return lines(ask.shape == h2::kShapeShip ? shipshape::Kind::Ship : shipshape::Kind::Solar, ask.arch), false;
        for (const h2::TargetMount& t : ball ? std::vector<h2::TargetMount>() : ask.mounts)
            if (t.arch.Has() && !mounted(t))
                return lines(shipshape::Kind::Mounted, t.arch.v), false;
        whole.of = ask;
        if (ball)
            return whole.said = "a ball", whole.m = h2::WireWhole(h2::WireBall(), {}, {}), false;
        std::vector<const h2::WireModel*> models;
        for (const h2::TargetMount& t : ask.mounts)
            models.push_back(mounted(t));
        whole.m = h2::WireWhole(r.lines[0].second, ask.mounts, models);
        const auto hung = std::count_if(whole.m.mounted.begin(), whole.m.mounted.end(), [](int at) { return at >= 0; });
        whole.said = r.said + ", " + std::to_string(hung) + " of " + std::to_string(ask.mounts.size()) + " mounted things on it, " +
                     std::to_string(whole.m.partOf.size()) + " lines in all";
        return false;
    });
}
// The lines of one archetype for the wire over a live ship (h2\h2_shipwire.h)
struct LinesRead
{
    shipshape::Kind kind = shipshape::Kind::Ship;
    uint32_t arch = 0;
    std::unique_ptr<h2::ShipLinesMake> make;
    JobTime time;
};
// one job of it; true: the last, r.make->out is what came of it (none: its why)
inline bool LinesJob(const reticlelook::Files& files, ModelStore& store, LinesRead& r)
{
    return r.time.Steps([&] {
        if (r.make)
            return !r.make->Step();
        if (store.tables.read[static_cast<size_t>(r.kind)])
            r.make = std::make_unique<h2::ShipLinesMake>(store.Of(files, r.kind, r.arch), r.kind != shipshape::Kind::Mounted);
        else
            (void)shipshape::TableStep(store.tables, files, r.kind);
        return false;
    });
}
// An item's picture from its model file, named under DATA\ as the game's goods name it (core\game\itemicon.h)
inline bool Item(const reticlelook::Files& files, const std::string& file, h2::Picture& out, std::string& said)
{
    std::vector<uint8_t> b;
    if (file.empty() || !files.Read("DATA\\" + file, b))
        return said = file + " missing", false;
    if (b.size() >= kMostBytes)
        return said = file + " is " + std::to_string(b.size() >> 20) + " MB: not a picture's file", false;
    itemicon::Square sq;
    if (!itemicon::Make(b, sq))
        return said = file + " " + sq.said, false;
    out = h2::Picture(), out.n = sq.n, out.lit = static_cast<float>(sq.inner) / static_cast<float>(sq.n), out.argb = std::move(sq.argb);
    return true;
}
// A texture of a UTF texture library by its name (the job board's and the news's large picture: the game's
// FSwappedMaterial::Swap loads `name` from `lib`, a path under DATA as the exe names it), read by the seeking reader (utf::Source:
// the index, then the one texture): its first level, MIP0 (TGA) before MIPS (DDS), set square on a clear ground. A name the
// library does not hold: the game's own result, an area in the material's diffuse colour alone (white: MaterialImpl.cpp
// 315-316, the swap writes the name though the lookup missed, 0x42D604), so the picture is a white square and `said` says why;
// true. False: the library does not read, or its texture does not decode.
// `key`: the id's file string, "<lib>|<name>" (TextureKey)
inline std::string TextureKey(const std::string& lib, const std::string& name) { return lib + "|" + name; }
// a picture set in the clear room an item's picture has round it (itemicon::RoomOf; the painter's item rule needs it: Picture::lit)
inline void Roomed(h2::Picture& p)
{
    const int in = p.n, room = itemicon::RoomOf(in), n = in + 2 * room;
    std::vector<uint32_t> all(static_cast<size_t>(n) * n, 0u);
    for (int y = 0; y < in; ++y)
        std::copy_n(p.argb.begin() + static_cast<std::ptrdiff_t>(y) * in, in, all.begin() + static_cast<std::ptrdiff_t>(y + room) * n + room);
    p.argb.swap(all), p.n = n, p.lit = static_cast<float>(in) / static_cast<float>(n);
}
// An animated library entry (the library's legacy record, Shading decomp TextureLibrary.cpp:936-1010): its node holds no
// image but `Texture count`, `FPS` (float, default 24), `Frame count` and `Frame rects` (each frame 20 bytes: u32 child,
// float u0, v0, u1, v1); its pictures are the textures `<name>_<child>`. A frame: that child's rectangle
struct Anim
{
    int count = 0;     // frames (0: not animated)
    float fps = 24.f;  // frames a second
    struct Frame
    {
        uint32_t child = 0;
        float uv[4] = {0.f, 0.f, 1.f, 1.f};
    };
    std::vector<Frame> frames;
};
inline bool LeafEnds(const std::string& path, const char* tail)
{
    const std::string low = IconLower(path), t = tail;
    return low.size() >= t.size() && low.compare(low.size() - t.size(), t.size(), t) == 0;
}
// the frames of `leaves` (one node's), false when it is not an animated entry or its rects do not read whole
inline bool AnimOf(const std::vector<utf::Leaf>& leaves, Anim& a)
{
    a = Anim();
    const utf::Leaf *count = nullptr, *rects = nullptr, *fps = nullptr;
    for (const utf::Leaf& l : leaves)
        count = LeafEnds(l.path, "\\frame count") ? &l : count, rects = LeafEnds(l.path, "\\frame rects") ? &l : rects, fps = LeafEnds(l.path, "\\fps") ? &l : fps;
    if (!count || !rects || count->data.size() < 4)
        return false;
    uint32_t n = 0;
    memcpy(&n, count->data.data(), 4);
    if (fps && fps->data.size() >= 4)
        memcpy(&a.fps, fps->data.data(), 4);
    if (!(a.fps > 0.f && a.fps < 1000.f))
        a.fps = 24.f;
    constexpr uint32_t kMostFrames = 256;
    if (n == 0 || n > kMostFrames || rects->data.size() < size_t{n} * 20)
        return false;
    for (uint32_t i = 0; i < n; ++i)
    {
        Anim::Frame f;
        memcpy(&f.child, rects->data.data() + i * 20, 4), memcpy(f.uv, rects->data.data() + i * 20 + 4, 16);
        a.frames.push_back(f);
    }
    a.count = static_cast<int>(n);
    return true;
}
// one texture's first level (MIP0 before MIPS) decoded; false: none, or it does not decode. `up`: its rows stored from the foot (StoredUp)
inline bool FirstLevel(const std::vector<utf::Leaf>& leaves, int& w, int& h, std::vector<uint32_t>& px, bool& found, bool& up)
{
    const utf::Leaf* first = nullptr;
    for (const utf::Leaf& l : leaves)
        if (LeafEnds(l.path, "\\mip0"))
            first = &l;
        else if (!first && LeafEnds(l.path, "\\mips"))
            first = &l;
    found = first != nullptr, up = first && StoredUp(first->data);
    return first && utf::ImageSides(first->data, w, h) && w > 0 && h > 0 && w <= itemicon::kAbsurd && h <= itemicon::kAbsurd &&
           utf::DecodeImage(first->data, w, h, px);
}
// `key`: "<lib>|<name>" or "<lib>|<name>#<frame>" (an animated entry's frame; `anim` gets its frames when it is one); "@x,y,w,h" after
// the name: that piece of it alone (h2_pics.h Cursor)
inline bool Texture(const reticlelook::Files& files, const std::string& key, h2::Picture& out, std::string& said, Anim* anim = nullptr)
{
    const size_t bar = key.find('|');
    const std::string lib = bar == std::string::npos ? std::string() : key.substr(0, bar);
    std::string name = bar == std::string::npos ? key : key.substr(bar + 1);
    int frame = 0, piece[4] = {}; // (`piece`: x, y, w, h, as mouse.ini's [Shape] has them; w 0: the whole texture)
    if (const size_t at = name.rfind('@'); at != std::string::npos && sscanf_s(name.c_str() + at + 1, "%d,%d,%d,%d", &piece[0], &piece[1], &piece[2], &piece[3]) == 4)
        name.resize(at);
    else
        piece[2] = 0;
    if (const size_t hash = name.rfind('#'); hash != std::string::npos)
        frame = atoi(name.c_str() + hash + 1), name.resize(hash);
    const std::string path = "DATA\\" + lib;
    utf::Source s;
    std::vector<uint8_t> none;
    if (lib.empty() || !files.ReadPart(path, 0, 0, none, &s.size))
        return said = path + " missing", false;
    s.read = [&files, path](uint64_t at, size_t n, std::vector<uint8_t>& o) { return files.ReadPart(path, at, n, o, nullptr); };
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(s, "\\texture library\\" + IconLower(name) + "\\");
    out = h2::Picture();
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    bool found = false, up = false;
    const bool decoded = FirstLevel(leaves, w, h, px, found, up);
    Anim a;
    if (!found && AnimOf(leaves, a)) // (an animated entry: frame `frame`'s child, cut to its rectangle)
    {
        if (anim)
            *anim = a;
        const Anim::Frame& f = a.frames[static_cast<size_t>(frame >= 0 ? frame % a.count : 0)];
        const std::string child = name + "_" + std::to_string(f.child);
        bool childFound = false;
        if (!FirstLevel(utf::LeavesOf(s, "\\texture library\\" + IconLower(child) + "\\"), w, h, px, childFound, up))
            return said = child + " (a frame of " + name + ") in " + lib + (childFound ? " does not decode" : " is missing"), false;
        const auto at = [](float v, int side) { return std::clamp(static_cast<int>(std::lround(v * side)), 0, side); };
        const int x0 = at(std::min(f.uv[0], f.uv[2]), w), x1 = at(std::max(f.uv[0], f.uv[2]), w);
        const int y0 = at(std::min(f.uv[1], f.uv[3]), h), y1 = at(std::max(f.uv[1], f.uv[3]), h);
        if (x1 <= x0 || y1 <= y0)
            return said = name + "'s frame " + std::to_string(frame) + " in " + lib + " is empty", false;
        std::vector<uint32_t> cut;
        if (!montage::Piece(px, w, h, up, x0, y0, x1 - x0, y1 - y0, cut)) // (its rows counted as stored, as any piece's)
            return said = name + "'s frame " + std::to_string(frame) + " in " + lib + " lies outside it", false;
        px.swap(cut), w = x1 - x0, h = y1 - y0, up = false;
    }
    else if (!found)
    {
        constexpr int kSide = 64;
        out.n = kSide, out.argb.assign(kSide * kSide, 0xFFFFFFFFu), Roomed(out);
        return said = name + " is not in " + lib + ": the material's own colour, white, as the game draws it", true;
    }
    else if (!decoded)
        return said = name + " in " + lib + " does not decode", false;
    // (a library's picture as the boards' window shows it: its first stored row at the foot - a TGA stored from its foot as it decodes, one
    // stored from the top (a DDS: the HD pack's genericnews, its planet stored over its mast) turned over. A piece is the other way: below)
    if (!up)
    {
        for (int y = 0; y < h / 2; ++y)
            std::swap_ranges(px.begin() + static_cast<std::ptrdiff_t>(y) * w, px.begin() + static_cast<std::ptrdiff_t>(y + 1) * w, px.begin() + static_cast<std::ptrdiff_t>(h - 1 - y) * w);
        up = true;
    }
    if (piece[2])
    {
        // (counted and turned as a montage's tile: buttonmontage.h Piece, the one rule. The cursor's own texture is a TGA stored from its foot)
        std::vector<uint32_t> cut;
        if (!montage::Piece(px, w, h, up, piece[0], piece[1], piece[2], piece[3], cut))
            return said = "a piece of " + name + " in " + lib + " lies outside it", false;
        px.swap(cut), w = piece[2], h = piece[3];
    }
    const int n = std::max(w, h);
    out.n = n, out.argb.assign(static_cast<size_t>(n) * n, 0u);
    for (int y = 0; y < h; ++y)
        std::copy_n(px.begin() + static_cast<std::ptrdiff_t>(y) * w, w, out.argb.begin() + static_cast<std::ptrdiff_t>(y + (n - h) / 2) * n + (n - w) / 2);
    // halved (each texel the mean of four) while over an item picture's side (itemicon::kMost): a page shows one at a time
    while (out.n > itemicon::kMost)
    {
        if (out.n % 2) // (an odd side: one clear row and column first, so the halving never stops above the item rule's side)
        {
            const int e = out.n + 1;
            std::vector<uint32_t> even(static_cast<size_t>(e) * e, 0u);
            for (int y = 0; y < out.n; ++y)
                std::copy_n(out.argb.begin() + static_cast<std::ptrdiff_t>(y) * out.n, out.n, even.begin() + static_cast<std::ptrdiff_t>(y) * e);
            out.argb.swap(even), out.n = e;
        }
        const int m = out.n / 2;
        std::vector<uint32_t> half(static_cast<size_t>(m) * m);
        for (int y = 0; y < m; ++y)
            for (int x = 0; x < m; ++x)
            {
                uint32_t sum[4] = {};
                for (int k = 0; k < 4; ++k)
                {
                    const uint32_t c = out.argb[static_cast<size_t>(2 * y + k / 2) * out.n + 2 * x + k % 2];
                    for (int ch = 0; ch < 4; ++ch)
                        sum[ch] += (c >> (8 * ch)) & 0xFF;
                }
                half[static_cast<size_t>(y) * m + x] = (sum[0] + 2) / 4 | ((sum[1] + 2) / 4) << 8 | ((sum[2] + 2) / 4) << 16 | ((sum[3] + 2) / 4) << 24;
            }
        out.argb.swap(half), out.n = m;
    }
    return Roomed(out), true;
}
} // namespace h2picread
