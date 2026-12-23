// The chat line's shell in HUD 2: chatline.h. The line's fields and its recipient's steps: core\game\screens\mpchat_screen.cpp; its view:
// pages\mp\chatline_view.cpp.
#include "chatline.h"

#include "game/deckmode.h"
#include "h2_dock.h"
#include "hud2.h"
#include "ui/typeblock.h"
#include "game/render.h"
#include "game/screens/mpchat_screen.h"
#include "navskin.h"
#include "nnpage_kit.h"
#include "skinkit.h"
#include "pages/mp/chatline_page.h"
#include "ui/hud2_kit.h"
#include "ui/winplates.h"

#include <sstream>

namespace chatline
{
static u32 g_parked = 0;        // the line whose box stands off the screen
static float g_home[3] = {};    // its position property before (the game's place)
static int g_steps = 0, g_refused = 0;
static bool g_tabHeld = false;  // a Tab taken: its key-up is ours too
// This frame's plan for the shared lane (SetPlan, from the page's or the map's view; Under forgets it) and the last one (the verb).
static page::ViewOut::LinePlan g_plan, g_lastPlan;
static float g_planRight = 0, g_lastRight = 0;

// The game makes CTID once and only hides it on a close (0x46A3C0: its place is set at the creation alone), so a parked box closed goes
// back to the game's place at once: the classic HUD, a mod or HUD 2's next open find it where the game put it.
static void Unpark()
{
    if (g_parked && mpchat::Line() == g_parked)
        nnkit::SetPosition(g_parked, g_home);
    g_parked = 0;
}

void Under()
{
    g_plan = page::ViewOut::LinePlan(), g_planRight = 0;
    mpchat::LineModel m;
    if (!mpchat::ReadLine(m) || !m.state.shown)
    {
        g_lastPlan = page::ViewOut::LinePlan(), g_lastRight = 0;
        Unpark();
        return;
    }
    if (g_parked != m.line)
    {
        float pos[3] = {};
        if (!safemem::Read(m.line + 0xA8, pos, sizeof(pos)))
            return; // (its place unread: the game's box stays, and so does HUD 2's line over it)
        g_parked = m.line, g_home[0] = pos[0], g_home[1] = pos[1], g_home[2] = pos[2];
    }
    nnkit::PlaceAt(m.line, -winplates::g_W, 0);
}

bool Open()
{
    mpchat::LineModel m;
    return mpchat::ReadLine(m) && m.state.shown && m.line == g_parked;
}

// A page stands (its shell set the prompt lane's floor this frame: nnpage_kit.h PageLane) or the full-screen map does.
bool TakesLane() { return (winplates::g_pageFloor > 0 || navskin::FullShown()) && Open(); }
bool Block() { return !(winplates::g_pageFloor > 0 || navskin::FullShown()); }

page::ViewIn::LaneShare Share(float left, float right, bool pad)
{
    page::ViewIn::LaneShare s;
    mpchat::LineModel m;
    const float H = winplates::g_H;
    if (pad || H < 100 || !mpchat::ReadLine(m) || !m.state.shown || m.line != g_parked)
        return s; // (closed, or the pad's: its pills keep off the plate by their own rule, the pages draw no mouse hints)
    s.on = true, s.left = left, s.right = right;
    s.need = chatlinepage::Need(&m, H, false, true), s.needMin = chatlinepage::Need(&m, H, false, false);
    s.needLeast = chatlinepage::Need(&m, H, false, false, true);
    s.lineTop = deckmode::LaneBottomH() * H - chatlinepage::kLaneRowH * H;
    return s;
}

void SetPlan(const page::ViewOut::LinePlan& plan, float right)
{
    g_plan = g_lastPlan = plan, g_planRight = g_lastRight = right;
}

void Draw(void* device, bool pad)
{
    typeblock::Mark(Block()); // (the pad's keyboard and pills stand in the typing block at the bottom right: core\ui\typeblock.h)
    mpchat::LineModel m;
    if (hud2::TakeTyped() || h2dock::Types() || !device || !mpchat::ReadLine(m) || !m.state.shown || m.line != g_parked)
        return; // (the game's box stands where the game put it until it is parked: never both lines, never none)
    render::SetDevice(device);
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sh < 100 || !hud2kit::Begin(device, sw, sh, std::max(8, static_cast<int>(0.026f * sh + 0.5f))))
        return;
    skinkit::SetScreen(static_cast<float>(sw), static_cast<float>(sh));
    page::ViewIn in = {};
    in.W = static_cast<float>(sw), in.H = static_cast<float>(sh), in.pad = pad;
    const bool lane = winplates::g_pageFloor > 0 || navskin::FullShown();
    in.laneTaken = lane;
    // the keyboard's line beside the page's or the map's hints where their view planned it (core\game\promptfit.h Share); else the lane's own
    const bool planned = lane && !pad && g_plan.set && g_planRight > g_plan.x0;
    in.share.words = !planned || g_plan.words, in.share.least = planned && g_plan.least;
    // outside the lane HUD 2's place: the pad's at the top of the typing block, the keyboard's the feed band's last row
    chatlinepage::Place p = planned ? chatlinepage::LaneSpan(g_plan.x0, g_planRight, in.H, deckmode::LaneBottomH())
                                    : chatlinepage::PlaceOf(in.W, in.H, pad, lane, deckmode::SideW(), deckmode::LaneBottomH());
    if (!lane)
        hud2::ChatLinePlace(in.W, in.H, pad, p.x0, p.y0, p.x1, p.y1);
    in.x0 = p.x0, in.x1 = p.x1, in.top = p.y0, in.bottom = p.y1;
    page::PageState st;
    page::ViewOut out;
    chatlinepage::View(in, &m, st, out);
    hud2kit::End();
    if (lane) // (in the lane: the pad's pills keep off the plate, as off every window's)
        winplates::g_keep.push_back({p.x0, p.y0, p.x1, p.y1});
}

bool Key(int vk, bool down)
{
    if (vk != VK_TAB)
        return false;
    if (!down)
    {
        const bool was = g_tabHeld;
        g_tabHeld = false;
        return was;
    }
    const bool back = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    const char* why = "";
    mpchat::LineModel m;
    if (!mpchat::ReadLine(m) || mpchatrules::CycleMay(m.state) != 0)
        return false; // (no line, or single player's: the key is the game's, as before)
    if (mpchat::CycleRecipient(back ? mpchatrules::kPrevRecipient : mpchatrules::kNextRecipient, &why))
        ++g_steps;
    else
        ++g_refused;
    g_tabHeld = true;
    return true;
}

void GiveBack()
{
    Unpark();
    g_tabHeld = false;
}

std::string Status()
{
    mpchat::LineModel m;
    const bool open = mpchat::ReadLine(m);
    float pos[3] = {};
    if (m.line)
        safemem::Read(m.line + 0xA8, pos, sizeof(pos));
    std::ostringstream s;
    s << "chatline pos=" << pos[0] << "," << pos[1] << " home=" << g_home[0] << "," << g_home[1] << " open=" << open << " shown=" << m.state.shown << " active=" << m.state.active << " mp=" << m.state.multiplayer
      << " table=" << m.state.table << " target=0x" << std::hex << m.state.target << std::dec << " chars=" << m.chars << "/" << m.maxChars
      << " caret=" << m.caret << " parked=" << (g_parked && g_parked == m.line) << " steps=" << g_steps << " refused=" << g_refused
      << " cycle=" << mpchatrules::RefusalName(mpchatrules::CycleMay(m.state)) << " lane=" << TakesLane() << " floor=" << winplates::g_pageFloor << " map=" << navskin::FullShown()
      << " share=" << g_lastPlan.step << " x0=" << g_lastPlan.x0 << " x1=" << g_lastRight << " words=" << g_lastPlan.words << " least=" << g_lastPlan.least;
    return s.str();
}
} // namespace chatline
