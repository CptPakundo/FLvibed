// The new map behind its seam: navnew.h. The fields: 07_navmap_facts.md and docs\game\windows.md "The nav map's labels and records"; the numbers: navmap_layout.h.
//
// Each write is remembered and given back while it still holds FLvibed's value; the window is a new object at every open, so a write's life is one opening. Every part
// falls back to the game's own: a transform that does not read gives the game's labels back, a control that will not move stays where it is.
#include "navnew.h"

#include "dimouse.h"
#include "flexe.h"
#include "game/attitude.h"
#include "game/deckmode.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/mapbases.h"
#include "game/navview.h"
#include "game/room.h"
#include "game/screens/modwindows.h"
#include "game/space.h"
#include "h2/h2_kinds.h" // Dist
#include "h2_ask.h"      // (a question over the map)
#include "h2_dock.h"     // (the page over the map: its cards, its wheel)
#include "hudhost.h"
#include "log.h"
#include "mapcells.h"
#include "navmap_labels.h"
#include "safemem.h"
#include "skinover.h"
#include "text.h"
#include "ui/hud2_kit.h"
#include "ui/ui.h" // HitTest
#include "ui/winplates.h"

#include <sstream>
#include <unordered_map>

namespace navnew
{
using namespace hud2kit;
using namespace winplates;
using Rc = navlayout::Rect;

constexpr u32 kFrameOrigin = 0x40C, kBoxW = 0x418, kBoxH = 0x41C, kScaleX = 0x4A8, kScaleZ = 0x4AC, kObjects = 0x400, kSelected = 0x90C, kZoom = 0x3F8, kCentre = 0x46C,
              kMapScale = 0xF48, kAnimating = 0x478, kPopupWatch = 0x92C; // (the last: the frame's 0x494920 closes the popup when the cursor leaves it)
// The record's fields.
constexpr u32 kRecFlags = 0x04, kRecPos = 0x30, kRecRadius = 0x3C, kRecVisible = 0x48, kRecName = 0x4C, kRecInfo = 0x50, kRecId = 0x70, kRecVisit = 0x74;
constexpr int kMaxRecords = 400, kMaxLabels = 128, kMembersMost = 16;
// The map's objects stand this far in from the box's edge at +0x4A8: the game's own labels say so (0x499C20: 0.2 and 0.18 over half its box, 0.2342), and frames agree (planet and ship, 7 Nov 2026).
constexpr float kFit = 0.2f / 0.2342f; // (= 112000 / 131072: the sectors' 8 x 8 run past +0x4A8 to 131072)
// The backgrounds' alpha fields: the system's and the sector's mesh, 0 under HUD 2's ground (the universe's keeps its art).
constexpr u32 kSystemAlpha = 0x374, kSectorAlpha = 0x39C;

// The full-screen map is the skin's map (the maintainer, 7 Nov 2026: phase 1, docs\MAP_PLAN.md); `navnew off` gives the game's size back for a comparison.
static bool g_on = true;
static bool g_selected = false;

struct Written
{
    u32 root = 0;
    bool grown = false;
    float origin[3] = {}, box[2] = {};     // as the game built them
    float mineOrigin[3] = {}, mineBox[2] = {};
    float baseScale[2] = {}, mineScale[2] = {}; // the game's +0x4A8 / +0x4AC, and what stands there now
    bool labelsOff = false;
    u8 labelsBefore = 0;
    bool showLabels = true;
};
static Written g_w;
static navlayout::MapOut g_lay;
static navlabels::View g_view;
static Rc g_port;
static float g_frameW = 0, g_frameH = 0;
static bool g_transform = false;
static u32 g_records = 0, g_drawn = 0, g_dropped = 0;
static Rc g_lastKeep[32]; // the keep-outs the last labels kept clear of (debug `navnew keep`)
static int g_nLastKeep = 0;
static Rc g_lastLabels[64]; // and the labels that stood
static int g_nLastLabels = 0;

struct Named
{
    std::wstring text;
    u32 colour = kChrome;
    float nextAsk = 0;
};
static std::unordered_map<u32, Named> g_names; // by name ids and object: one opening's

static bool RF(u32 a, float& v) { return safemem::Read(a, &v, 4); }

static void WF(u32 a, float v)
{
    __try
    {
        *reinterpret_cast<volatile float*>(a) = v;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

// The game's label byte, off while HUD 2's stand; a press on the native LABELS turns it on, and that press is the player's.
static void LabelsOff(bool off)
{
    if (!exe::NavMapLabelsOn.ok())
        return;
    const u32 at = static_cast<u32>(exe::NavMapLabelsOn.get());
    u8 now = 0;
    if (!R8(at, now))
        return;
    if (off)
    {
        if (!g_w.labelsOff)
            g_w.labelsBefore = now, g_w.labelsOff = true, g_w.showLabels = now != 0;
        else if (now)
            g_w.showLabels = !g_w.showLabels;
        if (now)
            W8(at, 0);
    }
    else if (g_w.labelsOff)
    {
        if (!now)
            W8(at, g_w.labelsBefore);
        g_w.labelsOff = false;
    }
}

bool LabelsShown(bool game) { return g_w.labelsOff ? g_w.showLabels : game; }

// The game's own box, origin and scale back where they still hold FLvibed's.
static void Restore()
{
    if (!g_w.grown || !g_w.root || !Valid(g_w.root, exe::VtNavMap.get()))
        return;
    float v = 0;
    for (int i = 0; i < 3; ++i)
        if (RF(g_w.root + kFrameOrigin + 4 * i, v) && v == g_w.mineOrigin[i])
            WF(g_w.root + kFrameOrigin + 4 * i, g_w.origin[i]);
    if (RF(g_w.root + kBoxW, v) && v == g_w.mineBox[0])
        WF(g_w.root + kBoxW, g_w.box[0]);
    if (RF(g_w.root + kBoxH, v) && v == g_w.mineBox[1])
        WF(g_w.root + kBoxH, g_w.box[1]);
    if (RF(g_w.root + kScaleX, v) && v == g_w.mineScale[0])
        WF(g_w.root + kScaleX, g_w.baseScale[0]);
    if (RF(g_w.root + kScaleZ, v) && v == g_w.mineScale[1])
        WF(g_w.root + kScaleZ, g_w.baseScale[1]);
}

// The Legend's icons are one textured quad, NAV_legend.3db (+0xC20, placed at +0x81C), drawn by the map's camera, which is as wide as it is tall. Its texture is square and its
// icons are square in it, but the quad is 0.3119 x 0.2759 half across (the mesh's VMeshRef), and 0x493184 scales its orientation x 1.175 and y 1.5: every icon stood 0.886 as wide
// as tall at any aspect, the game's own map too (measured at 16:9, 16:10, 4:3, 21:9, 11 Nov 2026; the maintainer: "shouldn't be stretched or squished"). The quad's x scale is set so a
// texel is square, and the quad moves so the icons' column (u 0.156 of the texture) stays under the words. Once per mesh: the game writes it only when it builds the quad.
constexpr u32 kLegendMesh = 0xC20, kLegendPos = 0x81C;
constexpr float kLegendHalfW = 0.31188f, kLegendHalfH = 0.27588f, kLegendColumn = kLegendHalfW * (2 * 0.156f - 1);
static u32 g_legendDone = 0;

static void SquareLegend(u32 root)
{
    static void** engineAt = nullptr;
    if (!engineAt)
        if (const HMODULE da = GetModuleHandleA("dalib.dll"))
            engineAt = reinterpret_cast<void**>(GetProcAddress(da, "?Engine@DALib@@3PAUIEngine@@A"));
    u32 mesh = 0;
    float pos[3] = {};
    if (!engineAt || !R32(root + kLegendMesh, mesh) || !mesh || mesh == 0xFFFFFFFFu || mesh == g_legendDone || !safemem::Read(root + kLegendPos, pos, sizeof(pos)))
        return;
    __try
    {
        void* engine = *engineAt;
        void** vt = *reinterpret_cast<void***>(engine);
        const float* now = reinterpret_cast<const float*(__stdcall*)(void*, u32)>(vt[0xA0 / 4])(engine, mesh);
        float m[12];
        memcpy(m, now, sizeof(m));
        if (!(m[0] > 0) || !(m[4] > 0))
            return;
        const float x = m[4] * kLegendHalfH / kLegendHalfW;
        pos[0] += kLegendColumn * (m[0] - x);
        m[0] = x;
        reinterpret_cast<void(__stdcall*)(void*, u32, const float*)>(vt[0x9C / 4])(engine, mesh, m);
        reinterpret_cast<void(__stdcall*)(void*, u32, const float*)>(vt[0x8C / 4])(engine, mesh, pos);
        reinterpret_cast<void(__stdcall*)(void*, u32, int, int)>(vt[0x6C / 4])(engine, mesh, 0, 0);
        g_legendDone = mesh;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_legendDone = mesh; // (fails closed: the game's own Legend)
    }
}

static void GiveBack()
{
    LabelsOff(false);
    Restore();
    g_w = Written();
    g_legendDone = 0;
    g_frameW = g_frameH = 0;
    navview::SetFrame(0, 0);
    g_names.clear();
}

// +0x4A8 / +0x4AC are the world's half size inside the box. The map's camera keeps its field of view, so a box unit is port W / the game's own box W pixels on BOTH axes, whatever the box
// (read from frames, 7 Nov 2026: planets 5.9 x from the centre, the same on both axes, at the first try). So the world has to fill more of the box: one scale on both axes, the system in the
// square. Written every frame, because the game rewrites +0x4A8 on a return from the universe. (Every part of the map reads them: the records, the lanes, the hit test.) True when they changed.
static bool HoldScale(u32 root, float ratioX, float ratioZ)
{
    float v = 0;
    bool changed = false;
    const u32 at[2] = {root + kScaleX, root + kScaleZ};
    const float ratio[2] = {ratioX, ratioZ};
    for (int i = 0; i < 2; ++i)
        if (RF(at[i], v) && v > 0)
        {
            if (v != g_w.mineScale[i])
                g_w.baseScale[i] = v;
            const float mine = g_w.baseScale[i] * ratio[i];
            changed |= std::fabs(mine - v) > 1;
            g_w.mineScale[i] = mine;
            WF(at[i], mine);
        }
    return changed;
}

// The game's box and origin as it built them, kept for the give-back; from here the map is the full-screen one.
static void TakeGame(float boxW, float boxH, const float* origin)
{
    g_w.box[0] = boxW, g_w.box[1] = boxH;
    memcpy(g_w.origin, origin, sizeof(g_w.origin));
    g_w.grown = true;
}

// The growth: once the window has stopped sliding, the box at `want`. The viewport's pixels per box unit are read, not assumed.
static void Grow(u32 root, const Rc& port, const Rc& want, const Rc& square)
{
    float boxW = 0, boxH = 0, origin[3] = {};
    if (!RF(root + kBoxW, boxW) || !RF(root + kBoxH, boxH) || !safemem::Read(root + kFrameOrigin, origin, sizeof(origin)) || !(boxW > 0.05f) || !(boxH > 0.05f))
        return;
    if (room::NNWindowBusy())
        return;
    const float kx = port.W() / boxW, ky = port.H() / boxH;
    if (!g_w.grown)
    {
        TakeGame(boxW, boxH, origin);
        Log("navnew: the map grown to %.0f x %.0f px at %.0f, %.0f", want.W(), want.H(), want.x0, want.y0);
    }
    // to `want` from where the viewport stands, whatever moved it (a change of view, windowtext's drop, a mod); the game's rectangle follows a frame later, so a move waits for it
    const float ex = want.x0 - port.x0, ey = want.y1 - port.y1, ew = want.W() - port.W(), eh = want.H() - port.H();
    if (std::fabs(ex) > 1 || std::fabs(ey) > 1 || std::fabs(ew) > 1 || std::fabs(eh) > 1)
    {
        origin[0] += ex / kx, origin[1] -= ey / ky; // (the box's y runs up)
        g_w.mineOrigin[0] = origin[0], g_w.mineOrigin[1] = origin[1], g_w.mineOrigin[2] = origin[2];
        g_w.mineBox[0] = want.W() / kx, g_w.mineBox[1] = want.H() / ky;
        WF(root + kFrameOrigin, origin[0]);
        WF(root + kFrameOrigin + 4, origin[1]);
        WF(root + kBoxW, g_w.mineBox[0]);
        WF(root + kBoxH, g_w.mineBox[1]);
    }
    // the camera's own pixels for a box unit (read, not assumed): the sectors' world across the solver's square, at one scale on both axes; the rest of the map works in what the viewport shows
    const float f = navview::PixelsPerBox(root);
    if (f > 0)
    {
        const float over = square.W() * kFit;
        if (HoldScale(root, boxW * f / over, boxH * f / over))
            navview::Replace(root);
        g_frameW = want.W() / f, g_frameH = want.H() / f;
        navview::SetFrame(g_frameW, g_frameH);
    }
    navview::Settle(root);
}

// HUD 2's ground stands where the game's backgrounds did: their alpha, every frame (the game writes it at each zoom). The universe's is the game's.
static void ArtOff(u32 root)
{
    WF(root + kSystemAlpha, 0);
    WF(root + kSectorAlpha, 0);
}

static void ReadView(u32 root)
{
    navlabels::View v;
    v.view = std::max(0, navview::ViewOf(root));
    float boxW = 0, boxH = 0;
    RF(root + kBoxW, boxW), RF(root + kBoxH, boxH);
    v.halfW = boxW / 2, v.halfH = boxH / 2;
    RF(root + kZoom, v.zoom), RF(root + kCentre, v.centreX), RF(root + kCentre + 4, v.centreY), RF(root + kMapScale, v.mapScale);
    RF(root + kScaleX, v.scaleX), RF(root + kScaleZ, v.scaleZ);
    g_view = v;
    g_transform = (v.view == 1 || v.view == 2) && v.scaleX > 0 && v.scaleZ > 0;
}

static u32 SelectedRecord(u32 root);

// The mouse on the map: the wheel zooms toward the cursor, the game's own drag moves it.
// The game's marks that have no size of their own (the ship, waypoints, the mission's: record types 2, 3, 4; +0x3C the size, read by 0x496600) grow with the map's scale and with Z up
// to 2 (Shockwave via the maintainer, 7 Nov 2026: "big McLargeHuge"). Held at about the game's own size on the screen, whatever the zoom: the square stands 1.6 x the game's map, Z / max(1, Z / 2) is the rest.
struct Mark
{
    float base, mine;
};
static std::unordered_map<u32, Mark> g_marks;
static void HoldMarks(u32 root)
{
    float z = 1;
    RF(root + kZoom, z);
    const float k = 0.7f * std::max(1.0f, z * 0.5f) / std::max(1.0f, z);
    u32 head = 0;
    if (!safemem::Read(root + kObjects, &head, 4) || !head)
        return;
    u32 node = 0;
    safemem::Read(head, &node, 4);
    for (int guard = 0; node && node != head && guard < 4096; ++guard)
    {
        u32 rec = 0, type = 0, next = 0;
        safemem::Read(node + 8, &rec, 4);
        safemem::Read(node, &next, 4);
        if (rec && safemem::Read(rec, &type, 4) && type >= 2 && type <= 4)
        {
            float r = 0;
            if (RF(rec + 0x3C, r) && r > 0)
            {
                Mark& m = g_marks[rec];
                if (r != m.mine)
                    m.base = r;
                m.mine = m.base * k;
                WF(rec + 0x3C, m.mine);
            }
        }
        node = next;
    }
}

// A press there is the map's: on it, on no card of the page over it and on no control of another mod's
static bool TakesPress(u32 root, float x, float y) { return navview::OnMap(root, x, y) && !h2dock::OnMapCard(x, y) && !modwindows::Takes(x, y); }

// The right button: a waypoint at the cursor in one click (the game's took a click and its popup's button), and on a waypoint that one away; each only where the
// game's own popup would offer it now (navview.h SetWaypoint, RemoveWaypoint).
static void RightClick(u32 root, bool down, bool free)
{
    static bool was = false;
    const bool pressed = down && !was && free;
    was = down;
    const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    if (!pressed || !TakesPress(root, mx, my))
        return;
    if (const int on = navview::WaypointAt(root, mx, my, kWaypointReach * g_H); on >= 0)
        navview::RemoveWaypoint(on);
    else
        navview::SetWaypointAt(root, mx, my, kWaypointReach * g_H);
}

// The left button where the game's own window does not hear it. The game gives a click to the one control its hit test finds (0x59D140), and the map's own box
// there keeps its first size: beside it (at 3840x2160 the sectors A, H, 7 and 8) a click was nobody's, and inside it the bases' list's scroll bar, which nothing
// draws, and the switch of the Neural Net's box took theirs. What the map draws it answers: the press starts the game's own drag, the release selects.
static void LeftClick(u32 root, bool down, bool free)
{
    static bool was = false, ours = false;
    static float fromX = 0, fromY = 0;
    if (!free)
        was = down, ours = false;
    const bool pressed = down && !was, released = !down && was;
    was = down;
    const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    if (pressed)
    {
        ours = TakesPress(root, mx, my) && ui::HitTest(mx, my) != root;
        fromX = mx, fromY = my;
        if (ours)
            uiclick::MapClick(root, true);
    }
    constexpr float kDragged = 4; // (pixels, both ways together: the game's own, 0x494920)
    if (released && ours && std::fabs(mx - fromX) + std::fabs(my - fromY) <= kDragged)
        uiclick::MapClick(root);
}

static void MouseFrame(u32 root)
{
    static unsigned long long last = 0;
    const unsigned long long now = flclock::WallMs64();
    const float dt = std::min(0.05f, static_cast<float>(now - last) / 1000.0f);
    const bool opens = now - last > 500;
    last = now;
    navview::Drive d;
    // (one reader of the wheel: the page over the map, where it stands - its cards scroll by it too)
    const int wheel = h2dock::OverMap() ? h2dock::MapNotches() : hostcalls::g.RealMouseWheel ? hostcalls::g.RealMouseWheel() : 0;
    d.zoomStep = static_cast<float>(wheel) * navview::kWheelNotch;
    navview::Frame(root, d, dt, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()));
    const bool left = (fl::MouseButtons() & 1) != 0 || dimouse::ButtonDown(0), // (or FLvibed's own mouse: h2_dockinput.cpp)
        right = ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0 && GetForegroundWindow() == fl::MainWindow()) || dimouse::ButtonDown(1);
    // (the press that opened the map is not one on it; nor is the one that answered a question over it: that is gone in the frame of the press)
    static h2ask::Under under;
    const bool asked = !under.Free(h2ask::Asks(), 0);
    RightClick(root, right, !opens && !asked), LeftClick(root, left, !opens && !asked);
}

void Frame(u32 root, const Rc& map, bool pad)
{
    if (!g_on)
    {
        if (g_w.root)
            GiveBack();
        return;
    }
    if (g_w.root != root)
        GiveBack(), g_w.root = root;
    g_port = map;
    g_lay = navlayout::Solve(g_W, g_H, deckmode::SideW());
    if (hostcalls::g.SetQuietZones)
        hostcalls::g.SetQuietZones(mapcells::Frame(root)); // (the filter ALL shows every zone on this map, outlined: DrawZoneEdges; the political one the cells once ready)
    u8 animating = 0;
    R8(root + kAnimating, animating);
    // (the universe's art and links have no second scale: it keeps the square; the game's zoom in and out of it runs there too)
    const int view = navview::ViewOf(root);
    const bool universe = view == 0 || animating;
    // the legend (layer 4) is drawn in the game's own box: its swatches and icons stand at box units beside its words, which stand in pixels, so on the grown box they
    // grew past the screen's edge (issue 59). It gets the game's box, origin and scale while it shows; the next layer grows the map again from where the game's stands
    int layer = 0;
    if (exe::NavMapMode.ok())
        safemem::Read(static_cast<u32>(exe::NavMapMode.get()), &layer, 4);
    if (layer == 4)
    {
        // (a map opened on the Legend is the full-screen map too: the game's values are taken as Grow takes them, and nothing is written)
        float boxW = 0, boxH = 0, origin[3] = {};
        if (!g_w.grown && !room::NNWindowBusy() && RF(root + kBoxW, boxW) && RF(root + kBoxH, boxH) && safemem::Read(root + kFrameOrigin, origin, sizeof(origin)) && boxW > 0.05f && boxH > 0.05f)
            TakeGame(boxW, boxH, origin);
        Restore();
        SquareLegend(root);
    }
    else
        Grow(root, map, universe ? g_lay.map : navlayout::Bleed(g_W, g_H, g_lay.map), g_lay.map);
    // the screen is the map: what the player presses here is the map's, not the ship's, on keys and mouse as on the pad (the maintainer, 7 Nov 2026)
    if (g_w.grown && hostcalls::g.SetFlightLock)
        hostcalls::g.SetFlightLock();
    if (g_w.grown && !universe && layer != 4)
        HoldMarks(root);
    if (!pad && g_w.grown)
        MouseFrame(root);
    // (on the pad the controller drives the view, padmap.cpp; a wheel turned beside it still zooms, as it did there)
    if (const int wheel = pad && g_w.grown && h2dock::OverMap() ? h2dock::MapNotches() : 0)
    {
        navview::Drive d;
        d.zoomStep = static_cast<float>(wheel) * navview::kWheelNotch;
        navview::Frame(root, d, 0, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()));
    }
    if (view != 0)
        ArtOff(root);
    ReadView(root);
    // ... but not from one view, or one system, into another: what it stood on is not there (its ZOOM OUT and SELECT stood in the Sirius view, 21 Dec 2026)
    static u32 stood[3] = {};
    const u32 stands[3] = {root, view == 0 ? 0u : navview::ShownSystemId(root), animating ? 1u : 0u};
    if (g_selected && stands[0] == stood[0] && (stands[1] != stood[1] || (stands[2] && !stood[2])))
        navview::HidePopup(root), g_selected = false;
    memcpy(stood, stands, sizeof(stood));
    // the selection stays until another takes its place: the game drops it when the cursor leaves its popup, which stood beside the object; HUD 2's buttons stand elsewhere (the maintainer, 7 Nov 2026)
    W8(root + kPopupWatch, 0);
    // a selection by an object takes the object: the game's own radius is smaller than the mark the player aims at, so Set Waypoint and Best Path get the object, not the point beside it
    if (const u32 rec = SelectedRecord(root))
    {
        float pos[3] = {};
        if (safemem::Read(rec + kRecPos, pos, sizeof(pos)))
        {
            WF(root + kSelected, pos[0]);
            WF(root + kSelected + 4, pos[1]);
            WF(root + kSelected + 8, pos[2]);
        }
    }
    // the game's labels back wherever HUD 2's have no transform: the universe's view, a value not read
    LabelsOff(g_transform);
}

bool Grown() { return g_on && g_w.grown; }
bool On() { return g_on; }

// ---- the panels, from the game's data: the hidden texts have no reader yet (probe 3), so nothing here depends on one
static std::wstring Km(float metres) { return h2::Dist(metres); }

constexpr int kRouteRows = 8;

float LeftHeight(const Rc&, float H)
{
    if (!Grown())
        return 0;
    const int rows = std::min<int>(kRouteRows, static_cast<int>(space::Waypoints().size()));
    return (0.060f + 0.040f + 0.08f + (rows ? 0.040f + rows * 0.036f : 0)) * H;
}

bool HasInfo()
{
    wchar_t obj[256] = {};
    return Grown() && (!space::Waypoints().empty() || (HostObjectiveText(obj, 256) && obj[0]));
}

void ReadLeft(std::wstring& objective, std::vector<navscene::RouteRow>& route)
{
    objective.clear(), route.clear();
    if (!Grown())
        return;
    wchar_t obj[256] = {};
    if (HostObjectiveText(obj, 256) && obj[0])
        objective = obj;
    const std::vector<space::Waypoint> wp = space::Waypoints();
    if (wp.empty())
        return;
    space::Pilot me;
    const bool have = space::ReadPilot(me);
    float from[3] = {me.pos[0], me.pos[1], me.pos[2]};
    for (size_t i = 0; i < wp.size() && i < static_cast<size_t>(kRouteRows); ++i)
    {
        const float dx = wp[i].pos[0] - from[0], dy = wp[i].pos[1] - from[1], dz = wp[i].pos[2] - from[2];
        const std::wstring name = wp[i].object ? hudinfo::RouteName(wp[i].object) : std::wstring(L"Waypoint");
        route.push_back({std::to_wstring(i + 1) + L"  " + name, have ? Km(std::sqrt(dx * dx + dy * dy + dz * dz)) : std::wstring()});
        memcpy(from, wp[i].pos, sizeof(from));
    }
}

void SetSelected(bool on) { g_selected = on; }

// The record at the map's selected point: +0x90C is a Vector, and the game finds the record by distance the same way (0x496D40): within its radius, the nearest, and
// only one the map shows (+0x48): without that test a place not found yet gave its name and its spot away (Trenton Outpost for Planet Manhattan, 21 Dec 2026).
static u32 SelectedRecord(u32 root)
{
    float at[3] = {};
    u32 head = 0, node = 0, best = 0;
    float bestD = 1e30f;
    if (!g_selected || !safemem::Read(root + kSelected, at, sizeof(at)) || !R32(root + kObjects, head) || !head || !R32(head, node))
        return 0;
    for (int i = 0; node && node != head && i < kMaxRecords; ++i)
    {
        u32 rec = 0;
        navlabels::Record d;
        u8 visible = 0;
        float pos[3] = {};
        if (!R32(node + 8, rec))
            return 0;
        if (R32(rec, reinterpret_cast<u32&>(d.type)) && R32(rec + kRecFlags, d.flags) && R8(rec + kRecVisible, visible) && R32(rec + kRecName, d.nameIds) &&
            (d.visible = visible != 0, navlabels::Selectable(d)) && safemem::Read(rec + kRecPos, pos, sizeof(pos)) && RF(rec + kRecRadius, d.radius))
        {
            const float dx = pos[0] - at[0], dz = pos[2] - at[2], far2 = dx * dx + dz * dz, own = navview::ClickReach(d.radius * g_view.mapScale, d.flags);
            if (far2 <= own * own) // (the game's own answer, as its hover tag beside the cursor says it)
                return rec;
            // (the selected point is where the cursor stood: a small station's radius is less than a mark on the screen, so the reach is the mark's too)
            const float zoom = g_view.view == 2 ? g_view.zoom : 1, sq = g_lay.map.W(), r = sq > 0 ? 0.03f * g_H * 2 * (g_w.baseScale[0] / kFit) / (sq * zoom) : 0;
            if (far2 <= r * r && far2 < bestD)
                bestD = far2, best = rec;
        }
        if (!R32(node, node))
            return 0;
    }
    return best;
}

float RightHeight(const Rc&, float H)
{
    if (!Grown() || !SelectedRecord(g_w.root))
        return 0;
    return 0.130f * H;
}

bool HasCard() { return Grown() && SelectedRecord(g_w.root) != 0; }

bool SelectedAt(float& x, float& y)
{
    float at[3] = {};
    if (!Grown() || !g_selected || !g_transform || !safemem::Read(g_w.root + kSelected, at, sizeof(at)))
        return false;
    if (const u32 rec = SelectedRecord(g_w.root))
        safemem::Read(rec + kRecPos, at, sizeof(at));
    return navview::Project(g_w.root, at[0], at[2], x, y) && g_port.Holds(x, y);
}

Selected SelectedNow()
{
    Selected s;
    const u32 rec = Grown() ? SelectedRecord(g_w.root) : 0;
    s.object = rec && R32(rec + kRecName, s.nameIds) && s.nameIds;
    if (s.object)
        R32(rec + kRecInfo, s.infoIds), R32(rec + kRecId, s.id), R8(rec + kRecVisit, s.visit);
    float scale = 0;
    s.placed = Grown() && g_selected && safemem::Read(rec ? rec + kRecPos : g_w.root + kSelected, s.world, sizeof(s.world)) && RF(g_w.root + kMapScale, scale) && scale > 0;
    for (float& v : s.world)
        v = s.placed ? v / scale : 0;
    if (!rec)
        s.world[1] = 0; // (the click's own depth is the map's plane)
    return s;
}

static u32 StandColour(bool known, float att)
{
    return !known ? kChrome : attitude::Hostile(att) ? kHostile : attitude::Friendly(att) ? kFriend : kNeutral;
}

void ReadRight(bool& card, bool& read, u32& edge, std::wstring& name, bool& hasId, std::wstring& line)
{
    card = read = hasId = false, edge = kChrome, name.clear(), line.clear();
    const u32 rec = Grown() ? SelectedRecord(g_w.root) : 0;
    card = rec != 0;
    u32 ids = 0, id = 0;
    if (!rec || !R32(rec + kRecName, ids) || !ids)
        return;
    read = true;
    R32(rec + kRecId, id);
    float att = 0;
    const bool known = id && space::AttitudeToPlayer(id, att);
    edge = StandColour(known, att);
    name = text::Ids(ids);
    if (id)
    {
        hasId = true;
        float pos[3] = {};
        space::Pilot me;
        line = hudinfo::FactionName(id);
        if (space::ObjectPos(id, pos) && space::ReadPilot(me))
        {
            const float dx = pos[0] - me.pos[0], dy = pos[1] - me.pos[1], dz = pos[2] - me.pos[2];
            line += (line.empty() ? L"" : L"  \u00B7  ") + Km(std::sqrt(dx * dx + dy * dy + dz * dz));
        }
    }
}

// ---- over the map: one mark per object, HUD 2's labels, the route, the player
static u32 AttitudeColour(u32 id)
{
    Named& n = g_names[id ^ 0x80000000u];
    const float now = static_cast<float>(flclock::WallMs64() % 100000000ULL) / 1000.0f;
    if (now >= n.nextAsk || now + 10 < n.nextAsk)
    {
        n.nextAsk = now + 1;
        float att = 0;
        const bool known = id && space::AttitudeToPlayer(id, att);
        n.colour = StandColour(known, att);
    }
    return n.colour;
}

static void Mark(float x, float y, float r, int rank, u32 colour)
{
    if (rank == 1) // a gate: a diamond
    {
        const float pts[8] = {x, y - r, x + r, y, x, y + r, x - r, y};
        Outline(pts, 4, std::max(1.5f, r * 0.3f), Argb(colour, 1));
    }
    else
        Ring(x, y, r, std::max(1.5f, r * 0.3f), Argb(colour, 1));
}

// Where the map shows a point of the records' coordinates: the game's camera, so a mark stands on what it marks at every zoom (the transform's sum missed the camera's scale: the maintainer's
// "parallax", 7 Nov 2026). False off the viewport.
static bool At(const Rc& port, float x, float z, float& sx, float& sy) { return navview::Project(g_w.root, x, z, sx, sy) && port.Holds(sx, sy); }

// The route through the system the map shows: its waypoints there, from the ship where it is in that one (a place of another system has the same
// numbers here and is none of this map's: the game hides those marks, 0x496f65)
static void DrawRoute(const Rc& port, float H)
{
    const std::vector<space::Waypoint> wp = space::Waypoints();
    const u32 shown = navview::ShownSystemId(g_w.root);
    if (wp.empty() || !shown)
        return;
    space::Pilot me;
    float px = 0, py = 0;
    const float ms = g_view.mapScale > 0 ? g_view.mapScale : 1; // (the records stand in the map's units)
    bool have = space::ReadPilot(me) && me.system == shown && At(port, me.pos[0] * ms, me.pos[2] * ms, px, py);
    for (const space::Waypoint& w : wp)
    {
        float x = 0, y = 0;
        if (w.system != shown || !At(port, w.pos[0] * ms, w.pos[2] * ms, x, y))
        {
            have = false;
            continue;
        }
        // one accent, used for nothing else on the map, the strongest line there (map-screens-rebuild.md 2)
        if (have)
            Line(px, py, x, y, std::max(3.0f, 0.0028f * H), Argb(kActive, 1));
        px = x, py = y, have = true; // (the waypoints' numbered diamonds are the game's own records)
    }
}

// Where the sectors stand, in place of the game's grid: small ticks at the corners, the letters and numbers dim, kept on the screen while their row or column shows.
static void DrawSectors(const Rc& port, float H)
{
    const float sx = g_w.baseScale[0] / kFit, sz = g_w.baseScale[1] / kFit;
    const float tick = 0.007f * H, width = std::max(1.0f, 0.001f * H);
    const u32 ink = Argb(kInk, 0.22f), word = Argb(kInk, 0.45f);
    float px[9] = {}, py[9] = {};
    for (int i = 0; i < 9; ++i)
    {
        float unused = 0;
        navview::Project(g_w.root, -sx + i * sx / 4, 0, px[i], unused);
        navview::Project(g_w.root, 0, -sz + i * sz / 4, unused, py[i]);
    }
    for (int i = 0; i < 9; ++i)
        for (int j = 0; j < 9; ++j)
            if (port.Holds(px[i], py[j]))
            {
                Line(px[i] - tick, py[j], px[i] + tick, py[j], width, ink);
                Line(px[i], py[j] - tick, px[i], py[j] + tick, width, ink);
            }
    const float size = 0.0216f * H;
    const float foot = std::max(py[0] - size, g_lay.map.y0 - size * 0.2f), side = std::max(px[0] - size, g_lay.map.x0 + size * 0.2f); // (the letters along the top: the foot is the prompts')
    float card[24][4];
    const int cards = h2dock::OverMap() ? h2dock::MapPanels(card, 24) : 0;
    for (int i = 0; i < 8; ++i)
    {
        const float cx = (px[i] + px[i + 1]) / 2, cy = (py[i] + py[i + 1]) / 2;
        bool under = false; // (a letter behind a panel shone through it at 4:3)
        for (int k = 0; k < cards && !under; ++k)
            under = cx > card[k][0] - size && cx < card[k][2] + size && foot > card[k][1] - size && foot < card[k][3] + size;
        if (cx > g_lay.map.x0 && cx < g_lay.map.x1 && !under)
            Text(cx, foot, std::wstring(1, static_cast<wchar_t>(L'A' + i)), size, word, Center);
        float at = side; // (beside the panels of the page over the map, not under them)
        for (int k = 0; k < cards; ++k)
            if (cy > card[k][1] - size && cy < card[k][3] + size && at > card[k][0] && at < card[k][2] + size)
                at = card[k][2] + size;
        if (cy > g_lay.map.y0 && cy < g_lay.map.y1)
            Text(at, cy, std::to_wstring(i + 1), size, word, Center);
    }
}

// The zones' outline (issue 61): on this map the filter ALL shows every zone, friendly and hostile over neutral (core\host\uihooks.cpp ZoneBuildHook), so a thin
// line in the colour of each zone's dominant relation keeps overlapping zones apart (none while the influence cells stand in for the political fill: mapcells.h). The edges are the game's vertices, placed as its zone draw places them (navview::ProjectZone).
constexpr float kNeutralZoneOutline = 0.85f; // the outline's opacity
static void DrawZoneEdges(const Rc& port, float H)
{
    static float seg[4096 * 7];
    const int n = hostcalls::g.MapZoneEdges ? hostcalls::g.MapZoneEdges(seg, 4096) : 0;
    const float width = std::max(1.0f, 0.0009f * H);
    for (int i = 0; i < n; ++i)
    {
        float ax = 0, ay = 0, bx = 0, by = 0;
        const float* s = seg + i * 7;
        u32 colour = 0;
        memcpy(&colour, s + 6, 4);
        if (navview::ProjectZone(g_w.root, s, ax, ay) && navview::ProjectZone(g_w.root, s + 3, bx, by) && (port.Holds(ax, ay) || port.Holds(bx, by)))
            Line(ax, ay, bx, by, width, Argb(colour & 0xFFFFFFu, kNeutralZoneOutline));
    }
}

void DrawOverMap(const Rc& port, const Rc* keep, int nKeep)
{
    if (!g_on || !g_transform)
        return;
    const float H = g_H;
    int layer = 0;
    if (exe::NavMapMode.ok())
        safemem::Read(static_cast<u32>(exe::NavMapMode.get()), &layer, 4);
    if (layer == 1 || layer == 2)
    {
        DrawZoneEdges(port, H);
        // the influence cells (political ALL), their legend in the right panel under the selection's card and under every card it would meet (the open
        // LAYERS card: GitHub 94), as the labels give way below
        const Rc legend = h2dock::OverMap() ? Rc{} : navscene::LegendColumn(g_lay.right, H, RightHeight(g_lay.right, H) > 0);
        mapcells::Draw(g_w.root, port, H, legend, g_W * (1 - navlayout::kGutterW), keep, nKeep); // (grows to the narrowest margin: GitHub 94)
    }
    if (!navlabels::LabelsInLayer(layer))
        return;
    static navlabels::Label labels[kMaxLabels];
    static int order[kMaxLabels];
    static struct
    {
        u32 ids, id;
        const std::wstring* text; // (ids 0: a member of the group; the game draws the mark)
    } meta[kMaxLabels];
    u32 head = 0, node = 0;
    if (!R32(g_w.root + kObjects, head) || !head || !R32(head, node))
        return;
    int n = 0;
    g_records = 0;
    const float size = std::max(TextFloor(), 0.024f * H), r = 0.007f * H;
    for (int i = 0; node && node != head && i < kMaxRecords && n < kMaxLabels; ++i)
    {
        u32 rec = 0;
        if (!R32(node + 8, rec) || !R32(node, node))
            break;
        ++g_records;
        navlabels::Record d;
        u8 visible = 0;
        float pos[3] = {};
        if (!R32(rec, reinterpret_cast<u32&>(d.type)) || !R32(rec + kRecFlags, d.flags) || !safemem::Read(rec + kRecPos, pos, sizeof(pos)) || !RF(rec + kRecRadius, d.radius) ||
            !R8(rec + kRecVisible, visible) || !R32(rec + kRecName, d.nameIds))
            continue;
        d.visible = visible != 0, d.x = pos[0], d.z = pos[2];
        const int rank = navlabels::Rank(d);
        float x = 0, y = 0;
        if (rank < 0 || !At(port, d.x, d.z, x, y))
            continue;
        u32 id = 0;
        R32(rec + kRecId, id);
        Named& name = g_names[d.nameIds];
        if (name.text.empty())
            name.text = text::Ids(d.nameIds);
        navlabels::Label& l = labels[n];
        l = navlabels::Label();
        l.x = x, l.y = y, l.rank = rank, l.gap = r * 1.6f, l.h = size * 1.1f, l.w = TextWidth(name.text, size);
        l.pinned = rec == SelectedRecord(g_w.root);
        if (!g_w.showLabels || !navlabels::LabelByRule(d, g_view))
            l.w = 1e6f; // (no room for it anywhere: its mark stays)
        meta[n] = {d.nameIds, id, &name.text};
        ++n;
    }
    // who the game's marks of the other members of the group are (its tip tests the wrong units where a system has a scale: 0x4A21F0)
    static std::vector<std::wstring> members;
    members.clear(), members.reserve(kMembersMost);
    if (space::Multiplayer() && g_view.view != 0)
        for (const mapbases::Member& q : mapbases::Members())
        {
            float x = 0, y = 0;
            if (n >= kMaxLabels || static_cast<int>(members.size()) >= kMembersMost || q.system != navview::ShownSystemId(g_w.root) ||
                !navview::ProjectWorld(g_w.root, q.pos[0], q.pos[2], x, y) || !port.Holds(x, y))
                continue;
            members.push_back(space::RepName(q.rep));
            if (members.back().empty())
                continue;
            navlabels::Label& l = labels[n];
            l = navlabels::Label();
            l.x = x, l.y = y, l.rank = 0, l.gap = r * 2.2f, l.h = size * 1.1f, l.w = TextWidth(members.back(), size), l.pinned = true;
            meta[n] = {0, 0, &members.back()};
            ++n;
        }
    // the name tag by the cursor (the last overlay's): one more keep-out, as the cards are, since text draws over every plate; and the place it names keeps no second label
    // under it (GitHub issue 75's frame: Trenton Outpost through the tag, Planet Manhattan twice)
    constexpr int kMaxKeep = 24;
    Rc keepAll[kMaxKeep + 1];
    int nAll = 0;
    for (int i = 0; i < nKeep && nAll < kMaxKeep; ++i)
        keepAll[nAll++] = keep[i];
    float tag[4] = {};
    std::wstring tagText;
    if (skinover::MapTag(tag, tagText))
    {
        keepAll[nAll++] = {tag[0], tag[1], tag[2], tag[3]};
        static bool named[kMaxLabels];
        for (int i = 0; i < n; ++i)
            named[i] = *meta[i].text == tagText;
        const int hovered = navlabels::Hovered(labels, named, n, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()));
        if (hovered >= 0)
            labels[hovered].w = 1e6f;
    }
    std::copy(keepAll, keepAll + nAll, g_lastKeep);
    g_nLastKeep = nAll;
    const int shown = navlabels::Declutter(labels, n, order, port, keepAll, nAll);
    g_drawn = static_cast<u32>(shown), g_dropped = static_cast<u32>(n - shown);
    g_nLastLabels = 0;
    for (int i = 0; i < n && g_nLastLabels < 64; ++i)
        if (labels[i].shown)
            g_lastLabels[g_nLastLabels++] = labels[i].box;
    DrawSectors(port, H);
    DrawRoute(port, H);
    for (int i = 0; i < n; ++i)
    {
        const navlabels::Label& l = labels[i];
        if (meta[i].ids)
            Mark(l.x, l.y, r, l.rank, AttitudeColour(meta[i].id));
        if (l.shown)
            Text(l.left ? l.box.x1 : l.box.x0, l.y, *meta[i].text, size, Argb(meta[i].ids ? kInk : kFriend, 1), l.left ? Right : Left);
    }
}

void Closed()
{
    g_marks.clear();
    if (g_w.root)
        GiveBack();
    navview::Closed();
}

void Shutdown()
{
    GiveBack();
    g_on = true; // (as a new logic starts: this runs at every leave of HUD 2 too, and off it left the map in its old small form at the next enter)
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "on" || what == "off")
        g_on = what == "on";
    std::ostringstream o;
    float at[3] = {};
    if (g_w.root)
        safemem::Read(g_w.root + kSelected, at, sizeof(at));
    o << "navnew sel=" << g_selected << " at=" << at[0] << "," << at[2] << " rec=" << (g_w.root ? SelectedRecord(g_w.root) : 0) << " on=" << g_on << " grown=" << g_w.grown << " transform=" << g_transform << " view=" << g_view.view << " scale=" << g_view.scaleX << "," << g_view.scaleZ
      << " zoom=" << g_view.zoom << " records=" << g_records << " labels=" << g_drawn << " dropped=" << g_dropped << " gameLabelsOff=" << g_w.labelsOff << " show=" << g_w.showLabels;
    if (what == "cells") // the influence cells (mapcells.h)
        o << "\n  " << mapcells::Status();
    if (what == "keep") // the keep-outs the last labels kept clear of, and the labels that stood
    {
        for (int i = 0; i < g_nLastKeep; ++i)
            o << "\n  keep " << g_lastKeep[i].x0 << "," << g_lastKeep[i].y0 << " - " << g_lastKeep[i].x1 << "," << g_lastKeep[i].y1;
        for (int i = 0; i < g_nLastLabels; ++i)
            o << "\n  label " << g_lastLabels[i].x0 << "," << g_lastLabels[i].y0 << " - " << g_lastLabels[i].x1 << "," << g_lastLabels[i].y1;
    }
    return o.str();
}

std::string Status()
{
    std::istringstream none;
    return Command(none);
}
} // namespace navnew
