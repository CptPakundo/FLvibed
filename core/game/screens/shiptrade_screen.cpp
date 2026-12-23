// The ship dealer page's reads and actions: shiptrade_screen.h. The reads are basepage.cpp's ReadShips, the ship dealer's part
// of its Update and what its DrawShips read as it drew; the actions its ShipPick / ShipBuy and the close; the 3D view's
// ViewBack, ShipTurn, ShipZoom and HoldWheel; all moved unchanged (audit 70b F3c).
#include "shiptrade_screen.h"

#include "clock.h"

#include "parked.h"
#include "screen_rules.h"
#include "game/baseinfo.h"
#include "game/choices/choices.h"
#include "game/dealers.h"
#include "game/equip_rules.h"
#include "game/fl.h"
#include "game/gamedata.h"
#include "game/hostcalls.h"
#include "game/room.h"
#include "flexe.h"
#include "hook.h"
#include "safemem.h"
#include "text.h"
#include "ui/ui.h" // (Project: a place on the screen in the UI's units)
#include "ui/views.h"
#include "ui/winplates.h"

#include <cmath>

namespace shiptradescreen
{
// The window's own fields (docs\research\neuronet-windows-facts.md): the ships' prices +0x3A8, their count +0x3CC, the chosen
// +0x3D0, their status +0x3FC (1 the level, 2 the standing), their level +0x408, the budget (cash and the trade-in) +0x3A4.
constexpr u32 kPrice = 0x3A8, kCount = 0x3CC, kChosen = 0x3D0, kStatus = 0x3FC, kLevel = 0x408, kBudget = 0x3A4;
static u32 g_soonAt = 0; // a pick asks the ships to be read again at this time (GetTickCount), 0 none

static u32 R32(u32 a)
{
    u32 v = 0;
    safemem::Read(a, &v, 4);
    return v;
}

static void ReadShips(Model& m, u32 ship)
{
    std::vector<Offer> offers;
    const int n = std::min(3, static_cast<int>(R32(ship + kCount)));
    for (int i = 0; i < n; ++i)
    {
        Offer o;
        o.price = static_cast<int>(R32(ship + kPrice + 4 * i));
        const int status = static_cast<int>(R32(ship + kStatus + 4 * i));
        o.refusal = status == 1 ? 1 : status == 2 ? 2 : o.price > static_cast<int>(R32(ship + kBudget)) ? 3 : 0;
        o.level = static_cast<int>(R32(ship + kLevel + 4 * i));
        char name[40];
        sprintf_s(name, "ShipTraderShipName%d", i);
        winplates::TextOf(uiclick::FindVisible(name), o.name);
        sprintf_s(name, "ShipTraderShipClass%d", i);
        winplates::TextOf(uiclick::FindVisible(name), o.kind);
        offers.push_back(o);
    }
    m.offers.swap(offers);
    m.sel = static_cast<int>(R32(ship + kChosen));
    if (m.sel >= static_cast<int>(m.offers.size()))
        m.sel = -1;
}

// ---- the actions: the window's own buttons
static u32 RowCtl(int i)
{
    char name[40];
    sprintf_s(name, "ShipTraderShipNameFrame%d", i);
    return uiclick::FindVisible(name);
}
// A ship chosen: its frame clicked; the ships read again soon (the window's choice shows in its fields).
static bool Pick(u32, int i)
{
    const u32 c = RowCtl(i);
    if (c)
        uiclick::Click(c);
    g_soonAt = (flclock::WallMs() + 50) | 1;
    return c != 0;
}
static int BuyMay(const void* model, int)
{
    const Model& m = *static_cast<const Model*>(model);
    const Offer* o = m.Chosen();
    return o && o->refusal == 0 ? 0 : 1; // (no ship chosen, or the game would refuse it: CanBuy's model half)
}
static bool Buy(u32, int)
{
    if (!uiclick::FindVisible("ShipTraderBuyButton") || room::NNWindowBusy())
        return false;
    uiclick::Click(uiclick::FindVisible("ShipTraderBuyButton"));
    return true;
}
static bool Close(u32, int) { return screens::PressClose(kCloseButton); }

const screens::ActionDesc kActions[] = {
    {kActPick, "pick", L"SHIP", nullptr, nullptr, nullptr, Pick, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr, false,
     screens::Answer::Now, 0, nullptr, nullptr},
    {kActBuy, "buy", L"BUY THIS SHIP", nullptr, BuyMay, nullptr, Buy, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr, false,
     screens::Answer::Now, 0, nullptr, nullptr},
    {kActClose, "close", L"CLOSE", nullptr, nullptr, nullptr, Close, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr, false,
     screens::Answer::Now, 0, nullptr, nullptr},
};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);
const hk::Sym* const kWindowClass = &exe::VtShipTrader;

// ---- the reads
uint64_t Stamp()
{
    static uint64_t frames = 0;
    return ++frames;
}

bool Read(Model& m, u32 root)
{
    if (room::NNWindowBusy() || !root)
        return false;
    const u32 now = flclock::WallMs();
    if (g_soonAt)
        m.rowsDue = g_soonAt, g_soonAt = 0;
    if (m.rowsDue != 0 && static_cast<int>(now - m.rowsDue) < 0) // (0: the open's first read, at once)
        return false;
    m.rowsDue = (now + 400) | 1;
    ReadShips(m, root);
    // No ship chosen (the open): the first one picked, and read back at once. The row's click runs the window's own 0x26 to its handler, whose 0x4B8A00
    // writes the choice (+0x3D0) before it returns, so the page shows the ship from this read: it showed "no ship" until the "soon" read 50 ms on, 3-4
    // frames at every open (audit 332_ T7, 342_). A pick that did not take reads -1 again and waits for that read, as before.
    if (const int at = screens::EntryRow(m.sel, static_cast<int>(m.offers.size())); at != m.sel)
    {
        m.cardFirst = 0, Pick(root, at);
        ReadShips(m, root);
    }
    if (g_soonAt) // (the pick's "soon" is this read's next)
        m.rowsDue = g_soonAt, g_soonAt = 0;
    return true;
}

void ReadFrame(Model& m, u32 root)
{
    m.devicePad = views::DevicePad();
    m.credits = baseinfo::Credits(), m.budget = static_cast<int>(R32(root + kBudget)), m.hull = baseinfo::HullTradeIn();
    m.own = baseinfo::ShipName();
    m.canBuy = CanBuy(m);
    m.need.clear(), m.nStats = 0, m.compare = false;
    const Offer* o = m.Chosen();
    if (!o)
        return;
    // the chosen ship's need against the player's own value, in the equipment card's form (issue 56; the row has no room for it
    // beside the class word). A refusal by standing has no number of the game's: the standing with the base's owners alone, in
    // the equipment rows' form.
    const int level = baseinfo::PlayerLevel();
    const gamedata::BaseFacts& base = gamedata::Base(fl::PlayerBase());
    float standing = 0;
    if (o->refusal == 1 && level >= 0)
        m.need = dealers::NeedLevel(o->level) + L" \xB7 YOU: LEVEL " + std::to_wstring(level);
    else if (o->refusal == 2 && !base.owner.empty() && baseinfo::Standing(base.owner.c_str(), standing))
        m.need = L"REFUSED \xB7 YOU: REP " + screens::RepWord(standing);
    // the card: a new ship's from its top
    const gamedata::ShipFacts s = gamedata::ShipNamed(o->name), mine = gamedata::Ship(baseinfo::ShipArch());
    if (s.arch != m.cardArch)
    {
        m.cardArch = s.arch, m.cardFirst = 0;
        m.cardText = text::InfoCard(s.infoIds[1]);
    }
    // the numbers against the player's
    m.compare = mine.ok;
    const auto stat = [&](const wchar_t* label, float value, float theirs)
    {
        Stat& r = m.stats[m.nStats++];
        r.label = label, r.mine = equiprules::ValueWord(value), r.diff.clear(), r.verdict = kSame;
        if (!m.compare)
            return;
        const equiprules::Stat e{label, value, 1, L""};
        const equiprules::Verdict j = equiprules::Judge(e, theirs);
        wchar_t b[24];
        if (j == equiprules::Verdict::Same)
            swprintf_s(b, L"=");
        else
            swprintf_s(b, L"%+.0f", value - theirs);
        r.diff = b, r.verdict = j == equiprules::Verdict::Better ? kBetter : j == equiprules::Verdict::Worse ? kWorse : kSame;
    };
    stat(L"ARMOR", s.hull, mine.hull);
    stat(L"CARGO SPACE", s.hold, mine.hold);
    stat(L"GUN MOUNTS", static_cast<float>(s.guns), static_cast<float>(mine.guns));
    stat(L"TURRET MOUNTS", static_cast<float>(s.turrets), static_cast<float>(mine.turrets));
    stat(L"BEST GUN CLASS", static_cast<float>(s.gunClass), static_cast<float>(mine.gunClass));
    stat(L"BEST SHIELD CLASS", static_cast<float>(s.shieldClass), static_cast<float>(mine.shieldClass));
    stat(L"NANOBOTS", s.nanobots, mine.nanobots);
    stat(L"SHIELD BATTERIES", s.batteries, mine.batteries);
    stat(L"TORPEDO MOUNTS", static_cast<float>(s.torpedoes), static_cast<float>(mine.torpedoes));
}

bool CanBuy(const Model& m) { return m.sel >= 0 && uiclick::FindVisible("ShipTraderBuyButton") != 0 && m.offers[m.sel].refusal == 0; }
bool CanBuyNow()
{
    Model m;
    const u32 root = uiclick::FindVisible(kWindowName);
    return root && (ReadShips(m, root), CanBuy(m));
}
u32 EntryCtl()
{
    Model m;
    const u32 root = uiclick::FindVisible(kWindowName);
    if (!root)
        return 0;
    ReadShips(m, root);
    const int at = screens::EntryRow(m.sel, static_cast<int>(m.offers.size()));
    return at < 0 ? 0 : RowCtl(at);
}

// ---- the 3D view
// The game's 3D view stays the game's: the window goes off the screen, the view comes back to the page's place, a hole in the
// ground over it. (it has no rectangle: it goes where the window goes, by its own position call, so it is called back)
static float g_hole[4] = {};
static bool g_holeSet = false;
static u32 g_viewOf = 0;   // the view whose own height below is of
static float g_viewY = 0;  // ... where its window put it, the UI's units
void SetHole(const float* rect)
{
    g_holeSet = rect && rect[2] > rect[0] && rect[3] > rect[1];
    for (int i = 0; i < 4; ++i)
        g_hole[i] = g_holeSet ? rect[i] : 0;
}
// The view (ShipViewControl, exe::VtShipView; the decompiled source's ship_view_control.cpp) draws in a viewport of its own: its place +0x60,
// its hardpoint's +0x47C and its offset +0x488, less and more its half size +0x470, put on the screen by the UI camera each Update
// (0x586310; a corner off the screen's left or top: it is not drawn). So the half size of a room IS that room, and cuts the ship at its edge
constexpr u32 kViewSize = 0x470, kViewAttach = 0x47C, kViewOffset = 0x488, kViewAmbient = 0x448, kViewWorld = 0x38C, kViewPlace = 0x3B0, kViewDirty = 0x3BC,
              kViewFov = 0x4B4, kViewScreen = 0x494, kViewShip = 0x334;
static float g_ownSize[3] = {};  // ... its window's own half size and ambient light, given back with the room
static u32 g_ownAmbient = 0;
static float g_ownPlace[3] = {}; // ... where the game's own framing had the camera for the ship it shows
static u32 g_framed = 0;         // ... in this view, FrameShip having moved it (0: it stands there)
static float g_fit = 0;          // the distance FrameShip last framed a ship at (the test surface)
// (a room's ship is read by its colours: the view's own lights alone, over black, leave the sides turned from them black)
constexpr u32 kRoomAmbient = 0xFF5C5C5C;
static void PutF(u32 at, float v) { *reinterpret_cast<float*>(static_cast<uintptr_t>(at)) = v; } // (the view's own fields, read before)
void ViewBack()
{
    const u32 view = uiclick::Find("ShipTrader3DShip");
    float pos[3] = {}, size[3] = {};
    u32 ambient = 0;
    if (!view || !safemem::Read(view + 0x60, pos, sizeof(pos)) || !safemem::Read(view + kViewSize, size, sizeof(size)) || !safemem::Read(view + kViewAmbient, &ambient, 4))
        return;
    if (view != g_viewOf)
        g_viewOf = view, g_viewY = pos[1], memcpy(g_ownSize, size, sizeof(size)), g_ownAmbient = ambient;
    float to[2] = {0, g_viewY}, half[2] = {g_ownSize[0], g_ownSize[1]};
    float base[6] = {}, at[2] = {}, unit[2] = {}; // (its hardpoint's place, its offset)
    const bool room = g_holeSet && exe::VtShipView.is(R32(view)) && safemem::Read(view + kViewAttach, base, sizeof(base)) &&
                      ui::Project(0, 0, base[2] + base[5] + pos[2], at[0], at[1]) && ui::Project(1, 1, base[2] + base[5] + pos[2], unit[0], unit[1]) &&
                      fabsf(unit[0] - at[0]) > 1 && fabsf(unit[1] - at[1]) > 1;
    for (int k = 0; room && k < 2; ++k)
    {
        const float per = unit[k] - at[k], a = (g_hole[k] - at[k]) / per, b = (g_hole[k + 2] - at[k]) / per;
        half[k] = (b - a) / 2, to[k] = (a + b) / 2 - base[k] - base[k + 3];
    }
    for (u32 k = 0; k < 2; ++k)
        if (size[k] != half[k])
            PutF(view + kViewSize + 4 * k, half[k]);
    if (const u32 light = room ? kRoomAmbient : g_ownAmbient; ambient != light)
        *reinterpret_cast<u32*>(static_cast<uintptr_t>(view + kViewAmbient)) = light;
    if (!g_holeSet && g_framed) // (the old page in its place: the game's framing again)
    {
        for (u32 k = 0; g_framed == view && k < 3; ++k)
            PutF(view + kViewPlace + 4 * k, g_ownPlace[k]);
        *reinterpret_cast<u8*>(static_cast<uintptr_t>(view + kViewDirty)) = 1;
        g_framed = 0;
    }
    const float near_ = room ? 0.0002f : 0.01f; // (a room's edge to a pixel)
    if (fabsf(pos[0] - to[0]) < near_ && fabsf(pos[1] - to[1]) < near_)
        return;
    pos[0] = to[0], pos[1] = to[1];
    reinterpret_cast<void(__thiscall*)(u32, const float*)>(R32(R32(view) + 0x14))(view, pos);
}
int ViewShip()
{
    const u32 view = ViewCtl();
    return view ? static_cast<int>(R32(view + kViewShip)) : -1;
}
// The camera of the view stands on its ship's one side (0x585630: its world turn +0x38C by rows, its columns right, up and back; its place
// +0x3B0; its lens +0x4B4, the half angle up and down) and looks at what is in front of it, so only its place is ours to say
bool FrameShip(u32 key, const float (*pts)[3], int n, const float turn[9], const float place[3], float zoom)
{
    const u32 view = ViewCtl();
    float w[9] = {}, fov = 0;
    if (!view || !g_holeSet || n < 1 || !safemem::Read(view + kViewWorld, w, sizeof(w)) || !safemem::Read(view + kViewFov, &fov, 4) || !(fov > 1 && fov < 80))
        return false;
    float lo[3], hi[3], mid[3], at[3];
    for (int k = 0; k < 3; ++k)
    {
        lo[k] = hi[k] = pts[0][k];
        for (int i = 1; i < n; ++i)
            lo[k] = std::min(lo[k], pts[i][k]), hi[k] = std::max(hi[k], pts[i][k]);
        mid[k] = (lo[k] + hi[k]) / 2;
    }
    const auto turned = [&](const float v[3], float out[3]) {
        for (int k = 0; k < 3; ++k)
            out[k] = turn[k * 3] * v[0] + turn[k * 3 + 1] * v[1] + turn[k * 3 + 2] * v[2];
    };
    turned(mid, at);
    static float wrote[3] = {}; // (a place that stands there and is not the one written last is the game's framing: a ship it took up)
    float stood[3] = {};
    if (!safemem::Read(view + kViewPlace, stood, sizeof(stood)))
        return false;
    if (g_framed != view || memcmp(stood, wrote, sizeof(stood)) != 0)
        g_framed = view, memcpy(g_ownPlace, stood, sizeof(stood));
    const float high = g_hole[3] - g_hole[1], wide = g_hole[2] - g_hole[0];
    static std::vector<float> p; // its points as the eye has them, from its middle: across, up, toward the eye
    float reach = 0, off[2] = {};
    p.clear();
    for (int i = 0; i < n; ++i)
    {
        float own[3] = {pts[i][0] - mid[0], pts[i][1] - mid[1], pts[i][2] - mid[2]}, q[3];
        turned(own, q), reach = std::max(reach, sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]));
        for (int c = 0; c < 3; ++c)
            p.push_back(w[c] * q[0] + w[3 + c] * q[1] + w[6 + c] * q[2]);
    }
    if (!std::isfinite(reach) || !(reach > 0))
        return false;
    const float lens = high / 2 / tanf(fov * 3.14159265f / 180), want = kShipShare * std::min(high, wide);
    // (how long the picture is along `c` from `away`, the eye gone sideways till it stands in the room's middle)
    const auto side = [&](size_t c, float away) {
        float lo_ = -reach, hi_ = reach, a = 0, b = 0;
        for (int k = 0; k < 20; ++k)
        {
            off[c] = (lo_ + hi_) / 2, a = 1e9f, b = -1e9f;
            for (size_t i = 0; i + 2 < p.size(); i += 3)
            {
                const float v = lens * (p[i + c] - off[c]) / (away - p[i + 2]);
                a = std::min(a, v), b = std::max(b, v);
            }
            (a + b > 0 ? lo_ : hi_) = off[c];
        }
        return b - a;
    };
    static u32 fitOf = 0;
    static float fitHigh = 0, fitWide = 0;
    static int fresh = 0; // (a new ship's first frames: the game turns it to where it starts in one of them)
    if (key != fitOf || high != fitHigh || wide != fitWide)
        fresh = 5;
    if (fresh > 0)
    {
        --fresh;
        // its picture's larger side takes kShipShare of the room's smaller one: nearer or farther till it does, by halves (nearer is
        // always larger; a long hull's near end grows too fast for a step by ratio)
        float near_ = 1.05f * reach, far_ = 40 * reach; // (no point of it is farther than `reach` from its middle: all stand before the eye)
        for (int k = 0; k < 20; ++k)
        {
            const float away = (near_ + far_) / 2, across = side(0, away), up = side(1, away);
            (std::max(across, up) > want ? near_ : far_) = away;
        }
        fitOf = key, fitHigh = high, fitWide = wide, g_fit = far_;
    }
    constexpr float kNear = 3.2f; // (its near plane stands at 3)
    const float dist = std::max(g_fit * zoom, reach + kNear);
    (void)side(0, dist), (void)side(1, dist); // (however it is turned, and from however near, in the room's middle)
    for (u32 k = 0; k < 3; ++k)
        wrote[k] = place[k] + at[k] + w[k * 3] * off[0] + w[k * 3 + 1] * off[1] + w[k * 3 + 2] * dist, PutF(view + kViewPlace + 4 * k, wrote[k]);
    *reinterpret_cast<u8*>(static_cast<uintptr_t>(view + kViewDirty)) = 1;
    return true;
}
std::string HoleSaid()
{
    const u32 view = ViewCtl();
    int r[4] = {};
    if (!view || !safemem::Read(view + kViewScreen, r, sizeof(r)))
        return "view=none";
    char s[120];
    sprintf_s(s, "view=%d,%d,%d,%d fit=%.1f light=%08X", r[0], r[1], r[2], r[3], g_fit, R32(view + kViewAmbient));
    return s;
}

// The pad's stick turns the game's ship view as its mouse drag does (ShipViewControl, exe::VtShipView; drag 0x584C80, decompiled 7 Nov 2026): yaw +0x520 and
// pitch +0x524 in degrees, wrapped to +-360, yaw's sense flipped past 180 of pitch; copied to the live YPR +0x37C / +0x380; the matrix +0x358 it draws by
// rebuilt the same way (Ry(yaw), then Rx(pitch); roll stays 0). No easing pair: what is written stands, and a later mouse drag goes on from it.
void Turn(float rx, float ry, float dt)
{
    constexpr float kDead = 0.2f, kYawRate = 180.0f, kPitchRate = 120.0f, kDeg = 3.14159265f / 180.0f;
    const float sx = fabsf(rx) > kDead ? rx : 0, sy = fabsf(ry) > kDead ? ry : 0;
    const u32 view = uiclick::Find("ShipTrader3DShip");
    if ((sx == 0 && sy == 0) || !view || !exe::VtShipView.is(R32(view)))
        return;
    float yp[2] = {};
    if (!safemem::Read(view + 0x520, yp, sizeof(yp)) || !std::isfinite(yp[0]) || !std::isfinite(yp[1]))
        return;
    const auto wrap = [](float a) { while (a > 360) a -= 360; while (a < -360) a += 360; return a; };
    const float yaw = wrap(yp[0] + (fabsf(yp[1]) > 180 ? -1.0f : 1.0f) * sx * kYawRate * dt), pitch = wrap(yp[1] - sy * kPitchRate * dt); // (stick down as a drag down)
    float mtx[9] = {};
    const float cy = cosf(yaw * kDeg), syw = sinf(yaw * kDeg), cp = cosf(pitch * kDeg), sp = sinf(pitch * kDeg);
    mtx[4] = 1, mtx[0] = mtx[8] = cy, mtx[2] = syw, mtx[6] = -syw;
    for (int k = 0; k < 3; ++k)
    {
        const float a = mtx[3 + k], b = mtx[6 + k];
        mtx[3 + k] = cp * a - sp * b, mtx[6 + k] = a * sp + cp * b;
    }
    const auto put = [view](u32 off, float v) { *reinterpret_cast<float*>(static_cast<uintptr_t>(view + off)) = v; }; // (the view's own fields, read just above)
    put(0x520, yaw), put(0x524, pitch), put(0x37C, yaw), put(0x380, pitch);
    for (u32 i = 0; i < 9; ++i)
        put(0x358 + i * 4, mtx[i]);
}

// The ship's zoom is HDE's, not the game's (flplusplus: its handler in the view's wheel slot vt[0x48] adds speed x notches to +0x3EC, negative = farther,
// clamped by its ini's min / max; research\repos\flplusplus src\shippreviewscroll.cpp). The triggers move that field each frame, smoothly (the maintainer, 7 Nov 2026:
// the wheel's notches were stepped). No such plugin in the slot: no zoom, no prompt.
u32 ViewCtl()
{
    const u32 view = uiclick::Find("ShipTrader3DShip");
    return view && exe::VtShipView.is(R32(view)) ? view : 0;
}
bool Zoomable()
{
    const u32 view = ViewCtl();
    HMODULE in = nullptr;
    return view && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                      reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(R32(R32(view) + 0x48))), &in) &&
           in != GetModuleHandleA(nullptr);
}
void Zoom(float lt, float rt, float dt)
{
    static bool read = false;
    static float speed = 3, nearest = 0, farthest = 100;
    if (!read)
    {
        read = true;
        char path[MAX_PATH] = {}, v[32] = {};
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        if (char* slash = strrchr(path, '\\'))
            strcpy_s(slash + 1, path + MAX_PATH - (slash + 1), "flplusplus.ini");
        strcpy_s(path, choices::FileOr(std::string(path)).c_str());
        const auto num = [&](const char* key, float def)
        {
            GetPrivateProfileStringA("flplusplus", key, "", v, sizeof(v), path);
            return v[0] ? static_cast<float>(atof(v)) : def;
        };
        speed = num("ship_preview_scrolling_speed", 3), nearest = num("ship_preview_scrolling_min_distance", 0), farthest = std::max(nearest, num("ship_preview_scrolling_max_distance", 100));
        GetPrivateProfileStringA("flplusplus", "ship_preview_scrolling_inverse", "", v, sizeof(v), path);
        if (!_stricmp(v, "true") || !strcmp(v, "1"))
            speed = -speed;
    }
    const float t = (rt > 0.1f ? rt : 0) - (lt > 0.1f ? lt : 0); // RT in (the field toward 0), LT out
    const u32 view = ViewCtl();
    float z = 0;
    if (t == 0 || !Zoomable() || !safemem::Read(view + 0x3EC, &z, 4) || !std::isfinite(z))
        return;
    z = std::max(-farthest, std::min(-nearest, z + t * speed * 8.0f * dt)); // (8 notches' worth a second at a full trigger)
    *reinterpret_cast<float*>(static_cast<uintptr_t>(view + 0x3EC)) = z;
}

bool OverShip()
{
    const float H = winplates::g_H, W = winplates::g_W, mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    if (g_holeSet)
        return mx >= g_hole[0] && mx < g_hole[2] && my >= g_hole[1] && my < g_hole[3];
    return fabsf(mx - W / 2) <= kShipHoleHalfW * H && my >= kShipHoleTop * H && my <= kShipHoleFoot * H;
}

static bool g_wheelHeld = false;
void HoldWheel(bool on)
{
    if (on != g_wheelHeld && hostcalls::g.HoldRealWheel)
        hostcalls::g.HoldRealWheel(on), g_wheelHeld = on;
}
} // namespace shiptradescreen
