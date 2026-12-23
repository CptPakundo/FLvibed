// FLvibed - `hud_size`, the one size choice: AUTOMATIC, SMALL, NORMAL, LARGE (the HUD 2 inputs record 7, private).
// Pure: the frame resolves it once from the setting, the screen and the machine (core\game\handheld.h) and writes three
// globals every layout reads: the scale's base (hudsize::g_baseK), the text floor (textfit::g_floorH) and Large's margins
// and text (deckmode::g_on). Small keeps Normal's text at the handheld's height, where its smaller text would go under the
// floor a handheld needs. text_size stays a trim on top of the preset: 100 means the preset's own.
#pragma once
#include "game/deckmode.h"
#include "game/signsize.h"
#include "game/textfit.h"

namespace hudsize
{
enum Preset : int
{
    Automatic = 0,
    Small = 1,
    Normal = 2,
    Large = 3
};

constexpr float kSmallK = 0.875f;     // the classic HUD's text size, by the ratio of their heights in real frames
constexpr float kSmallFloorH = 0.021f, kNormalFloorH = 0.024f;
constexpr float kHandheldH = 800.0f;  // at or under this height Small keeps Normal's text

inline float g_baseK = 1.0f;          // the scale's base: what text_size 100 means (promptfit::Hud2Scale)
inline int g_preset = Normal;         // the preset in force (never Automatic)

// How high a button's sign stands on a screen this tall at the size in force (px): the older kit's pages' and the classic HUD's too.
inline float SignH(float H) { return signsize::Of(g_preset - Small) * H / 1080; }

// The preset the setting asks for. `detected` = the machine's answer for Automatic (Normal or Large).
inline int Resolve(int setting, int detected)
{
    if (setting >= Small && setting <= Large)
        return setting;
    return detected == Large ? Large : Normal;
}

// `deck_mode`'s saved value as a `hud_size`: 1 on = Large, 2 off = Normal, 0 automatic = Automatic.
inline int FromDeckMode(int deckMode) { return deckMode == 1 ? Large : deckMode == 2 ? Normal : Automatic; }

// The scale's base and the text floor of a preset on a screen this tall.
inline float BaseK(int preset, float H) { return preset == Small && H > kHandheldH ? kSmallK : 1.0f; }
inline float FloorH(int preset, float H) { return preset == Small && H > kHandheldH ? kSmallFloorH : kNormalFloorH; }

// The game's own text: on the classic HUD always the game's size, whatever `game_text_size` says (the maintainer, 18 Nov 2026: the classic HUD is the
// game's own, larger text is HUD 2's; a larger size ran classic's fixed boxes over, audit 223_). With HUD 2 a chosen size, or under Automatic (0)
// Large's 125 and the game's size on the others.
inline int GameTextPercent(int setting, int preset, bool classic) { return classic ? 100 : setting != 0 ? setting : preset == Large ? 125 : 100; }

// When the game's text takes a new size (gametext::Frame): at the main menu, where no rich text window is open, and at once on the frame the HUD
// style changes (the maintainer, 18 Nov 2026: a live switch kept HUD 2's 125 % on the classic HUD until the next main menu, audit 223_), but only once
// the main menu has been reached: before it the game's font tables may not be read yet, and the menu applies anyway. Any other change of
// game_text_size waits for the main menu, as before.
inline bool GameTextNow(bool menu, bool menuSeen, bool styleChanged) { return menu || (menuSeen && styleChanged); }

// The preset drawn on this screen (the maintainer, 6 Dec 2026 03:11: "800x600 would only have a single normal panel size,
// 1024x768 would have only Normal and Large"): a preset HUD 2 lays out as another there (`sameAs`, its answer, core\ui\hud_door.h
// SizeSameAs: that preset, 0 none) gives way to it, its margins and text with it; the saved setting stays (a larger screen brings
// it back). The options page greys such a preset (OnScreen != preset) and never picks it.
inline int OnScreen(int preset, int sameAs) { return sameAs >= Small && sameAs <= Large ? sameAs : preset; }

// The frame's one write. Returns the text_size to draw with: Large's own unless the player chose a size.
inline int Apply(int preset, float H, int chosenTextSize)
{
    g_preset = preset;
    g_baseK = BaseK(preset, H);
    textfit::g_floorH = FloorH(preset, H);
    deckmode::g_on = preset == Large;
    return deckmode::TextSize(deckmode::g_on, chosenTextSize);
}
} // namespace hudsize
