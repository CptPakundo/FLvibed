// FLvibed - the subtitles' lines, for HUD 2's drawing of them (the maintainer, 12 Dec 2026: 17:15 "Subtitles are a thing of
// their own - they can come without a background box or with one. The default is with no background box at all. ... we can
// still use the HoloHUD design language for them", 18:06 "Yes, build it" on the study's look, 19:00 "With the new HUD"). The
// talk box's twin (core\ui\talk.h: the spoken line and the side chat in flight); this one carries the subtitles the module
// still places itself - under the letterbox bars, in the bases, in flight where no talk row takes them.
// WHAT and WHERE stay the Subtitles module's: which lines, their rows and pages, their times, their place and size, the
// speaker's colour, the player's box setting (modules\subtitles\src\impl\display.cpp Post, each frame it lays its stack out).
// HOW they look is HUD 2's: its element `subs` draws the board (modules\hud\src\h2_subsfill.h reads it into the model;
// h2\h2_subs.cpp draws it) and says so here (`drew`). No module calls the other's drawing.
// ONE LOOK A LINE, chosen as it comes: HUD 2's pass runs before the subtitles' in the frame's cursor pass (core\host\router.cpp),
// so it draws the board the module posted the frame before (one frame late: 1/60 s at 60 frames a second) and stamps its
// serial in `drew`. A line's first board drawn by HUD 2: HUD 2's line to its end (its fade too); not drawn (the classic HUD,
// the new HUD off or not ready yet, a frame with no cursor pass): the module's own look to its end, never posted again - a
// HUD 2 that becomes ready takes the next line. FAILS CLOSED: a HUD 2 line still standing whose board HUD 2 did not draw (a
// refused or failed frame) is drawn in the module's own look for that frame - a line is never lost. Movies never post.
// One instance in the logic (core_all.h includes every core\ui header at global scope: `inline` is one object), as talk.h's
// box. Pure and game-free.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

namespace subsbox
{
// The text's size by the player's [Subtitles] size (small .. huge), a share of the screen's height: the module sizes its lines by
// it (display.cpp, with its stack's fit on top), HUD 2 makes their letters ahead by it (h2_ahead.h). One table for both
inline constexpr float kSizes[] = {0.030f, 0.036f, 0.044f, 0.054f, 0.072f};
// the text's px on a screen `h` high at a share of it (kSizes', the stack fit's on it): the one rule, so the letters HUD 2 makes
// ahead are the size the module draws
inline int PxOf(float h, float share) { return (std::max)(8, static_cast<int>(floorf(h * share + 0.5f))); }

// Whether a spoken line stands as a SCENE's: inside the lower bar, without a plate, in every scene alike. The story's camera (a launch's too) says so on
// either HUD; under HUD 2 also the docking camera, and any bars: a jump's, which stays on the flight's camera (docs\game\flight.md), and those that still go
// after a scene. HUD 2's own place for who speaks is not there then, and the line stood in the older HUD's plate at the top edge, half under the bar. The
// classic HUD keeps that plate
inline bool InScene(bool storyCamera, bool dockCamera, int bar, bool hud2) { return storyCamera || (hud2 && (dockCamera || bar > 0)); }

struct Row
{
    std::wstring text;
    int name = 0; // the letters at its start in the speaker's colour (the inline "Name: "; the whole row: a name row of its own)
    float y = 0;  // its middle (px)
    // its spoken words now (the module's word pop, its one timing: display.cpp PopOf): letters [from, to) of `text`, strength
    // 0..1; HUD 2 brightens them (OW 13 Dec 00:29 "Brighten only"), never grows them
    struct Lit
    {
        int from = 0, to = 0;
        float k = 0;
    };
    std::vector<Lit> lit;
};
struct Line
{
    uint32_t rgb = 0xFFFFFF; // the speaker's colour (0xRRGGBB: the module's name colour)
    uint32_t text = 0;       // the text's colour, the player's text_color (0xRRGGBB; 0: white - HUD 2's own white then)
    bool hostile = false;    // a hostile speaker's line, the player's hostile_marker on: HUD 2's hostile mark before it
    float x = 0;             // the rows' centre (px)
    float top = 0, bottom = 0; // the block's box from its first row's top to its last row's foot (px)
    float px = 0;            // the text size (px): the player's subtitle size (its stack fit's scale on it)
    float age = 0;           // seconds since it came, at `Board::at`
    float gone = -1;         // seconds since it began to go, at `Board::at` (< 0: it stands)
    std::vector<Row> rows;   // its page's rows, top first
};
struct Board
{
    uint32_t serial = 0; // the module's posts, counted (1, 2, ...): each frame it laid its stack out, lines or none
    uint32_t drew = 0;   // the serial of the board HUD 2 last drew (0: none)
    double at = 0;       // the module's clock at the post (core\clock.h flclock::SpeechSec)
    bool box = false;    // the player's setting "Box behind subtitles" ([Subtitles] box_behind; default off: no box)
    float size = 0;      // the player's text size, kSizes' share of the screen's height (0: the subtitles off): HUD 2 makes
                         // the letters ahead at it alone (h2_ahead.h)
    bool held = false;   // HUD 2's, each frame: its first frame of a flight is on its way (hud2_roots.h FlightGap): a scene's lines stay
                         // where the scene had them, any other waits, and nobody draws one in the older look in between
    float out = 0;       // HUD 2's, each frame: how long a line of its look takes to go (s; 0: at once)
    float crosses = 0;   // the module's, each frame: a scene's lines still going, their light out in so many seconds (0: none). HUD 2's first frame of the
                         // flight and its panel wait for that: the old out, then the new in (core\ui\talk.h GoesOver)
    std::vector<Line> lines;
};
inline Board board;

// the module, before it lays its stack out: whether HUD 2 drew the last board it posted (its standing lines HUD 2's this
// frame too), and a new board begun
inline bool Begin(Board& b, double now, bool box, float size)
{
    const bool took = b.serial != 0 && b.drew == b.serial;
    ++b.serial;
    if (b.serial == 0) // (wrapped: never 0, the "none" of `drew`)
        b.serial = 1;
    b.at = now, b.box = box, b.size = size, b.lines.clear();
    return took;
}
// HUD 2, the frame its element stood with the board's lines drawn (`serial`: the board it read)
inline void Drew(Board& b, uint32_t serial) { b.drew = serial; }

// A sample of a spoken line for a page that sets the subtitles (core\ui\options_kit.h Sample): at the size of kSizes' `size` on a screen
// `H` high, in the middle of the box x0 y0 x1 y1 (px), the speaker's name over it, before it or not said (`names` 0, 1, 2: the setting
// speaker_names); on two rows where one is wider than the box. `text` 0: white. Its height: bottom - top
inline Line SampleLine(float H, float x0, float y0, float x1, float y1, int size, int names, uint32_t rgb, uint32_t text)
{
    constexpr float kLetter = 0.34f, kPitch = 1.28f; // (a letter's mean width in HUD 2's face - this sentence at 78 px: 1030 px - and a row's height, by the text's)
    const std::wstring name = L"Juni", first = L"Trent, this is Juni.", second = L"Meet me at the bar.";
    Line l;
    l.rgb = rgb & 0xFFFFFFu, l.text = text, l.x = (x0 + x1) / 2, l.age = 60;
    l.px = static_cast<float>(PxOf(H, kSizes[(std::min)((std::max)(size, 0), static_cast<int>(std::size(kSizes)) - 1)]));
    const std::wstring lead = names == 1 ? name + L": " : std::wstring();
    if (names == 0)
        l.rows.push_back({name, static_cast<int>(name.size()), 0, {}});
    const std::wstring whole = lead + first + L" " + second;
    if (static_cast<float>(whole.size()) * kLetter * l.px <= x1 - x0)
        l.rows.push_back({whole, static_cast<int>(lead.size()), 0, {}});
    else
        l.rows.push_back({lead + first, static_cast<int>(lead.size()), 0, {}}), l.rows.push_back({second, 0, 0, {}});
    const float pitch = kPitch * l.px, high = pitch * static_cast<float>(l.rows.size());
    l.top = (y0 + y1 - high) / 2, l.bottom = l.top + high;
    for (size_t i = 0; i < l.rows.size(); ++i)
        l.rows[i].y = l.top + pitch * (static_cast<float>(i) + 0.5f);
    return l;
}
} // namespace subsbox
