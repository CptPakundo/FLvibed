// The windows another mod made: modwindows.h.
#include "modwindows.h"

#include "clock.h"
#include "flexe.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "log.h"
#include "maker.h"
#include "safemem.h"
#include "text.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <algorithm>
#include <map>
#include <sstream>
#include <utility>

namespace modwindows
{
// (kMesh: what the control draws, -1 nothing: the image control's draw 0x588770 ends there; kPicture: the file it was built from)
constexpr u32 kParent = 0x04, kName = 0x18, kState = 0x6C, kMesh = 0x84, kPicture = 0xD0, kNone = 0xFFFFFFFF;
// (the image control's colours: +0x346 no_coloring, +0x348 its own two, the first at +0x410: decomp src\freelancer\Client\nn_static_control.h)
constexpr u32 kNoColoring = 0x346, kOwnColour = 0x410;
constexpr double kBlinkS = 2.2; // (a blink's longest dark time, as the game's own: modules\hud\src\hudvis.h kAlertHoldMs)

// The executable: what lies in its image, and the strings of its data sections (none of them in its code).
struct Exe
{
    uintptr_t base = 0, end = 0;
    std::vector<std::pair<const char*, size_t>> data;
    std::map<std::string, bool> names; // asked once each
    Exe()
    {
        base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        end = base + nt->OptionalHeader.SizeOfImage;
        const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
            if ((s->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) && !(s->Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_DISCARDABLE)))
                data.push_back({reinterpret_cast<const char*>(base + s->VirtualAddress), std::min<size_t>(s->Misc.VirtualSize, s->SizeOfRawData)});
    }
    bool Holds(u32 a) const { return a >= base && a < end; }
    bool Has(const std::string& name)
    {
        const auto known = names.find(name);
        if (known != names.end())
            return known->second;
        if (names.size() >= 512) // (a mod that numbers its windows anew without end)
            names.clear();
        return names[name] = std::any_of(data.begin(), data.end(), [&](const auto& d) { return GameHas(d.first, d.second, name); });
    }
};

static std::vector<Window> g_all, g_shown; // every one in the list; those shown this frame
static std::vector<Alert> g_alerts;
static bool g_alertsTaken = false; // (TakeAlerts, this frame)
static u32 g_gen = 0;                      // the count of controls come and gone the list was walked at; 0 not walked

// Each control in the game's list: f(control, its parent, its class, its name)
template <class F> static void Each(F f)
{
    const u32 head = exe::UiControls.ok() ? Mem<u32>(exe::UiControls) : 0;
    u32 node = 0;
    if (!head || !safemem::Read(head + 4, &node, 4))
        return;
    for (int n = 0; node && node != head && n < 20000; ++n)
    {
        u32 link[2] = {}; // the next, the control
        struct
        {
            u32 vt, parent;
            char between[kName - 8], name[33];
        } c = {};
        if (!safemem::Read(node + 4, link, sizeof link))
            break;
        node = link[0];
        if (link[1] && safemem::Read(link[1], &c, kName + 32) && _strnicmp(c.name, "FLvibed", 7))
            f(link[1], c.parent, c.vt, c.name);
    }
}

static std::string Text(u32 at, size_t most)
{
    char s[0x100] = {};
    return safemem::Read(at, s, std::min(most, sizeof s - 1)) ? s : "";
}

static void Walk()
{
    static Exe exe;
    Each([](u32 ctl, u32 parent, u32 vt, const char* name) {
        const bool byMod = maker::ByMod(ctl);
        if (!byMod && exe.Holds(vt))
            return;
        // (made by nobody seen, its class outside the executable: a mod's only with a name of its own)
        const std::wstring maker = maker::Of(ctl);
        if (!(byMod || (maker.empty() && name[0])) || exe.Has(name))
            return;
        // (under another control it is a piece of that one's window, the game's or a mod's: it stands and goes with it. The one the alerts
        // stand under is no window)
        if (!parent)
            g_all.push_back({ctl, name, maker});
        else if (Text(parent + kName, 32) == "Targetable_Objects")
            if (const std::string file = Text(ctl + kPicture, 0xFF); file.size() > 4 && !_stricmp(file.c_str() + file.size() - 4, ".3db"))
                g_alerts.push_back({ctl, name, "DATA\\" + file, maker});
    });
}

static void Look()
{
    // (no count: the host's hooks on the list were refused, and nothing would say when a control is gone)
    const u32 gen = hostcalls::g.UiGeneration ? hostcalls::g.UiGeneration() : 0;
    if (gen == g_gen)
        return;
    std::vector<Window> was;
    was.swap(g_all);
    std::vector<Alert> alerts;
    alerts.swap(g_alerts);
    if (gen)
        Walk();
    g_gen = gen;
    for (Alert& a : g_alerts)
    {
        const auto o = std::find_if(alerts.begin(), alerts.end(), [&](const Alert& b) { return b.ctl == a.ctl && b.name == a.name && b.picture == a.picture; });
        if (o != alerts.end())
            a = *o;
        else
            Log("a mod's own alert: %s, %s, made by %s", a.name.c_str(), a.picture.c_str(), a.maker.empty() ? "?" : text::Utf8(a.maker).c_str());
    }
    for (const Window& w : g_all)
        if (std::none_of(was.begin(), was.end(), [&](const Window& o) { return o.ctl == w.ctl && o.name == w.name; }))
            Log("a mod's own window: %s, made by %s", w.name.c_str(), w.maker.empty() ? "?" : text::Utf8(w.maker).c_str());
}

const std::vector<Window>& Shown()
{
    static u32 frame = 0; // (read once a frame, whoever asks)
    if (frame == coreframe::g_frame && frame)
        return g_shown;
    frame = coreframe::g_frame;
    Look();
    g_shown.clear();
    for (Window w : g_all)
    {
        u32 state = 0;
        if (w.ctl == winplates::Caught() || !safemem::Read(w.ctl + kState, &state, 4) || (state & 3) != 3)
            continue;
        ui::TreePieces(w.ctl, w.pieces);
        if (w.pieces.empty())
            continue;
        w.takes = std::any_of(w.pieces.begin(), w.pieces.end(), [](const ui::Piece& p) { return p.clicks; });
        g_shown.push_back(std::move(w));
    }
    return g_shown;
}

bool Takes(float x, float y)
{
    for (const Window& w : Shown())
        for (const ui::Piece& p : w.pieces)
            if (w.takes && x >= p.x0 && x < p.x1 && y >= p.y0 && y < p.y1)
                return true;
    return false;
}

bool Meets(float x0, float y0, float x1, float y1)
{
    for (const Panel& p : Panels())
        if (p.x0 < x1 && p.x1 > x0 && p.y0 < y1 && p.y1 > y0)
            return true;
    return false;
}

const std::vector<Panel>& Panels()
{
    static u32 frame = 0; // (as Shown)
    static std::vector<Panel> all;
    const std::vector<Window>& shown = Shown();
    if (frame == coreframe::g_frame && frame)
        return all;
    frame = coreframe::g_frame;
    all.clear();
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    for (const Window& w : shown)
        if (W > 0 && H > 0)
            PanelsOf(w, W, H, all);
    return all;
}

std::vector<const Alert*> TakeAlerts()
{
    Look();
    const double now = flclock::WallSec();
    std::vector<const Alert*> on;
    for (Alert& a : g_alerts)
    {
        u32 state = 0;
        if (safemem::Read(a.ctl + kState, &state, 4) && (state & 2))
            a.seenAt = now, a.onAt = a.onAt < 0 ? now : a.onAt;
        else if (now - a.seenAt >= kBlinkS)
            a.seenAt = a.onAt = -1;
        // (the colour the game's draw gives it, read as its draw reads it: an image control's alone; its first colour, the mesh's)
        struct
        {
            u8 noColoring, field, useColours;
        } f = {};
        u32 vt = 0, own = 0;
        a.tint = -1;
        if (exe::UiColourNormal.ok() && safemem::Read(a.ctl, &vt, 4) && exe::VtImage.is(vt) && safemem::Read(a.ctl + kNoColoring, &f, sizeof f) &&
            safemem::Read(a.ctl + kOwnColour, &own, 4))
            a.tint = DrawTint(f.noColoring, f.useColours, own, Mem<u32>(exe::UiColourNormal));
        if (a.onAt >= 0)
            on.push_back(&a);
    }
    g_alertsTaken = true;
    return on;
}

void HideAlerts(int drew)
{
    Look(); // (one gone since is not written to)
    const bool all = std::exchange(g_alertsTaken, false) && drew >= std::count_if(g_alerts.begin(), g_alerts.end(), [](const Alert& a) { return a.onAt >= 0; });
    for (Alert& a : g_alerts)
    {
        u32 mesh = kNone;
        if (all && a.onAt >= 0 && !a.left && safemem::Read(a.ctl + kMesh, &mesh, 4) && mesh != kNone && safemem::WriteAs<u32>(a.ctl + kMesh, kNone))
            a.mesh = mesh, a.hidAt = coreframe::g_frame;
    }
}

void GiveAlertsBack()
{
    for (Alert& a : g_alerts)
    {
        u32 mesh = 0;
        if (a.mesh == kNone)
            continue;
        if (Text(a.ctl + kName, 32) == a.name && safemem::Read(a.ctl + kMesh, &mesh, 4))
        {
            if (mesh == kNone)
                safemem::WriteAs<u32>(a.ctl + kMesh, a.mesh);
            else
                a.left = true; // (it loads its drawing in the pass: each hide would cost it one more)
        }
        a.mesh = kNone;
    }
}

std::string Report()
{
    const std::vector<Window>& shown = Shown();
    std::ostringstream o;
    o << "modwindows " << g_all.size() << " shown " << shown.size() << " watch=" << maker::Watching() << " generation=" << g_gen;
    for (const Window& a : g_all)
    {
        o << "\n  " << a.name << " ctl=" << std::hex << a.ctl << std::dec << " maker=" << (a.maker.empty() ? "?" : text::Utf8(a.maker));
        const auto s = std::find_if(shown.begin(), shown.end(), [&](const Window& w) { return w.ctl == a.ctl; });
        if (s == shown.end())
        {
            o << " not shown";
            continue;
        }
        o << " takes=" << s->takes << " pieces";
        for (const ui::Piece& p : s->pieces)
            o << " " << static_cast<int>(p.x0) << "," << static_cast<int>(p.y0) << ".." << static_cast<int>(p.x1) << "," << static_cast<int>(p.y1) << (p.clicks ? "*" : "") << (p.shows ? "" : "-");
    }
    for (const Panel& p : Panels())
        o << "\n  panel " << static_cast<int>(p.x0) << "," << static_cast<int>(p.y0) << ".." << static_cast<int>(p.x1) << "," << static_cast<int>(p.y1) << " takes=" << p.takes << " shows=" << p.shows;
    for (const Alert& a : g_alerts)
        o << "\n  alert " << a.name << " on=" << (a.onAt >= 0) << " drawn=" << (!a.hidAt || coreframe::g_frame - a.hidAt > 1) << " picture=" << a.picture << " tint=" << std::hex << a.tint << std::dec
          << " maker=" << (a.maker.empty() ? "?" : text::Utf8(a.maker));
    // every sign beside them, the game's own too: the colour its draw adds, read the same way (DrawTint)
    Each([&](u32 ctl, u32 parent, u32 vt, const char* name) {
        struct
        {
            u8 noColoring, field, useColours;
        } f = {};
        u32 own = 0;
        if (parent && exe::VtImage.is(vt) && exe::UiColourNormal.ok() && Text(parent + kName, 32) == "Targetable_Objects" && safemem::Read(ctl + kNoColoring, &f, sizeof f) &&
            safemem::Read(ctl + kOwnColour, &own, 4))
            o << "\n  sign " << name << " picture=" << Text(ctl + kPicture, 0xFF) << " no_coloring=" << int(f.noColoring) << " own=" << int(f.useColours) << " tint=" << std::hex
              << DrawTint(f.noColoring, f.useColours, own, Mem<u32>(exe::UiColourNormal)) << std::dec;
    });
    // what else other modules put into windows that are no mod's own: hidden and shown with the game's
    Each([&](u32 ctl, u32 parent, u32, const char* name) {
        if (std::any_of(g_alerts.begin(), g_alerts.end(), [&](const Alert& a) { return a.ctl == ctl; }))
            return;
        u32 root = parent, up = parent;
        for (int i = 0; i < 40 && up; ++i)
            root = up, safemem::Read(up + kParent, &up, 4);
        char in[33] = {};
        if (!parent || !maker::ByMod(ctl) || std::any_of(g_all.begin(), g_all.end(), [&](const Window& w) { return w.ctl == root; }) || !safemem::Read(root + kName, in, 32))
            return;
        o << "\n  piece " << (name[0] ? name : "-") << " in " << (in[0] ? in : "-") << " maker=" << text::Utf8(maker::Of(ctl));
    });
    return o.str();
}
} // namespace modwindows
