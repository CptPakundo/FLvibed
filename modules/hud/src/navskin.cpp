// The nav map's frame and words: navskin.h. The control names: docs\game\windows.md "Nav map"; the table: modules\hud\docs\UI_HUD2_SKIN.md 6.1.
#include "navskin.h"

#include "flexe.h"
#include "game/deckmode.h"
#include "game/fl.h"
#include "game/hudsize.h"
#include "game/navview.h"
#include "game/nnwin.h"
#include "game/promptfit.h"
#include "game/room.h"
#include "game/space.h"
#include "h2/h2_buttonnames.h"
#include "h2_dock.h" // OverMap
#include "log.h"
#include "chatline.h"
#include "navmap_layout.h"
#include "navmap_record.h"
#include "navmap_scene.h"
#include "navnew.h"
#include "nnpage_kit.h"
#include "pages/page_record.h"
#include "safemem.h"
#include "skin_rules.h"
#include "skinchip.h"
#include "text.h"
#include "ui/hud2_kit.h"
#include "ui/hud_rows.h"
#include "ui/glyphs.h"
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "windowtext.h"

#include <sstream>

namespace navskin
{
using namespace hud2kit;
using namespace winplates;
using navlayout::kChipGap;
using navlayout::kChipH;
using navlayout::kPanelPad;
using navlayout::kSectionH;
using navlayout::kColumnMin;
using navlayout::kPanelGap;
using navlayout::kWordH;
using navlayout::Grid;
using navlayout::PanelTop;
using Rc = navlayout::Rect;

// NeuroNetNavMap's fields (07_navmap_facts.md): the viewport in pixels (x, y from the top, width, height) and the view, 0 universe, 1 system, 2 sector.
constexpr u32 kViewX = 0x424, kViewY = 0x428, kViewW = 0x430, kViewH = 0x434;
constexpr u32 kLeftWindow = 0xBB8, kRightWindow = 0xBBC;

struct Def
{
    const char* native;   // the button the chip calls
    const char* caption;  // its own caption, hidden with it (null: an icon)
    const wchar_t* word;
    const wchar_t* universeWord; // in the universe view (null: the same)
    Group group;
    int mode; // a layer: exe::NavMapMode's value (-1 none)
};
// Words for icons, by the table of 6.1: the buttons' names, HUD 2's one table's (h2\h2_buttonnames.h). A map's button stands
// where the game shows it, disabled where the game disables it.
using h2::ButtonWord;
constexpr Def kDefs[] = {
    {"NavMapShipButton", nullptr, ButtonWord(h2::kBnNavShip), nullptr, GView, -1},
    {"NavMapUniverseButton", nullptr, ButtonWord(h2::kBnNavUniverse), nullptr, GView, -1},
    {"NavMapContinueButton", "NavMapContinueText", ButtonWord(h2::kBnNavContinue), nullptr, GMission, -1},
    {"NavMapAbortMissionButton", "NavMapAbortMissionText", ButtonWord(h2::kBnNavAbortMission), nullptr, GMission, -1},
    {"NavMapSetWaypointButton", nullptr, ButtonWord(h2::kBnNavSetWaypoint), nullptr, GSelect, -1},
    {"NavMapBestPathButton", nullptr, ButtonWord(h2::kBnNavBestPath), nullptr, GSelect, -1},
    {"NavMapInZoom", nullptr, ButtonWord(h2::kBnNavZoomIn), ButtonWord(h2::kBnNavOpenSystem), GSelect, -1},
    {"NavMapOutZoom", nullptr, ButtonWord(h2::kBnNavZoomOut), nullptr, GSelect, -1},
    {"NavMapClearWaypointButton", nullptr, ButtonWord(h2::kBnNavClearWaypoint), nullptr, GSelect, -1},
    {"NavMapClearAllWaypointsButton", "NavMapClearAllWaypointsText", ButtonWord(h2::kBnNavClearAll), nullptr, GSelect, -1},
    {"NavMapSelectObjectButton", nullptr, ButtonWord(h2::kBnNavSelect), nullptr, GSelect, -1},
    {"NavMapJumpGateButton", nullptr, ButtonWord(h2::kBnNavJumpGate), nullptr, GSelect, -1},
    {"NavMapPhysicalFilter", nullptr, ButtonWord(h2::kBnNavPhysical), nullptr, GLayer, 0},
    {"NavMapPoliticalFilter", nullptr, ButtonWord(h2::kBnNavPolitical), nullptr, GLayer, 1},
    {"NavMapPatrolFilter", nullptr, ButtonWord(h2::kBnNavPatrols), nullptr, GLayer, 2},
    {"NavMapmineableFilter", nullptr, ButtonWord(h2::kBnNavMining), nullptr, GLayer, 5},
    {"NavMapBaseListFilter", nullptr, ButtonWord(h2::kBnNavBases), nullptr, GLayer, 7},
    {"NavMapLegendFilter", nullptr, ButtonWord(h2::kBnNavLegend), nullptr, GLayer, 4},
    {"NavMapMissionFilter", nullptr, ButtonWord(h2::kBnNavMission), nullptr, GLayer, 3},
    {"NavMapLabelButton", nullptr, ButtonWord(h2::kBnNavLabels), nullptr, GFilter, -1},
    {"NavMapAllFilter", nullptr, ButtonWord(h2::kBnNavAll), nullptr, GFilter, -1},
    {"NavMapFriendlyFilter", nullptr, ButtonWord(h2::kBnNavFriendly), nullptr, GFilter, -1},
    {"NavMapHostileFilter", nullptr, ButtonWord(h2::kBnNavHostile), nullptr, GFilter, -1},
};
constexpr int kDefCount = static_cast<int>(sizeof(kDefs) / sizeof(kDefs[0]));
constexpr int kLayerLine = kDefCount; // the pad's one line of layers
constexpr int kOpenLayers = kDefCount + 1; // the mouse's chip that opens the layers' card
static bool g_layersOpen = false;
static_assert(kDefCount + 2 <= 32, "every chip fits the click box beside the strip");
static_assert(kDefs[kAbortButton].group == GMission && kDefs[kPhysicalButton].mode == 0 && kDefs[kBaseListButton].mode == 7 && kDefs[kLegendButton].mode == 4 &&
                  kDefs[kLabelsButton].group == GFilter && kAllButton + 3 == kDefCount && kDefs[kSetWaypointButton].word == ButtonWord(h2::kBnNavSetWaypoint) &&
                  kDefs[kBestPathButton].word == ButtonWord(h2::kBnNavBestPath) && kDefs[kClearWaypointButton].word == ButtonWord(h2::kBnNavClearWaypoint) &&
                  kDefs[kClearAllButton].word == ButtonWord(h2::kBnNavClearAll),
              "navskin::ButtonId: kDefs' places");

struct Chip
{
    int id = -1;
    navlayout::Rect r;
    bool enabled = false, stepper = false;
};
static u32 g_root = 0;
static u32 g_ctl[kDefCount] = {};
static Chip g_chips[kDefCount + 2];
static int g_nChips = 0;
static int g_focus = -1;
static bool g_listOpen = false; // the pad's destination list stands
static bool g_failed = false, g_restoreOwed = false, g_nativeAsked = false;
static bool g_pad = false;
// What the full-screen map draws over itself (the title, the strip, the cards, the chips, the lines at its foot): the labels keep out of it (issue 72; text draws after
// every plate, so a label there stood on the card). The map's labels draw first, so they read the last frame's.
constexpr int kMaxKeepOut = 24;
static Rc g_keepOut[kMaxKeepOut];
static int g_nKeepOut = 0;

bool NativeAsked() { return g_nativeAsked; }

static void Fail(const char* why)
{
    if (g_failed)
        return;
    g_failed = g_restoreOwed = true;
    g_root = 0;
    Log("navskin: the map goes back to the game's for this session: %s", why);
}

bool TakeFailure()
{
    const bool owed = g_restoreOwed;
    g_restoreOwed = false;
    return owed;
}

bool Bind(u32 root, Hides& out)
{
    if (g_failed || NativeAsked() || !nnwin::Ready()) // (the chips' close and switch go through the manager: without it the old map keeps its own)
        return false;
    u32 side[2] = {};
    if (!R32(root + kLeftWindow, side[0]) || !R32(root + kRightWindow, side[1]) || !side[0] || !side[1] ||
        !(NameIs(side[0], "NavMapLeftWindow") || NameIs(side[0], "NavMapRightWindow")) || !(NameIs(side[1], "NavMapLeftWindow") || NameIs(side[1], "NavMapRightWindow")))
    {
        Fail("its side windows are not where the build says");
        return false;
    }
    out.nArt = 0;
    out.art[out.nArt++] = side[0];
    out.art[out.nArt++] = side[1];
    for (int i = 0; i < kDefCount; ++i)
    {
        g_ctl[i] = Child(root, kDefs[i].native);
        if (g_ctl[i])
            out.art[out.nArt++] = g_ctl[i];
        if (kDefs[i].caption)
            if (const u32 c = Child(root, kDefs[i].caption))
                out.art[out.nArt++] = c;
    }
    if (const u32 c = Child(root, "NavMapCloseButton")) // (the lane's CLOSE, the pad's B)
        out.art[out.nArt++] = c;
    // the game's info card on the selection (its framed box, title and words) stood over HUD 2's VIEW panel (the maintainer's frames, 7 Nov 2026: "This still needs
    // fixing"): hidden. The map still marks and labels the selection; HUD 2's own card is the map plan's P3 (docs\MAP_PLAN.md: +0x90C is no selection to read)
    // (... nor its "?" on the map, which opens that card: the page's INFO by the selection is it)
    for (const char* name : {"NavMapInfo", "NavMapInfoCard", "NavMapInfoText", "NavMapInfoTitle"})
        if (const u32 c = Child(root, name))
            out.art[out.nArt++] = c;
    if (navnew::On()) // the full-screen map: HUD 2 draws the sectors, and the left panel names the system
    {
        for (const char* name : {"NavMapSystemName", "NavMapFilterTitle"}) // (the layer's own word: the panel's chip says it)
            if (const u32 c = Child(root, name))
                out.art[out.nArt++] = c;
        for (int i = 0; i < 8; ++i)
        {
            char n[32];
            sprintf_s(n, "NavMapGridLetter%c", 'A' + i);
            if (const u32 c = Child(root, n))
                out.art[out.nArt++] = c;
            sprintf_s(n, "NavMapGridNumber%d", i + 1);
            if (const u32 c = Child(root, n))
                out.art[out.nArt++] = c;
        }
    }
    if (!g_ctl[0] && !g_ctl[1]) // (a window with neither view button is not the map this table knows)
    {
        Fail("neither view button is there");
        return false;
    }
    g_root = root;
    return true;
}

static bool g_full = false; // the full-screen map's furniture drew this pass (FullShown)
void BeginPass() { g_nChips = 0, g_full = false; }
bool FullShown() { return g_full; }

// The mission briefing's CONTINUE / ABORT MISSION: hiding the captions as art took their frames but not their words, so the game's CONTINUE stood at the map's foot under
// the panel's own chip (Shockwave, 7 Nov 2026). Their text goes blank through the text control's setter (message 0x1D) while the chips stand, and comes back after.
struct Blanked
{
    u32 ctl = 0;
    wchar_t saved[48] = {};
};
// (... and what HUD 2's page over the map says and asks itself: no best path, the abort question's two answers; the briefing's title, the game's
// MissionBriefingText at the top centre in the game's own letters, which the page's place card says instead - remnant 4, OW 2428)
constexpr int kBlanks = 6, kBriefingTitle = 5;
static const char* const kBlankNames[kBlanks] = {"NavMapContinueText", "NavMapAbortMissionText", "NavMapNoBestPathText", "NavMapAbortYesText", "NavMapAbortNoText", "MissionBriefingText"};
static Blanked g_blanked[kBlanks];
static bool SetCaption(u32 ctl, const wchar_t* text)
{
    __try
    {
        const u32 fn = Mem<u32>(Mem<u32>(ctl) + 0xA8);
        if (!exe::TextCtlSetProperty.is(fn))
            return false;
        reinterpret_cast<u32(__thiscall*)(u32, u32, const void*, u32)>(fn)(ctl, 0x1D, text, 0);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
static void BlankCaptions()
{
    for (int i = 0; i < (h2dock::OverMap() ? kBlanks : 2); ++i)
    {
        // (the briefing's title is not the map's own child: the briefing's window over it, found where it shows)
        const u32 c = i == kBriefingTitle ? uiclick::FindVisible(kBlankNames[i]) : Child(g_root, kBlankNames[i]);
        std::wstring now;
        if (!c || !TextOf(c, now) || now == L" ")
            continue;
        Blanked& b = g_blanked[i];
        b.ctl = c;
        wcsncpy_s(b.saved, now.c_str(), _TRUNCATE);
        SetCaption(c, L" ");
    }
}
static void RestoreCaptions()
{
    for (int i = 0; i < kBlanks; ++i)
    {
        Blanked& b = g_blanked[i];
        if (b.ctl && uiclick::Find(kBlankNames[i]) == b.ctl) // (only the control that is still there)
            SetCaption(b.ctl, b.saved);
        b = Blanked();
    }
}

std::wstring BriefingTitle()
{
    const Blanked& b = g_blanked[kBriefingTitle];
    return b.ctl && uiclick::FindVisible(kBlankNames[kBriefingTitle]) == b.ctl ? std::wstring(b.saved) : std::wstring();
}

void Unbind()
{
    RestoreCaptions();
    navnew::Closed();
    g_root = 0, g_nChips = 0, g_focus = -1, g_nKeepOut = 0;
    memset(g_ctl, 0, sizeof(g_ctl));
}

static bool NativeEnabled(u32 ctl)
{
    if (!Enabled(ctl))
        return false;
    u32 vt = 0;
    u8 flags = 0;
    // (the icon button's mouse handler takes nothing unless this bit is set: 0x55B956)
    if (R32(ctl, vt) && exe::VtIconButton.is(vt) && R8(ctl + 0x331, flags))
        return (flags & 2) != 0;
    return true;
}

static int View()
{
    const int v = navview::ViewOf(g_root);
    return v < 0 ? 1 : v;
}

static int Layer()
{
    if (!exe::NavMapMode.ok())
        return -1;
    int m = -1;
    safemem::Read(static_cast<u32>(exe::NavMapMode.get()), &m, 4);
    return m;
}

static bool LabelsOn()
{
    if (!exe::NavMapLabelsOn.ok())
        return false;
    u8 on = 0;
    safemem::Read(static_cast<u32>(exe::NavMapLabelsOn.get()), &on, 1);
    return navnew::LabelsShown(on != 0);
}

static const wchar_t* Word(int id, int view) { return view == 0 && kDefs[id].universeWord ? kDefs[id].universeWord : kDefs[id].word; }

static bool Current(int id, int view, int layer)
{
    const Def& d = kDefs[id];
    if (d.group == GLayer)
        return d.mode == layer;
    if (id == 0)
        return view != 0;
    if (id == 1)
        return view == 0;
    return strcmp(d.native, "NavMapLabelButton") == 0 && LabelsOn();
}

// Presses the native button by its own action, if it still is that button and the game has it enabled.
static void Press(int id)
{
    if (id < 0 || id >= kDefCount || !g_root)
        return;
    const u32 c = g_ctl[id];
    if (c && NameIs(c, kDefs[id].native) && Shown(c) && NativeEnabled(c))
        uiclick::Click(c);
}

// The layer next to the one in force among those the game offers: the pad's one line.
static void StepLayer(int dir)
{
    int ids[8], n = 0, at = -1;
    const int layer = Layer();
    for (int i = 0; i < kDefCount && n < 8; ++i)
        if (kDefs[i].group == GLayer && g_ctl[i] && Shown(g_ctl[i]) && NativeEnabled(g_ctl[i]))
        {
            if (kDefs[i].mode == layer)
                at = n;
            ids[n++] = i;
        }
    if (n)
        Press(ids[((at < 0 ? 0 : at) + (dir < 0 ? n - 1 : 1)) % n]);
}

static const wchar_t* CurrentLayerWord(int layer)
{
    for (const Def& d : kDefs)
        if (d.group == GLayer && d.mode == layer)
            return d.word;
    return L"PHYSICAL";
}

static void DrawChip(int id, const navlayout::Rect& r, const wchar_t* word, float size, bool enabled, bool current, bool stepper, int hover)
{
    const int slot = enabled ? skinchip::Hot(r, [](int i) { i == kOpenLayers ? void(g_layersOpen = !g_layersOpen) : i == kLayerLine ? StepLayer(+1) : Press(i); }, id) : -1;
    skinchip::Look look = !enabled && !current ? skinchip::Look::Disabled : current ? skinchip::Look::Current : skinchip::Look::Plain;
    if (slot >= 0 && slot == hover)
        look = skinchip::Look::Hover;
    if (g_focus == id)
        look = skinchip::Look::Focus;
    skinchip::Chip(r, word, size, look);
    if (g_nChips <= kDefCount + 1)
        g_chips[g_nChips++] = {id, r, enabled, stepper};
}

// The game's waypoint list on the map, read for HUD 2's own ROUTE section: NavMapMissionObjectiveText1..n (TextControls, "Player Waypoint 1\nNew York
// System\nSector D3"), the entries the game shows (its own shown bit: a page of three, its scroll bar beside). The game lays its boxes out under its
// own info card, over HUD 2's VIEW panel, and re-lays them each frame (a move did not hold, 7 Nov 2026): they are hidden (uiskin Reclear) and drawn here.
static void Waypoints(std::vector<std::vector<std::wstring>>& out)
{
    out.clear();
    for (int i = 1; i <= 8; ++i)
    {
        char name[40];
        sprintf_s(name, "NavMapMissionObjectiveText%d", i);
        const u32 c = Child(g_root, name);
        std::wstring s;
        if (!c || !Shown(c) || !TextOf(c, s) || s.empty())
            continue;
        std::vector<std::wstring> lines;
        size_t at = 0;
        for (size_t nl; (nl = s.find(L'\n', at)) != std::wstring::npos; at = nl + 1)
            if (nl > at)
                lines.push_back(s.substr(at, nl - at));
        if (at < s.size())
            lines.push_back(s.substr(at));
        if (lines.size() > 3)
            lines.resize(3);
        if (!lines.empty())
            out.push_back(std::move(lines));
    }
}


static bool g_show = false; // the under pass found the map up: the overlay draws
static Rc g_mapRect;

// A panel's plate eases to what it holds (kMoveSec's rule: a change of height travels): its height of the last frame is this frame's plate, and the content says the next.
// (the full-screen map's furniture carries them in its scene's state, navmap_scene.h; the in-window form shares the panels' heights)
static navscene::SceneState g_scene;
static float (&g_panelH)[3] = g_scene.panelH;
static unsigned long long g_panelTick = 0;

static float PanelDt() { return std::min(0.05f, static_cast<float>(flclock::WallMs64() - g_panelTick) / 1000.0f); }
static void EasePanel(float& h, float target) { navscene::Ease(h, target, PanelDt()); }

// The click box's slot for a full-screen map's chip, its action by its id (navmap_scene.h SceneIn hot).
static int HotChip(void*, const Rc& r, int id)
{
    return skinchip::Hot(r, [](int i) { i == kOpenLayers ? void(g_layersOpen = !g_layersOpen) : i == kLayerLine ? StepLayer(+1) : Press(i); }, id);
}

// The full-screen map's furniture (docs\MAP_PLAN.md; the maintainer, 7 Nov 2026: "the two panels at the sides of the navmap ... need to be re-considered"):
// what it shows read from the game and the views here, laid out and drawn by navmap_scene.cpp; its chips, keep-outs and lane keep-outs taken back.
static void DrawFull(const navlayout::MapOut& lay, int v, int layer, float size, int hover, bool pad)
{
    const float W = g_W, H = g_H;
    auto shown = [&](int i) { return g_ctl[i] && Shown(g_ctl[i]); };
    navscene::SceneIn in;
    in.W = W, in.H = H, in.side = lay.side * W, in.panel = lay.panel * H, in.top = deckmode::EdgeH() * H;
    in.laneTopH = deckmode::LaneTopH(), in.laneBottomH = deckmode::LaneBottomH();
    in.size = size, in.glyphs = {glyphs::Current(), uiopt::Get().glyphLook}, in.signH = hudsize::SignH(H);
    g_full = true;
    in.laneTaken = chatline::Open(); // (the open chat line stands in the lane over the map: chatline.h TakesLane)
    // the keyboard's: it shares the lane with the mouse's line, left of the strip's CLOSE (chatline.h Share)
    const page::ViewIn::LaneShare share = chatline::Share(lay.side * W, nnstrip::CloseLeft() - 0.02f * H, pad);
    in.share = share.on, in.shareRight = share.right, in.shareNeed = share.need, in.shareNeedMin = share.needMin, in.shareNeedLeast = share.needLeast, in.shareLineTop = share.lineTop;
    in.pad = pad, in.view = v, in.zoomed = !navview::AtWidest(), in.inSpace = space::PlayerShipId() != 0, in.listOpen = g_listOpen;
    in.focus = g_focus, in.layersOpen = g_layersOpen, in.hover = hover, in.openLayersId = kOpenLayers;
    // the title: the game's own word for the system on show, at the pages' title place
    if (const u32 c = Child(g_root, "NavMapSystemName"))
        TextOf(c, in.system);
    const nnkit::Frame f = nnkit::Bounds();
    in.titleLeft = f.left, in.titleY = f.titleY;
    // the strip and the mouse's CLOSE, the pad's prompt pills (one row or two): they draw after the map, so their places from the last
    Rc strip[2];
    for (int i = 0, n = nnstrip::LastAreas(strip); i < n; ++i)
        in.after.push_back(strip[i]);
    float plates[promptfit::kLaneMax * 4];
    for (int i = 0, n = views::DevicePromptPlates(plates, promptfit::kLaneMax); i < n; ++i)
        in.after.push_back({plates[i * 4], plates[i * 4 + 1], plates[i * 4 + 2], plates[i * 4 + 3]});
    // the left card's words and chips, the selection's card and what it offers on the mouse, the layers' card's chips
    navnew::ReadLeft(in.objective, in.route);
    for (int i = 0; i < kDefCount && in.mission.size() < 4; ++i)
        if (kDefs[i].group == GMission && shown(i))
            in.mission.push_back({i, kDefs[i].word, NativeEnabled(g_ctl[i]), false});
    navnew::ReadRight(in.card, in.selRead, in.selEdge, in.selName, in.selHasId, in.selLine);
    if (!pad)
        for (int i = 0; i < kDefCount && in.select.size() < 8; ++i)
            if (kDefs[i].group == GSelect && shown(i))
                in.select.push_back({i, Word(i, v), NativeEnabled(g_ctl[i]), false});
    for (int i = 0; i < 2; ++i)
        in.views[i] = {i, kDefs[i].word, shown(i) && NativeEnabled(g_ctl[i]) && !Current(i, v, layer), Current(i, v, layer)};
    for (int i = 0; i < kDefCount && in.layers.size() < 12; ++i)
        if ((kDefs[i].group == GLayer || kDefs[i].group == GFilter) && shown(i))
            in.layers.push_back({i, kDefs[i].word, NativeEnabled(g_ctl[i]), Current(i, v, layer)});
    in.mouseX = static_cast<float>(fl::MouseX()), in.mouseY = static_cast<float>(fl::MouseY());
    in.clicked = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    in.dt = PanelDt();
    in.hot = HotChip;
    navscene::SceneOut out;
    pagerec::Stands(navscene::kSceneId, pagerec::Rank::Surface); // (a take with no page standing names the furniture: page_record.h)
    if (pagerec::On() && pagerec::Wants(navscene::kSceneId)) // (a take that names the furniture only)
    {
        // the scene recorder (navmap_record.h): the same furniture, its click box's answers kept; drawn exactly as below
        navscene::Record rec;
        navscene::ToRecord(in, g_scene, rec);
        navscene::Tape tape;
        tape.hot = in.hot, tape.ctx = in.hotCtx, tape.answers = &rec.hot;
        in.hot = navscene::Tape::Hot, in.hotCtx = &tape;
        page::ViewIn vin = {};
        vin.W = W, vin.H = H;
        page::PageState pst = {};
        pagerec::Before(navscene::kSceneId, vin, &rec, pst);
        navscene::Furniture(in, g_scene, out);
        pagerec::Amend(&rec);
        page::ViewOut vo;
        navscene::ToViewOut(out, vo);
        pagerec::After(vo);
    }
    else
        navscene::Furniture(in, g_scene, out);
    if (share.on && out.lineSet)
    {
        page::ViewOut::LinePlan plan;
        plan.set = true, plan.x0 = out.lineX0, plan.words = out.lineWords, plan.least = out.lineLeast, plan.step = out.lineStep;
        chatline::SetPlan(plan, share.right);
    }
    for (const navscene::PlacedChip& c : out.chips)
        if (g_nChips <= kDefCount + 1)
            g_chips[g_nChips++] = {c.id, c.r, c.enabled, c.stepper};
    for (const Rc& r : out.keep)
        g_keep.push_back({r.x0, r.y0, r.x1, r.y1});
    g_nKeepOut = static_cast<int>(std::min<size_t>(out.keepOut.size(), kMaxKeepOut));
    std::copy(out.keepOut.begin(), out.keepOut.begin() + g_nKeepOut, g_keepOut);
}

void Draw(const Win* map, bool pad)
{
    g_pad = pad;
    g_show = false;
    if (!map || !g_root || map->root != g_root || !Shown(map->root))
        return;
    const float W = g_W, H = g_H;
    float view[4] = {};
    if (!safemem::Read(g_root + kViewX, &view[0], 8) || !safemem::Read(g_root + kViewW, &view[2], 8) || !(view[2] > 8) || !(view[3] > 8) || view[2] > W * 2 || view[3] > H * 2)
    {
        Fail("its viewport does not read");
        return;
    }
    g_mapRect = {view[0], view[1], view[0] + view[2], view[1] + view[3]};
    navnew::Frame(g_root, g_mapRect, pad);
    BlankCaptions();
    g_show = true;
}

// Over the game's UI, because the map's viewport now runs under the panels: the marks, then the panels on them.
void DrawOver()
{
    if (!g_show || !g_root)
        return;
    const bool pad = g_pad;
    const Rc mapRect = g_mapRect;
    const float W = g_W, H = g_H;
    const navlayout::MapOut lay = navnew::Grown() ? navlayout::Solve(W, H, deckmode::SideW()) : navlayout::Around(W, H, deckmode::SideW(), mapRect);
    if (lay.panel < kColumnMin)
        return; // (no room beside the map in this slide's frame: the words wait for it to settle)
    const int v = View(), layer = Layer();
    // (the popup stands, by the zoom button every popup shows: Set Waypoint is not in the popup of an object the click hit, the maintainer's Newark, 7 Nov 2026)
    navnew::SetSelected((Child(g_root, "NavMapOutZoom") && Shown(Child(g_root, "NavMapOutZoom"))) || (Child(g_root, "NavMapInZoom") && Shown(Child(g_root, "NavMapInZoom"))));
    if (!navnew::Grown())
        g_nKeepOut = 0;
    navnew::DrawOverMap(mapRect, g_keepOut, g_nKeepOut);
    const float size = kWordH * H * hudsize::g_baseK * (deckmode::g_on ? 1.2f : 1.0f);
    const int hover = skinchip::Hovered();
    if (navnew::Grown())
    {
        // the mission briefing's MISSION BRIEFING (the game's MissionBriefingText) stood on the map's letter row (Shockwave, 7 Nov 2026): on the top line, with
        // the system's name and LAYERS
        windowtext::StandText("MissionBriefingText", 0.041f * H);
        DrawFull(lay, v, layer, size, hover, pad);
        g_panelTick = flclock::WallMs64();
        return;
    }
    const float limit = deckmode::LaneTopH() * H - kPanelGap * H;
    auto shown = [&](int i) { return g_ctl[i] && Shown(g_ctl[i]); };
    auto panel = [&](const Rc& p, float height) { return Rc{p.x0, PanelTop(p.y0, height, limit), p.x1, 0}; };

    // the left panel: the view, then what the mission asks
    {
        int ids[4], n = 0;
        for (int i = 0; i < kDefCount; ++i)
            if (kDefs[i].group == GMission && shown(i))
                ids[n++] = i;
        const int cols = lay.column ? 1 : 2;
        const int viewRows = (2 + cols - 1) / cols;
        const float head = kSectionH * H;
        // the route: the game's waypoint list in HUD 2's words, under VIEW (the maintainer, 7 Nov 2026: "HUD 2's own list"; the game's boxes, which it lays out
        // under its own info card over this panel, are hidden: Waypoints())
        std::vector<std::vector<std::wstring>> route;
        Waypoints(route);
        const float wpLine = size * 1.15f, wpGap = kChipGap * H;
        float routeH = route.empty() ? 0 : head;
        for (const auto& e : route)
            routeH += static_cast<float>(e.size()) * wpLine + wpGap;
        const float height = head + viewRows * (kChipH + kChipGap) * H + n * (kChipH + kChipGap) * H + routeH + 2 * kPanelPad * H;
        if (g_panelH[0] <= 0)
            g_panelH[0] = height;
        Rc p = panel(lay.left, g_panelH[0]);
        p.y1 = p.y0 + g_panelH[0];
        Plate(p.x0, p.y0, p.x1, p.y1, 0.012f * H, kTL | kBR, 0.92f, kChrome, 0.69f);
        float y = p.y0 + kPanelPad * H;
        skinchip::Section(p.x0 + kPanelPad * H, y + head / 2, L"VIEW");
        y += head;
        Rc cell[2];
        y = Grid(p, H, y, 2, cols, cell);
        for (int i = 0; i < 2; ++i)
            DrawChip(i, cell[i], kDefs[i].word, size, shown(i) && NativeEnabled(g_ctl[i]) && !Current(i, v, layer), Current(i, v, layer), false, hover);
        for (int k = 0; k < n; ++k)
        {
            Rc c[1];
            y = Grid(p, H, y + kChipGap * H, 1, 1, c);
            DrawChip(ids[k], c[0], kDefs[ids[k]].word, size, NativeEnabled(g_ctl[ids[k]]), false, false, hover);
        }
        if (!route.empty())
        {
            y += kChipGap * H;
            const float x = p.x0 + kPanelPad * H, w = (p.x1 - p.x0) - 2 * kPanelPad * H;
            skinchip::Section(x, y + head / 2, L"ROUTE");
            y += head;
            for (const auto& e : route)
            {
                for (size_t l = 0; l < e.size(); ++l, y += wpLine)
                    TextFit(x, y + wpLine / 2, e[l], l == 0 ? size : size * 0.85f, w, Argb(l == 0 ? kInk : kDim, 1));
                y += wpGap;
            }
        }
        EasePanel(g_panelH[0], y + kPanelPad * H - p.y0);
        g_keep.push_back({p.x0, p.y0, p.x1, p.y1});
    }

    // the right panel: what the selection offers, then the layers
    {
        int sel[8], nSel = 0, lay2[8], nLay = 0, fil[4], nFil = 0;
        for (int i = 0; i < kDefCount; ++i)
            if (shown(i))
            {
                if (kDefs[i].group == GSelect && nSel < 8)
                    sel[nSel++] = i;
                else if (kDefs[i].group == GLayer && nLay < 8)
                    lay2[nLay++] = i;
                else if (kDefs[i].group == GFilter && nFil < 4)
                    fil[nFil++] = i;
            }
        const float pitch = (kChipH + kChipGap) * H, head = kSectionH * H;
        const int layerRows = pad ? 1 : (nLay + 1) / 2, filterRows = (nFil + 1) / 2;
        const float height = (nSel + 1) / 2 * pitch + (layerRows + filterRows) * pitch + head + 2 * kPanelPad * H;
        if (g_panelH[1] <= 0)
            g_panelH[1] = height;
        Rc p = panel(lay.right, g_panelH[1]);
        p.y1 = p.y0 + g_panelH[1];
        Plate(p.x0, p.y0, p.x1, p.y1, 0.012f * H, kTL | kBR, 0.92f, kChrome, 0.69f);
        float y = p.y0 + kPanelPad * H;
        Rc c[12];
        // (an odd last tile takes the whole row: nothing stands with a hole beside it)
        auto tiles = [&](float at, int count)
        {
            const bool odd = count % 2 != 0;
            float bottom = Grid(p, H, at, count - (odd ? 1 : 0), 2, c);
            if (odd)
            {
                Rc last[1];
                bottom = Grid(p, H, count > 1 ? bottom + kChipGap * H : at, 1, 1, last);
                c[count - 1] = last[0];
            }
            return bottom;
        };
        y = nSel ? tiles(y, nSel) + kChipGap * H : y;
        for (int i = 0; i < nSel; ++i)
            DrawChip(sel[i], c[i], Word(sel[i], v), size, NativeEnabled(g_ctl[sel[i]]), false, false, hover);
        skinchip::Section(p.x0 + kPanelPad * H, y + head / 2, L"LAYERS");
        y += head;
        // the layers and the filters in one block of tiles: nothing stands alone with a hole beside it, and an odd last tile takes the row (one line for the layers on the pad: 6.1)
        struct Tile
        {
            int id;
            const wchar_t* word;
            bool enabled, current, stepper;
        } t[12];
        int nt = 0;
        if (pad)
            t[nt++] = {kLayerLine, CurrentLayerWord(layer), nLay > 0, false, true};
        else
            for (int i = 0; i < nLay; ++i)
                t[nt++] = {lay2[i], kDefs[lay2[i]].word, NativeEnabled(g_ctl[lay2[i]]), Current(lay2[i], v, layer), false};
        for (int i = 0; i < nFil; ++i)
            t[nt++] = {fil[i], kDefs[fil[i]].word, NativeEnabled(g_ctl[fil[i]]), Current(fil[i], v, layer), false};
        y = tiles(y, nt);
        for (int i = 0; i < nt; ++i)
            DrawChip(t[i].id, c[i], t[i].word, size, t[i].enabled, t[i].current, t[i].stepper, hover);
        EasePanel(g_panelH[1], y + kPanelPad * H - p.y0);
        g_keep.push_back({p.x0, p.y0, p.x1, p.y1});
    }
    g_panelTick = flclock::WallMs64();
}

u32 Window() { return g_root && navnew::On() && !NativeAsked() && Valid(g_root, exe::VtNavMap.get()) && Shown(g_root) ? g_root : 0; }

void DrawCanvas(const navlayout::Rect* keep, int nKeep)
{
    if (!g_show || !g_root || !navnew::Grown())
        return; // (still sliding in: the marks wait for it to settle)
    auto up = [](const char* name) {
        const u32 c = Child(g_root, name);
        return c && Shown(c);
    };
    navnew::SetSelected(up("NavMapOutZoom") || up("NavMapInZoom")); // (the popup stands, by the zoom button every popup shows: DrawOver)
    navnew::DrawOverMap(g_mapRect, keep, nKeep);
}

int Buttons(Button* out, int max)
{
    int n = 0;
    if (!g_root)
        return 0;
    const int v = View(), layer = Layer();
    int zones = -1; // (0 all, 1 hostile, 2 friendly)
    if (exe::NavMapZoneFilter.ok())
        safemem::Read(static_cast<u32>(exe::NavMapZoneFilter.get()), &zones, 4);
    for (int i = 0; i < kDefCount && n < max; ++i)
    {
        const bool there = g_ctl[i] && NameIs(g_ctl[i], kDefs[i].native) && Shown(g_ctl[i]);
        const bool filter = i >= kAllButton && zones == (i == kAllButton ? 0 : i == kAllButton + 1 ? 2 : 1);
        out[n++] = {i, kDefs[i].group, Word(i, v), there, there && NativeEnabled(g_ctl[i]), filter || Current(i, v, layer)};
    }
    return n;
}
int LayerNow() { return Layer(); }
bool CloseCard()
{
    constexpr int kCard = 6;
    const u32 c = g_root && Layer() == kCard ? Child(g_root, "NavMapCloseInfocardButton") : 0;
    return c && Shown(c) && uiclick::Click(c);
}
std::wstring SystemShown()
{
    std::wstring s;
    if (const u32 c = g_root ? Child(g_root, "NavMapSystemName") : 0)
        TextOf(c, s);
    return s;
}

bool LayersChip(float& left, float& gap)
{
    for (int i = 0; i < g_nChips; ++i)
        if (g_chips[i].id == kOpenLayers)
        {
            left = g_chips[i].r.x0, gap = kChipGap * g_H;
            return true;
        }
    return false;
}

int Chips(views::MapChip* out, int max)
{
    const int n = std::min(max, g_nChips);
    for (int i = 0; i < n; ++i)
    {
        const Chip& c = g_chips[i];
        out[i] = {c.r.x0, c.r.y0, c.r.x1, c.r.y1, c.id, c.enabled, c.stepper};
    }
    return n;
}

void ChipPress(int id)
{
    if (id == kLayerLine)
        StepLayer(+1);
    else
        Press(id);
}

void ChipStep(int id, int dir)
{
    if (id == kLayerLine)
        StepLayer(dir);
}

void ChipFocus(int id) { g_focus = id; }
void ListOpen(bool on) { g_listOpen = on; }

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "click") // the map's own click at the cursor (`mouse x y` first): a test's left button, no real mouse needed
        return g_root && uiclick::MapClick(g_root) ? "navskin: clicked" : "navskin: no map";
    if (what == "double") // ... and its double click, as the second press of one reaches it (uiclick.h MapClick with the game's record 3)
    {
        const int twice[2] = {-1, 3};
        return g_root && exe::NavMapMouse.ok() ? (hk::Call<u32(__thiscall*)(u32, const int*)>(exe::NavMapMouse, g_root, twice), "navskin: clicked twice") : "navskin: no map";
    }
    if (what == "native") // native on|off (test aid): the game's own map for the session; it takes effect at the map's next open
    {
        std::string v;
        in >> v;
        g_nativeAsked = v == "on";
        return "navskin native=" + std::to_string(g_nativeAsked);
    }
    if (what == "press") // press <id>: a chip's action
    {
        int id = -1;
        in >> id;
        ChipPress(id);
        return "navskin pressed " + std::to_string(id);
    }
    std::ostringstream o;
    o << "navskin bound=" << (g_root != 0) << " failed=" << g_failed << " native=" << g_nativeAsked << " chips=" << g_nChips << " focus=" << g_focus << " layer=" << Layer();
    if (g_root)
        o << " view=" << View() << " labels=" << LabelsOn();
    for (int i = 0; i < g_nChips; ++i)
    {
        const Chip& c = g_chips[i];
        char b[120];
        sprintf_s(b, "\n  %2d %-30s %.0f,%.0f - %.0f,%.0f%s", c.id, c.id < kDefCount ? kDefs[c.id].native : "(the layers' line)", c.r.x0, c.r.y0, c.r.x1, c.r.y1, c.enabled ? "" : " disabled");
        o << b;
    }
    o << "\n" << navnew::Status();
    return o.str();
}
} // namespace navskin
