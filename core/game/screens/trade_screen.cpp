// The trade window's reads and presses: trade_screen.h. NN_Trade's offsets, its lists' and its rows': the decompiled sources' nn_trade.h and
// trade_equip_list.h, checked on the code 0x4BE670-0x4C3910 of the 1.1 exe and HD Edition 0.7.1's and 0.8's (the same bytes but for the padding
// between functions). docs\game\multiplayer.md "The trade window".
#include "trade_screen.h"

#include "flexe.h"
#include "game/dealers.h"
#include "game/room.h"
#include "hook.h"
#include "safemem.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace tradescreen
{
using namespace winplates;

namespace
{
// the window
constexpr u32 kLists[kSides] = {0x330, 0x334, 0x338};
constexpr u32 kTradeClose = 0x340, kAmountBar = 0x34C, kAmountAccept = 0x354, kAmountReject = 0x358, kAmountNow = 0x364, kCardClose[2] = {0x380, 0x36C}, kMode = 0x390,
              kPlayerName = 0x398, kTargetName = 0x39C, kPlayerUsed = 0x3C0, kTargetUsed = 0x3E8, kTargetHold = 0x3F0, kPlayerText = 0x410, kTargetText = 0x414,
              kAcceptButton = 0x41C, kAskedLine = 0x424, kAskedItem = 0x428, kTargetShip = 0x42C;
constexpr u32 kModeBrowse = 2, kModeAmount = 3;
// a list, its rows
constexpr u32 kBar = 0x08, kRowsBegin = 0x14, kRowsEnd = 0x18, kItems = 0x20, kItemCount = 0x28, kVisible = 0x30, kSelectMode = 0x5D;
constexpr u32 kRowOwner = 0x04, kRowButton = 0x0C, kRowItem = 0x24, kRowUsed = 0x28;
// a bar (ScrollControl)
constexpr u32 kBarLeast = 0x658, kBarMost = 0x65C, kBarValue = 0x664;
// the messages a control and the window take at vt[0xA8]
constexpr u32 kMsgScroll = 0x3E, kMsgBarValue = 0x38;
constexpr u32 kGreen = 0xC000FF00;                  // (SetTargetAccepted 0x4C2620 and SetPlayerAccepted 0x4C2690: R, G, B, A = 00 FF 00 C0 once accepted, FF 00 00 C0 not)
constexpr int kMostItems = 512, kMostRows = 64;     // (a list longer than these is not one of the window's)

// The window whose X was pressed here: it stands on until the server answers, its X off (0x340; the bit that says so is not to be read: Press)
u32 g_closed = 0;
u32 g_stood = 0; // the window at the last look, and how many came and went (Visit)
unsigned g_visit = 0;
int g_blind = 0; // TEST ONLY (Blind)

bool IsTrade(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtTrade.is(vt);
}
bool F64(u32 a, float& v)
{
    double d = 0;
    if (!RBytes(a, &d, sizeof d) || !std::isfinite(d) || fabs(d) > 1e9)
        return false;
    v = static_cast<float>(d);
    return true;
}
bool ItemAt(u32 at, Item& e)
{
    u32 count = 0;
    if (!at || !RBytes(at + 2, &e.id, 2) || !R32(at + 4, e.arch) || !RBytes(at + 0x10, &e.health, 4) || !R32(at + 0x14, count))
        return false;
    e.count = static_cast<int>(count);
    e.health = std::isfinite(e.health) ? std::clamp(e.health, 0.0f, 1.0f) : 1.0f;
    return true;
}
struct Held : Item
{
    u32 at = 0; // the game's record of it
};
// A list's entries in their order. False: it is not one
bool ItemsOf(u32 root, Side side, std::vector<Held>& out)
{
    u32 list = 0, head = 0, n = 0, size = 0;
    if (!R32(root + kLists[side], list) || !list || !R32(list + kItems + 4, head) || !head || !R32(list + kItemCount, size) || size > kMostItems || !R32(head, n))
        return false;
    for (u32 i = 0; n && n != head; ++i)
    {
        Held e;
        e.at = n + 8;
        if (i >= size || !ItemAt(e.at, e) || !R32(n, n))
            return false;
        out.push_back(e);
    }
    return out.size() == size;
}
bool Accepted(u32 root, u32 text, bool& on)
{
    u32 ctl = 0, vt = 0, colour = 0;
    const bool ok = R32(root + text, ctl) && ctl && R32(ctl, vt) && exe::VtTitleText.is(vt) && R32(ctl + kColour, colour);
    on = ok && colour == kGreen;
    return ok;
}
// A message to a control or a window, as the game's own code sends it: vt[0xA8], three arguments
bool Tell(u32 ctl, u32 msg, u32 a, u32 b)
{
    __try
    {
        reinterpret_cast<u32(__thiscall*)(u32, u32, u32, u32)>((*reinterpret_cast<void***>(ctl))[0xA8 / 4])(ctl, msg, a, b);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool Press(u32 root, u32 button)
{
    u32 ctl = 0;
    // (by the shown bit: a window out of sight is without the one the game turns a button off by, modules\hud\src\pages\sight.h)
    return R32(root + button, ctl) && ctl && Shown(ctl) && uiclick::Click(ctl);
}
bool ModeIs(u32 root, u32 mode)
{
    u32 now = 0;
    return R32(root + kMode, now) && now == mode;
}
// An info card of the window's own stands open (only from before HUD 2 drew the window): it takes the rows' presses, so it is closed first
bool CardShut(u32 root, Side side)
{
    u32 list = 0;
    u8 on = 0;
    if (side == kMine)
        return true;
    if (!R32(root + kLists[side], list) || !list || !R8(list + kSelectMode, on))
        return false;
    return !on || (Press(root, kCardClose[side == kCargo]) && R8(list + kSelectMode, on) && !on);
}
} // namespace

u32 Open()
{
    u32 root = 0;
    if (!(exe::TradeWindow.ok() && exe::VtTrade.ok() && exe::VtTitleText.ok() && R32(exe::TradeWindow.get(), root) && IsTrade(root)))
        root = 0;
    g_closed = g_closed == root ? g_closed : 0;
    return root;
}
unsigned Visit()
{
    if (const u32 root = Open(); root != g_stood)
        g_stood = root, ++g_visit;
    return g_visit;
}
void Step()
{
    (void)Visit();
    TestStep();
}
u32 OverFlight()
{
    const u32 root = Open();
    u8 st = 0;
    return root && R8(root + kState, st) && (st & 1) && !(st & 8) ? root : 0;
}
int Blind(int n) { return std::exchange(g_blind, n); }

bool Read(Model& m)
{
    m = Model();
    const u32 root = Open();
    if (!root || (g_blind > 0 && g_blind--))
        return false;
    for (int s = 0; s < kSides; ++s)
    {
        std::vector<Held> held;
        if (!ItemsOf(root, static_cast<Side>(s), held))
            return false;
        m.items[s].assign(held.begin(), held.end());
    }
    u32 mode = 0, ctl = 0;
    if (!R32(root + kMode, mode) || (mode != kModeBrowse && mode != kModeAmount) || !R32(root + kTargetShip, m.ship) || !F64(root + kPlayerUsed, m.used) ||
        !F64(root + kTargetUsed, m.theirUsed) || !F64(root + kTargetHold, m.theirHold))
        return false;
    if (R32(root + kPlayerName, ctl))
        TextOf(ctl, m.name);
    if (R32(root + kTargetName, ctl))
        TextOf(ctl, m.partner);
    if (!Accepted(root, kPlayerText, m.accepted) || !Accepted(root, kTargetText, m.theyAccepted))
        return false;
    m.closing = g_closed == root;
    if (mode == kModeAmount)
    {
        u32 line = 0, owner = 0, item = 0, bar = 0, v[3] = {};
        if (!R32(root + kAskedLine, line) || !line || !R32(line + kRowOwner, owner) || !R32(root + kAskedItem, item) || !ItemAt(item, m.of) || !R32(root + kAmountBar, bar) || !bar ||
            !R32(bar + kBarLeast, v[0]) || !R32(bar + kBarMost, v[1]) || !R32(bar + kBarValue, v[2]))
            return false;
        u32 mine = 0;
        m.from = R32(root + kLists[kMine], mine) && owner == mine ? kMine : kCargo;
        m.asks = true, m.least = static_cast<int>(v[0]), m.most = static_cast<int>(v[1]), m.value = static_cast<int>(v[2]);
    }
    m.root = root;
    return true;
}

Picked Pick(Side side, const Item& e)
{
    const u32 root = Open();
    std::vector<Held> held;
    if (!root || side == kTheirs || !ModeIs(root, kModeBrowse) || !CardShut(root, side) || !ItemsOf(root, side, held))
        return Picked::No;
    const auto it = std::find_if(held.begin(), held.end(), [&](const Held& h) { return h.Same(e); });
    u32 list = 0, bar = 0, seen = 0, begin = 0, end = 0;
    if (it == held.end() || !R32(root + kLists[side], list) || !R32(list + kBar, bar) || !bar || !R32(list + kVisible, seen) || !seen || seen > kMostRows)
        return Picked::No;
    // the list scrolled to it, the bar first and then the window, as a drag of the bar tells both
    const u32 index = static_cast<u32>(it - held.begin()), top = std::min<u32>(index, held.size() > seen ? static_cast<u32>(held.size()) - seen : 0);
    if (!Tell(bar, kMsgBarValue, top, 0) || !Tell(root, kMsgScroll, bar, top) || !R32(list + kRowsBegin, begin) || !R32(list + kRowsEnd, end) || end < begin || (end - begin) / 4 > kMostRows)
        return Picked::No;
    for (u32 p = begin; p < end; p += 4)
    {
        u32 row = 0, item = 0, button = 0;
        u8 used = 0;
        if (!R32(p, row) || !row || !R32(row + kRowItem, item) || item != it->at || !R8(row + kRowUsed, used) || !used || !R32(row + kRowButton, button) || !button)
            continue;
        if (!uiclick::Click(button) || Open() != root)
            return Picked::No;
        return ModeIs(root, kModeAmount) ? Picked::Asks : ModeIs(root, kModeBrowse) ? Picked::Full : Picked::No;
    }
    return Picked::No;
}

bool Amount(int value)
{
    Model m;
    u32 bar = 0, now = 0, shown = 0;
    if (!Read(m) || !m.asks || value < m.least || value > m.most || !R32(m.root + kAmountBar, bar) || !Tell(bar, kMsgBarValue, static_cast<u32>(value), 0) ||
        !Tell(m.root, kMsgScroll, bar, static_cast<u32>(value)))
        return false;
    // (the number goes out from the bar: anything else there, and nothing is pressed)
    if (!R32(bar + kBarValue, now) || !R32(m.root + kAmountNow, shown) || static_cast<int>(now) != value || static_cast<int>(shown) != value)
        return false;
    return Press(m.root, kAmountAccept) && Open() == m.root && ModeIs(m.root, kModeBrowse);
}
bool AmountCancel()
{
    const u32 root = Open();
    return root && ModeIs(root, kModeAmount) && Press(root, kAmountReject);
}
bool Accept()
{
    const u32 root = Open();
    return root && ModeIs(root, kModeBrowse) && Press(root, kAcceptButton);
}
bool Close()
{
    const u32 root = Open();
    if (!root || g_closed == root || !Press(root, kTradeClose))
        return false;
    g_closed = root;
    return true;
}
} // namespace tradescreen
