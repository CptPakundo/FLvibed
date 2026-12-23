// The autopilot goal panel: its tabs, rows and actions, input from pad and keyboard, drawing and debug command.
#include "goals.h"
#include "aphost.h"

#include "game/hudsize.h"
#include "game/events.h"
#include "autopilot.h"
#include "barbutton.h" // the autopilot key's name for the foot's Shift + key
#include "ui/flightmodal.h"
#include "log.h"
#include "ui/options_page.h" // LocalBus: the bus over this DLL's own sections when the host has none
#include "settings_bus.h"
#include "game/hostcalls.h"
#include "ui/views.h"
#include "ui/hudplaces.h" // the game's own flight HUD: its panels, and where this one stands
#include "ui/hud2_kit.h" // HUD 2's chrome under the panel's texts (7 Nov 2026)
#include "ui/ui.h" // Collect: the HUD's bottom-right panel by its controls' names
#include "ui_meta.h"

#include <algorithm>
#include <climits>
#include <sstream>

// (ASCII only: the build reads the sources as cp1252, so non-ASCII text goes in as \u escapes)
namespace goals
{
using namespace flightmodal;

enum Tab
{
    Actions,
    Queue,
    Settings,
    TabCount
};
static const wchar_t* kTabNames[TabCount] = {L"ACTIONS", L"QUEUE", L"SETTINGS"};

struct ActionRow
{
    enum Kind
    {
        StartMode,  // autopilot::Start(mode, target)
        Order,      // ATTACK: the player's focus order (autopilot::Order: a running fight takes it, else one starts)
        TravelTo,   // Travel with the target as the destination (the fastest way: lanes, gates, dock)
        TravelList, // Travel along the waypoint list as it is
        Objective,  // the objective mode (ap start objective)
    } kind = StartMode;
    autopilot::Mode mode = autopilot::Mode::Off;
    u32 target = 0;
    std::wstring label, detail;
    bool enabled = true;
};

// The player rows of the SETTINGS tab (UI_SPEC.json AUTOPILOT tab; the same registry rows through the bus).
static const char* kSettingKeys[] = {"role", "engage", "missiles", "countermeasures", "repair", "loot", "caution"};
constexpr int kSettingCount = 7;

static bool g_open = false;
static int g_tab = Actions;
static int g_focus = 0;
static int g_scroll = 0;
static std::vector<ActionRow> g_actions;
static std::vector<std::wstring> g_queue; // the QUEUE tab's lines (rebuilt with the actions)
static float g_rebuildIn = 0;
static Edges g_edges;
constexpr int kVisibleActions = 6;
static int g_visibleActions = kVisibleActions; // as many as the room above the HUD's bottom-right panel allows (Render)

// HUD 2 draws the panel (lbmod::HudDrewGoals): how many rows it shows (0: this file's form stands, or its rows take no press), and how
// many frames an open panel has waited for HUD 2's first
static int g_hudRows = 0, g_hudWaited = 0;

// The keyboard + mouse form (the autopilot identical on both devices). The same panel, rows and
// behaviour; its keys are the options page's grammar (uikit: arrows, Enter / Space, Esc / Backspace, Tab / Shift+Tab,
// Page Up / Down), queued by OnRawKey while the panel is open and run in Tick; its clicks come through FLvibed's native
// click box (HostApi v22 SetHudHotspots - the box HUD 2's keyboard form uses, free while a modal is open: HUD 2 stands
// its own set down then), so the game's hit test arbitrates click vs fire. Keycaps instead of glyphs in the panel's foot.
enum HotSlot
{
    kHotTab = 0,     // 0..2 the tabs
    kHotClose = 3,   // the title's close mark
    kHotUp = 4,      // the scroll arrows
    kHotDown = 5,
    kHotRow = 6,     // 6.. the visible rows (actions or settings)
    kHotRows = 8,
    kHotSlots = kHotRow + kHotRows
};
static HudHotspot g_hot[kHotSlots] = {};
static bool g_hotPushed = false; // the host holds our set (hidden once when the panel closes / the pad takes over)
static int g_hotHover = -1;
static int g_keyQueue[16];
static int g_nKeys = 0;
static bool g_keyShift = false; // Shift as the raw keys tell it (a posted key leaves GetKeyState alone)
static int g_clickQueue[8];
static int g_nClicks = 0;

static bool Kbm() { return !views::DevicePad(); }

static void HotRect(int slot, float x0, float y0, float x1, float y1)
{
    if (slot >= 0 && slot < kHotSlots)
        g_hot[slot] = {std::floor(x0), std::floor(y0), std::ceil(x1), std::ceil(y1), 1};
}

static float g_hudTop = 0; // the panels' edge the last Render kept above (the report)

static const SettingsBus* Bus()
{
    if (hostcalls::g.GetSettingsBus)
        if (const SettingsBus* b = hostcalls::g.GetSettingsBus())
            return b;
    const SettingsBus* local = options_page::LocalBus();
    return local && local->Count() ? local : nullptr;
}

static std::string Get(const char* key)
{
    char buf[128] = {};
    const SettingsBus* bus = Bus();
    return bus && bus->Get("Autopilot", key, buf, sizeof(buf)) ? buf : "";
}

static bool g_settingsChanged = false; // saved when the panel closes, as the options page saves at its close

static void Set(const char* key, const std::string& v)
{
    const SettingsBus* bus = Bus();
    if (!bus || !bus->Set("Autopilot", key, v.c_str()))
        events::Push("goals: set %s = %s refused (no bus row)", key, v.c_str());
    else
        g_settingsChanged = true;
}

static std::wstring NameOf(u32 id)
{
    if (!id)
        return L"";
    const space::Contact c = autopilot::FindContact(id);
    if (c.id)
        return ContactName(c);
    const std::wstring n = Upper(space::SpeakerName(id));
    if (!n.empty())
        return n;
    wchar_t buf[24];
    swprintf_s(buf, L"#%u", id);
    return buf;
}

// The objective as the game's banner shows it (hudinfo::ObjectiveLine: formatted by the game, a job's blank first step
// skipped). The raw resource text showed a job's "FIND YOUR TARGET, %S0 %S1, ..." with its codes.
static std::wstring ObjectiveText()
{
    ObjectiveStep step = {};
    if (!HostObjectiveNow(&step) || !step.textId)
        return L"";
    return Upper(hudinfo::ObjectiveLine(step.textId));
}

// The ACTIONS tab while it flies: what it can do with the selection, then what needs none.
static void FlyingActions()
{
    const u32 tid = fl::TargetId();
    if (tid)
    {
        const space::Contact c = autopilot::FindContact(tid);
        if (c.id)
        {
            const std::wstring name = ContactName(c), d = Dist(c.distance);
            if (autopilot::Attackable(c))
            {
                ActionRow r;
                r.kind = ActionRow::Order;
                r.mode = autopilot::Mode::Combat;
                r.target = tid;
                r.label = L"ATTACK " + name;
                r.detail = std::wstring(L"FIGHT IT") +
                           (autopilot::Engages() ? L", THEN THE NEAREST ENEMY" : L", THEN STOP") + Sep() + d;
                g_actions.push_back(r);
            }
            else if (c.ship)
            {
                ActionRow r;
                r.target = tid;
                r.mode = autopilot::Mode::Escort;
                r.label = L"ESCORT " + name;
                r.detail = L"STAY WITH IT, FIGHT WHAT THREATENS IT, REJOIN" + Sep() + d;
                g_actions.push_back(r);
                r.mode = autopilot::Mode::Follow;
                r.label = L"FOLLOW " + name;
                wchar_t buf[64];
                swprintf_s(buf, L"STAY WITH IT WITHIN %.0f M", autopilot::FollowDistance());
                r.detail = std::wstring(buf) + Sep() + d;
                g_actions.push_back(r);
                r.mode = autopilot::Mode::Formation;
                r.label = L"FORMATION WITH " + name;
                r.detail = L"JOIN ITS FORMATION (THE GAME'S OWN)" + Sep() + d;
                g_actions.push_back(r);
            }
            if (Dockable(c))
            {
                ActionRow r;
                r.mode = autopilot::Mode::Dock;
                r.target = tid;
                r.label = L"DOCK AT " + name;
                if (c.type & space::kTradelaneRing)
                    r.detail = L"RIDE THE TRADE LANE FROM THIS RING";
                else if (c.type & (space::kJumpGate | space::kJumpHole))
                    r.detail = L"JUMP THROUGH IT";
                else
                    r.detail = autopilot::FastDock() ? L"FAST DOCK: FULL SPEED TO THE BAY, THE REQUEST AT ITS MOUTH"
                                                         : L"THE GAME'S DOCK";
                r.detail += Sep() + d;
                g_actions.push_back(r);
                if (c.base) // a base: the fastest way there (lanes, gates) then the dock
                {
                    ActionRow tr;
                    tr.kind = ActionRow::TravelTo;
                    tr.mode = autopilot::Mode::Travel;
                    tr.target = tid;
                    tr.label = L"TRAVEL TO " + name;
                    tr.detail = L"THE FASTEST WAY: LANES, GATES, THE DOCK AT THE END" + Sep() + d;
                    g_actions.push_back(tr);
                }
            }
            ActionRow g;
            g.mode = autopilot::Mode::Goto;
            g.target = tid;
            g.label = L"GOTO " + name;
            g.detail = ((c.type & space::kLoot) ? L"TO THE LOOT (THE TRACTOR TAKES WHAT IS IN REACH)" : L"THE GAME'S GOTO, ROUTE ROUND HAZARDS") +
                       Sep() + d;
            g_actions.push_back(g);
        }
    }
    {
        ActionRow r;
        r.kind = ActionRow::Objective;
        r.label = L"MISSION OBJECTIVE";
        const std::wstring text = ObjectiveText();
        r.enabled = hostcalls::g.ObjectiveNow != nullptr;
        if (!r.enabled)
            r.detail = L"NEEDS THE GAME RESTARTED (HOST API 11)";
        else if (text.empty())
            r.detail = L"NO OBJECTIVE NOW - IT FLIES WHAT THE NEXT ONE ASKS";
        else
            r.detail = (autopilot::ObjectiveOn() ? L"RUNNING: " : L"DO WHAT IT ASKS: ") + text;
        g_actions.push_back(r);
    }
    {
        const std::vector<space::Waypoint> wps = space::Waypoints();
        fl::Kinematics k;
        if (!wps.empty() && fl::PlayerKinematics(k))
        {
            ActionRow r;
            r.kind = ActionRow::TravelList;
            r.mode = autopilot::Mode::Travel;
            r.label = L"TRAVEL ALONG THE WAYPOINTS";
            const float d[3] = {wps[0].pos[0] - k.pos[0], wps[0].pos[1] - k.pos[1], wps[0].pos[2] - k.pos[2]};
            wchar_t buf[96];
            swprintf_s(buf, L"%u WAYPOINT%ls (THE NAV MAP'S LIST), THE FIRST %ls AWAY", static_cast<unsigned>(wps.size()),
                       wps.size() == 1 ? L"" : L"S", Dist(sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2])).c_str());
            r.detail = buf;
            if (wps[0].object)
                r.label = L"TRAVEL TO " + NameOf(wps[0].object);
            g_actions.push_back(r);
        }
    }
    {
        ActionRow r;
        r.mode = autopilot::Mode::Hold;
        r.label = L"HOLD HERE";
        r.detail = L"STOP AND KEEP STATION, THE NOSE ON THE SCENE";
        g_actions.push_back(r);
    }
}

// The same while the player flies: the one thing it does, with or without a hostile selected.
static void GunnerActions()
{
    const space::Contact c = autopilot::FindContact(fl::TargetId());
    const bool hostile = c.id && autopilot::Attackable(c);
    ActionRow r;
    r.kind = hostile ? ActionRow::Order : ActionRow::StartMode;
    r.mode = autopilot::Mode::Gunner;
    r.target = hostile ? c.id : 0;
    r.label = hostile ? L"SHOOT " + ContactName(c) : L"SHOOT WHAT I SELECT";
    r.detail = hostile ? L"YOU FLY, IT WORKS THE GUNS UNTIL IT IS DESTROYED" + Sep() + Dist(c.distance) : L"YOU FLY, IT WORKS THE GUNS ON THE ENEMY YOU SELECT";
    g_actions.push_back(r);
}

static void Rebuild()
{
    g_actions.clear();
    autopilot::OwnDuties().steers ? FlyingActions() : GunnerActions();
    // the QUEUE tab: what runs now (honest: one goal at a time)
    g_queue.clear();
    if (autopilot::Active())
    {
        const autopilot::Mode m = autopilot::Current();
        std::wstring now = L"NOW";
        if (m != autopilot::Mode::Off)
        {
            now += Sep() + apmode::Verb(m);
            const std::wstring n = NameOf(autopilot::TargetId());
            if (!n.empty())
                now += L" " + n;
            const space::Contact c = autopilot::FindContact(autopilot::TargetId());
            if (c.id)
                now += Sep() + Dist(c.distance);
        }
        else
            now += Sep() + L"DECIDING";
        g_queue.push_back(now);
        if (autopilot::ObjectiveOn())
        {
            g_queue.push_back(L"MISSION" + Sep() + ObjectiveText());
            g_queue.push_back(L"   STEP " + Upper(str::Widen(autopilot::ObjectiveActionName())));
        }
        if (const route::Plan* travel = m == autopilot::Mode::Travel ? autopilot::TravelPlan() : nullptr)
        {
            const route::Plan& plan = *travel;
            for (size_t i = 0; i < plan.steps.size(); ++i)
            {
                const route::Step& st = plan.steps[i];
                std::wstring line = i == autopilot::TravelStep() ? L" > " : L"   ";
                switch (st.kind)
                {
                case route::Kind::Lane: line += L"LANE " + NameOf(st.object) + L" -> " + NameOf(st.endRing); break;
                case route::Kind::Jump: line += L"JUMP " + NameOf(st.object); break;
                case route::Kind::Dock: line += L"DOCK " + NameOf(st.object); break;
                case route::Kind::Via: line += L"WAYPOINT"; break;
                case route::Kind::Arrive:
                {
                    fl::Kinematics k;
                    line += L"ARRIVE";
                    if (fl::PlayerKinematics(k))
                    {
                        const float d[3] = {st.pos[0] - k.pos[0], st.pos[1] - k.pos[1], st.pos[2] - k.pos[2]};
                        line += L" " + Dist(sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
                    }
                    break;
                }
                }
                g_queue.push_back(line);
            }
        }
    }
    else
        g_queue.push_back(L"AUTOPILOT OFF");
    g_queue.push_back(L"");
    g_queue.push_back(L"ONE GOAL AT A TIME: THERE IS NO QUEUE YET.");
    g_queue.push_back(L"DO NOW REPLACES THE RUNNING GOAL; QUEUE AND DO NEXT COME LATER.");
    g_rebuildIn = 0.5f;
    const int n = g_tab == Actions ? static_cast<int>(g_actions.size()) : g_tab == Settings ? kSettingCount : 0;
    g_focus = std::clamp(g_focus, 0, std::max(0, n - 1));
}

static int RowCount()
{
    return g_tab == Actions ? static_cast<int>(g_actions.size()) : g_tab == Settings ? kSettingCount : 0;
}

static void KeepVisible()
{
    const int vis = g_hudRows > 0 ? g_hudRows : g_tab == Actions ? g_visibleActions : 8;
    if (g_focus < g_scroll)
        g_scroll = g_focus;
    if (g_focus >= g_scroll + vis)
        g_scroll = g_focus - vis + 1;
    g_scroll = std::clamp(g_scroll, 0, std::max(0, RowCount() - vis));
}

static void MoveFocus(int dir)
{
    const int n = RowCount();
    if (!n)
        return;
    g_focus = ((g_focus + dir) % n + n) % n;
    KeepVisible();
}

static void SwitchTab(int dir)
{
    g_tab = ((g_tab + dir) % TabCount + TabCount) % TabCount;
    g_focus = g_scroll = 0;
}

static void DoNow(const ActionRow& r)
{
    if (!r.enabled)
    {
        events::Push("goals: %ls not available", r.label.c_str());
        return;
    }
    bool ok = false;
    switch (r.kind)
    {
    case ActionRow::StartMode: ok = autopilot::StartMode(r.mode, r.target); break;
    case ActionRow::Order: ok = autopilot::Order(r.target, "goal panel"); break; // the ORDER verb (focus.h)
    case ActionRow::TravelTo:
        ok = autopilot::StartTravelTo(r.target);
        break;
    case ActionRow::TravelList: ok = autopilot::StartWaypoints(); break; // the list as it is (the smart start's)
    case ActionRow::Objective: ok = autopilot::StartObjective(); break;  // as `ap start objective` / the smart start
    }
    events::Push("goals do-now %ls -> %s", r.label.c_str(), ok ? "started" : "refused");
    if (ok)
    {
        views::PadMarkApUsed(); // the AUTOPILOT legend row and the prompts may show (controller.cpp g_apUsed)
        Close(); // one goal at a time: the status line shows it (the panel would only repeat it)
    }
}

// SETTINGS: dir -1 / +1 steps a picker or sets a toggle, 0 toggles / cycles (A)
static void ActOnSetting(int i, int dir)
{
    if (i < 0 || i >= kSettingCount)
        return;
    const uimeta::Row* m = uimeta::FindRegistryRow("Autopilot", kSettingKeys[i]);
    const std::string v = Get(kSettingKeys[i]);
    if (!m || v.empty())
        return;
    if (m->kind == uimeta::Toggle)
    {
        const bool on = atof(v.c_str()) != 0;
        const bool want = dir == 0 ? !on : dir > 0;
        if (want != on)
            Set(kSettingKeys[i], want ? "1" : "0");
    }
    else if (m->kind == uimeta::Picker && m->optionCount > 0)
    {
        const int n = m->optionCount;
        int idx = atoi(v.c_str()) + (dir == 0 ? 1 : dir);
        idx = ((idx % n) + n) % n;
        Set(kSettingKeys[i], std::to_string(idx));
    }
}

void Open()
{
    if (g_open)
        return;
    g_open = true;
    g_tab = Actions;
    g_focus = g_scroll = g_hudWaited = 0;
    g_edges.Reset();
    Rebuild();
    events::Push("goals open actions=%u ap=%s", static_cast<unsigned>(g_actions.size()),
                 autopilot::Active() ? autopilot::ModeName(autopilot::Current()) : "off");
}

void Close()
{
    if (!g_open)
        return;
    g_open = false;
    g_nKeys = g_nClicks = 0;
    if (g_settingsChanged)
    {
        g_settingsChanged = false;
        if (const SettingsBus* bus = Bus())
            bus->Save("Autopilot");
    }
    events::Push("goals close");
}

void Toggle()
{
    if (g_open)
        Close();
    else
        Open();
}

bool IsOpen() { return g_open; }

// The keyboard's grammar (uikit's, the options page's): the queued keys of this frame.
static void RunKeys()
{
    for (int i = 0; i < g_nKeys && g_open; ++i)
    {
        switch (g_keyQueue[i])
        {
        case VK_ESCAPE:
        case VK_BACK: Close(); break;
        case VK_UP: MoveFocus(-1); break;
        case VK_DOWN: MoveFocus(+1); break;
        case VK_TAB: SwitchTab(g_keyShift || (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : +1); break;
        case VK_PRIOR: SwitchTab(-1); break;
        case VK_NEXT: SwitchTab(+1); break;
        case VK_LEFT:
        case VK_RIGHT:
            if (g_tab == Settings)
                ActOnSetting(g_focus, g_keyQueue[i] == VK_LEFT ? -1 : +1);
            break;
        case VK_RETURN:
        case VK_SPACE:
            if (g_tab == Actions && g_focus < static_cast<int>(g_actions.size()))
                DoNow(g_actions[g_focus]);
            else if (g_tab == Settings)
                ActOnSetting(g_focus, 0);
            break;
        }
    }
    g_nKeys = 0;
}

// A click on one of the panel's hotspots (the same actions as the keys / the pad's buttons).
static void RunClicks()
{
    for (int i = 0; i < g_nClicks && g_open; ++i)
    {
        const int slot = g_clickQueue[i];
        events::Push("goals click %d", slot);
        if (slot >= kHotTab && slot < kHotTab + TabCount)
        {
            g_tab = slot - kHotTab;
            g_focus = g_scroll = 0;
            Rebuild();
        }
        else if (slot == kHotClose)
            Close();
        else if (slot == kHotUp)
            MoveFocus(-1);
        else if (slot == kHotDown)
            MoveFocus(+1);
        else if (slot >= kHotRow && slot < kHotRow + kHotRows)
        {
            const int row = g_scroll + slot - kHotRow;
            if (row < RowCount())
            {
                g_focus = row;
                if (g_tab == Actions)
                    DoNow(g_actions[row]);
                else if (g_tab == Settings)
                    ActOnSetting(row, 0);
            }
        }
    }
    g_nClicks = 0;
}

// The click box: our set while open on the keyboard + mouse (renewed each frame: the host hides a set not renewed),
// hidden once otherwise; the hovered slot moves the focus as the mouse does on the options page.
// Where HUD 2 drew the panel, its places to press are its own (lbmod::HudGoalBoxes), the rows told from the first shown.
static void HudBoxes()
{
    g_hudRows = 0;
    lbmod::GoalBox at[kHotSlots];
    const int n = g_open && lbmod::HudDrewGoals() ? lbmod::HudGoalBoxes(at, kHotSlots) : 0;
    int first = INT_MAX;
    for (int i = 0; i < n; ++i)
        if (at[i].piece >= kHotRow)
            first = std::min(first, at[i].piece - kHotRow);
    for (int i = 0; i < n; ++i)
    {
        const bool row = at[i].piece >= kHotRow;
        HotRect(row ? at[i].piece - first : at[i].piece, at[i].x0, at[i].y0, at[i].x1, at[i].y1);
        g_hudRows += row;
    }
    if (g_hudRows > 0)
        g_scroll = first;
}

static void PushHotspots()
{
    HudBoxes();
    const bool want = g_open && Kbm() && hostcalls::g.SetHudHotspots;
    if (want)
    {
        hostcalls::g.SetHudHotspots(g_hot, kHotSlots);
        g_hotPushed = true;
        const int h = hostcalls::g.HudHotspotHovered ? hostcalls::g.HudHotspotHovered() : 0;
        const int hover = h >= kUiBtnHud2 && h < kUiBtnHud2 + kHotSlots ? h - kUiBtnHud2 : -1;
        if (hover != g_hotHover && hover >= kHotRow && hover < kHotRow + kHotRows && g_scroll + hover - kHotRow < RowCount())
            g_focus = g_scroll + hover - kHotRow;
        g_hotHover = hover;
    }
    else
    {
        if (g_hotPushed && hostcalls::g.SetHudHotspots)
        {
            static const HudHotspot none[1] = {};
            hostcalls::g.SetHudHotspots(none, 0);
        }
        g_hotPushed = false;
        g_hotHover = -1;
    }
    for (HudHotspot& s : g_hot) // Render records this frame's rectangles
        s.shown = 0;
}

void Tick(float dt)
{
    if (g_open && !fl::PlayerIObj())
        Close();
    if (g_open)
    {
        RunKeys(); // (on the rows as they were shown: before the list is made anew)
        RunClicks();
        g_rebuildIn -= dt;
        if (g_open && g_rebuildIn <= 0)
            Rebuild();
    }
    g_nKeys = g_nClicks = 0;
    PushHotspots();
}

bool OnRawKey(int vk, bool down, bool textField)
{
    if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT)
        g_keyShift = down;
    if (!g_open || textField)
        return false;
    switch (vk)
    {
    case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_RETURN: case VK_SPACE: case VK_TAB:
    case VK_PRIOR: case VK_NEXT: case VK_ESCAPE: case VK_BACK:
        if (down && g_nKeys < 16)
            g_keyQueue[g_nKeys++] = vk;
        return true; // the open panel's key (its release too): the game never sees it while the panel is open
    default: return false;
    }
}

bool OwnsHotspots() { return g_hotPushed; }

void OnHotspot(int slot)
{
    if (g_nClicks < 8)
        g_clickQueue[g_nClicks++] = slot;
}

void Update(float dt, const bool down[glyphs::kAllCount])
{
    if (!g_open)
        return;
    g_edges.Update(dt, down);
    const bool* p = g_edges.pressed;
    if (p[glyphs::B])
    {
        Close();
        return;
    }
    if (p[glyphs::LB])
        SwitchTab(-1);
    if (p[glyphs::RB])
        SwitchTab(+1);
    if (p[glyphs::DU])
        MoveFocus(-1);
    if (p[glyphs::DD])
        MoveFocus(+1);
    if (g_tab == Actions)
    {
        if (p[glyphs::A] && g_focus < static_cast<int>(g_actions.size()))
            DoNow(g_actions[g_focus]);
        if (p[glyphs::X] || p[glyphs::Y])
            events::Push("goals: no queue - %s is not available yet (DO NOW replaces the running goal)",
                         p[glyphs::X] ? "QUEUE" : "DO NEXT");
    }
    else if (g_tab == Settings)
    {
        if (p[glyphs::A])
            ActOnSetting(g_focus, 0);
        if (p[glyphs::DL])
            ActOnSetting(g_focus, -1);
        if (p[glyphs::DR])
            ActOnSetting(g_focus, +1);
    }
}

// A keyboard key in the panel's foot / title (the keyboard form's twin of a glyph): a thin frame round its name in the
// current font; returns its width.
static float KeyCap(const render::Font& font, float x, float cy, float h, const std::wstring& name, u32 argb, float H)
{
    render::SetFont(font);
    const float tw = static_cast<float>(render::TextWidth(font, name));
    const float w = std::max(h, tw + h * 0.6f);
    uidraw::Frame(x, cy - h * 0.5f, w, h, std::max(1.0f, H * 0.0012f), argb);
    render::Text(x + (w - tw) * 0.5f, cy - font.lineHeight * 0.5f, name, argb);
    return w;
}

void Render(void* device)
{
    // (HUD 2 drew it last frame with an LB look: this one stands down; and for the few frames its first takes)
    constexpr int kHudFrames = 6;
    if (!g_open || lbmod::HudDrewGoals() || (lbmod::ChordSetNow() && ++g_hudWaited <= kHudFrames))
        return;
    Screen s;
    if (!BeginScreen(device, s))
        return;
    const float H = s.H, W = s.W, ts = s.ts;
    const uikit::Fonts& f = *s.f;
    const bool kbm = Kbm();
    // the pad's buttons, one list: the shared prompt bar shows them with HUD 2; on the classic HUD (the HUD module off, or
    // hud_style classic) the bar's bottom-right place is the game's weapon list, so they stand in the panel's own foot
    // instead (the maintainer, 13 Nov 2026, card N13: "Inside the panel's foot")
    // ... and the keyboard form's keys, from the same list (the maintainer's yes to the K&M goal keys, audit 133_ Q5): each item's
    // keycaps (none: the item is the pad's alone, QUEUE / DO NEXT have no key while there is no queue; no glyph: the
    // keyboard's alone), its word on the keyboard where it reads otherwise. CLOSE carries the panel's own keys, Shift +
    // the autopilot key and Shift + click on the bar button (barbutton.cpp TogglePanel), which were shown nowhere
    struct PadItem
    {
        glyphs::Id a, b; // b: a second glyph or COUNT; a COUNT: not on the pad
        const wchar_t* label;
        bool enabled;
        std::wstring k1, k2;            // the keyboard's caps ("": not on the keyboard)
        const wchar_t* kLabel = nullptr; // the keyboard's word, when it is not the label
    };
    std::wstring apKey = L"SHIFT+";
    for (const char* c = barbutton::KeyName(); c && *c; ++c)
        apKey += static_cast<wchar_t>(toupper(static_cast<unsigned char>(*c)));
    if (apKey.size() == 6 || barbutton::KeyRefused()) // (no key, or the game's own command has it: Shift + it opens nothing)
        apKey.clear();
    std::vector<PadItem> padItems;
    padItems.push_back({glyphs::LB, glyphs::RB, L"TAB", true, L"TAB", L"", L"NEXT TAB"});
    if (g_tab == Actions)
    {
        padItems.push_back({glyphs::A, glyphs::COUNT, L"DO NOW", true, L"ENTER", L""});
        padItems.push_back({glyphs::COUNT, glyphs::COUNT, L"ROW", true, L"UP/DOWN", L""});
        padItems.push_back({glyphs::X, glyphs::COUNT, L"QUEUE", false, L"", L""});
        padItems.push_back({glyphs::Y, glyphs::COUNT, L"DO NEXT", false, L"", L""});
    }
    else if (g_tab == Settings)
    {
        padItems.push_back({glyphs::A, glyphs::COUNT, L"CHANGE", true, L"ENTER", L""});
        padItems.push_back({glyphs::DL, glyphs::DR, L"VALUE", true, L"LEFT/RIGHT", L""});
    }
    padItems.push_back({glyphs::B, glyphs::COUNT, L"CLOSE", true, apKey.empty() ? std::wstring(L"SHIFT+CLICK") : apKey,
                        apKey.empty() ? std::wstring() : std::wstring(L"SHIFT+CLICK")});
    // this form's items
    std::vector<PadItem> items;
    for (const PadItem& p : padItems)
        if (kbm ? !p.k1.empty() : p.a != glyphs::COUNT)
            items.push_back(p);
    const bool hud2 = views::HudActive();
    const bool footPrompts = !kbm && !hud2;
    std::vector<Prompt> prompts;
    if (!footPrompts)
        for (const PadItem& p : padItems) // (the bar's as before, the keyboard form's too)
            if (p.a != glyphs::COUNT)
                prompts.push_back({GlyphToken(p.a) + (p.b != glyphs::COUNT ? GlyphToken(p.b) : std::wstring()) + L" " + p.label, p.enabled});
    const float barTop = PromptBar(s, prompts);
    // the panel, right-middle (one column; the settings rows need the kit's control column: 0.34 H). Its bottom stays
    // above the HUD's bottom-right panel group (the consumables / weapon group row over the target panel; the strip at
    // ~0.70 H at every aspect, release acceptance 25 Oct 2026: the panel's bottom at ~0.73 H covered it) and above the
    // prompt bar; the action rows shrink when the room between the top margin and that edge is short.
    const float pad = H * 0.012f;
    // the width from what it holds (Shockwave, 7 Nov 2026: at 1280x800 the settings' names were cut to two letters beside the kit's 0.36 H control
    // column): the widest name in the row kit's capitals and the control column, the panel growing to the left as far as the reticle's ring
    // leaves room; only past that does the kit's fit rule shrink a name (the maintainer: panels grow first, abbreviation last)
    float names = 0;
    for (const char* key : kSettingKeys)
    {
        const uimeta::Row* m = uimeta::FindRegistryRow("Autopilot", key);
        std::wstring upper = m ? uikit::Widen(m->label) : uikit::Widen(key);
        for (wchar_t& c : upper)
            if (c >= L'a' && c <= L'z')
                c = static_cast<wchar_t>(c - L'a' + L'A');
        names = std::max(names, static_cast<float>(render::TextWidth(f.label, upper)));
    }
    const float x1Edge = W - W * 0.02f;
    const float need = pad * 3.2f + H * (0.03f + 0.01f + 0.36f) + names + H * 0.012f;
    // (at least the ring's default size, 0.10 H, when the HUD has none to say. The panel that reached over the ring at 1280x800 was the
    // base width below at Large, where the text scale reads 1.2: not this bound - corrected 7 Nov 2026, fff604af said otherwise)
    const float roomLeft = x1Edge - (W * 0.5f + std::max(views::HudRingRadius(), H * 0.10f) + pad * 2);
    // ... and never over the ring (HUD 2's standards, the maintainer 7 Nov 2026: at Large the base width alone reached over it); a floor of 0.45 H at the narrowest aspect
    const float w = std::max(std::min(std::max(std::min(H * 0.6f * ts, W * 0.48f), need), roomLeft), H * 0.45f);
    const float headH = H * 0.05f * ts, tabH = H * 0.038f;
    const float actionPitch = (f.label.lineHeight + f.body.lineHeight) * 1.15f;
    const float settingPitch = H * 0.0454f, linePitch = f.label.lineHeight * 1.35f;
    float hudTop = 0; // the panels at the screen's foot: HUD 2's with the prompts over them; the game's own (the prompts stand in this panel's foot there)
    const bool ours = views::HudBottomPanelsTop(hudTop);
    if (!ours)
        hudTop = hudplaces::FootNow(W, H);
    g_hudTop = hudTop;
    const float limit = std::min(hud2 || hudTop <= 0 ? barTop - H * 0.01f : H, hudTop > 0 ? hudTop - H * 0.012f : H);
    // the foot: the keyboard form's keys, or the pad's buttons on the classic HUD (wrapped onto more lines when the width is short)
    const float footGlyphH = hudsize::SignH(H), footLineH = std::max(f.body.lineHeight * 1.5f, footGlyphH * 1.2f);
    auto capW = [&](const std::wstring& name) { return std::max(footGlyphH, static_cast<float>(render::TextWidth(f.body, name)) + footGlyphH * 0.6f); };
    auto itemLabel = [&](const PadItem& p) { return kbm && p.kLabel ? p.kLabel : p.label; };
    auto padItemW = [&](const PadItem& p)
    {
        float iw = 0;
        if (kbm)
            iw = capW(p.k1) + (p.k2.empty() ? 0 : pad * 0.2f + capW(p.k2));
        else
        {
            iw = glyphs::Width(glyphs::Menu(p.a), footGlyphH);
            if (p.b != glyphs::COUNT)
                iw += pad * 0.2f + glyphs::Width(glyphs::Menu(p.b), footGlyphH);
        }
        return iw + pad * 0.4f + static_cast<float>(render::TextWidth(f.body, itemLabel(p)));
    };
    int footLines = 0;
    if (footPrompts || kbm) // (the keyboard's keys wrap as the pad's buttons do)
    {
        float lx = 0;
        footLines = 1;
        for (const PadItem& p : items)
        {
            const float iw = padItemW(p);
            if (lx > 0 && lx + iw > w - pad * 3.2f) // (the rows' text width: left..right below)
                ++footLines, lx = 0;
            lx += iw + pad * 1.4f;
        }
    }
    const float footH = footLines ? f.body.lineHeight * 0.4f + footLineH * footLines : 0; // (one line: the keyboard's 1.9 lines as before)
    // (the pad's foot is taken from the action rows' room; the keyboard form's foot as before)
    const float top = H * 0.02f, room = limit - top - (headH + tabH + pad * 3.5f) - (footPrompts ? footH : 0);
    g_visibleActions = std::clamp(static_cast<int>(room / actionPitch), 3, kVisibleActions);
    // (the settings' rows and the focused row's help line under them, with a pad's gap before the foot: at 4K the help line
    // stood right on the pad's new foot, 119_ unasked change 5)
    const float settingsH = kSettingCount * settingPitch + pad * 1.5f + f.body.lineHeight;
    const float bodyH = std::max(g_visibleActions * actionPitch, std::max(settingsH, 8 * linePitch));
    const float h = headH + tabH + bodyH + footH + pad * 3.5f;
    const float x1 = W - W * 0.02f, x0 = x1 - w;
    float y0 = H * 0.5f - h * 0.5f;
    if (y0 + h > limit)
        y0 = limit - h;
    y0 = std::max(y0, top);
    if (!hud2) // (who speaks, the warnings and the pad's list give way)
        hudplaces::Say(hudplaces::Who::Goals, {{x0, y0, x1, y0 + h}}, flclock::WallMs64());
    // the tabs' places, for both passes: across the width on the keyboard, between the bumpers' glyphs on the pad
    const float tabY = y0 + pad + headH, gh = hudsize::SignH(H), gw = kbm ? 0.0f : glyphs::Width(glyphs::LB, gh);
    const float tabX0 = kbm ? x0 + pad : x0 + pad + gw + pad;
    const float tabW = (kbm ? w - 2 * pad : w - 2 * (pad + gw + pad)) / TabCount - pad * 0.5f;
    auto tabX = [&](int t) { return tabX0 + static_cast<float>(t) * (tabW + pad * 0.5f); };
    const float contentY = tabY + tabH + pad;
    // HUD 2 (the maintainer, 7 Nov 2026: "bring it up to HUD 2 style and standards"; the Options page's HUD 2 pass is the model, hud2_skin.md 3): the
    // chrome in HUD 2's kit under the texts - one chamfered glass plate, the rule under the title, tab plates with the current one's yellow underline, the
    // one focus style (28 % active yellow over the row, the bar outside its left edge); the texts after it in HUD 2's colours. Without HUD 2 the classic panel
    if (hud2)
    {
        render::End(false);
        if (hud2kit::Begin(device, static_cast<int>(W), static_cast<int>(H), std::max(8, static_cast<int>(0.026f * H + 0.5f))))
        {
            namespace hk = hud2kit;
            hk::SetAlpha(1), hk::SetOffset(0, 0);
            hk::Plate(x0, y0, x1, y0 + h, H * 0.012f, hk::kTL | hk::kBR, 0.92f, hk::kChrome, 175 / 255.0f);
            hk::Line(x0 + pad, tabY - pad * 0.35f, x1 - pad, tabY - pad * 0.35f, std::max(1.0f, H * 0.0012f), hk::Argb(hk::kChrome, 0.3f));
            for (int t = 0; t < TabCount; ++t)
            {
                const bool cur = t == g_tab, lit = kbm && g_hotHover == kHotTab + t;
                hk::Plate(tabX(t), tabY, tabX(t) + tabW, tabY + tabH, H * 0.010f, hk::kTL | hk::kBR, 220 / 255.0f, hk::kChrome, (cur || lit ? 200 : 120) / 255.0f);
                if (cur)
                    hk::Line(tabX(t) + H * 0.012f, tabY + tabH - H * 0.004f, tabX(t) + tabW - H * 0.012f, tabY + tabH - H * 0.004f, H * 0.004f, hk::Argb(hk::kActive, 1));
            }
            float fy = -1, fh = 0;
            if (g_tab == Actions && g_focus >= g_scroll && g_focus - g_scroll < g_visibleActions && g_focus < static_cast<int>(g_actions.size()))
                fy = contentY + static_cast<float>(g_focus - g_scroll) * actionPitch, fh = actionPitch;
            else if (g_tab == Settings && g_focus >= 0 && g_focus < kSettingCount)
                fy = contentY + static_cast<float>(g_focus) * settingPitch, fh = settingPitch;
            if (fy >= 0)
            {
                const float fx0 = x0 + pad * 0.9f, fx1 = x1 - pad * 0.9f;
                hk::Rect(fx0, fy, fx1 - fx0, fh, hk::Argb(hk::kActive, 0.28f));
                hk::Rect(fx0 - H * 0.008f, fy, H * 0.005f, fh, hk::Argb(hk::kActive, 1));
            }
            hk::End();
        }
        render::Begin(f.label);
    }
    else
        uidraw::HudPanel(x0, y0, w, h, 0.92f, H, GetTickCount64() / 1000.0);
    const u32 ink = hud2 ? hud2kit::kInk : kHud, dim = hud2 ? hud2kit::kDim : kGrey, active = hud2 ? hud2kit::kActive : kHud;
    // the title
    float y = y0 + pad;
    render::SetFont(f.title);
    const std::wstring title = L"AUTOPILOT GOALS";
    uidraw::TextShadow(x0 + (w - render::TextWidth(f.title, title)) * 0.5f, y + (headH - f.title.lineHeight) * 0.5f, title,
                       Argb(ink, 0.95f), std::max(1.0f, H * 0.001f));
    if (kbm) // the close mark: its key, clickable
    {
        const float kh = hudsize::SignH(H);
        const float kw = KeyCap(f.body, 0, 0, kh, L"ESC", 0, H); // (measure: drawn transparent)
        const float kx = x1 - pad - kw, cy = y + headH * 0.5f;
        KeyCap(f.body, kx, cy, kh, L"ESC", Argb(g_hotHover == kHotClose ? kWhite : kHud, 0.9f), H);
        HotRect(kHotClose, kx - pad * 0.3f, cy - kh * 0.7f, kx + kw + pad * 0.3f, cy + kh * 0.7f);
    }
    y += headH;
    if (!kbm) // the bumpers at the tabs' sides
    {
        glyphs::Draw(glyphs::LB, x0 + pad + gw * 0.5f, y + tabH * 0.5f, gh, 0.9f);
        glyphs::Draw(glyphs::RB, x1 - pad - glyphs::Width(glyphs::RB, gh) * 0.5f, y + tabH * 0.5f, gh, 0.9f);
    }
    for (int t = 0; t < TabCount; ++t) // each clickable on the keyboard (Tab / Shift+Tab step them)
    {
        const bool lit = kbm && g_hotHover == kHotTab + t;
        if (hud2) // the plate is the HUD 2 pass's: the caption alone, the current one yellow
        {
            render::SetFont(f.label);
            const std::wstring cap = Fit(f.label, kTabNames[t], tabW - H * 0.01f);
            uidraw::TextShadow(tabX(t) + (tabW - render::TextWidth(f.label, cap)) * 0.5f, y + (tabH - f.label.lineHeight) * 0.5f, cap,
                               Argb(t == g_tab ? active : lit ? hud2kit::kInk : hud2kit::kChrome, 0.95f), std::max(1.0f, H * 0.001f));
        }
        else
            uikit::TabButton(f, tabX(t), y, tabW, tabH, H, kTabNames[t], t == g_tab, lit);
        if (kbm)
            HotRect(kHotTab + t, tabX(t), y, tabX(t) + tabW, y + tabH);
    }
    y += tabH + pad;
    const float left = x0 + pad * 1.6f, right = x1 - pad * 1.6f;
    if (g_tab == Actions)
    {
        const int n = static_cast<int>(g_actions.size());
        for (int i = g_scroll, vi = 0; i < n && vi < g_visibleActions; ++i, ++vi)
        {
            const ActionRow& r = g_actions[i];
            const float ry = y + vi * actionPitch;
            if (i == g_focus && !hud2) // (HUD 2: the focus is the pass's fill and bar)
                uidraw::FocusFrame(x0 + pad * 0.7f, ry, w - pad * 1.4f, actionPitch, H, Argb(uidraw::kFrame & 0xFFFFFF, 0.9f));
            render::SetFont(f.label);
            uidraw::TextShadow(left, ry + actionPitch * 0.08f, Fit(f.label, r.label, right - left),
                               Argb(!r.enabled ? dim : hud2 && i == g_focus ? active : ink, 0.95f), std::max(1.0f, H * 0.001f));
            render::SetFont(f.body);
            render::Text(left + H * 0.01f, ry + actionPitch * 0.08f + f.label.lineHeight, Fit(f.body, r.detail, right - left - H * 0.01f),
                         Argb(!r.enabled ? dim : hud2 ? hud2kit::kInk : kWhite, 0.85f));
            if (vi < kHotRows) // a click = DO NOW (the keyboard form; the mouse over a row focuses it)
                HotRect(kHotRow + vi, x0 + pad * 0.7f, ry, x1 - pad * 1.6f, ry + actionPitch);
        }
        if (n > g_visibleActions)
        {
            const float ax = x1 - pad * 0.9f, a = H * 0.009f;
            uidraw::Triangle(ax, y + a, a, 0, g_scroll > 0 ? uidraw::kText : uidraw::kDisabled);
            uidraw::Triangle(ax, y + g_visibleActions * actionPitch - a, a, 1,
                             g_scroll + g_visibleActions < n ? uidraw::kText : uidraw::kDisabled);
            HotRect(kHotUp, ax - a * 1.6f, y, ax + a * 1.6f, y + a * 3);
            HotRect(kHotDown, ax - a * 1.6f, y + g_visibleActions * actionPitch - a * 3, ax + a * 1.6f,
                    y + g_visibleActions * actionPitch);
        }
    }
    else if (g_tab == Queue)
    {
        render::SetFont(f.label);
        for (size_t i = 0; i < g_queue.size() && i < 10; ++i)
        {
            const bool note = i + 2 >= g_queue.size();
            render::Text(left, y + i * linePitch, Fit(f.label, g_queue[i], right - left), Argb(note ? (hud2 ? hud2kit::kDim : kDim) : ink, 0.95f));
        }
    }
    else
    {
        const SettingsBus* bus = Bus();
        for (int i = 0; i < kSettingCount; ++i)
        {
            const uimeta::Row* m = uimeta::FindRegistryRow("Autopilot", kSettingKeys[i]);
            uikit::RowGeom g;
            g.y = y + i * settingPitch;
            g.h = settingPitch;
            g.labelX = left + H * 0.03f;
            g.controlRight = right - H * 0.012f; // (the kit's focus frame reaches 0.015 H past the control column)
            g.controlLeft = right - 0.36f * H;
            g.sh = H;
            uikit::RowStyle st;
            st.focused = i == g_focus && !hud2; // (HUD 2: the pass's fill and bar, the row lit yellow as the Options page's)
            st.lit = hud2 && i == g_focus;
            const std::string v = Get(kSettingKeys[i]);
            st.enabled = bus && m && !v.empty();
            std::wstring label = m ? uikit::Widen(m->label) : uikit::Widen(kSettingKeys[i]);
            uikit::RowLabel(f, g, st, label);
            if (i < kHotRows) // a click = CHANGE (the next value)
                HotRect(kHotRow + i, x0 + pad * 0.7f, g.y, x1 - pad * 0.7f, g.y + g.h);
            if (!m || !st.enabled)
                uikit::RowPicker(f, g, st, L"NOT AVAILABLE");
            else if (m->kind == uimeta::Toggle)
                uikit::RowToggle(f, g, st, atof(v.c_str()) != 0);
            else
            {
                const int idx = atoi(v.c_str());
                uikit::RowPicker(f, g, st,
                                 idx >= 0 && idx < m->optionCount ? uikit::Widen(m->options[idx]) : uikit::Widen(v.c_str()));
            }
        }
        // the help line of the focused row
        if (const uimeta::Row* m = uimeta::FindRegistryRow("Autopilot", kSettingKeys[std::clamp(g_focus, 0, kSettingCount - 1)]))
        {
            render::SetFont(f.body);
            render::Text(left, y + kSettingCount * settingPitch + pad * 0.5f, Fit(f.body, uikit::Widen(m->help), right - left),
                         Argb(kDim, 0.95f));
        }
    }
    if (kbm || footPrompts) // the foot, one list (above): the keyboard's keys, or the pad's buttons on the classic HUD - glyph or cap and word, as the bar draws them
    {
        const float lineH = footLineH;
        float cy = y0 + h - pad - footH + f.body.lineHeight * 0.2f + lineH * 0.5f, kx = left;
        for (const PadItem& p : items)
        {
            if (kx > left && kx + padItemW(p) > right)
                kx = left, cy += lineH;
            const float alpha = p.enabled ? 0.9f : 0.4f;
            if (kbm)
                for (const std::wstring* k : {&p.k1, &p.k2})
                {
                    if (k->empty())
                        continue;
                    if (k != &p.k1)
                        kx += pad * 0.2f;
                    kx += KeyCap(f.body, kx, cy, footGlyphH, *k, Argb(kHud, alpha), H);
                }
            else
                for (glyphs::Id id : {p.a, p.b})
                {
                    if (id == glyphs::COUNT)
                        continue;
                    if (id != p.a)
                        kx += pad * 0.2f;
                    const glyphs::Id shown = glyphs::Menu(id);
                    const float gw2 = glyphs::Width(shown, footGlyphH);
                    glyphs::Draw(shown, kx + gw2 * 0.5f, cy, footGlyphH, alpha);
                    kx += gw2;
                }
            kx += pad * 0.4f;
            render::SetFont(f.body);
            render::Text(kx, cy - f.body.lineHeight * 0.5f, itemLabel(p), Argb(p.enabled ? kWhite : kDim, 0.85f));
            kx += static_cast<float>(render::TextWidth(f.body, itemLabel(p))) + pad * 1.4f;
        }
        if (kbm) // (the mouse's way, where the last line leaves room)
        {
            render::SetFont(f.body);
            const std::wstring click = L"CLICK A ROW";
            const float cw = static_cast<float>(render::TextWidth(f.body, click));
            if (kx + cw < right)
                render::Text(right - cw, cy - f.body.lineHeight * 0.5f, click, Argb(kDim, 0.9f));
        }
    }
    render::End(false);
}

bool Snapshot(lbmod::GoalView& out)
{
    out.open = g_open;
    out.rows.clear();
    if (!g_open)
        return false;
    out.tab = g_tab, out.focus = g_focus, out.first = g_scroll, out.title.clear();
    if (g_tab == Actions)
    {
        if (!g_queue.empty())
            out.title = g_queue[0]; // (the running goal's line: the QUEUE tab's first)
        for (const ActionRow& r : g_actions)
            out.rows.push_back({r.label, r.detail, r.enabled});
    }
    else if (g_tab == Queue)
    {
        for (const std::wstring& l : g_queue)
            if (!l.empty())
                out.rows.push_back({l, L"", true});
    }
    else
    {
        const SettingsBus* bus = Bus();
        for (int i = 0; i < kSettingCount; ++i)
        {
            const uimeta::Row* m = uimeta::FindRegistryRow("Autopilot", kSettingKeys[i]);
            const std::string v = Get(kSettingKeys[i]);
            lbmod::GoalRow r{uikit::Widen(m ? m->label : kSettingKeys[i]), L"NOT AVAILABLE", bus && m && !v.empty()};
            const int at = atoi(v.c_str());
            if (r.ready)
                r.line = m->kind == uimeta::Toggle ? (atof(v.c_str()) != 0 ? L"ON" : L"OFF") : uikit::Widen(at >= 0 && at < m->optionCount ? m->options[at] : v.c_str());
            out.rows.push_back(r);
            if (m && i == g_focus)
                out.title = uikit::Widen(m->help);
        }
    }
    return true;
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    if (what == "open")
        Open();
    else if (what == "close")
        Close();
    else if (what == "toggle")
        Toggle();
    else if (what == "tab")
    {
        int t = 0;
        in >> t;
        g_tab = std::clamp(t, 0, TabCount - 1);
        g_focus = g_scroll = 0;
        Rebuild();
    }
    else if (what == "up")
        MoveFocus(-1);
    else if (what == "down")
        MoveFocus(+1);
    else if (what == "a")
    {
        if (g_tab == Actions && g_focus < static_cast<int>(g_actions.size()))
            DoNow(g_actions[g_focus]);
        else if (g_tab == Settings)
            ActOnSetting(g_focus, 0);
    }
    else if (what == "left")
        ActOnSetting(g_focus, -1);
    else if (what == "right")
        ActOnSetting(g_focus, +1);
    else if (what == "x" || what == "y")
        events::Push("goals: no queue - %s is not available yet", what == "x" ? "QUEUE" : "DO NEXT");
    else if (what == "rebuild")
        Rebuild();
    else if (what == "click") // goals click <slot>: a click as the host routes it (the keyboard + mouse form's logic half)
    {
        int slot = -1;
        in >> slot;
        OnHotspot(slot);
    }
    else if (what != "state" && !what.empty())
        return "goals: open | close | toggle | tab <0-2> | up | down | a | x | y | left | right | rebuild | click <slot> | state";
    std::ostringstream o;
    o << "goals open=" << g_open << " tab=" << text::Utf8(kTabNames[g_tab]) << " focus=" << g_focus
      << " visibleActions=" << g_visibleActions << " hudTop=" << g_hudTop
      << " ap=" << (autopilot::Active() ? autopilot::ModeName(autopilot::Current()) : "off")
      << " objective=" << autopilot::ObjectiveOn() << " bus=" << (Bus() ? Bus()->Count() : -1) << " form="
      << (Kbm() ? "kbm" : "pad") << " clickbox=" << g_hotPushed << " hover=" << g_hotHover << "\n";
    if (g_hotPushed)
    {
        o << "hotspots:";
        for (int i = 0; i < kHotSlots; ++i)
            if (g_hot[i].shown)
                o << " " << i << "(" << g_hot[i].x0 << "," << g_hot[i].y0 << "-" << g_hot[i].x1 << "," << g_hot[i].y1 << ")";
        o << "\n";
    }
    o << "actions:";
    for (size_t i = 0; i < g_actions.size(); ++i)
        o << (g_tab == Actions && static_cast<int>(i) == g_focus ? "\n > " : "\n   ") << text::Utf8(g_actions[i].label)
          << " | " << text::Utf8(g_actions[i].detail) << (g_actions[i].enabled ? "" : " (greyed)");
    o << "\nqueue:";
    for (const std::wstring& l : g_queue)
        o << "\n   " << text::Utf8(l);
    o << "\nsettings:";
    for (int i = 0; i < kSettingCount; ++i)
        o << (g_tab == Settings && i == g_focus ? "\n > " : "\n   ") << kSettingKeys[i] << " = " << Get(kSettingKeys[i]);
    return o.str() + "\n";
}
} // namespace goals
