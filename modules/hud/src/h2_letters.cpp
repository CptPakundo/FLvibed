// The pad's keyboard in HUD 2: h2_letters.h.
#include "h2_letters.h"

#include "clock.h"
#include "game/deckmode.h"
#include "game/gamemode.h"
#include "h2_game.h"
#include "hud2.h"
#include "ui/hud_door.h"
#include "ui/typeblock.h"
#include "ui/uiopt.h"
#include "uiskin.h"

#include <algorithm>

namespace h2letters
{
namespace
{
int g_own = -1;           // which of the windows drawn it is
ULONGLONG g_drewAt = 0;   // when it last stood on the screen
constexpr ULONGLONG kFreshMs = 250;
bool Read(padboxes::LettersView& v) { return padboxes::view.letters && padboxes::view.letters(v); }
} // namespace

bool Due()
{
    padboxes::LettersView v;
    return Read(v);
}
// (h2_ask.cpp Draws' rule: the flight HUD's own frame in a flight that runs on, HUD 2's pass over the screen anywhere else)
bool May()
{
    const gamemode::Mode at = gamemode::Detect(nullptr, nullptr);
    if ((at == gamemode::Mode::Space || at == gamemode::Mode::SpaceUi) && !hud2::ModalUp() && !hud2::DockStands())
        return hud2::WindowsStand();
    return uiskin::On() && huddoor::FlightHud() && !h2game::StoodDown() && h2game::Stands(h2game::kPartWindows, "window0");
}
bool Drew() { return g_drewAt && flclock::WallMs64() - g_drewAt < kFreshMs; }
bool GroupsMay() { return hud2::WindowsStand(); }

void Frame(h2::Model& m, bool pad)
{
    m.windows.erase(std::remove_if(m.windows.begin(), m.windows.end(), [](const h2::Window& w) { return w.id == kId; }), m.windows.end());
    g_own = -1;
    padboxes::LettersView v;
    if (!pad || !Read(v))
        return;
    h2::WinPoint by;
    if (v.block) // (the block's keyboard and its pills' room: the prompts are one line in the panel itself, their foot the block's)
    {
        const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H);
        const typeblock::Block b = typeblock::Pad(W, H, uiopt::Get().textSize / 100.0f, deckmode::SideW(), deckmode::LaneBottomH());
        const float high = b.keys.y1 - b.keys.y0 + (typeblock::kPillH + typeblock::kPillRowGap) * H;
        by = {b.keys.x0, b.pills.y1 - high, b.keys.x1, b.pills.y1};
    }
    m.input.device.Set(h2::kDevicePad), m.input.family.Set(static_cast<int>(glyphs::Current())); // (a menu's frame has read no ship: no device either)
    g_own = static_cast<int>(m.windows.size());
    m.windows.push_back(Describe(v, by, glyphs::Menu(glyphs::A), glyphs::Menu(glyphs::B)));
}

void Drawn()
{
    h2game::Box at;
    if (g_own >= 0 && h2game::WindowBox(h2::kPartGround, 0, -1, at, g_own))
        g_drewAt = flclock::WallMs64();
}
} // namespace h2letters
