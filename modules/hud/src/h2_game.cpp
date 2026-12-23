// HUD 2's new renderer in the game (h2_game.h): the frame built from the model, its plan drawn through
// core\game\render_blocks.h (h2_blocks.h makes its layers), the input facts' actions performed with the game's own target call.
#include "h2_game.h"
#include "arch_dress_read.h"
#include "archlook.h"
#include "h2_blocks.h"
#include "h2_gamefill.h"
#include "h2_making.h"
#include "h2/h2_house.h"
#include "h2_head.h"
#include "h2_housetype.h"
#include "h2_livecells.h"
#include "h2_manfill.h"
#include "h2_pics.h"
#include "h2_reads.h" // (the world pass: ShipSeenNow, FrameNo)
#include "h2/h2_input.h"
#include "h2/h2_middle.h"
#include "h2/h2_lb.h"
#include "h2/h2_edges.h"
#include "h2/h2_arch12.h"
#include "h2/h2_hudlook.h"
#include "h2/h2_pattern.h"
#include "h2/h2_kinds.h"
#include "h2/h2_sense.h"
#include "h2/h2_damage.h"
#include "h2/h2_sphere.h"
#include "h2/h2_shiphouse.h"
#include "h2/h2_rules.h"
#include "h2/h2_text.h"
#include "h2/h2_travel.h"
#include "h2/h2_itemlook.h"
#include "h2/h2_winlay.h" // (GroundOf)
#include "h2/h2_winlook.h"
#include "nnstrip.h" // (a press on a Neural Net window's button)
#include "reticle_view.h"

#include "clock.h"
#include "game/fl.h"
#include "game/baseinfo.h"
#include "game/coreframe.h"
#include "game/fontcache.h"
#include "game/gamedata.h"
#include "game/letterworker.h"
#include "game/fontraster.h"
#include "game/gamefont.h"
#include "game/hostcalls.h"
#include "game/hudsize.h"
#include "game/ini.h"
#include "game/render_blocks.h"
#include "game/render_copy.h"
#include "game/screens/modwindows.h"
#include "game/space.h"
#include "log.h"
#include "str.h"
#include "text.h"
#include "settings_bus.h"
#include "ui/glyphs.h"
#include "ui/hud_rows.h"
#include "ui/subsbox.h"
#include "ui/typeblock.h"
#include "ui/uiopt.h"
#include "ui_meta.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <memory>

namespace h2game
{
namespace
{
// a mod's window in our frame (ModFrames): its window's id; its pane's `at`, which no page's free pane has, so none who asks for his own gets it
constexpr char kModFrame[] = "mod";
constexpr int kModPane = 15;
std::wstring Chars()
{
    std::wstring s;
    for (wchar_t c = 0x20; c < 0x7F; ++c)
        s += c;
    for (wchar_t c = 0xA0; c <= 0xFF; ++c)
        s += c;
    return s;
}
// The face a voice is drawn in: the base's Body the label face as the kit asks it (gamefont), PX4's words' weight - the same type the
// bench's core draws (tools\bench\flight\host.cpp) -; its one voice beside it Italic, that face with GDI's italic flag (the face has
// no italic file: GDI slants the upright, type_scheme.tsv's BASE Italic row; h2_paint.cpp TypeFor); a house's type: its voice's face,
// weight and slant from the shipped scheme, only when its faces were loaded (h2_housetype.h). False: none, the base face draws it
bool FaceOf(const char* type, int voice, letters::Face& out)
{
    const h2::TypeFaction* t = type && type[0] ? h2housetype::Type(type) : nullptr;
    if ((type && type[0] && !t) || (!t && voice != h2::kBody && voice != h2::kItalic) || voice < 0 || voice >= h2::kVoices)
        return false;
    out = t ? letters::Face{h2housetype::FaceW(t->v[voice]), t->v[voice].weight, t->v[voice].italic} : letters::Face{gamefont::LabelFace(), gamefont::LabelWeight(), voice == h2::kItalic};
    return true;
}
// ... its raster, built once (core\game\fontcache.h: in memory, and its files in the game's folder)
// (the rasters asked and their time, for `hud2 core trace`: a frame's line says what its type cost; each thread its own - the
// worker's making, Making below, is no frame's cost)
thread_local unsigned g_rasters = 0;
thread_local long long g_rasterTicks = 0;
bool RasterVoice(void*, const char* type, int voice, int px, render::Raster& out)
{
    letters::Face f;
    if (!FaceOf(type, voice, f))
        return false;
    static const std::wstring chars = Chars();
    const long long t0 = flclock::CostTicks();
    const bool ok = fontcache::Rasterize(out, f.name.c_str(), px, f.weight, chars, f.italic, fontcache::Folder());
    ++g_rasters, g_rasterTicks += flclock::CostTicks() - t0;
    return ok;
}
bool RasterFace(void*, int px, render::Raster& out) { return RasterVoice(nullptr, "", h2::kBody, px, out); }
// ... and its letters past those, made by use
bool LettersOf(void*, const char* type, int voice, int px, const std::vector<std::wstring>& words, letters::Set& out)
{
    letters::Face f;
    return FaceOf(type, voice, f) && fontcache::Letters(out, f.name.c_str(), px, f.weight, f.italic, words, fontcache::Folder());
}
// a house type's one size scale (type_scheme.tsv's share); 1 the base
float ShareOf(void*, const char* type)
{
    const h2::TypeFaction* t = h2housetype::Type(type);
    return t ? t->share / 100.0f : 1.0f;
}
// the approved arch's solve at the full size (as the unit tests hand it)
bool ArchSolve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
// ... at a size and with its energy band (the arch finish, h2_arch12.h: FrameIn::archSolveAt)
bool ArchSolveAt(float W, float H, float fit, bool band, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = fit;
    return reticleview::Solve(s, band, g);
}
bool SetTarget(void*, uint32_t id) { return space::SetTarget(id); }

struct Clicks // one kind's boxes of the last frame drawn
{
    h2::ActionKind kind;
    const char* from;
    Box at[14] = {}; // (hud2_click.cpp's row slots; a maneuver's five; the list's five filter tabs; the goal panel's three tabs, close, two arrows, eight rows)
    int n = 0;
};
struct State
{
    std::unique_ptr<h2::Frame> frame;
    h2::FontSource fonts{nullptr, RasterFace, RasterVoice, ShareOf, LettersOf};
    renderblocks::Gpu gpu;
    h2blocks::Lists lists;
    std::vector<renderblocks::Cut> cuts; // (the last frame's: ModCuts)
    u32 cutAt = 0;                       // ... and when that was (coreframe::g_frame)
    h2::Focus focus;
    Clicks clicks[7] = {{h2::ActionKind::Target, "list (click)"}, {h2::ActionKind::Maneuver, "maneuvers (click)"}, {h2::ActionKind::Filter, "list tabs (click)"},
                        {h2::ActionKind::NnWindow, "Neural Net (click)"}, {h2::ActionKind::Arrow, "edge arrow (click)"}, {h2::ActionKind::Panel, "panel title (click)"},
                        {h2::ActionKind::Goal, "goal panel (click)"}};
    Box els[h2::kElKinds] = {}; // the last built frame's shown elements, as shares of its screen (ElementShare)
    bool elShown[h2::kElKinds] = {};
    float lastW = 0, lastH = 0; // its screen (RowShare)
    unsigned built = 0, drawn = 0, refused = 0, deviceRefused = 0;
    std::string why;
    long long waitFrom = 0; // since when the HUD waits for the worker (flclock::CostTicks; 0: it does not)
    std::string answers; // the last action's answer
    bool logged = false, loggedEmptied = false, loggedOver = false, loggedCleared = false, loggedFull = false; // (a cause said once: the device; h2::Cost's profiles, its atlas)
    size_t picsOut = 0;       // the most pictures a frame had no room for (h2::Cost::picsOut), said at each new most
    h2::StandIn standIn;      // the data-unknown stand-in's numbers (the approved look: h2_standin.h)
    bool middleDrew = false;  // the last Draw drew the middle's cursor (MiddleDrew)
    bool travelDrew = false;  // the last Draw drew the travel element (TravelDrew)
    bool typingDrew = false;  // the last Draw drew the typing box (TypingDrew)
    bool nnRadiation = false, nnTractor = false, shieldsDown = false; // ... the panel's RADIATION row, its TRACTOR ACTIVE, the arch's SHIELDS DOWN (NnRadiationDrew)
    int nnMods = 0; // ... its rows of mods' own alerts (NnModsDrew)
    bool groupsDrew = false; // (GroupsDrew)
    bool pickerDrew = false, goalsDrew = false; // the last Draw drew the pad's picker / goal panel (LbPickerDrew)
    bool subsDrew = false;    // the last Draw drew the subtitles (SubsDrew)
    bool standing = false;    // the last Draw built its frame (Standing)
    h2::HudLook hud; // the whole-HUD look (h2_hudlook.h, his 9 Dec answers)
    uint32_t cruiseTone = 0;  // the ship's cruise colour (PatternsFill; 0: none read yet, the house's travel colour meanwhile)
    const char* cruiseSaid = "not asked yet";
    h2::SenseLook sense;      // the sensor-range cue's look (h2_sense.h)
    h2::SenseCarry senseCarry; // the sensor-range rule's carry (SenseFill)
    h2::Patterns patterns;    // the meters' patterns handed in, made from...
    std::string patternsFrom; // ... the look of this print, or the reason none came ("": not made yet)
    uint32_t patternsShip = 0; // ... the ship whose look they are (its archetype; 0 none)
    h2::BarLooks barLooks;    // what the other ships' bars wear (BarLooksFill), asked for...
    std::vector<std::pair<int, uint32_t>> barsAsked; // ... these; whether one is still being read
    bool barsWait = false;
    // TEST ONLY `hud2 core trace` (default off: traceLeft 0, nothing below runs): the next frames' cost lines (the bench's
    // core_time_frames.tsv columns, tools\bench\h2time.h kFrameHeader) and, asked, each frame's model as text (h2_text.h)
    int traceLeft = 0, traceFrames = 0;
    bool traceModels = false;
    flclock::CycleRate traceRate; // (made again when a trace is asked: own_us)
    std::string traceLines, traceText;
    void* copyDev = nullptr; // the device and the answer of the guard's copy last said in the log (CopyScene)
    rendercopy::Why copyWhy = rendercopy::Why::NoDevice;
    // the in-world list (WorldPass): the HUD frame it last drew in and last came in, why the last pass drew nothing, its passes
    // drawn and not, the vertices and the time (us) of the drawn ones
    uint32_t worldAt = 0, worldCame = 0;
    const char* worldWhy = "no frame with the sphere yet";
    // ... whether that is for want of the hook or the depth, not of the view, and that it was said (WorldSay); the HUD frame that
    // last drew the sphere in flight, the one that last drew its rings over the own ship for that want, and since when (s) in a row
    bool worldLost = false, worldSaid = false;
    uint32_t worldFlew = 0, worldOver = 0;
    double worldOverT = 0;
    unsigned worldDrawn = 0, worldNot = 0;
    unsigned long long worldVerts = 0;
    double worldUs = 0, worldUsMost = 0, worldDrawUs = 0; // (the whole pass with the camera's read and the place's solve, which
                                                          // the frame then takes; the device's part alone)
    unsigned worldSlow = 0, worldMostAt = 0;  // passes over 1 ms; the pass (its count) the slowest was
    float worldShift = 0, worldShiftMost = 0; // the sphere's middle from the ship's box's, px: the last pass's, the most
    float worldDrift = 0; // the most the ship's box moved between the world pass's read and the frame's own (Draw), px
    std::vector<h2::V> worldList; // (its room kept)
};
State g;
// the scene copied on the card for the wash-out guard (render_blocks.h Over), and that copy given back before a Reset
const char* CopyScene(void* dev, int w, int h, void*& tex)
{
    // (Use::Scene: the copy is read only as the background behind the panels, its gate render_copy.h's rule for that use)
    const rendercopy::Why why = rendercopy::CopyRegion(dev, 0, 0, w, h, tex, rendercopy::Use::Scene);
    const char* code = nullptr; // (closed: the device code the gate read, the reason's own words)
    if (why == rendercopy::Why::Closed)
        rendercopy::GateOf(dev, &code, rendercopy::Use::Scene);
    if (g.copyDev != dev || g.copyWhy != why) // (the log: once a device and answer)
    {
        g.copyDev = dev, g.copyWhy = why;
        Log("hud2 core: the wash-out guard's copy of the scene: %s%s%s%s", rendercopy::WhyName(why), code ? ": " : "", code ? code : "",
            why == rendercopy::Why::Ok ? "" : " - its fallback drawn");
    }
    return why == rendercopy::Why::Ok ? nullptr : code ? code : rendercopy::WhyName(why);
}
void SceneLost() { renderblocks::Lost(g.gpu); }
// the automatic house, kept by the ship it was picked for for the session (HouseFill; GiveBack keeps it)
struct HouseKept
{
    uint32_t ship = 0; // the archetype id picked for (0: none yet)
    h2::ShipHousePick pick;
    std::string house, said; // the frame's house and why (the last HouseFill)
    unsigned waited = 0;     // frames with auto and a ship key while the worker had not answered for it
};
HouseKept gh;
// The houses the frame may wear, read once a session from the files shipped beside the DLL (EXE\FLvibed\houses\*.json, one
// a house, h2_house.h HouseAdd; moddable) and each house's arch dress from houses\dresses\ (the file its row names), by the
// worker (FilesReady). A missing folder, a file that does not read or a dress that does not: said (`hud2 core status`),
// and that house draws the base look and HUD 2's own cells (fails closed: never a half-read house).
struct HousesRead
{
    bool read = false;
    std::string dir; // EXE\FLvibed\houses\ (ends in a backslash)
    h2::HouseSet set;
    std::string said;
    std::vector<std::pair<std::string, std::unique_ptr<archdress::Dress>>> dresses; // by house id (null: none, or not read)
};
HousesRead ghs;
// a file's bytes as text (false: missing, unreadable or over 1 MB, which no house or dress file comes near)
bool FileText(const std::string& path, std::string& out)
{
    const HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart >= 0 && size.QuadPart <= (1 << 20);
    if (ok)
    {
        out.assign(static_cast<size_t>(size.QuadPart), '\0');
        DWORD got = 0;
        ok = out.empty() || (ReadFile(h, &out[0], static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size());
    }
    CloseHandle(h);
    return ok;
}
void ReadHouses(HousesRead& o)
{
    o.read = true;
    o.dir = ini::DataPath("") + "..\\EXE\\FLvibed\\houses\\";
    std::vector<std::string> names;
    WIN32_FIND_DATAA fd;
    const HANDLE f = FindFirstFileA((o.dir + "*.json").c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE)
    {
        do
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                names.push_back(fd.cFileName);
        while (FindNextFileA(f, &fd));
        FindClose(f);
    }
    std::sort(names.begin(), names.end());
    for (const std::string& n : names)
    {
        std::string text;
        if (!FileText(o.dir + n, text))
            o.said += "houses: " + n + ": cannot read it (left out)\n";
        else
            h2::HouseAdd(n, text, o.set, o.said);
    }
    char b[160];
    snprintf(b, sizeof b, "houses: %zu read of %zu files in EXE\\FLvibed\\houses\\%s", o.set.rows.size(), names.size(),
             names.empty() ? " (none: every house draws the base)" : "");
    o.said = std::string(b) + "\n" + o.said;
    Log("hud2 core: %s", b);
    for (const h2::HouseRow& r : o.set.rows)
        if (!r.id.empty() && !r.dress.empty())
        {
            auto d = std::make_unique<archdress::Dress>();
            std::string text, why;
            if (!FileText(o.dir + "dresses\\" + r.dress, text))
                why = "cannot read it";
            else if (!archdress::Read(text, *d, why))
                d.reset();
            if (!why.empty())
                o.said += "dress of " + r.id + ": dresses\\" + r.dress + ": " + why + " (HUD 2's own cells drawn)\n", d.reset();
            else
                d->file = r.dress;
            o.dresses.push_back({r.id, std::move(d)});
        }
}
// the house's arch dress (null: the base, a house with no row or no dress, or a dress file that did not read: said)
const archdress::Dress* DressOf(const std::string& house)
{
    const h2::HouseRow* r = h2::HouseById(&ghs.set, house);
    for (const auto& k : ghs.dresses)
        if (r && k.first == r->id)
            return k.second.get();
    return nullptr;
}
constexpr char kLayoutKey[] = "standard"; // the layout's look in layout.tsv. No look of that key: the layout refused with the key in
                                          // its reason, HUD 2's flight off and the game's own HUD up (StoodDown, Status)
// The looks of the parts that are data (h2_game.h Part), read once while HUD 2 stays on (GiveBack) from EXE\FLvibed\looks\ (FilesReady), each by its
// ReadLook (h2_lookfile.h: fails closed, with the line; a draft row refused, Drafts' default), the file's first look worn - but the layout's,
// the look of the key the game draws (kLayoutKey). A part not read is off; said.
struct Looks
{
    bool read = false;
    std::string dir;       // EXE\FLvibed\looks\ (ends in a backslash)
    bool on[kParts] = {};
    std::string said[kParts];
    h2::MiddleLook middle;
    h2::TravelLook travel;
    h2::LbLook lb;
    h2::EdgesLook edges;
    h2::ArchFinLook arch;
    h2::SphereLook sphere;
    h2::WinLook windows;
    h2::ItemLook items;
    h2::ShipLook ships;
    h2::DamageLook damage;
    h2::Layout layout;
    h2::Look look = h2::BaseLook(); // the look handed to the frame: the base with the items' numbers of their file
};
Looks gl;
h2::ShipPics g_shipPics; // the live ships' pictures after the last frame (Draw; FrameIn::ships)
// the live ships asked for and a stand-in shown: why (h2::ShipsNotShown), for `hud2 core status`; each reason
// that does not pass by itself logged once ("live ships asked, none shown: ..."), until HUD 2 leaves
struct LiveSaid
{
    uint32_t frames = 0, without = 0, run = 0; // frames built with it on; ... of them with a stand-in; ... of those in a row now
    std::string last;                          // the last such frame's reason, with its ship
    std::vector<std::string> said;             // (the reasons logged, without the ship)
    void Note(bool shown, uint32_t id, const std::string& why, bool waits)
    {
        ++frames;
        if (shown)
            return void(run = 0);
        ++without, ++run;
        char head[32] = "";
        if (id)
            snprintf(head, sizeof head, "%08X: ", id);
        last = head + why;
        if (!waits && std::find(said.begin(), said.end(), why) == said.end())
            said.push_back(why), Log("hud2 core: live ships asked, none shown: %s (each reason logged once)", last.c_str());
    }
    std::string Line() const
    {
        char b[96];
        snprintf(b, sizeof b, "live ships asked: %u frames, a stand-in in %u (%u in a row now)", frames, without, run);
        return std::string(b) + (last.empty() ? "" : "; the last: " + last) + "\n";
    }
} g_liveSaid;
const char* const kPartNames[kParts] = {"middle", "travel", "lb", "edges", "arch", "sphere", "windows", "items", "ships", "damage", "layout"}; // (a part's file: <name>.tsv)

// one part's look `key` (empty: the file's first) from a file, `said` what it reads as; a refusal (why) leaves the look it
// had (and its `on`)
bool ReadPart(Looks& o, int part, const std::string& path, const std::string& key, std::string& said, std::string& why)
{
    std::string text;
    if (!FileText(path, text))
        return why = "cannot read " + path, false;
    if (!h2::lookfile::NoQuestion(text, why))
        return why = path + " refused: " + why, false;
    auto read = [&](auto& look) {
        if (!h2::ReadLook(text, key, look, why))
            return why = path + " refused: " + why, false;
        said = "look " + look.key;
        return true;
    };
    if (!(part == kPartMiddle   ? read(o.middle)
          : part == kPartTravel ? read(o.travel)
          : part == kPartLb     ? read(o.lb)
          : part == kPartEdges  ? read(o.edges)
          : part == kPartArch   ? read(o.arch)
          : part == kPartSphere ? read(o.sphere)
          : part == kPartItems  ? read(o.items)
          : part == kPartShips  ? read(o.ships)
          : part == kPartDamage ? read(o.damage)
          : part == kPartLayout ? read(o.layout)
                                : read(o.windows)))
        return false;
    if (part == kPartItems)
        o.look.item = o.items.pic;
    o.on[part] = true;
    return true;
}
const char* ShippedLook(Looks& o, int part)
{
    std::string said, why;
    o.on[part] = false;
    if (part == kPartItems)
        o.look.item = h2::ItemPic(); // (none: no item's picture)
    const bool ok = ReadPart(o, part, o.dir + kPartNames[part] + ".tsv", part == kPartLayout ? kLayoutKey : std::string(), said, why);
    o.said[part] = ok ? said : "OFF: " + why + (part == kPartLayout ? " (no element has a place: the new HUD stays off, the game's own HUD stays)" : " (its game piece stays)");
    Log("hud2 core: %s: %s", kPartNames[part], o.said[part].c_str());
    return o.said[part].c_str();
}
void ReadLooks(Looks& o)
{
    o.read = true;
    o.dir = ini::DataPath("") + "..\\EXE\\FLvibed\\looks\\";
    for (int p = 0; p < kParts; ++p)
        ShippedLook(o, p);
}

// What the frame needs from files - the houses with their dresses, the parts' looks, the houses' typefaces - read by the
// looks worker (archlook.h Read), asked during the load (LoadStep) or at the first frame. `done` is set last: until then only
// the worker touches the rest.
struct FilesRead
{
    HousesRead houses;
    Looks looks;
    std::atomic<bool> done{false};
};
std::shared_ptr<FilesRead> g_files;
bool FilesReady()
{
    if (ghs.read && gl.read)
        return true;
    if (!g_files)
    {
        (void)gamefont::LabelFace(); // (the label face is found at its first ask: here, before the worker asks)
        auto f = std::make_shared<FilesRead>();
        const bool houses = !ghs.read;
        if (archlook::Read("the frame's files", [f, houses](const reticlelook::Files&) {
                if (houses)
                    ReadHouses(f->houses);
                ReadLooks(f->looks);
                (void)h2housetype::Type(nullptr);
                f->done = true;
            }))
            g_files = std::move(f);
        return false;
    }
    if (!g_files->done)
        return false;
    if (!ghs.read)
        ghs = std::move(g_files->houses);
    gl = std::move(g_files->looks), g_files.reset();
    return true;
}

// What failed (h2_game.h Stands, StoodDown): an element's shown frames failed running, off at kFaultFrames; the frame's
constexpr int kFaultFrames = 30; // (half a second at 60 fps: a lone bad frame turns nothing off)
struct Fault
{
    std::string row;
    int run = 0;
    bool off = false;
    std::string why;
};
struct Faults
{
    std::vector<Fault> rows;
    std::vector<std::string> staged; // (TEST ONLY `hud2 core fail`)
    int refused = 0;                 // frames refused running
    bool late = false;               // ... the last of them only waited for the worker
};
Faults gf;
void FaultNote(const char* row, bool ok, const std::string& why)
{
    if (ok && gf.rows.empty())
        return;
    auto f = std::find_if(gf.rows.begin(), gf.rows.end(), [&](const Fault& x) { return x.row == row; });
    if (ok)
    {
        if (f != gf.rows.end())
            gf.rows.erase(f);
        return;
    }
    if (f == gf.rows.end())
        gf.rows.push_back(Fault()), f = gf.rows.end() - 1, f->row = row;
    if (f->off)
        return;
    f->why = why;
    if (++f->run >= kFaultFrames)
        f->off = true, Log("hud2 core: %s OFF after %d failed frames running: %s (its game piece back)", f->row.c_str(), f->run, f->why.c_str());
}
void FaultsStep(const h2::Frame& fr)
{
    for (const h2::ElementOut& e : fr.els)
        if (e.row && e.shown)
            FaultNote(e.row->id, e.ok, e.why);
}
void FrameRefused(const std::string& why)
{
    gf.late = false;
    if (++gf.refused == kFaultFrames)
        Log("hud2 core: no frame for %d running: %s (the game's HUD back until one draws)", kFaultFrames, why.c_str());
}

h2::RulesCarry grules; // HUD 2's rules' carry (RulesFill; GiveBack forgets the situation's, the flight's end each warning's start too)
const h2::SitCarry& gsit = grules.situation;

// The meters' patterns (h2\h2_pattern.h) from the looks worker (archlook.h: one job, the newest key asked; null until
// answered), asked with the model's own keys (PatternKey, as the bench asks kitlist); made again only when the look's print
// or the reason none came changes; while the worker resolves another key (a part lost in flight) the ones in hand stay. With them the ship's cruise colour for the
// whole-HUD look (h2_hudlook.h CruiseToneOf: the arch's rim cycles with it while cruise is disrupted; 0: the house's travel
// colour). True: the worker has this key still to answer.
bool PatternsFill(const h2::Model& m)
{
    const reticlelook::Key key = h2::PatternKey(m.own, &m.weapons); // (the weapons too: the energy meter's shot colours)
    std::string print, why;
    const reticlelook::Look* look = nullptr;
    // (a page or the letterbox over the flight names the ship alone: the ones in hand are the same ship's with all it carries, and stay -
    // else the frame after it draws a shield with no pattern until the worker has answered again)
    if (key.ship && key.ship == g.patternsShip && !key.shield && !key.engine && !key.thruster)
        return false;
    if (h2::PatternKeyEmpty(key))
        why ="no equipment keys in the model (not flying, or none read)";
    else if (!(look = archlook::For(key, &print)))
    {
        if (archlook::Waiting(key))
            return true;
        why = archlook::Status();
    }
    g.patternsShip = look ? key.ship : 0;
    const std::string from = look ? "look " + print : why;
    if (from == g.patternsFrom)
        return false;
    h2::PatternsOf(look, why, g.patterns, print);
    g.patternsFrom = from;
    g.cruiseTone = h2::CruiseToneOf(&g.patterns, 0, &g.cruiseSaid);
    Log("hud2 core: cruise colour #%06X (%s; %s)", g.cruiseTone, g.cruiseTone ? g.cruiseSaid : "none read: the house's travel colour",
        look ? g.patterns.meter[h2::kPatEngine].effect.c_str() : why.c_str());
    return false;
}

// The other ships' bars' pictures (h2\h2_barlook.h) from the looks worker, each archetype's once a session (archlook.h Worn): made
// again when the ships shown change, or one still being read has come - its bars are plain until then, the frame never waits
void BarLooksFill(const h2::Model& m)
{
    std::vector<std::pair<int, uint32_t>> asked = h2::BarLooksAsked(m);
    if (asked == g.barsAsked && !g.barsWait)
        return;
    g.barsAsked = std::move(asked), g.barsWait = false;
    h2::BarLooks now;
    for (const auto& [band, arch] : g.barsAsked)
    {
        h2::BarLooks::One one;
        one.band = band, one.arch = arch;
        g.barsWait |= !archlook::Worn(one);
        now.all.push_back(std::move(one));
    }
    g.barLooks = std::move(now);
}

// The windows' look a frame is made with: the file's, or a copy with the test verb's plate over it (TEST ONLY: g_testPlate,
// `hud2 core dock plate`; a copy a thread, so the worker's making reads its own)
static const h2::WinLook& WindowsLookNow(const h2::WinLook& file)
{
    if (g_testPlate < 0)
        return file;
    thread_local h2::WinLook tried;
    tried = file;
    tried.plate = static_cast<float>(g_testPlate);
    return tried;
}
// What a frame is made from, but for the model (h2_frame.h FrameIn): the approved looks and every approved part, over what is
// handed in - the game's thread its own (g, gl), the worker's making its copies
h2::FrameIn FrameInOf(const h2::Model& m, const h2::Focus& focus, const h2::Patterns& patterns, const h2::BarLooks& barLooks, uint32_t cruiseTone, const Looks& k,
                      const Pictures& pictures)
{
    h2::FrameIn in;
    in.fonts = &g.fonts, in.look = &k.look, in.archSolve = ArchSolve;
    in.laterLetters = letterworker::Run;
    in.houses = &ghs.set, in.dress = DressOf(m.given.house); // (the house HouseFill picked: hud_house over the flown ship's)
    in.focus = &focus; // (the pad's focus the last Input moved: its row draws SELECTED)
    in.dataUnknown = &g.standIn;
    in.patterns = &patterns, in.barLooks = &barLooks;
    in.buttons = true, in.faceColours = m.input.family.Has() && glyphs::FaceColours(static_cast<glyphs::Family>(m.input.family.v));
    in.middle = k.on[kPartMiddle] ? &k.middle : nullptr;
    in.travel = k.on[kPartTravel] ? &k.travel : nullptr;
    in.lb = k.on[kPartLb] ? &k.lb : nullptr;
    in.edges = k.on[kPartEdges] ? &k.edges : nullptr;
    in.windows = k.on[kPartWindows] ? &WindowsLookNow(k.windows) : nullptr;
    in.pictures = &pictures;
    if (k.on[kPartArch])
        in.archFin = &k.arch, in.archSolveAt = ArchSolveAt;
    in.hud = &g.hud, in.cruiseTone = cruiseTone;
    in.sense = &g.sense;
    in.wires = uiopt::Get().hudWireframes; // (the view itself, `wire`, is the game thread's: Draw)
    in.sphere = k.on[kPartSphere] && k.on[kPartEdges] ? &k.sphere : nullptr; // (as Stands says)
    in.damage = k.on[kPartDamage] ? &k.damage : nullptr;
    in.layout = k.on[kPartLayout] ? &k.layout : nullptr; // (none: no frame - Draw does not ask one, StoodDown)
    for (const Fault& f : gf.rows) // (an element that is off is not tried: h2_game.h Stands)
        if (f.off)
            in.fail.push_back(f.row);
    in.fail.insert(in.fail.end(), gf.staged.begin(), gf.staged.end());
    return in;
}

// the flown ship's own house is still to come (HouseFill: the base is not shown meanwhile)
bool HouseAsked(const h2::Model& m)
{
    const uint32_t ship = h2::PatternKey(m.own).ship;
    return h2::HouseSettingAuto(coreframe::opts.hudHouse) && ship && ship != gh.ship;
}
std::shared_ptr<Making> g_making, g_madeFrom; // (h2_making.h: the one running; the one the standing frame came from)
// the frame that stood before the standing one, with what it came from: a page opened in flight and the flight's HUD under it are
// two frames, and the close has its own back at once (Draw). What it carries is safe over any gap: how hectic it is starts anew after a
// second without a frame (h2_hectic.h Step), who is here then is no newcomer (h2_newcomer.h), a hit's flash is by its age (h2_hudlook.cpp
// HudTint), the life's clock moves on by a second at most (h2_life.cpp LifeStep); a load drops it (Forget)
struct Aside
{
    std::unique_ptr<h2::Frame> frame;
    std::shared_ptr<Making> from;
};
Aside g_aside;
bool AsideFits(const h2::Model& m, const h2::FrameIn& in) // (the same ship's too: its looks are in nearly every block)
{
    auto ship = [](const h2::Model& q) { return q.own.shipKey.Has() ? q.own.shipKey.v : 0; };
    return g_aside.frame && g_aside.from && g_aside.frame->MadeFor(m, in) && ship(g_aside.from->m) == ship(m);
}
bool g_older = false; // the frame that stands is of the flight before a load: another is made in its place, on its letters (Draw)
std::vector<std::string> g_stood; // the pages the frame showed that another takes the place of, until that one is drawn (Draw; h2::Frame::Arrive)
void SwapAside()
{
    std::swap(g.frame, g_aside.frame), std::swap(g_madeFrom, g_aside.from), g_older = false; // (none waits aside over a load: Forget)
    NewLists(g.lists), g.gpu.texFrom = nullptr; // (the card holds the other's: sent whole)
    for (renderblocks::Gpu::Map& map : g.gpu.light)
        map.from = nullptr;
    if (g.frame)
        g.frame->AtOnce(), g.frame->Arrive(g_stood); // (but its page, if it has one: that comes)
}
Ahead g_ahead;                               // (... and the one made while the game loads)
// One made for `m` (h2_making.h: `frame` the one that stood, `ahead` the one made while the game loaded, null: none): asked of
// the worker; null: it takes none (Draw's `later` says why). `lettersOnly`: itself one made ahead.
std::shared_ptr<Making> MakeFrame(const h2::Model& m, const Pictures& pictures, std::unique_ptr<h2::Frame> frame, std::shared_ptr<Making> ahead,
                                  bool lettersOnly = false)
{
    auto k = std::make_shared<Making>();
    k->lettersOnly = lettersOnly;
    Log("hud2 core: %s asked of the worker: scene %d, %dx%d, size %d, house \"%s\", ship %08X%s", lettersOnly ? "the letters ahead" : "a frame", m.given.scene,
        m.given.W, m.given.H, m.given.hudSize, m.given.house.c_str(), m.own.shipKey.Has() ? m.own.shipKey.v : 0, frame ? ", over the one that stood" : "");
    auto looks = std::make_shared<const Looks>(gl);
    k->m = m, k->focus = g.focus, k->patterns = g.patterns, k->barLooks = g.barLooks, k->pictures = pictures;
    k->in = FrameInOf(k->m, k->focus, k->patterns, k->barLooks, g.cruiseTone, *looks, k->pictures);
    k->looks = std::move(looks), k->frame = std::move(frame), k->ahead = std::move(ahead), k->kit = hud2kit::LettersInUse();
    return Make(std::move(k));
}

// the player's click on a panel's title: the setting hud_parts with that panel closed, or open again, in its file at once
bool TurnPanel(void*, int part)
{
    const SettingsBus* bus = hostcalls::g.GetSettingsBus ? hostcalls::g.GetSettingsBus() : nullptr;
    hudparts::Mask now = hudrows::Parts();
    now.closed ^= 1u << part;
    return bus && bus->Set("Controller", "hud_parts", hudparts::Write(now).c_str()) && (bus->Save("Controller"), true); // (one the file does not take is owed)
}
std::string Perform(const h2::Model& m, const h2::Action& a)
{
    h2::Outcome o;
    switch (a.kind)
    {
    case h2::ActionKind::Maneuver: o = h2::PerformManeuver(m, a, h2manfill::Press, nullptr); break;
    case h2::ActionKind::Target: o = h2::PerformTarget(m, a, SetTarget, nullptr); break;
    case h2::ActionKind::Arrow: o = h2::PerformArrow(m, a, SetTarget, nullptr); break;
    case h2::ActionKind::Panel: o = h2::PerformPanel(a, TurnPanel, nullptr); break;
    case h2::ActionKind::Filter: o = h2::PerformFilter(a, [](void*, int k) { return hud2::SetListFilter(k); }, nullptr); break;
    case h2::ActionKind::NnWindow: // (as a room's word for it: the one press rule of the Neural Net's windows)
        o = h2::PerformNnWindow(m, a, [](void*, int tab) { nnstrip::Word w; return w.tab = tab, nnstrip::PressWord(w); }, nullptr);
        break;
    default: o.why = "not an action the game performs here"; break;
    }
    char b[240];
    snprintf(b, sizeof b, "action %s subject=%u from=%s seq=%u: %s%s%s\n", h2::ActionName(a.kind), a.subject, a.from.c_str(), a.seq,
             o.answer == h2::Answer::Done ? "done" : "refused", o.why.empty() ? "" : " - ", o.why.c_str());
    g.answers = b;
    Log("hud2 core: %s", b);
    return b;
}

// one traced frame (`hud2 core trace`): its steps' us (CostTicks a..d; a step not reached: the stamp before it), what it
// made (the bench's frame line: tools\bench\h2time.h Step), and its model's text when asked
// `own`: the thread's own cycles in it (flclock::ThreadCycles), written as us at the processor's counter rate: a frame
// whose core_us is far over its own_us was held up by the rest of the PC, not by what it made
void TraceFrame(const h2::Model& m, long long a, long long b, long long c, long long d, unsigned rasters0, long long rasterTicks0,
                unsigned long long own, bool drawn)
{
    static const h2::Frame none; // (a frame being made: nothing of it here)
    const h2::Frame& fr = g.frame ? *g.frame : none;
    const renderblocks::Stats& l = g.gpu.last;
    const long long target = m.target.id.Has() ? static_cast<long long>(m.target.id.v) : m.target.id.IsUnknown() ? -1 : 0;
    char ln[600];
    snprintf(ln, sizeof ln, "%d\t%.6f\t%lld\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%u\t%zu\t%zu\t%d\t%d\t%u\t%u\t%llu\t%u\t%llu\t%llu\t%d\t%s\n", g.traceFrames,
             m.given.t, target, flclock::CostUs(a, b), flclock::CostUs(b, c), flclock::CostUs(c, d), flclock::CostUs(a, d), g.traceRate.Us(own),
             (g_rasterTicks - rasterTicks0) * 1e6 / static_cast<double>(flclock::CostTicksPerSec()), g_rasters - rasters0, fr.cost.sent,
             fr.cost.lookups, fr.cost.atlasRepaint, fr.atlas.Height(), l.layouts, l.blockWrites, static_cast<unsigned long long>(l.keptBytes),
             l.texUploads, static_cast<unsigned long long>(l.texBytes), static_cast<unsigned long long>(l.lightBytes), drawn ? 1 : 0, fr.Made().c_str());
    g.traceLines += ln;
    // (how hectic the flight is and what makes it so, h2_hectic.h: each row's value this moment)
    g.traceLines.pop_back();
    const h2::Hectic& hectic = fr.HecticOf();
    snprintf(ln, sizeof ln, "\t%zu\t%.4f", fr.plan.size(), hectic.now), g.traceLines += ln;
    for (const float v : hectic.held)
        snprintf(ln, sizeof ln, "\t%.3f", v), g.traceLines += ln;
    g.traceLines += '\n';
    if (g.traceModels)
        g.traceText += "# frame " + std::to_string(g.traceFrames) + "\n" + h2text::Write(m);
    ++g.traceFrames, --g.traceLeft;
}
// this frame (at `t`, the HUD's clock) drew the sphere's rings `over` the own ship: said once, after a second of such frames in a
// row for want of the hook or the depth (the view inside the shell: over the ship too, not said). In a row: a HUD frame that did
// not - the rings behind the ship, no sphere, nothing drawn, a menu or a dock - and the second starts anew
void WorldSay(bool over, double t)
{
    if (!over || !g.worldLost)
        return;
    if (g.worldOver + 1 != hud2::FrameNo())
        g.worldOverT = t;
    g.worldOver = hud2::FrameNo();
    if (g.worldSaid || t - g.worldOverT < 1)
        return;
    g.worldSaid = true;
    Log("hud2 core: the threat sphere's rings lie over the own ship, not behind it: %s (logged once)", g.worldWhy);
}
} // namespace

decltype(coreframe::g_frame) g_windowsAt = 0; // the frame that last drew a window, or one on its way out; 0 none (WindowsLeave)
bool WindowsLeave() { return g_windowsAt && coreframe::g_frame - g_windowsAt <= 2; }
void WindowsGone()
{
    if (g.frame && WindowsLeave())
        g.frame->AtOnce(), g.frame->Arrive(); // (but the next page comes)
    g_windowsAt = 0;
}
// WHAT STANDS STANDS WHILE THE NEXT FRAME IS MADE: the HUD's size, its text or its house changed under it (the options page, a setting in flight),
// the worker has a new frame to make, and until that is done the one that stood is drawn on, as it was made and with what is new to say
// (g_stoodGiven: what it was last built for). Else nothing was drawn for 3 to 5 frames. Never another screen's frame, none from before a load
// (LoadStep), and with no page over it none for longer than a wait may last: the worker hangs, `later` has the game's HUD back. Another scene's only for
// spoken lines under the game's bars, which look the same in every scene: a scene in space runs on into flight in mid-line
static h2::Given g_stoodGiven;
static decltype(coreframe::g_frame) g_stoodAt = 0; // the frame that last drew one, 0 none
static long long g_heldFrom = 0;                   // since when one stands on that was made for something else, 0 it was not
static bool Stood() { return g_stoodAt && coreframe::g_frame - g_stoodAt <= 2 && !(g_heldFrom && archlook::WaitOver(archlook::Gone(), flclock::CostUs(g_heldFrom, flclock::CostTicks()) / 1e6)); }
static bool DrawOne(void* device, int sw, int sh, const h2::Model& m, std::string& why, bool held);
static bool Holds(const h2::Model& m)
{
    const bool scene = m.given.scene == g_stoodGiven.scene || (m.given.bars && !m.subs.lines.empty() && !WindowsLeave());
    return g.frame && (WindowsLeave() || Stood()) && scene && m.given.W == g_stoodGiven.W && m.given.H == g_stoodGiven.H;
}
// a scene's subtitle that still has light keeps the letters it came in: the house of the flight after it is worn once it is out (the frame for that made
// meanwhile, or waiting aside)
static bool KeepsLetters(const h2::Model& m)
{
    return m.given.bars && (subsbox::board.held || subsbox::board.crosses > 0) && !WindowsLeave() &&
           std::any_of(m.subs.lines.begin(), m.subs.lines.end(), [](const h2::SubLine& l) { return !l.gone.Has() || l.gone.v < h2::kTalkOutS; });
}
static bool DrawHeld(void* device, int sw, int sh, const h2::Model& m, std::string& why)
{
    if (!g_heldFrom)
        g_heldFrom = flclock::CostTicks();
    h2::Model was = m;
    was.given.hudSize = g_stoodGiven.hudSize, was.given.textPick = g_stoodGiven.textPick, was.given.floor = g_stoodGiven.floor, was.given.house = g_stoodGiven.house;
    was.given.scene = g_stoodGiven.scene;
    return DrawOne(device, sw, sh, was, why, true);
}
bool Draw(void* device, int sw, int sh, const h2::Model& m, std::string& why) { return DrawOne(device, sw, sh, m, why, false); }
// `held`: `m` is as the standing frame was made for (DrawHeld): no other is asked for here
static bool DrawOne(void* device, int sw, int sh, const h2::Model& m, std::string& why, bool held)
{
    // (the frame's three steps timed apart under hud2.core: the HUD 2 profile names which one a slow frame spent; traced:
    // stamped too, `hud2 core trace`, all this thread does here counted)
    const bool tracing = g.traceLeft > 0;
    const unsigned rasters0 = g_rasters;
    const unsigned long long own0 = tracing ? flclock::ThreadCycles() : 0;
    auto own = [&] { return flclock::ThreadCycles() - own0; };
    const long long rasterTicks0 = g_rasterTicks, ta = tracing ? flclock::CostTicks() : 0;
    long long tb = ta, tc = ta;
    g.middleDrew = false; // (set again only at the end of a frame drawn: MiddleDrew)
    g.travelDrew = g.travelDrew && m.given.bars; // (likewise; a frame under the bars, the pause menu's too, has no marks: the flight's answer stands)
    g.typingDrew = g.nnRadiation = g.nnTractor = g.shieldsDown = false, g.nnMods = 0; // (likewise: TypingDrew)
    g.pickerDrew = g.goalsDrew = g.groupsDrew = false; // (LbDrew: the same)
    g.subsDrew = g.standing = false;    // (SubsDrew, Standing: the same)
    for (Clicks& c : g.clicks)
        c.n = 0;
    for (bool& s : g.elShown)
        s = false;
    // not this frame: what it is made from is on its way from the worker (nothing failed), which is hurried; no worker, or a
    // wait longer than anything waits for it, is a frame refused like any other (StoodDown: the game's HUD back)
    auto later = [&](const char* what) {
        const char* no = archlook::DoesNotWork();
        why = no ? no : what;
        archlook::Hurry(true);
        if (!g.waitFrom)
            g.waitFrom = flclock::CostTicks(), archlook::Note("the HUD waits from here");
        if (g.why != why)
            archlook::Note(what);
        if (archlook::WaitOver(archlook::Gone(), flclock::CostUs(g.waitFrom, flclock::CostTicks()) / 1e6))
            FrameRefused(why), ++g.refused, gf.late = true;
        g.why = why;
        if (tracing)
            TraceFrame(m, ta, ta, ta, flclock::CostTicks(), rasters0, rasterTicks0, own(), false);
        return false;
    };
    if (!FilesReady())
        return later("its files are being read");
    if (!gl.on[kPartLayout]) // (no places: no frame is asked; the game's own HUD stays, StoodDown; the status says the line)
        return why = "the layout " + gl.said[kPartLayout], false;
    if (g_making && !held)
    {
        if (!g_making->done)
            return Holds(m) ? DrawHeld(device, sw, sh, m, why) : later("the frame is being made");
    }
    if (g_making && !held && g_making->built && Holds(m))
    {
        // (a page stood on meanwhile, and goes on standing until a frame that fits what is asked for NOW is there: the one made waits aside, taken
        // below if it is that one. In the page's place at once, one made for a size the player has left since took the page away until the next)
        Log("hud2 core: a frame made by the worker in %.1f ms, under a page that stands", g_making->ms);
        g_making->before.reset(), g_making->ahead.reset();
        g_aside.frame = std::move(g_making->frame), g_aside.from = std::move(g_making);
    }
    if (g_making && !held)
    {
        if (g.frame) // (one stood on meanwhile: it waits aside, its pages are no new ones)
        {
            if (WindowsLeave())
                g_stood = g.frame->Pages();
            g_aside.frame = std::move(g.frame), g_aside.from = std::move(g_madeFrom);
        }
        g_madeFrom = std::move(g_making);
        g.frame = std::move(g_madeFrom->frame), NewLists(g.lists), g_older = false;
        if (g.frame)
            g.frame->Arrive(g_stood);
        // what the card's textures were written from: this frame's own, or those of the frame it took them of (Frame::TakeAhead):
        // only what changed is sent; another's, gone by now: the whole
        const h2::Frame* before = g_madeFrom->before.get();
        auto stays = [](const void*& from, const void* own, const void* befores) {
            const bool took = befores && from == befores;
            from = took || from == own ? own : nullptr;
            return took;
        };
        const bool moved = stays(g.gpu.texFrom, &g.frame->atlas, before ? &before->atlas : nullptr);
        for (renderblocks::Gpu::Map& map : g.gpu.light)
            stays(map.from, &g.frame->LightOf(), before ? &before->LightOf() : nullptr);
        g_madeFrom->before.reset(), g_madeFrom->ahead.reset();
        if (!g_madeFrom->lettersWhy.empty())
            Log("hud2 core: not every situation's letters made before the flight: %s", g_madeFrom->lettersWhy.c_str());
        if (!g_madeFrom->built)
            return FrameRefused(g_madeFrom->why), ++g.refused, why = g.why = g_madeFrom->why, g.waitFrom = 0, false;
        Log("hud2 core: a frame made by the worker in %.1f ms%s", g_madeFrom->ms, moved ? ", on the atlas the card has" : "");
    }
    // (the ship's looks before its first frame, and before one in its own house: h2_game.h HouseFill)
    const Pictures* pictures = h2pics::Frame(m.own.shipKey.Has() ? m.own.shipKey.v : 0);
    if (PatternsFill(m) && (!g.frame || HouseAsked(m)))
        return later("the ship's looks are being read");
    BarLooksFill(m);
    h2::FrameIn in = FrameInOf(m, g.focus, g.patterns, g.barLooks, g.cruiseTone, gl, *pictures);
    // (WorldPass, its hook in at the first frame in flight with the sphere; none, or a pass that drew nothing: the hoops over the ship)
    const bool sphereFlies = in.sphere && m.given.scene == h2::kSceneFlight;
    const bool worldPass = sphereFlies && hostcalls::g.InstallWorldPass && hostcalls::g.InstallWorldPass();
    // (no pass came: for want of it only where the frame before flew the sphere too; not flown under a menu or a dock, nor is the
    // pass asked for there, nor yet in the frame that brings the HUD back: hud2.cpp Render, WorldDone, coreframe.cpp OnWorldDone)
    const bool flew = g.worldFlew + 1 == hud2::FrameNo();
    if (sphereFlies)
        g.worldFlew = hud2::FrameNo();
    if (sphereFlies && !worldPass)
        g.worldLost = true, g.worldWhy = "the world pass's hook does not stand";
    else if (worldPass && g.worldCame != hud2::FrameNo())
        g.worldLost = flew, g.worldWhy = flew ? "no third-person world pass came in the last frame (the cockpit, or another hook over the pass)"
                                              : "the sphere's first frame, or its first after a menu or a dock";
    in.frameNo = worldPass ? hud2::FrameNo() : 0, in.hoopsInWorld = in.frameNo && g.worldAt == in.frameNo;
    if (in.hoopsInWorld) // (the camera read again here against the world pass's read: the most its ship box moved since, px)
    {
        const hud2::ShipSeen now = hud2::ShipSeenRead(), &then = hud2::ShipSeenNow();
        for (int i = 0; i < 4 && now.ship && then.ship; ++i)
            g.worldDrift = std::max(g.worldDrift, fabsf(now.box[i] - then.box[i]));
    }
    // (the items' tiles and the edge arrows' rails made by the looks worker; while it does not answer the rails are the frame's)
    in.laterItems = [](std::function<void()> job) { return archlook::Read("a frame's part", [job = std::move(job)](const reticlelook::Files&) { job(); }, true); };
    if (archlook::Works())
        in.later = in.laterItems;
    if (held && !g.frame->MadeFor(m, in)) // (something else changed with it: its look)
        return later("the frame is being made");
    if (g_older && g.frame && m.given.scene == h2::kSceneFlight && !Holds(m)) // (what its elements remember is that flight's: never this one's news)
    {
        if (h2pics::Waiting())
            return later("the install's pictures are being read");
        g_older = false, g_making = MakeFrame(m, *pictures, std::move(g.frame), std::move(g_ahead.made));
        return later("another flight: the frame is being made");
    }
    if (g.frame && !g.frame->MadeFor(m, in) && WindowsLeave())
        g_stood = g.frame->Pages();
    if (const bool fits = AsideFits(m, in); g.frame && !g.frame->MadeFor(m, in) && Holds(m) && (!fits || KeepsLetters(m)))
    {
        if (!fits && !h2pics::Waiting()) // (made over the one aside, as below)
            g_making = MakeFrame(m, *pictures, std::exchange(g_aside, Aside()).frame, m.given.scene == h2::kSceneFlight ? std::move(g_ahead.made) : nullptr);
        return DrawHeld(device, sw, sh, m, why);
    }
    if (const bool fits = AsideFits(m, in); g.frame && !g.frame->MadeFor(m, in) && (fits || !h2pics::Waiting()))
    {
        SwapAside(); // (none aside, or another's: the new one is made over that one, and the one that stood waits aside)
        if (fits)
            Log("hud2 core: the frame that stood before stands again, scene %d", m.given.scene);
        else if (g.frame && g.frame->MadeFor(m, in)) // (another ship's)
            g.frame.reset();
    }
    if (!g.frame || !g.frame->MadeFor(m, in))
    {
        // (what it shows is asked by now - a docked page's goods too -, ahead of it in the worker's queue: made with it)
        if (h2pics::Waiting())
            return later("the install's pictures are being read");
        g_making = MakeFrame(m, *pictures, std::move(g.frame), m.given.scene == h2::kSceneFlight ? std::move(g_ahead.made) : nullptr);
        return later("the frame is being made");
    }
    // the models drawn small, asked only once the frame stands: none is in the worker's line before it (none in a frame the worker makes)
    if (in.sphere)
        in.models = h2pics::Models(renderblocks::SheetMost(g.gpu, device, h2::ModelSheet::kW), g.gpu.sheetWhy);
    in.wire = h2pics::WireNow(m.target.id.Has() ? m.target.id.v : 0);
    // the live ships' pictures as the cells had them after the last frame, with the look's file read: an approved part of the new
    // flight HUD, no switch of its own (the maintainer, 12 Dec 2026, docs\OWNER_WORDS.md:1788 "On with the new HUD"; the one door,
    // huddoor::FlightHud, stands before every call of Draw: hud2.cpp CorePass, DockStands). The card asks (h2_panels_card.cpp CardView);
    // its cost: about 0.3 ms a frame (HUD 2's make step, median 331-333 us on against 20 off, 600 frames of a fight each, SaveG004 at
    // 1920x1080 in a held world, 12 Dec 2026), the card's picture made again in 85-99 % of frames while the target turns (508 of 600,
    // 596 of 600). Source: ..\.flvibed\lane_scratch\tronmodels\trial\cost_12dec\ (trace_on3/on4/off2/off4.tsv, tracesum.py; the
    // counts: host_34_20261212_024122.log)
    const bool live = gl.on[kPartShips];
    if (!live) // (asked with the look's file not read: said below, once a frame is built)
        g_shipPics.all.clear(), g_shipPics.why.clear();
    // the threat sphere's marks ask too (h2_threatmark.h; no switch: OW 1304), the lane archpics' alone until his card on it. Their
    // cost: about 0.3 ms a frame more (the make step, median 304 us against 19 baked, p90 407 against 32, 4 to 7 marks, no target,
    // SaveG004 at 1920x1080 in a held world, 12 Dec 2026; with the card's live target too: 650 against 397-417). Source:
    // ..\.flvibed\lane_scratch\tronmodels\trial\sphere_12dec\ s5_trace_onoffon.tsv, seg_onoffon.py; s5_trace_target.tsv, seg.py
    in.ships = live ? &g_shipPics : nullptr;
    if (g.waitFrom)
        archlook::Note("the HUD's frame is here");
    g.waitFrom = 0, archlook::Hurry(false); // (all it waits for is here, whatever becomes of the frame)
    h2::Frame& fr = *g.frame;
    bool built = false;
    {
        perf::Scope ps("hud2.core.build");
        fr.Rested(m.given.t, WindowsLeave());
        built = fr.Build(m, in, why);
        g_stoodGiven = m.given;
    }
    if (tracing)
        tb = tc = flclock::CostTicks();
    if (!built)
    {
        if (tracing)
            TraceFrame(m, ta, tb, tc, tc, rasters0, rasterTicks0, own(), false);
        FrameRefused(why);
        return ++g.refused, g.why = why, false;
    }
    ++g.built, g.standing = true, g_stoodAt = coreframe::g_frame, g_heldFrom = held ? g_heldFrom : 0, g_windowsAt = fr.WindowsLeft() ? coreframe::g_frame : 0, g_stood.clear();
    // the pad's letter block keeps off the arch and the right column's panels, which stand where they stand (its owners ask its place of
    // core\ui\typeblock.h). The card's foot as it last stood: the block stays where it is when the target goes
    if (const h2::ElementOut* arch = fr.Find("arch"); arch && arch->shown && arch->circle)
    {
        const float keep = h2::kExtentGap * arch->uN + 1;
        typeblock::HudAt at{arch->cx, arch->cy, arch->r + keep, h2::EdgeGapPx(*in.layout, static_cast<float>(m.given.H))};
        at.top = at.edge, at.foot = static_cast<float>(m.given.H);
        if (const h2::ElementOut* card = fr.Find("card"); card && card->y1 > 0)
            at.top = card->y1 + keep;
        for (const char* id : {"weapons", "pad"})
            if (const h2::ElementOut* e = fr.Find(id); e && e->shown)
                at.foot = std::min(at.foot, e->y0 - keep), at.left = at.left > 0 ? std::min(at.left, e->x0 - keep) : e->x0 - keep;
        typeblock::KeepOff(at);
    }
    // the live ships asked for: a seat that showed its stand-in, and why (the cells as the last frame left them: before they are asked again)
    if (live)
    {
        h2::ShipNotShown no;
        const bool standIn = h2::ShipsNotShown(fr, m, g_shipPics, h2live::Cells(static_cast<float>(sh)), no);
        if (standIn || std::any_of(fr.els.begin(), fr.els.end(), [](const h2::ElementOut& e) { return e.shown && e.ok && !e.seats.empty(); }))
            g_liveSaid.Note(!standIn, no.id, no.why, no.waits);
    }
    else // (the look's file not read: none is asked for, the wire view stands in)
        g_liveSaid.Note(false, 0, "the ships look not read (part ships: " + (gl.read ? gl.said[kPartShips] : std::string("not read yet")) + ")", false);
    static h2::WireAsk ask; // (kept for its lists' room)
    if (h2::WireAsked(fr, m, ask))
        h2pics::WireFor(ask);
    h2pics::Shapes(m);
    h2pics::Icons(m);
    if (fr.cost.profilesEmptied && !g.loggedEmptied)
        g.loggedEmptied = true, Log("hud2 core: the line profiles were full after %u frames: emptied, the frame painted again (logged once)", g.built);
    if (fr.cost.profilesOver && !g.loggedOver)
        g.loggedOver = true, Log("hud2 core: one frame's own line profiles do NOT fit: an element lacking one is not drawn (logged once)");
    if (fr.cost.atlasCleared && !g.loggedCleared)
        g.loggedCleared = true, Log("hud2 core: the atlas was full after %u frames: emptied of the looks worn before, the frame painted again (logged once)", g.built);
    if (fr.cost.atlasOver && !g.loggedFull)
        g.loggedFull = true, Log("hud2 core: one look's own words and pictures do NOT fit the atlas: what found no room is not drawn (logged once)");
    if (fr.cost.picsOut > g.picsOut)
        g.picsOut = fr.cost.picsOut, Log("hud2 core: %s", fr.PicsOut().c_str());
    FaultsStep(fr);
    // the mouse's boxes (the hotspots' rows, the maneuvers), their subjects captured now. Whole under a FLUF window too: they are the
    // game's own controls, clicked by its commands USER_BUTTON0 on (0x59D140), and FLUF keeps those from the game where the cursor lies
    // over a window that takes them (docs\compatibility\fluf.md "Hotkeys and key remaps") - the press's point, judged once, by FLUF
    for (const h2::ElementOut& e : fr.els)
        if (e.shown && e.ok)
            for (const h2::HitBox& h : e.hits)
                for (Clicks& c : g.clicks)
                    if (h.kind == c.kind && c.n < static_cast<int>(std::size(c.at)))
                        c.at[c.n++] = {h.x0, h.y0, h.x1, h.y1, h.subject};
    g.lastW = static_cast<float>(m.given.W), g.lastH = static_cast<float>(m.given.H);
    // the shown elements' boxes as shares (the bus's rectangles)
    if (m.given.W > 0 && m.given.H > 0)
        for (const h2::ElementOut& e : fr.els)
            if (e.shown && e.ok && e.row && e.row->kind >= 0 && e.row->kind < h2::kElKinds && e.x1 > e.x0 && e.y1 > e.y0)
            {
                const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H);
                Box& b = g.els[e.row->kind];
                const Box s = {e.x0 / W, e.y0 / H, e.x1 / W, e.y1 / H, 0};
                b = g.elShown[e.row->kind] ? Box{std::min(b.x0, s.x0), std::min(b.y0, s.y0), std::max(b.x1, s.x1), std::max(b.y1, s.y1), 0} : s;
                g.elShown[e.row->kind] = true;
            }
    // the speaker's head, where an element shows it: the game draws it now, as large as it stands (h2_head.h)
    void *head = nullptr, *headGone = nullptr;
    for (const h2::ElementOut& e : fr.els)
    {
        if (e.HostDrawn() && e.hostTex != h2::kHostShips && !e.host.empty() && !(e.grow.out && e.grow.host.empty()))
        {
            std::string no;
            const std::vector<h2::V>& strips = e.grow.out ? e.grow.host : e.host; // (as painted: drawn, its drawer's edge cuts it, and its picture was made anew at another size each frame of the way)
            const int px = std::max(1, static_cast<int>(lroundf(strips.back().y - strips.front().y))); // (its first strip's top, its last one's foot)
            h2::HeadLook look = gl.edges.head;
            if (m.given.commHologram) // (the form the frame took: h2_frame.cpp Build)
                look.form = h2::kHeadLight;
            head = e.shown ? h2head::Draw(device, px, look, e.whose, no) : h2head::Last(e.whose);
            if (head || !no.empty()) // (none and no reason: a fading head whose picture went with the device)
                FaultNote(kHeadDraw, head != nullptr, no);
        }
        if (e.Drawn() && e.hostGone && e.grow.face.tex == h2::kHostHeadGone) // (after this one's: another's face takes the picture, and the last one's is kept)
            headGone = h2head::Last(e.grow.face.is);
    }
    // the live ships this frame's elements show (h2_shipcell.h ShipsAsked: each seat's ask from the model), asked of the cells -
    // which keeps them, and makes what is due - and their pictures as they stand then, for the next frame (FrameIn::ships)
    static std::vector<h2::ShipAsk> asks; // (kept for their lists' room)
    static std::vector<bool> placed;      // ... each given a place (ShipCells::Want)
    asks.clear(), placed.clear();
    if (live)
    {
        h2::ShipCells& cells = h2live::Cells(static_cast<float>(sh));
        h2::ShipsAsked(fr, m, asks);
        h2::ShipPic pic;
        for (const h2::ShipAsk& a : asks)
            placed.push_back(cells.Want(a, m.given.t, gl.ships, pic));
    }
    void* const ships = gl.on[kPartShips] ? h2live::Draw(device, gl.ships, m.given.t) : nullptr;
    if (live)
    {
        g_shipPics.all.clear();
        const bool some = std::find(placed.begin(), placed.end(), true) != placed.end(); // (none placed: each says so itself)
        const std::string drew = ships || !some ? std::string() : h2live::Why();
        g_shipPics.why = ships || !some ? std::string() : drew.empty() ? "no reason given" : drew;
        const h2::ShipCells& cells = h2live::Cells(static_cast<float>(sh));
        for (size_t i = 0; i < asks.size(); ++i)
        {
            const h2::ShipAsk& a = asks[i];
            if (h2::ShipPics::One o{a.id, a.use, a.px, {}}; !placed[i]) // (no place for it: none, so the next frame says why)
                o.pic.none = true, g_shipPics.all.push_back(o);
            else if (ships && cells.Seen(a, o.pic))
                g_shipPics.all.push_back(o);
        }
    }
    renderblocks::Frame bf;
    bool made = false, drawn = false;
    {
        perf::Scope ps("hud2.core.make");
        made = h2blocks::Make(fr, g.lists, bf, sw, sh, head, ships, headGone);
    }
    // (a page, a menu or a question is drawn over the whole screen after the game's own UI: never over a mod's window. The flight HUD alone dims
    // there, h2_frame.cpp Under, so the pointer it draws is never cut away)
    if (std::any_of(m.windows.begin(), m.windows.end(), [](const h2::Window& w) { return w.id != kModFrame; }))
        bf.cuts = ModCuts();
    g.cuts = bf.cuts, g.cutAt = coreframe::g_frame;
    if (tracing)
        tc = flclock::CostTicks();
    // (all the player left on has nothing to say now, the rest he turned off (hud_parts): an empty frame is the one he asked for, drawn like
    // any other - the game's HUD, its crosshair and its marks never come back for it)
    const bool empty = !made && fr.plan.empty() && std::any_of(fr.els.begin(), fr.els.end(), [](const h2::ElementOut& e) { return e.off; }) &&
                       std::none_of(fr.els.begin(), fr.els.end(), [](const h2::ElementOut& e) { return e.Drawn() || (e.shown && !e.ok); });
    if (!made && !empty)
    {
        if (tracing)
            TraceFrame(m, ta, tb, tc, tc, rasters0, rasterTicks0, own(), false);
        why = "nothing to draw (no element shown, or no atlas)", g.why = why;
        for (const h2::ElementOut& e : fr.els) // (an element stands and no frame came of it: a fault; none shown is not one)
            if (e.shown && e.ok)
            {
                FrameRefused(why);
                return false;
            }
        if (gf.late) // (stood down by a slow worker alone, and its frame is here: in a room or a menu nothing else would draw and end that)
            gf.refused = 0, gf.late = false;
        return false;
    }
    {
        perf::Scope ps("hud2.core.device");
        if (bf.wash.over.factor)
            bf.wash.over.copy = CopyScene, render::AtDeviceLost(SceneLost);
        drawn = empty || renderblocks::Draw(g.gpu, device, bf);
    }
    if (tracing)
        TraceFrame(m, ta, tb, tc, flclock::CostTicks(), rasters0, rasterTicks0, own(), drawn);
    if (!drawn)
    {
        ++g.deviceRefused;
        why = std::string("the device: ") + g.gpu.why, g.why = why;
        if (!g.logged)
            g.logged = true, Log("hud2 core: %s (logged once)", why.c_str());
        FrameRefused(why);
        return false;
    }
    ++g.drawn, g.why.clear(), why.clear(), gf.refused = 0;
    // the middle drew its cursor this frame: its element shown and not failed, with the aim's place known (no place: the
    // cursor NOT shown, h2_middle.cpp) - the adapter hides the game's own only then (hud2.cpp MiddleNative; fails closed)
    for (const h2::ElementOut& e : fr.els)
        if (e.row && e.row->kind == h2::kElMiddle)
            g.middleDrew = in.middle && (e.shown || e.off) && e.ok && m.aim.x.Has() && m.aim.y.Has(); // (one the player turned off counts as drawn: not the game's again)
        else if (e.row && e.row->kind == h2::kElTravel && !m.given.bars) // (its element shown, with nothing to mark too, and not failed: the
            g.travelDrew = in.travel && (e.shown || e.off) && e.ok; // game's marks off only then, hud2.cpp)
        else if (e.row && !strcmp(e.row->id, "typing")) // (the chat line's own view stands down only then)
            g.typingDrew = in.edges && e.shown && e.ok;
        else if (e.row && !strcmp(e.row->id, "nn") && in.edges && e.shown && e.ok && !e.closed)
            h2::NnDrew(e, g.nnRadiation, g.nnTractor, g.nnMods);
        else if (e.row && e.row->kind == h2::kElArch) // (SHIELDS DOWN as the arch drew it: none where its plate is too small)
            g.shieldsDown |= e.shown && e.ok && h2::ArchDrewDown(e);
        else if (e.row && e.row->kind == h2::kElSubs) // (the subtitles stand down for the board drawn only then: core\ui\subsbox.h)
            g.subsDrew = e.shown && e.ok;
        else if (e.row && e.row->kind == h2::kElSphere)
            WorldSay(sphereFlies && e.shown && e.ok && !in.hoopsInWorld && h2::HoopsPainted(e), m.given.t);
    // the pad's picker and goal panel drawn by HUD 2 this frame (its LB look read, the element shown and not failed):
    // the old ones stand down then (core\ui\lbmod.h drawn; picker.cpp / goals.cpp Render)
    for (const h2::ElementOut& e : fr.els)
        g.groupsDrew = g.groupsDrew || (e.row && e.row->kind == h2::kElWeapons && e.shown && e.ok && e.drawer > 0 && m.pad.groupEdit.open.Has() && m.pad.groupEdit.open.v);
    for (const h2::ElementOut& e : fr.els)
        if (e.row && in.lb && e.shown && e.ok)
            g.pickerDrew = g.pickerDrew || e.row->kind == h2::kElPicker, g.goalsDrew = g.goalsDrew || e.row->kind == h2::kElGoals;
    return true;
}

bool WorldPass(void* device)
{
    if (g.worldAt == hud2::FrameNo()) // (drawn in this HUD frame already: a second pass's would add the rings' light twice)
        return true;
    const long long t0 = flclock::CostTicks();
    g.worldCame = hud2::FrameNo();
    auto no = [&](const char* why, bool lost = false) { return g.worldWhy = why, g.worldLost = lost, ++g.worldNot, false; };
    if (g_making || !g.frame || !g.standing)
        return no("no frame stands (being made, or none drawn)");
    if (!gl.on[kPartSphere] || !gl.on[kPartEdges])
        return no("no sphere look");
    h2::ElementOut* e = nullptr;
    for (h2::ElementOut& x : g.frame->els)
        if (x.row && x.row->kind == h2::kElSphere && x.shown && x.ok)
            e = &x;
    if (!e)
        return no("no sphere shown in the last frame");
    // this frame's camera (the fill takes the same read: hud2::ShipSeenNow) and the world's projection as the pass left it: a
    // perspective one (w = the view's depth) with a finite far (input.md "The world's depth buffer")
    const hud2::ShipSeen& s = hud2::ShipSeenNow();
    const float W = g.lastW, H = g.lastH;
    if (!s.ship || !s.eyeRead || !(W > 0 && H > 0))
        return no("the ship or the camera unread", true);
    h2::Aim a;
    a.sx0.Set(s.box[0] / W), a.sy0.Set(s.box[1] / H), a.sx1.Set(s.box[2] / W), a.sy1.Set(s.box[3] / H);
    a.eyeYaw.Set(s.eye[0]), a.eyePitch.Set(s.eye[1]), a.eyeRoll.Set(s.eye[2]);
    float P[16] = {};
    if (!renderblocks::Projection(device, P) || P[11] != 1.0f || P[15] != 0.0f || !(P[10] > 0) || !(P[14] < 0))
        return no("the world's projection unread, or not a perspective one with its depth growing away", true);
    h2::WorldView v;
    v.depth = s.depth, v.sx = s.sx, v.view = s.view, v.p10 = P[10], v.p14 = P[14], v.opacity = g.frame->Opacity();
    const char* why = "";
    const bool solved = h2::SphereWorld(*e, gl.sphere, a, v, hud2::FrameNo(), g.worldList, why);
    g.worldShift = v.shift, g.worldShiftMost = std::max(g.worldShiftMost, v.shift);
    if (!solved)
        return no(why);
    static_assert(sizeof(h2::V) == sizeof(renderblocks::Vtx), "h2::V is renderblocks::Vtx");
    const long long t1 = flclock::CostTicks();
    if (!renderblocks::DrawWorld(g.gpu, device, reinterpret_cast<const renderblocks::Vtx*>(g.worldList.data()), static_cast<uint32_t>(g.worldList.size()),
                                 static_cast<int>(W), static_cast<int>(H), why))
        return no(why, true);
    const long long t2 = flclock::CostTicks();
    const double us = flclock::CostUs(t0, t2);
    g.worldAt = hud2::FrameNo(), g.worldWhy = "", g.worldLost = false, ++g.worldDrawn, g.worldVerts += g.worldList.size();
    g.worldDrawUs += flclock::CostUs(t1, t2), g.worldUs += us, g.worldSlow += us > 1000;
    if (us > g.worldUsMost)
        g.worldUsMost = us, g.worldMostAt = g.worldDrawn;
    return true;
}

// TEST ONLY (`hud2 core facts <file> | off`, default off): lines of h2_text.h's format laid over the new model each flight
// frame (h2text::LayOver) once the game's facts are read and before the rules made from them (the situation, the warnings'
// times), so a staged missile is their missile: the state a design picture needs that a held world does not reach by itself
// (a hull at 18 %, a missile homing). A line `given.situation =` stands in place of the rule's own answer. The fills after
// it are not staged here (the cue, who is talking, the house, the pad's layer: each its own verb). Fails closed: a file that
// does not read is refused whole; a frame the facts do not fit stays the game's, and the verb alone says why
static h2text::Overlay g_facts;
static std::string g_factsWhy;
std::string SetFacts(const std::string& file)
{
    if (file.empty())
        return "usage: hud2 core facts <model lines.txt> | off (now " + (g_facts.Empty() ? std::string("off") : "on") +
               (g_factsWhy.empty() ? std::string() : ", the last frame refused them: " + g_factsWhy) + ")";
    g_factsWhy.clear();
    if (file == "off")
        return g_facts = h2text::Overlay(), "hud2 core facts off";
    std::string text, why;
    if (!FileText(file, text))
        return "hud2 core facts: cannot read " + file;
    if (!h2text::ReadOverlay(text, g_facts, why))
        return "hud2 core facts: " + file + " refused: " + why;
    return "hud2 core facts " + std::to_string(g_facts.facts.size()) + " laid over the model, " + std::to_string(g_facts.dropped.size()) +
           " of the game's lists dropped, from " + file;
}

// TEST ONLY (`hud2 core hudnow [reset]`): what the whole-HUD look drew in the last frame (h2_hudlook.h HudNow); reset: its
// clock forgets every hit and fight (clips from the same start)
std::string HudNowReply(bool reset)
{
    if (!g.frame)
        return "hud2 core hudnow: no frame built yet";
    if (reset)
        g.frame->ResetHudClock();
    const h2::HudNow& n = g.frame->HudNowOf();
    char b[400];
    sprintf_s(b, "hud2 core hudnow sit=%d panel_flash=%.2f since=%.2f cruise=#%06X (%s) disrupt_hz=%.1f",
              n.sit, n.panelHeat, n.since, g.cruiseTone,
              g.cruiseTone ? g.cruiseSaid : "none read: the house's travel colour", g.hud.disruptHz);
    return b;
}

// TEST ONLY (`hud2 core hit <share 0..1> [band 0|1] [placed] | off`): one fall staged into the next frame's situation (the
// whole-HUD look's hits clock) and kept off the band's value from then on (the arch's rim heats by the fall), until `hit off`
static float g_hitStaged = 0;
static int g_hitBand = 0;
static bool g_hitPlaced = false;
static float g_ownDrop[2] = {0, 0}; // (the staged hits' loss kept off the shield [0] and hull [1]: StageFacts)
std::string StageHit(float share, int band, bool placed)
{
    if (share == 0)
        return g_hitStaged = g_ownDrop[0] = g_ownDrop[1] = 0, "hud2 core hit off";
    if (!(share > 0 && share <= 1))
        return "usage: hud2 core hit <share 0..1> [band 0 shield | 1 hull] [placed] | off";
    g_hitStaged = share, g_hitBand = band == 1 ? 1 : 0, g_hitPlaced = placed;
    return "hud2 core hit " + std::to_string(share) + " band " + std::to_string(g_hitBand) +
           (placed ? " placed (the attacker dead ahead: the rule's fight)" : " (no attacker placed: the rule's danger)") + " (the next frame)";
}

// TEST ONLY (`hud2 core sitrule <fight hold s> <danger hold s>`): the situation rule's holds (h2_situation.h SitRule: 4 and 2),
// for the timer card's with / without picture
static h2::SitRule g_sitRule;
std::string SetSitRule(float fightHold, float threatHold)
{
    if (!(fightHold >= 0 && fightHold <= 60 && threatHold >= 0 && threatHold <= 60))
        return "usage: hud2 core sitrule <fight hold s> <danger hold s> (now " + std::to_string(g_sitRule.fightHoldS) + " " +
               std::to_string(g_sitRule.threatHoldS) + ")";
    g_sitRule.fightHoldS = fightHold, g_sitRule.threatHoldS = threatHold;
    return "hud2 core sitrule fight " + std::to_string(fightHold) + " s, danger " + std::to_string(threatHold) + " s";
}

// TEST ONLY (`hud2 core disrupt <seconds> | off`): a cruise disruption staged on the arch (Fin::disrupt 1..0 over the
// seconds on HUD 2's clock, own.cruise_seconds the wait left), as the game's fill would give it (h2_gamefin.h)
static double g_disruptT0 = -1, g_disruptLen = 0;
std::string StageDisrupt(float seconds)
{
    if (!(seconds > 0 && seconds < 60))
    {
        g_disruptT0 = -1;
        return "hud2 core disrupt off";
    }
    g_disruptT0 = -2, g_disruptLen = seconds; // (-2: starts at the next frame's clock)
    return "hud2 core disrupt " + std::to_string(seconds) + " s from the next frame";
}

// the TEST stagings, before the rule, which reads them as the game's: the standing facts (hud2 core facts), then the two
// that run on a clock (hud2 core hit / disrupt)
static void StageFacts(h2::Model& m)
{
    g_factsWhy.clear();
    if (!g_facts.Empty())
        h2text::LayOver(g_facts, m, g_factsWhy);
    if (g_hitStaged > 0)
    {
        h2::Hit& h = m.situation.hits[m.situation.hits[0].share.Has() ? 1 : 0];
        h.share.Set(g_hitStaged), h.band.Set(g_hitBand);
        if (g_hitPlaced)
            h.yaw.Set(0), h.pitch.Set(0);
        g_ownDrop[g_hitBand] += g_hitStaged; // (the band it lands on loses that share and stays down: the arch's rim heats
        g_hitStaged = 0;                     // by the fall, h2_arch.cpp RimStep, as for a real hit)
    }
    // (TEST ONLY too: g_ownDrop is above 0 only after `hud2 core hit`, so no real shield is ever set to failed here)
    for (int b = 0; b < 2; ++b)
    {
        h2::Fact<float>& v = b ? m.own.hull : m.own.shield;
        if (g_ownDrop[b] > 0 && v.Has())
            v.v = std::max(0.0f, v.v - g_ownDrop[b]);
        if (g_ownDrop[b] > 0 && !b && v.Has() && v.v <= 0) // (a shield shot to nothing has failed, as the game's own then)
            m.own.shieldState.Set(h2::kShieldRebuilding);
    }
    if (g_disruptT0 == -2)
        g_disruptT0 = m.given.t;
    if (g_disruptT0 >= 0)
    {
        const double left = g_disruptLen - (m.given.t - g_disruptT0);
        if (left > 0) // (the engine's state disrupted too: the arch's slot and meter follow the state, h2_arch12.cpp ArchFinMeterOf)
            m.fin.disrupt.Set(static_cast<float>(left / g_disruptLen)), m.own.cruiseSeconds.Set(static_cast<float>(left)),
                m.own.engine.Set(h2::kEngDisrupted);
        else
            g_disruptT0 = -1;
    }
}

void RulesFill(h2::Model& m)
{
    StageFacts(m);
    h2::RulesSaid said; // (the staged facts stand)
    said.situation = g_facts.Names("given.situation"), said.good = g_facts.Names("situation.good"), said.prompts = g_facts.Names("edges.prompts_rest");
    for (int k = 0; k < h2::kGaugeKinds && !g_facts.Empty(); ++k)
        said.gauge[k] = g_facts.Names("edges.gauge[" + std::to_string(k) + "].since");
    h2::RulesFill(m, grules, said, g_sitRule, fl::GamePaused());
}

bool SenseWants(double t, uint32_t& subject)
{
    const h2::SenseCarry& c = g.senseCarry;
    subject = c.cue.on ? c.cue.subject.id : 0;
    return !(t >= c.t) || c.t < -1e299 || t - c.beat >= h2::SenseRule().beat; // (as SenseStep's reset and beat)
}

void SenseFill(h2::Model& m, const h2::SenseIn& in)
{
    h2::SenseStep(in, h2::SenseRule(), g.senseCarry);
    h2::SenseFacts(g.senseCarry, in.t, m.sense);
}

std::string SenseSay(const std::string& verb)
{
    char b[400];
    if (verb == "state")
    {
        const h2::SenseCarry& c = g.senseCarry;
        snprintf(b, sizeof b,
                 "hud2 sense on: t=%.3f why=\"%s\" in_set=%zu seen=%zu beats=%d events=%d cues=%d merges=%d swallowed=%d silent_until=%.3f quiet_until=%.3f\n",
                 c.t > -1e299 ? c.t : -1.0, c.why, c.inSet, c.seen.size(), c.beats, c.events, c.cues, c.merges,
                 c.swallowed, c.silentUntil > -1e299 ? c.silentUntil : -1.0, c.quietUntil > -1e299 ? c.quietUntil : -1.0);
        std::string out = b;
        if (c.cue.on)
        {
            const h2::SenseObj& o = c.cue.subject;
            std::string name;
            for (wchar_t ch : o.name)
                name += ch < 128 ? static_cast<char>(ch) : '?';
            snprintf(b, sizeof b, "cue: id=%u kind=%d cls=%d att=%d name=\"%s\" count=%d more=%d range=%.0f x=%.3f y=%.3f ang=%.1f yaw=%.1f pitch=%.1f age=%.2f left=%.2f\n",
                     o.id, o.kind, c.cue.cls, o.attitude, name.c_str(), c.cue.count, c.cue.more, o.range, o.x, o.y, o.ang, o.yaw, o.pitch,
                     c.t - c.cue.t0, c.cue.end - c.t);
            out += b;
        }
        else
            out += "cue: none\n";
        return out;
    }
    if (verb == "forget")
    {
        h2::SenseForget(g.senseCarry);
        return "hud2 sense: the known set forgotten (what is near now known again after the silence; the next crossing tells)\n";
    }
    return "usage: hud2 sense state|forget\n";
}

// (the one pick: HouseFill's and HouseOf's; `said` why)
static std::string HousePick(const h2::Own& own, const std::string* baseOwner, std::string* said)
{
    const std::string& setting = coreframe::opts.hudHouse;
    h2::ShipHousePick pick;
    if (h2::HouseSettingAuto(setting))
    {
        const reticlelook::Key key = h2::PatternKey(own); // (without the weapons PatternsFill asks with: archlook answers a house by the ship)
        h2::ShipHousePick answer;
        if (baseOwner)
        {
            if (!archlook::FactionHouse(key, *baseOwner, pick))
                pick.how = "the looks worker has not read the factions yet (hud2 core jobs): the base meanwhile";
        }
        else if (!key.ship && gh.ship) // (a load's first and last frames, the ship lost: the base for them would be the whole HUD made twice)
            pick = gh.pick, pick.how = "no ship key in the model: the last one's, " + gh.pick.how;
        else if (!key.ship)
            pick.how = "no ship key in the model (not flying, or none read): the base";
        else if (key.ship == gh.ship)
            pick = gh.pick;
        else if (archlook::ShipHouse(key, answer))
        {
            gh.ship = key.ship, gh.pick = answer, pick = answer;
            Log("hud2 core: house for ship %08X: %s (%s), after %u frames", key.ship, answer.house.empty() ? "base" : answer.house.c_str(),
                answer.how.c_str(), gh.waited);
            gh.waited = 0;
        }
        else
            ++gh.waited, pick.how = "the looks worker has not answered for this ship yet (hud2 core jobs): the base meanwhile";
    }
    return h2::HouseChosen(setting, pick, said);
}
void LooksOffered(std::vector<huddoor::Look>& out)
{
    out.clear();
    if (!FilesReady())
        return;
    for (const h2::HouseRow& r : ghs.set.rows)
        if (!r.id.empty())
        {
            const bool string = !r.gameName.empty() && r.gameName.find_first_not_of("0123456789") == std::string::npos;
            const std::wstring said = text::Ids(string ? static_cast<u32>(strtoul(r.gameName.c_str(), nullptr, 10)) : r.gameName.empty() ? 0 : gamedata::FactionIds(r.gameName));
            out.push_back({r.id, !said.empty() ? said : str::Widen(r.name.empty() ? r.id : r.name)});
        }
    std::sort(out.begin(), out.end(), [](const huddoor::Look& a, const huddoor::Look& b) { return str::Upper(a.name) < str::Upper(b.name); });
}
void HouseFill(h2::Model& m, const std::string* baseOwner)
{
    m.given.house = HousePick(m.own, baseOwner, &gh.said);
    gh.house = m.given.house;
}
std::string HouseOf(uint32_t ship, const std::string* group)
{
    h2::Own own;
    if (ship)
        own.shipKey.Set(ship);
    std::string said;
    return HousePick(own, group, &said);
}

void LoadStep()
{
    g_stoodAt = 0;
    g.waitFrom = 0; // (no frame is asked for while the game loads: a wait begun before it is over, the next flight's counts from its own start)
    archlook::Hurry(true); // (until that flight's first frame)
    AheadStep();
}
void AheadStep()
{
    int sw = 0, sh = 0;
    void* device = hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr;
    if (!device || !render::ScreenSize(sw, sh))
        return;
    if (device != g.gpu.dev)
        (void)renderblocks::Warm(g.gpu, device, sw, sh); // (once a device: it is the Gpu's from here on)
    const bool files = FilesReady();
    reticlelook::Key key;
    key.ship = baseinfo::ShipArch();
    if (!key.ship)
        return;
    if (key.ship != gh.ship) // (by the ship: a page over the flight asks here each frame, the flight's patterns with the weapons)
        archlook::ForShip(key);
    const Pictures* pictures = h2pics::Frame(key.ship); // (the ship's outline)
    // (a flight's frame that stands, or waits aside, holds the letters; a menu's or a docked page's does not: the main menu's stands at
    // every load since the menus are HUD 2's, and with it in the way nothing was made ahead - the first flight's HUD came seconds late,
    // the first flight, 21 Dec 2026)
    auto flight = [](const std::unique_ptr<h2::Frame>& f, const std::shared_ptr<Making>& from) { return f && (!from || from->m.given.scene == h2::kSceneFlight); };
    if (!files || flight(g.frame, g_madeFrom) || flight(g_aside.frame, g_aside.from) || g_making || !gl.on[kPartLayout]) // (no layout: nothing to make ahead, Draw says why)
        return;
    if (!g_ahead.asked)
    {
        h2::Model m; // (what the letters go by)
        m.own.shipKey.Set(key.ship);
        m.given.scene = h2::kSceneFlight, m.given.W = sw, m.given.H = sh, m.given.hudSize = h2gamefill::HudSizeOf(hudsize::g_preset);
        if (subsbox::board.size > 0) // (the subtitles' letters at the player's size alone: h2_ahead.h)
            m.subs.size.Set(subsbox::board.size);
        HouseFill(m);
        if (h2pics::Waiting() || HouseAsked(m))
            return;
        g_ahead.made = MakeFrame(m, *pictures, nullptr, nullptr, true), g_ahead.asked = true;
        if (!g_ahead.made)
            Log("hud2 core: nothing made ahead of the flight: %s", archlook::DoesNotWork());
    }
    if (!g.frame) // (the card holds the standing frame's atlas: the one made ahead goes with the flight's first frame)
        AheadSend(g_ahead, g.gpu, g.lists, device, sw, sh);
}

bool MiddleDrew() { return g.middleDrew; }
bool TravelDrew() { return g.travelDrew; }
bool TypingDrew() { return g.typingDrew; }
void AtOnce()
{
    if (g.frame)
        g.frame->AtOnce();
}
bool NnRadiationDrew() { return g.nnRadiation; }
bool TractorActiveDrew() { return g.nnTractor; }
int NnModsDrew() { return std::exchange(g.nnMods, 0); }
bool ShieldsDownDrew() { return g.shieldsDown; }
bool SubsDrew() { return g.subsDrew; }
bool Standing() { return g.standing; }
bool OnScreen() { return g.standing && g.why.empty(); }
bool LbPickerDrew() { return g.pickerDrew; }
bool LbGoalsDrew() { return g.goalsDrew; }
bool GroupsDrew() { return g.groupsDrew; }
int LbGoalBoxes(lbmod::GoalBox* out, int max)
{
    Box at[14];
    const int n = g.goalsDrew ? Boxes(h2::ActionKind::Goal, at, std::min(max, static_cast<int>(std::size(at)))) : 0;
    for (int i = 0; i < n; ++i)
        out[i] = {at[i].x0, at[i].y0, at[i].x1, at[i].y1, static_cast<int>(at[i].subject)};
    return n;
}

bool Stands(int part, const char* row)
{
    if (part >= 0 && (part >= kParts || !gl.read || !gl.on[part])) // (read by the worker: FilesReady)
        return false;
    if (part == kPartSphere && !gl.on[kPartEdges])
        return false;
    for (const Fault& f : gf.rows)
        if (f.off && row && f.row == row)
            return false;
    return true;
}

void ReadNote(const char* name, bool ok, const std::string& why) { FaultNote(name, ok, why); }
const h2::TravelLook& TravelLookOn() { return gl.travel; }

bool StoodDown() { return gf.refused >= kFaultFrames || (gl.read && !gl.on[kPartLayout]); }

int LbChordSet()
{
    // (the layer alone, never the card's drawer: a panel late, with no room or failed takes no chord away.) lbmod.h ChordSets: Map 1, his
    return !StoodDown() && Stands(kPartLb, "lbhints") ? 1 : 0;
}

std::string SetLook(const std::string& part, const std::string& file, const std::string& key)
{
    const std::string head = "hud2 core look " + part;
    const bool back = file == "default";
    for (int p = 0; p < kParts; ++p)
        if (part == kPartNames[p] && !file.empty())
        {
            if (!gl.read)
                return head + ": the shipped looks are not read yet (no frame)";
            if (back)
                return head + " default: " + ShippedLook(gl, p);
            std::string said, why;
            if (!ReadPart(gl, p,file, key, said, why))
                return head + ": " + why;
            gl.said[p] = "TEST " + said + " of " + file;
            return head + " " + gl.said[p];
        }
    return "usage: hud2 core look middle|travel|lb|edges|arch|sphere|windows|items|ships|damage|layout <file.tsv> [key] | default";
}

std::string StageFail(const std::string& rows)
{
    gf = Faults(); // (every element tried again)
    if (rows != "off")
        for (size_t a = 0; a < rows.size();)
        {
            const size_t b = std::min(rows.find(',', a), rows.size());
            if (b > a)
                gf.staged.push_back(rows.substr(a, b - a));
            a = b + 1;
        }
    return gf.staged.empty() ? std::string("hud2 core fail off") : "hud2 core fail " + rows;
}

int Boxes(h2::ActionKind kind, Box* out, int max)
{
    for (const Clicks& c : g.clicks)
        if (c.kind == kind)
            return std::copy_n(c.at, std::min(max, c.n), out), std::min(max, c.n);
    return 0;
}

bool WindowAt(float x, float y, h2::WinHit& out)
{
    h2::Action a;
    if (std::any_of(g.cuts.begin(), g.cuts.end(), [&](const renderblocks::Cut& c) { return x >= c.x0 && x < c.x1 && y >= c.y0 && y < c.y1; }))
        return false; // (cut away under a mod's window: what is not seen there is not pressed)
    if (!g.frame || !g.frame->Press(x, y, a) || a.kind != h2::ActionKind::Window)
        return false;
    return out = h2::WinHitOf(a.subject), true;
}
h2::WinHit PointedNow()
{
    h2::WinHit at;
    if (!WindowAt(static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()), at))
        at = {};
    return at;
}
bool Waits() { return g.waitFrom && flclock::CostUs(g.waitFrom, flclock::CostTicks()) <= archlook::kStuckS * 1e6; }
bool WindowBox(int part, int at, int index, Box& out, int window)
{
    if (g.frame)
        for (const h2::ElementOut& e : g.frame->els)
            for (const h2::HitBox& b : e.hits)
                if (const h2::WinHit w = h2::WinHitOf(b.subject);
                    e.shown && e.ok && b.kind == h2::ActionKind::Window && w.part == part && w.at == at && (index < 0 || w.index == index) && (window < 0 || w.window == window))
                    return out = {b.x0, b.y0, b.x1, b.y1, b.subject}, true;
    return false;
}

int WindowPanels(Box* out, int max)
{
    int n = 0;
    if (!g.frame)
        return 0;
    for (const h2::ElementOut& e : g.frame->els)
    {
        if (!e.shown || !e.ok)
            continue;
        const int from = n;
        Box all{};
        for (const h2::HitBox& b : e.hits)
        {
            if (b.kind != h2::ActionKind::Window)
                continue;
            if (const int part = h2::WinHitOf(b.subject).part; n < max && (part == h2::kPartList || part == h2::kPartCard || part == h2::kPartGround))
                out[n++] = {b.x0, b.y0, b.x1, b.y1, b.subject};
            all = all.x1 > all.x0 ? Box{std::min(all.x0, b.x0), std::min(all.y0, b.y0), std::max(all.x1, b.x1), std::max(all.y1, b.y1), b.subject} : Box{b.x0, b.y0, b.x1, b.y1, b.subject};
        }
        if (n == from && n < max && all.x1 > all.x0)
            out[n++] = all;
    }
    return n;
}

bool ModPlateLook(ModPlateInk& out)
{
    if (!g.frame || !g.standing || coreframe::g_frame - g.cutAt > 1) // (as Grounds' mods: no frame of ours round a mod's window now, no plate)
        return false;
    const h2::Look& k = g.frame->LookNow();
    out.frame = k.fam[h2::kFamFrame][0], out.frame2 = k.fam[h2::kFamFrame][1];
    out.dark = k.ground > 0;
    out.ground = out.dark ? k.groundRgb : k.dark;
    out.fill = k.chipFill, out.line = k.edge > 0 ? k.edge : 1.0f;
    const h2::WinLook& w = WindowsLookNow(gl.windows);
    out.plate = gl.on[kPartWindows] && !out.dark ? static_cast<int>(w.plate + 0.5f) : 0;
    out.u = WindowUnit(), out.white = k.white, out.inkDark = k.dark;
    out.hand = h2::WinPlateFor(k, w, k.fam[h2::kFamFrame][0], k.fam[h2::kFamGroup][0], h2::kPlateHand).edge;
    out.handEdge = h2::PlateEdgePx(w, static_cast<float>(hud2::g_coreModel.given.H), true, out.dark), out.glow = k.glowK;
    return true;
}

bool LookWorn(WornLook& out)
{
    if (!g.frame)
        return false;
    const h2::Look& k = g.frame->LookNow();
    out.type.assign(k.type, strnlen(k.type, sizeof k.type)), out.scale = g.frame->atlas.TypeScale(g.fonts, out.type.c_str());
    out.white = k.white, out.frame = k.fam[h2::kFamFrame][0], out.line = k.edge > 0 ? k.edge : 1.0f;
    out.ground = k.ground > 0 ? k.groundRgb : k.dark;
    return true;
}
std::vector<float> PlateOutline(float x0, float y0, float x1, float y1, float u)
{
    std::vector<float> xy;
    if (g.frame)
    {
        const h2::Look& k = g.frame->LookNow();
        for (const h2::P& p : h2::OutlineOf((k.form ? *k.form : h2::BaseForm()).chip, x0, y0, x1, y1, u))
            xy.push_back(p.x), xy.push_back(p.y);
    }
    return xy;
}

float WindowUnit()
{
    if (g.frame)
        for (const h2::ElementOut& e : g.frame->els)
            if (e.shown && e.ok && std::any_of(e.hits.begin(), e.hits.end(), [](const h2::HitBox& b) { return b.kind == h2::ActionKind::Window; }))
                return e.u;
    return 0;
}

void ModFrames(h2::Model& m)
{
    int n = 0;
    const h2::ElementDef* const all = h2::Elements(n);
    const auto rows = std::count_if(all, all + n, [](const h2::ElementDef& e) { return e.kind == h2::kElWindow; });
    for (const modwindows::Panel& p : modwindows::Panels())
    {
        if (!p.takes || !p.shows || static_cast<std::ptrdiff_t>(m.windows.size()) >= rows) // (bare hot spots: nothing to frame, their presses stay theirs)
            continue;
        h2::Window w;
        w.id = kModFrame, w.frame = h2::kFramePanes, w.by = {p.x0, p.y0, p.x1, p.y1};
        h2::WinPane q;
        q.kind = h2::kPaneFree, q.at = kModPane, q.ground = true;
        w.panes.push_back(q);
        m.windows.push_back(std::move(w));
    }
    // every screen's tab rows under the pointer, once over all the frame's windows - the docked pages (their slide too), the menus, the
    // bindings screen, a question - by the one rule (h2_winkit.h PointTabs): the pointer's hit on the last frame's boxes, as each screen's
    // own presses read it; a pad's hidden cursor points at nothing (PointerRests); nothing behind a pop-up - a question, the bindings
    // screen's box - is pointed at (PointTabs); the HUD's clock for the pulse and the turn
    static h2::TabMotion motion;
    const bool pad = m.input.device.Has() && m.input.device.v == h2::kDevicePad;
    h2::PointTabs(m.windows, PointedNow(), PointerRests(pad), motion, m.given.t);
}

std::vector<renderblocks::Cut> ModCuts()
{
    std::vector<renderblocks::Cut> out;
    float gap = 0;
    const bool framed = g.frame && EdgeGap(g.lastH, gap);
    for (const modwindows::Panel& p : modwindows::Panels())
    {
        if (!p.shows) // (bare hot spots: nothing of the mod's drawn there to keep clear)
            continue;
        const auto cut = [&](float x0, float y0, float x1, float y1) { // (every piece whole)
            x0 = std::min(x0, p.in[0]), y0 = std::min(y0, p.in[1]), x1 = std::max(x1, p.in[2]), y1 = std::max(y1, p.in[3]);
            out.push_back({static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(ceilf(x1)), static_cast<int>(ceilf(y1))});
        };
        const size_t was = out.size();
        for (size_t i = 0; framed && i < g.frame->els.size(); ++i)
            for (const h2::HitBox& b : g.frame->els[i].hits)
                if (const h2::ElementOut& e = g.frame->els[i]; e.shown && e.ok && b.kind == h2::ActionKind::Window && fabsf(b.x0 - p.x0) < 1 && fabsf(b.y0 - p.y0) < 1)
                    if (const h2::WinHit w = h2::WinHitOf(b.subject); w.part == h2::kPartView && w.at == kModPane && w.index == 0)
                    {
                        // (up to its outline at every side, but for the look's corners: two boxes that cross)
                        const h2::Box4 box{b.x0, b.y0, b.x1, b.y1};
                        const float line = 4 * e.u, corner = h2::ThingIn(h2::GroundOf(g.frame->LookNow(), box, g.lastW, gap, e.u), box, box.y0, line, gl.windows.inset * e.u).x0 - box.x0;
                        cut(box.x0 + line, box.y0 + corner, box.x1 - line, box.y1 - corner), cut(box.x0 + corner, box.y0 + line, box.x1 - corner, box.y1 - line);
                    }
        if (out.size() == was)
            cut(p.x0, p.y0, p.x1, p.y1);
    }
    return out;
}

void Grounds(void (*draw)(const float* xy, int n, float light), bool mods)
{
    float gap = 0;
    if (!g.frame || !g.standing || !EdgeGap(g.lastH, gap) || (mods && coreframe::g_frame - g.cutAt > 1)) // (a mod's, where no frame of ours is drawn now - a room with no page: no ground without its outline)
        return;
    for (const h2::ElementOut& e : g.frame->els)
        for (const h2::HitBox& b : e.hits)
            if (const h2::WinHit w = h2::WinHitOf(b.subject); e.shown && e.ok && b.kind == h2::ActionKind::Window && w.part == h2::kPartView && (w.at == kModPane ? w.index == 0 : !mods && w.index == 1))
                if (Box all; WindowBox(h2::kPartView, w.at, 0, all, w.window))
                {
                    const std::vector<h2::P> pts = h2::GroundOf(g.frame->LookNow(), {all.x0, all.y0, all.x1, all.y1}, g.lastW, gap, e.u);
                    std::vector<float> xy;
                    for (const h2::P& p : pts)
                        xy.push_back(p.x), xy.push_back(p.y);
                    draw(xy.data(), static_cast<int>(pts.size()), e.light);
                }
}

float WindowLight(int part, int at, int index)
{
    if (g.frame)
        for (const h2::ElementOut& e : g.frame->els)
            for (const h2::HitBox& b : e.hits)
                if (const h2::WinHit w = h2::WinHitOf(b.subject); e.shown && e.ok && b.kind == h2::ActionKind::Window && w.part == part && w.at == at && w.index == index)
                    return e.light;
    return 0;
}

bool RowShare(const char* row, Box& out)
{
    if (!g.frame || g.frame->els.empty() || !(g.lastW > 0 && g.lastH > 0))
        return false;
    for (const h2::ElementOut& e : g.frame->els)
        if (e.row && e.shown && e.ok && e.x1 > e.x0 && e.y1 > e.y0 && !strcmp(e.row->id, row))
            return out = {e.x0 / g.lastW, e.y0 / g.lastH, e.x1 / g.lastW, e.y1 / g.lastH, 0}, true;
    return false;
}

bool SpotOf(const char* row, hudspot::Spot& out)
{
    using hudspot::Seen;
    out = {};
    const h2::ElementOut* const e = g.standing && g.frame && g.lastW > 0 && g.lastH > 0 ? g.frame->Find(row) : nullptr;
    if (!e || !e->row)
        return false;
    const hudparts::Mask& parts = hudrows::Parts(); // (the player's own word: a part hidden in calm is not asked for its own)
    if (hudparts::Has(parts.off, row))
        return true;
    const auto at = [&](Seen seen, float x0, float y0, float x1, float y1) { out = {seen, true, (x0 + x1) / 2 / g.lastW, (y0 + y1) / 2 / g.lastH}; };
    const bool stands = e->shown && e->ok && e->x1 > e->x0 && e->y1 > e->y0, lit = stands && !e->bare && e->fade > 0.5f; // (asleep in calm it stands at no light)
    if (stands && !e->bare)
        at(hudparts::Has(parts.closed, row) ? Seen::Closed : !lit ? Seen::Rests : Seen::Shown, e->x0, e->y0, e->x1, e->y1);
    else if (e->base.up) // (the list, hidden whole in calm)
        at(hudparts::Has(parts.closed, row) ? Seen::Closed : Seen::Rests, e->base.x0, e->base.y0, e->base.x1, e->base.y1);
    else
    {
        // nothing in it: its home, where that is a corner or the top's middle
        const h2::Home h = e->row->home;
        const bool left = h == h2::Home::TopLeft || h == h2::Home::BottomLeft, right = h == h2::Home::TopRight || h == h2::Home::BottomRight, mid = h == h2::Home::TopCentre || h == h2::Home::BottomCentre;
        out.seen = Seen::Empty, out.placed = left || right || mid;
        out.x = left ? 0.0f : right ? 1.0f : 0.5f, out.y = h == h2::Home::BottomLeft || h == h2::Home::BottomRight || h == h2::Home::BottomCentre ? 1.0f : 0.0f;
    }
    return true;
}

bool EdgeGap(float H, float& gap)
{
    if (!gl.read || !gl.on[kPartLayout] || !(H > 0))
        return false;
    return gap = h2::EdgeGapPx(gl.layout, H), true;
}

bool NoRoom(const char* row)
{
    const h2::ElementOut* e = g.standing && g.frame ? g.frame->Find(row) : nullptr;
    return e && !e->shown && e->noRoom;
}

bool Hovered(const char* row)
{
    const h2::ElementOut* e = g.standing && g.frame ? g.frame->Find(row) : nullptr;
    return e && e->hovered;
}

bool BaseShare(const char* row, Box& out)
{
    const h2::ElementOut* e = g.standing && g.frame && g.lastW > 0 && g.lastH > 0 ? g.frame->Find(row) : nullptr;
    if (!e || !e->base.up)
        return false;
    return out = {e->base.x0 / g.lastW, e->base.y0 / g.lastH, e->base.x1 / g.lastW, e->base.y1 / g.lastH, 0}, true;
}

bool ElementShare(int kind, Box& out)
{
    if (kind < 0 || kind >= h2::kElKinds || !g.elShown[kind])
        return false;
    out = g.els[kind];
    return true;
}

std::string Click(const h2::Model& m, h2::ActionKind kind, int k)
{
    for (const Clicks& c : g.clicks)
        if (c.kind == kind && k >= 0 && k < c.n)
        {
            h2::Action a;
            a.kind = kind, a.subject = c.at[k].subject, a.from = c.from;
            return Perform(m, a);
        }
    return "hud2 core: click on no box\n";
}

std::string Input(const h2::Model& m, const h2::InputEvents& ev)
{
    if (!g.frame)
        return "hud2 core: no frame yet\n";
    std::vector<h2::Action> acts;
    h2::Route(*g.frame, ev, g.focus, acts);
    std::string s;
    for (const h2::Action& a : acts)
        s += Perform(m, a);
    if (acts.empty())
        s = "no action (nothing under the input)\n";
    char b[120];
    snprintf(b, sizeof b, "focus: %s subject=%u\n", g.focus.element.empty() ? "none" : g.focus.element.c_str(), g.focus.subject);
    return s + b;
}

std::string Status()
{
    char b[900];
    const renderblocks::Stats &l = g.gpu.last, &t = g.gpu.total;
    snprintf(b, sizeof b,
             "frames built=%u drawn=%u refused=%u device_refused=%u why=\"%s\"\n"
             "device last: draws=%u vb=%u up=%u layouts=%u block_writes=%u tex_uploads=%u tex_bytes=%llu fails=%u kept_bytes=%llu live_verts=%llu "
             "wash_draws=%u wash_fallback=%d wash_why=\"%s\" wash_copy=%d copy_why=\"%s\"\n"
             "device all: frames=%u draws=%u layouts=%u block_writes=%u tex_uploads=%u tex_bytes=%llu fails=%u kept_bytes=%llu live_verts=%llu wash_draws=%u\n",
             g.built, g.drawn, g.refused, g.deviceRefused, g.why.c_str(), l.draws, l.vbDraws, l.upDraws, l.layouts, l.blockWrites, l.texUploads,
             static_cast<unsigned long long>(l.texBytes), l.fails, static_cast<unsigned long long>(l.keptBytes), static_cast<unsigned long long>(l.liveVerts),
             l.washDraws, l.washFallback, g.gpu.washWhy, l.washCopy, g.gpu.copyWhy, t.frames, t.draws, t.layouts, t.blockWrites, t.texUploads, static_cast<unsigned long long>(t.texBytes),
             t.fails, static_cast<unsigned long long>(t.keptBytes), static_cast<unsigned long long>(t.liveVerts), t.washDraws);
    std::string s = b;
    s += "house: " + (gh.house.empty() ? std::string("base") : gh.house) + " (" + (gh.said.empty() ? std::string("no frame yet") : gh.said) + ")\n";
    s += ghs.read ? ghs.said : std::string("houses: not read yet (no frame)\n");
    s += h2pics::Status() + "\n" + h2live::Status() + "\n" + g_liveSaid.Line() + h2head::Status();
    snprintf(b, sizeof b, "situation: %s (%s) t=%.3f fight_last=%.3f (%s) threat_last=%.3f (%s)\n", h2::SitName(gsit.sit), gsit.why,
             gsit.t > -1e299 ? gsit.t : -1.0, gsit.fightLast > -1e299 ? gsit.fightLast : -1.0, gsit.fightWhy,
             gsit.threatLast > -1e299 ? gsit.threatLast : -1.0, gsit.threatWhy);
    s += b;
    s += "buffers: laid=" + std::to_string(l.laidVerts) + "\n";
    snprintf(b, sizeof b, "world: drawn=%u not=%u at=%u verts=%llu us_mean=%.1f us_most=%.1f (pass %u) over_1ms=%u draw_us_mean=%.1f drift_px=%.2f "
                          "shift_px=%.1f shift_most=%.1f why=\"%s\"\n",
             g.worldDrawn, g.worldNot, g.worldAt, g.worldVerts, g.worldDrawn ? g.worldUs / g.worldDrawn : 0.0, g.worldUsMost,
             g.worldMostAt, g.worldSlow, g.worldDrawn ? g.worldDrawUs / g.worldDrawn : 0.0, g.worldDrift, g.worldShift, g.worldShiftMost, g.worldWhy);
    s += b;
    for (int p = 0; p < kParts; ++p)
        s += std::string("part ") + kPartNames[p] + ": " + (gl.read ? gl.said[p] : std::string("not read yet (no frame)")) + "\n";
    for (const Fault& f : gf.rows)
        s += "element " + f.row + (f.off ? " OFF, its game piece back: " : " failing (" + std::to_string(f.run) + " frames): ") + f.why + "\n";
    if (gl.read && !gl.on[kPartLayout])
        s += "the new HUD is off, the game's own HUD stays: the layout " + gl.said[kPartLayout] + "\n";
    else if (StoodDown())
        s += "no frame for " + std::to_string(gf.refused) + " frames running: the game's HUD back until one draws\n";
    s += "patterns from " + (g.patternsFrom.empty() ? std::string("nothing yet") : g.patternsFrom) + "\n" + h2::PatternsText(g.patterns) + h2::BarLooksText(g.barLooks);
    if (g.frame)
        s += g.frame->Report();
    s += g.cuts.empty() ? "" : "cut away:"; // (the places our page or menu left to a mod's windows in the last frame: ModCuts)
    for (const renderblocks::Cut& c : g.cuts)
        s += " " + std::to_string(c.x0) + "," + std::to_string(c.y0) + ".." + std::to_string(c.x1) + "," + std::to_string(c.y1);
    s += g.cuts.empty() ? "" : "\n";
    for (const Clicks& c : g.clicks)
        for (int i = 0; i < c.n; ++i)
        {
            snprintf(b, sizeof b, "%s %d: %.0f,%.0f-%.0f,%.0f subject=%u\n", c.kind == h2::ActionKind::Target ? "box" : h2::ActionName(c.kind), i, c.at[i].x0,
                     c.at[i].y0, c.at[i].x1, c.at[i].y1, c.at[i].subject);
            s += b;
        }
    return s + "last answer: " + (g.answers.empty() ? std::string("none\n") : g.answers);
}

std::string Trace(const std::string& verb, const std::string& arg)
{
    static const char* kHead = "frame\tt\ttarget\tbuild_us\tmake_us\tdevice_us\tcore_us\town_us\traster_us\trasters\tsent\tlookups\tatlas_repaint\tatlas_h\t"
                               "layouts\tblock_writes\tkept_bytes\ttex_uploads\ttex_bytes\tlight_bytes\tdrawn\tfresh\tdraws\thectic";
    if (verb == "save")
    {
        if (arg.empty())
            return "usage: hud2 core trace save <file.tsv>";
        // (a trace not run out stops here: what it holds is written - a game whose flight ended draws no more frames)
        const int left = g.traceLeft;
        g.traceLeft = 0;
        FILE* f = nullptr;
        if (fopen_s(&f, arg.c_str(), "wb") != 0 || !f)
            return "hud2 core trace: cannot write " + arg;
        fputs(kHead, f);
        for (const h2::HecticRow& r : h2::kHecticRows)
            fprintf(f, "\t%s", r.name);
        fputc('\n', f), fwrite(g.traceLines.data(), 1, g.traceLines.size(), f), fclose(f);
        std::string said = "hud2 core trace saved " + std::to_string(g.traceFrames) + " frame(s) to " + arg +
                           (left > 0 ? " (stopped with " + std::to_string(left) + " still asked)" : "");
        if (!g.traceText.empty())
        {
            const std::string models = arg.substr(0, arg.find_last_of('.') == std::string::npos ? arg.size() : arg.find_last_of('.')) + "_models.txt";
            if (fopen_s(&f, models.c_str(), "wb") != 0 || !f)
                return said + "; cannot write " + models;
            fwrite(g.traceText.data(), 1, g.traceText.size(), f), fclose(f);
            said += " and their models to " + models;
        }
        return said;
    }
    if (verb == "status")
        return "hud2 core trace: " + std::to_string(g.traceFrames) + " frame(s) traced, " + std::to_string(g.traceLeft) + " to go";
    char* end = nullptr;
    const long v = strtol(verb.c_str(), &end, 10);
    const int n = !verb.empty() && end && *end == 0 && v >= 0 && v <= 20000 ? static_cast<int>(v) : -1;
    if (n < 0 || n > 20000 || (!arg.empty() && arg != "models"))
        return "usage: hud2 core trace <frames 0..20000> [models] | status | save <file.tsv>";
    g.traceLeft = n, g.traceFrames = 0, g.traceModels = arg == "models";
    g.traceRate = flclock::CycleRate();
    g.traceLines.clear(), g.traceText.clear();
    // (the lines' room made now, so no traced frame pays a copy of them; the models' text is not reserved: a trace with
    // models is for the counts, not the times)
    g.traceLines.reserve(static_cast<size_t>(n) * 192);
    return "hud2 core trace: the next " + std::to_string(n) + " frame(s)" + (g.traceModels ? " with their models" : "");
}

void Forget(bool flight)
{
    grules.situation = h2::SitCarry(), h2::SenseForget(g.senseCarry);
    if (flight) // (and the frame kept aside: it is of the flight before, the same ship's or not)
        grules.gauge = h2::GaugeCarry(), g_aside = Aside();
}
void FlightLoaded() { g_older = g.frame && (!g_madeFrom || g_madeFrom->m.given.scene == h2::kSceneFlight); }

void GiveBack(void* device)
{
    if (g.gpu.dev && g.gpu.dev == device)
        renderblocks::Release(g.gpu);
    else
        renderblocks::Forget(g.gpu);
    g.frame.reset(), g_making.reset(), g_madeFrom.reset(), g_aside = Aside(), g_ahead = Ahead(), g_files.reset(), g.waitFrom = 0; // (a job running keeps its own, and frees it)
    for (Clicks& c : g.clicks)
        c.n = 0;
    g.lists = h2blocks::Lists(), g.focus = h2::Focus(), g.picsOut = 0, g.logged = g.loggedEmptied = g.loggedOver = g.loggedCleared = g.loggedFull = false;
    g.patterns = h2::Patterns(), g.patternsFrom.clear(), g.patternsShip = 0; // (made again at the next frame)
    g.barLooks = h2::BarLooks(), g.barsAsked.clear(), g.barsWait = false;
    g.copyDev = nullptr; // (the copy's answer said again)
    g.cruiseTone = 0, g.cruiseSaid = "not asked yet";
    Forget();
    gf.rows.clear(), gf.refused = 0; // (what failed is tried again; the TEST verb's stay staged)
    gl.read = false; // (the shipped looks read again, the destroyed lines' detour asked for again: the module's stop retires it)
    g.middleDrew = g.travelDrew = g.typingDrew = g.pickerDrew = g.goalsDrew = g.nnRadiation = g.nnTractor = g.shieldsDown = g.subsDrew = g.standing = false;
    h2head::GiveBack(), h2live::GiveBack(), g_shipPics = h2::ShipPics(), g_liveSaid = LiveSaid();
    for (bool& s : g.elShown)
        s = false;
}
} // namespace h2game
