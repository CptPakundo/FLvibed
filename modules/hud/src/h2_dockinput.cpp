// The docked pages' input: which button and key is which input, what the pad, the keys and the mouse did since the last update
// (h2_dockstate.h; what a press does: h2_dockhand.h).
#include "h2_dockstate.h"

#include "binds_screen.h"
#include "dimouse.h"
#include "h2_ask.h"
#include "h2_menufill.h" // kMainMenuKey
#include "h2_menus.h"
#include "h2_listbar.h"
#include "hud2.h"
#include "game/gamekeys.h"
#include "game/nntabs.h"
#include "pages/pagepad.h"
#include "ui/glyphs.h"
#include "ui/views.h"

namespace h2dock
{
namespace
{
// A page's inputs (h2_dockfacts.h Input; design.md 2, the one button table): the pad's button and the key of each. A key with a
// game command is whatever the player bound that command to (the Options' keys); the others are the page's own
struct InputRow
{
    Input id;
    u32 pad;
    int key, key2; // (key2: 0 none)
    int cmd;       // the game's command, -1 none
};
constexpr InputRow kInputRows[] = {
    {kInYours, XINPUT_GAMEPAD_DPAD_LEFT, VK_LEFT, 'A', -1},
    {kInTheirs, XINPUT_GAMEPAD_DPAD_RIGHT, VK_RIGHT, 'D', -1},
    {kInFilter, XINPUT_GAMEPAD_RIGHT_SHOULDER, 'E', 0, -1},
    {kInTrade, XINPUT_GAMEPAD_A, VK_RETURN, 0, fl::USER_ENTER},
    {kInClose, XINPUT_GAMEPAD_B, VK_ESCAPE, 0, fl::USER_CANCEL},
    {kInTake, XINPUT_GAMEPAD_X, 'R', 0, -1},
    {kInGo, XINPUT_GAMEPAD_Y, VK_SPACE, 0, -1}, // (Y: the only face button free on both sides; Space: USER_TURN_SHIP (keymap.ini:744-748),
                                                // which the game gives nothing docked: INFERRED, not read nor run, docs\game\bases.md:150.
                                                // Docked it is the page's: on the room's page an action of the room has it, h2_dockfacts.h kRoomKeys)
    {kInMore, views::kPagePadRt, VK_OEM_PLUS, VK_ADD, -1},
    {kInLess, views::kPagePadLt, VK_OEM_MINUS, VK_SUBTRACT, -1},
    {kInFilterBack, XINPUT_GAMEPAD_LEFT_SHOULDER, 'Q', 0, -1},
    {kInUp, XINPUT_GAMEPAD_DPAD_UP, VK_UP, 'W', -1},
    {kInDown, XINPUT_GAMEPAD_DPAD_DOWN, VK_DOWN, 'S', -1},
    {kInWhole, XINPUT_GAMEPAD_RIGHT_THUMB, 'I', 0, -1},
    {kInMainMenu, XINPUT_GAMEPAD_RIGHT_THUMB, h2menufill::kMainMenuKey, 0, -1},
    {kInTextUp, views::kPagePadRsUp, VK_PRIOR, 0, -1},
    {kInTextDown, views::kPagePadRsDown, VK_NEXT, 0, -1},
};
int GlyphOf(u32 pad)
{
    return pad == views::kPagePadRt ? glyphs::RT : pad == views::kPagePadLt ? glyphs::LT : pad == views::kPagePadRsDown || pad == views::kPagePadRsUp ? glyphs::RS : pad == XINPUT_GAMEPAD_RIGHT_THUMB ? glyphs::R3 : pagepad::GlyphOf(pad);
}
} // namespace
// what each stands on now: with a pad its button as the menus have it (confirm_button: glyphs::Menu), else its key's name.
// True: another than `f` had
bool ReadKeys(Facts& f, bool pad)
{
    bool other = false;
    for (const InputRow& r : kInputRows)
    {
        h2::Binding b;
        if (const int glyph = GlyphOf(r.pad); pad && glyph >= 0)
            b.glyph.Set(glyphs::Menu(static_cast<glyphs::Id>(glyph))), b.key.SetNone();
        else if (pad)
            b.glyph.SetNone(), b.key.SetNone();
        else
            b.glyph.SetNone(), b.key.Set(gamekeys::Word(r.cmd, r.key));
        h2::Binding& was = f.keys[r.id];
        other = other || was.glyph.Has() != b.glyph.Has() || was.glyph.v != b.glyph.v || was.key.v != b.key.v;
        was = b;
    }
    const int cursor = !pad ? kCursorNone : h2game::g_padCursor ? kCursorShown : views::pageCursor ? kCursorHidden : kCursorNone;
    other = other || cursor != f.cursor;
    f.cursor = cursor, f.cursorKey.glyph.Set(glyphs::LS), f.cursorKey.key.SetNone();
    f.viewKey.key.SetNone(), pad ? f.viewKey.glyph.Set(glyphs::VIEW) : f.viewKey.glyph.SetNone();
    return other;
}
namespace
{
// the inputs of a pad's buttons
u32 PadInputs(u32 buttons)
{
    u32 in = 0;
    for (const InputRow& r : kInputRows)
        in |= buttons & r.pad ? Bit(r.id) : 0;
    return in;
}
} // namespace

// whether the page's card's words ran past it in the last frame (its bar drawn: the SCROLL prompt, h2_dockfill_shared.h ScrollAct)
bool TextMore()
{
    h2game::Box b;
    return h2game::WindowBox(h2::kPartTrack, 0, 0, b);
}
namespace
{
// The band of a card's words' bar at height y (`bar`: its window and card), clamped to the first and the last: the last frame's
// bands (h2_window.cpp, one per line the text can have at its top, top to bottom); -1 none drawn (the words fit now, or the page went)
int TrackBand(const h2::WinHit& bar, float y)
{
    h2game::Box first, last, b;
    if (!h2game::WindowBox(h2::kPartTrack, bar.at, 0, first))
        return -1;
    int n = 1;
    last = first;
    while (n < 4096 && h2game::WindowBox(h2::kPartTrack, bar.at, n, b))
        last = b, ++n;
    if (!(last.y1 > first.y0))
        return -1;
    return std::clamp(static_cast<int>((y - first.y0) / (last.y1 - first.y0) * static_cast<float>(n)), 0, n - 1);
}
h2game::ListBar g_listBar; // (a list's position bar under the mouse)
} // namespace
Ins ReadIns(bool pad)
{
    Ins in;
    // the triggers zoom the ship's view while the right stick turns it, and are the page's while it rests (OW 2012): the camera is
    // asked every frame, before the page acts on them, whose each press is
    float lt = g.padHeld & views::kPagePadLt ? 1.0f : 0.0f, rt = g.padHeld & views::kPagePadRt ? 1.0f : 0.0f;
    h2dockcam::TakeTriggers(pad && !g.hand.whole, lt, rt); // (the card opened whole has the right stick: the triggers stay the page's)
    if (!(lt > 0))
        g.padHeld &= ~views::kPagePadLt, g.padPressed &= ~views::kPagePadLt;
    if (!(rt > 0))
        g.padHeld &= ~views::kPagePadRt, g.padPressed &= ~views::kPagePadRt;
    in.held = PadInputs(g.padHeld) | g.keyHeld, in.pressed = PadInputs(g.padPressed) | g.keyPressed;
    g.padHold.Read();
    g.padHeld = g.padPressed = g.keyPressed = 0; // (a pad that stops saying is let go)
    // (the left stick moves the pad's cursor on every page, OW 2268; only while a place is chosen does it walk as the D-pad does: OW 2014,
    // "you can choose the available hardpoint on the left panel, with the dpad or left stick". Past this it counts as pushed, the further
    // axis. The pad's own state, h2_dockcam.h Sticks: the flight's view, views::PadSticks, hides a held stick while docked)
    constexpr float kPushed = 0.55f;
    float s[4] = {};
    if (pad && g.hand.place.on)
        h2dockcam::Sticks(s);
    const float lx = s[0], ly = s[1];
    if (std::max(fabsf(lx), fabsf(ly)) > kPushed)
        in.held |= fabsf(ly) >= fabsf(lx) ? Bit(ly > 0 ? kInUp : kInDown) : Bit(lx > 0 ? kInTheirs : kInYours);
    const float x = static_cast<float>(fl::MouseX()), y = static_cast<float>(fl::MouseY());
    in.at = h2game::PointedNow();
    // (FLvibed's own virtual mouse beside the game's: with the game behind, its poll drops the buttons it is given)
    const u32 buttons = (fl::MouseButtons() & 3u) | (dimouse::ButtonDown(0) || g.testButton ? 1u : 0u) | (dimouse::ButtonDown(1) ? 2u : 0u), went = buttons & ~g.mouse;
    g.mouse = buttons;
    in.click = (went & 1) != 0, in.rightClick = (went & 2) != 0, in.down = (buttons & 1) != 0;
    // (a press on a card's words' bar holds that bar till the button is let go: the drag follows the pointer's height wherever it
    // goes - off the lane, past its ends - as a scroll bar's thumb does; its bands are the last frame's, h2_window.cpp kPartTrack)
    if (float top = 0; g_listBar.Step((went & 1) != 0, (buttons & 1) != 0, x, y, top)) // (a list's bar, held the same way: its index the row at the list's top)
        in.at = g_listBar.At(top);
    if (!(buttons & 1))
        g.dragging = false;
    else if (!g.dragging && in.at.part == h2::kPartTrack && !h2::IsListBar(in.at))
        g.drag = in.at, g.dragging = true;
    else if (g.dragging)
    {
        const int band = TrackBand(g.drag, y);
        g.dragging = band >= 0;
        if (band >= 0)
            in.at = {g.drag.window, h2::kPartTrack, g.drag.at, band};
    }
    g.ptrX = x, g.ptrY = y;
    in.wheel = (hostcalls::g.RealMouseWheel ? -hostcalls::g.RealMouseWheel() : 0) - g.testWheel;
    g.testWheel = 0;
    g.notches = in.at.part == h2::kPartView ? -in.wheel : 0;
    if (h2dockcam::Turning()) // (the right button held over the ship turns the view, OW 2003: the page hears nothing of the mouse meanwhile,
    {                         // and the wheel zooms wherever the pointer went)
        g.notches = -in.wheel;
        in.at = {}, in.click = in.rightClick = in.down = false, in.wheel = 0;
    }
    if (h2game::PointerRests(pad) && !buttons && !in.wheel) // (a pad's hidden cursor points at nothing: every press is the row's in hand)
        in.at = {};
    if (!g.ask.Free(h2ask::Asks() || h2binds::IsOpen() || h2menus::HoldsRoom(), in.held)) // (a question, a caught window or the bindings screen over the page: every press is its)
        h2ask::Turn(h2menus::HoldsRoom() ? 0 : in.wheel), g.keyHeld = 0, g.notches = 0, in = {};
    else
        in.held &= ~g.ask.held;
    g.pointed = in.at, g.pressing = in.down;
    return in;
}
void HoldWheel(bool on)
{
    if (on != g.wheelHeld && hostcalls::g.HoldRealWheel)
        hostcalls::g.HoldRealWheel(on), g.wheelHeld = on;
}
// A card's words scrolled past their end come back to the line the last frame drew at their top (only the paint knows the words'
// length: h2_card.cpp draws min(first, all - shown), its kPartText hit's index): the stick, Page Up and the wheel then turn back at
// once, never through dead steps (every page's card, one rule; no words drawn: as it was)
int TextKept(int text)
{
    h2game::Box b;
    return text > 0 && h2game::WindowBox(h2::kPartText, 0, -1, b) ? std::min(text, static_cast<int>(h2::WinHitOf(b.subject).index)) : text;
}

unsigned PagePad(unsigned pressed, unsigned held)
{
    // the cursor is at home on every page, but while a place is chosen: then the left stick walks the places (ReadIns). Shown, A is its
    // click: the controller's, the game's own left button (a person of the room under it, a piece of the page), so it is not the page's press
    const bool place = g.page == kEquipment && g.hand.place.on;
    if (g.page == kMap && !g.facts.fault) // (the map under it is the controller's: h2_dockmap.cpp)
        return MapPad(pressed, held);
    h2game::g_padCursor = (held & views::kPagePadCursor) && !place;
    const unsigned a = CursorHasA(g.padA, (held & XINPUT_GAMEPAD_A) != 0, h2game::g_padCursor) ? static_cast<unsigned>(XINPUT_GAMEPAD_A) : 0u;
    const unsigned says = views::kPagePadCursor | (place ? views::kPagePadStick : 0u) | (g.page == kBar ? views::kPagePadRoom : 0u);
    g.padPressed |= pressed & ~a, g.padHeld = g.padHold.Say(pressed, held, 0xFFFFu | views::kPagePadLt | views::kPagePadRt) & ~a;
    if (const unsigned own = g.facts.fault ? 0u : Spec(g.page).pad) // (a page that takes some buttons (not with its fault line: every one): the rest - B, the Neural Net - stays the game's and the pad's)
        return (own & ~a) | says;
    // (everything but View and Start; the right stick's bits are the pad's own for its triggers)
    return (((0xFFFFu & ~static_cast<unsigned>(XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)) | views::kPagePadRsUp | views::kPagePadRsDown) & ~a) | says;
}

// whether the page has a use for the input's key now; what it has none for is the game's
static bool Listens(Input id)
{
    if (id == kInMainMenu)
        return g.logDeath;
    const u32 its = Spec(g.page).inputs | (g.page == kMap && g.map.info ? Bit(kInClose) : 0u); // (the map's info card closes before the map does)
    return !its || g.facts.fault || (its & Bit(id));
}
bool Key(int vk, bool down)
{
    const auto taken = std::find(g.keysTaken.begin(), g.keysTaken.end(), vk);
    u32 in = 0;
    for (const InputRow& r : kInputRows)
        if ((vk == r.key2 || vk == gamekeys::Vk(r.cmd, r.key)) && Listens(r.id))
            in |= Bit(r.id);
    // (the map's close keys: Escape, once its info card is closed, and its own again, which closes both)
    const bool esc = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE);
    if (down && vk > 0 && ((esc && !g.map.info) || vk == gamekeys::Vk(fl::USER_NAV_MAP, 0)) && MapPictured())
        return taken == g.keysTaken.end() ? g.keysTaken.push_back(vk), true : true;
    if (!down)
    {
        g.keyHeld &= ~in;
        return taken != g.keysTaken.end() && (g.keysTaken.erase(taken), true);
    }
    if (!g.stands || !in)
        return false;
    g.keyPressed |= in & ~g.keyHeld, g.keyHeld |= in; // (a held key's own repeats are the page's to make)
    if (taken == g.keysTaken.end())
        g.keysTaken.push_back(vk);
    return true;
}
} // namespace h2dock
