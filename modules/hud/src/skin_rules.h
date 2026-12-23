// HUD 2's skin: the language in numbers and pure rules (modules\hud\docs\UI_HUD2_SKIN.md 4, 6.2-6.7, 8). Host-free: no game, no drawing, so
// tests\unit\skin_rules_test.cpp holds it. Sizes are fractions of the screen's height, Normal's. skinkit.* draws from these; skinload.*,
// skincursor.* and skinmenu.* take their tables from here.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "str.h"

#include <cwchar> // (iswalnum: the CRT's wchar.h declares them)
#include <string>

namespace skinrules
{
// ---- the primitives' sizes (section 4)
constexpr float kPlateFill = 0.85f, kRimAlpha = 0.70f;
constexpr float kChamfer = 0.012f;
constexpr float kHeaderTitle = 0.040f, kHeaderTag = 0.024f, kHeaderRule = 0.0012f;
constexpr float kSection = 0.024f;
constexpr float kBodyLow = 0.030f, kBodyHigh = 0.032f;
constexpr float kRowMin = 0.046f;
constexpr float kChipLow = 0.046f, kChipWord = 0.030f;
constexpr float kFocusBar = 0.005f, kFocusGap = 0.008f, kFocusEdge = 0.002f;
constexpr float kScrollTrack = 0.005f;
constexpr float kScrimModal = 0.70f, kScrimMap = 0.78f;
constexpr float kScrimFullMap = 0.97f; // the full-screen map's ground: the flight scene is gone, a trace of it stays alive behind (map-screens-rebuild.md 7)
constexpr float kTooltipBody = 0.026f;
constexpr float kTooltipFill = 0.94f; // (as the flight HUD's: h2\h2_edges.h tipFill)
constexpr float kMaxFlashHz = 3.0f; // the maintainer's limit for every flash cue

// A flash cue's rate is allowed.
inline bool FlashOk(float hz) { return hz > 0 && hz < kMaxFlashHz; }

// ---- the grammar (section 4, R12): what carries HUD 2's flavour onto a new screen
// Pips for any quantity: how many of n segments a share lights. Anything above zero lights one, so a nearly empty quantity never reads as none.
inline int PipsLit(float share, int n)
{
    if (n <= 0 || !(share > 0))
        return 0;
    const float s = std::min(1.0f, share);
    return std::max(1, std::min(n, static_cast<int>(s * n + 0.5f)));
}
// The accent edge faces the eye: a plate's edge is on the side nearest the reticle or the reading start. A plate left of the reference has it on
// its right, one right of it on its left; a dialog keeps its centred plate's top edge (R10).
enum class Edge
{
    Left,
    Right,
    Top
};
inline Edge AccentEdge(float plateCentreX, float eyeX, bool dialog)
{
    if (dialog)
        return Edge::Top;
    return plateCentreX < eyeX ? Edge::Right : Edge::Left;
}
// The HOLD ring: the share of the ring filled; a released hold shows nothing.
inline float HoldShare(float held, float needed, bool down)
{
    if (!down || needed <= 0 || held <= 0)
        return 0;
    return std::min(1.0f, held / needed);
}
// Which of a control's kinds takes the focused word in INK (R9): text controls, through +0x348. Box buttons and rich text keep today's.
enum class WordClass
{
    TextControl,
    BoxButton,
    RichText,
    SkinChip
};
inline bool WordTakesInk(WordClass c) { return c == WordClass::TextControl || c == WordClass::SkinChip; }

// The text control that carries the focused row's word (R9), by the focused control's name; false when the row has none. `out` holds at least 40.
inline bool FocusWord(const char* focus, char* out, size_t outLen)
{
    struct Map
    {
        const char *row, *word;
        bool pad2; // the word's number has two digits, the row's may have one
    };
    static const Map kMap[] = {{"PauseButtonBox", "PauseButtonText", false},
                               {"MissionVendorSummaryBox", "MissionVendorSummaryTitle", false},
                               {"ItemView", "ItemName", true},
                               {"ItemButton", "ItemName", true}};
    for (const Map& m : kMap)
    {
        const size_t n = strlen(m.row);
        if (strncmp(focus, m.row, n) != 0 || focus[n] < '0' || focus[n] > '9')
            continue;
        const int number = atoi(focus + n);
        const int wrote = m.pad2 ? snprintf(out, outLen, "%s%02d", m.word, number) : snprintf(out, outLen, "%s%d", m.word, number);
        return wrote > 0 && static_cast<size_t>(wrote) < outLen;
    }
    return false;
}

// ---- motion (6.7)
enum Motion : int
{
    MotionFull = 0,
    MotionFades = 1,
    MotionNone = 2
};
inline int ClampMotion(int v) { return v < MotionFull || v > MotionNone ? MotionFull : v; }
constexpr float kEaseInS = 0.150f, kEaseOutS = 0.100f;
// The scrim's level (0..1 of its peak) one step on: it eases in and out, input never waits for it. skin_motion 2 cuts.
inline float EaseStep(float level, bool open, float dt, int motion)
{
    if (ClampMotion(motion) == MotionNone)
        return open ? 1.0f : 0.0f;
    const float step = dt / (open ? kEaseInS : kEaseOutS);
    return open ? std::min(1.0f, level + step) : std::max(0.0f, level - step);
}

// THE MAP COMES AND GOES (the maintainer, 21 Dec 2026: "Opening the NavMap lacks a proper transition"): the full-screen ground rises from the
// press on, while the game's window slides unseen; the map comes out of it as its page's panels come, and all of it goes with the panels.
struct MapCome
{
    float ground = 0, veil = 1; // how far the ground is in; how much of it lies over the game's map still
    // `comes`: the map is on its way; `stands`: its page stands over it; inS, outS: the panels' own seconds (h2\h2_elements.h kFadeIn, kTurnOut)
    void Step(bool comes, bool stands, float dt, int motion, float inS, float outS)
    {
        if (ClampMotion(motion) == MotionNone)
            return void((ground = comes || stands ? 1.0f : 0.0f, veil = stands ? 0.0f : 1.0f));
        ground = comes || stands ? std::min(1.0f, ground + dt / inS) : std::max(0.0f, ground - dt / outS);
        veil = stands ? std::max(0.0f, veil - dt / inS) : 1.0f;
    }
    static float Eased(float v) { return v * v * (3 - 2 * v); }
};

// WHAT THE GAME DRAWS UNDER A PAGE GOES WITH IT: the game ends its window at the press (the map, the dealer's ship), in one frame, while the page over
// it fades. So the press waits for one more drawn frame, of which a picture is taken; that picture goes with the page
struct LastPicture
{
    enum Stage
    {
        None,
        Asked, // the press waits, the next frame drawn is pictured
        Taken, // it goes on; the picture stands in for the window, and goes once that is gone
    } stage = None;
    bool went = false; // the press went on
    float since = 0;   // how long this stage lasts, s
    float light = 0;
    static constexpr float kDrawnByS = 0.1f, kGoneByS = 1; // no picture until then, the press goes on without; the window never went
    // the press comes: true: it waits (Step says when it goes on)
    bool Holds(int motion)
    {
        if (stage == Taken || ClampMotion(motion) == MotionNone)
            return false;
        if (stage == None)
            stage = Asked, since = 0, light = 0;
        return true;
    }
    // the frame was drawn; `ok`: and pictured
    void Drawn(bool ok)
    {
        if (stage == Asked)
            stage = Taken, went = false, since = 0, light = ok ? 1.0f : 0.0f;
    }
    // once a frame, `stands`: the game's window does. True, once: the press goes on now. (A stage's end is looked for before the frame's time is
    // added, so one long frame alone ends none: a slow PC has its picture too)
    bool Step(bool stands, float dt, float outS)
    {
        if (stage == Asked && (!stands || since >= kDrawnByS))
            stage = stands ? Taken : None, went = false, since = 0;
        const float was = since;
        since += dt;
        if (stage != Taken)
            return false;
        if (!stands)
            light -= dt / outS;
        else if (!went)
            return went = true;
        if ((!stands && light <= 0) || was >= kGoneByS)
            stage = None, light = 0;
        return false;
    }
    // the game did not take the press that went on: its window lives on, and no still picture lies over it
    void Refused() { stage = None, light = 0; }
    // from the frame the press went on: the window may stand empty for one more before it is gone (the ship dealer's, without its ship)
    bool Shows() const { return stage == Taken && went && light > 0; }
};

// WHO DRAWS A FLIGHT'S FRAME under a menu and just after it: the flight HUD is off while a menu pauses the flight, and comes back some frames after it
// is gone. Until then the menu's own pass goes on, or its last frame is followed by an empty one and then by its fade
struct FlightFrame
{
    bool asks = false;    // a menu, a question or the bindings screen stands, or the last of them goes
    bool modal = false;   // a menu of the game's is up
    bool menu = false;    // ... or one HUD 2 draws
    bool hudDraws = false; // the flight HUD is out
    bool goes = false;    // windows of ours stood in the last frame
};
inline bool OverFlight(const FlightFrame& f) { return (f.asks && (f.modal || f.menu)) || (f.goes && !f.hudDraws); }

// ---- the loading screen, form C (6.4)
constexpr float kLoadBarAfterS = 1.5f;
constexpr int kLoadPips = 24;
constexpr float kLoadGapS = 2.0f; // brackets further apart than this are another load
// What the screen shows after `elapsed` seconds of a load.
inline bool LoadBarShows(float elapsed) { return elapsed >= kLoadBarAfterS; }
// The native bar's share read as progress: the game has no 0..1 value, only a fill that wraps, so a wrap holds full: never a looped animation.
inline float LoadShare(float was, float now)
{
    if (!(now >= 0) || now > 1)
        return was;
    return std::max(was, now);
}

// ---- the cursor set (6.6, decisions\D1b_cursor.jpg): the 19 names of DATA\mouse.ini, one meaning each
enum class CursorShape
{
    Arrow,
    Stretch,
    Reticle,
    Bubble
};
enum class CursorTint
{
    Chrome,
    Neutral,
    Hostile,
    Friend,
    Amber
};
enum CursorForm : unsigned
{
    FormPlain = 0,
    FormCorners = 1, // hostile (drawn since 7 Nov 2026 as the solid darts its tint gives: skinover DrawReticle)
    FormSpokes = 2,  // firing (the darts pushed in, the ring bolder)
    FormBar = 4      // cannot fire
};
struct CursorRow
{
    const char* name;
    CursorShape shape;
    CursorTint tint;
    unsigned form;
    const wchar_t* word; // a bubble's
};
constexpr int kCursorCount = 19;
inline const CursorRow* CursorRows()
{
    static const CursorRow rows[kCursorCount] = {
        {"arrow", CursorShape::Arrow, CursorTint::Chrome, FormPlain, nullptr},
        {"stretch", CursorShape::Stretch, CursorTint::Chrome, FormPlain, nullptr},
        {"cross", CursorShape::Reticle, CursorTint::Chrome, FormPlain, nullptr},
        {"neutral", CursorShape::Reticle, CursorTint::Neutral, FormPlain, nullptr},
        {"hostile", CursorShape::Reticle, CursorTint::Hostile, FormCorners, nullptr},
        {"friendly", CursorShape::Reticle, CursorTint::Friend, FormPlain, nullptr},
        {"fire", CursorShape::Reticle, CursorTint::Hostile, FormSpokes, nullptr},
        {"fire_neutral", CursorShape::Reticle, CursorTint::Neutral, FormSpokes, nullptr},
        {"fire_friendly", CursorShape::Reticle, CursorTint::Friend, FormSpokes, nullptr},
        {"no_fire", CursorShape::Reticle, CursorTint::Amber, FormBar, nullptr},
        {"talk_mission", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"JOB"},
        {"talk_info", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"INFO"},
        {"talk_rumor", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"RUMOR"},
        {"talk_story", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"STORY"},
        {"talk_bribe", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"BRIBE"},
        {"talk_blowoff", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"..."},
        {"talk_equip_dealer", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"GEAR"},
        {"talk_commodity_dealer", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"GOODS"},
        {"talk_ship_dealer", CursorShape::Bubble, CursorTint::Chrome, FormPlain, L"SHIPS"},
    };
    return rows;
}
// The row of the game's current cursor name; null for a name the table does not know (a mod's): that cursor stays the game's.
inline const CursorRow* CursorFor(const char* name)
{
    if (!name)
        return nullptr;
    const CursorRow* rows = CursorRows();
    for (int i = 0; i < kCursorCount; ++i)
#ifdef _WIN32
        if (_stricmp(rows[i].name, name) == 0)
#else
        if (strcmp(rows[i].name, name) == 0)
#endif
            return &rows[i];
    return nullptr;
}
// The game's software cursor scales with the screen's width, so this one does: 0.052 H at 16:9, the size of the frames.
constexpr float kCursorSizeW = 0.052f * 9.0f / 16.0f;
inline float CursorSize(float screenW) { return kCursorSizeW * screenW; }

// ---- the hover help's place (6.6): the box where the game put it, unless something HUD 2 draws over the game's UI stands there (the strip, the room
// words, the NeuroNet box, a map panel, the prompt lane: the game's own box sat under them, GitHub issue 71); then the free place nearest to it. Pixels.
struct TipRect
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
inline bool TipOverlaps(const TipRect& a, const TipRect& b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }
// `want` the box at the game's place, `area` where a box may stand (the safe area), `blocks` what it must not cover, `gap` kept from them. The candidates are the
// wanted place kept inside the area and, for each block a candidate covers, that candidate moved just past each of the block's four sides (three rounds: a
// box pushed off the strip may land on the room words). The nearest free one wins (its top-left's distance from the wanted one); with none free, the
// wanted place inside the area (false).
inline bool TipPlace(const TipRect& want, const TipRect& area, const TipRect* blocks, int n, float gap, TipRect& out)
{
    const float w = want.x1 - want.x0, h = want.y1 - want.y0;
    const auto at = [&](float x, float y)
    {
        TipRect r;
        r.x0 = std::min(std::max(x, area.x0), area.x1 - w), r.y0 = std::min(std::max(y, area.y0), area.y1 - h);
        r.x1 = r.x0 + w, r.y1 = r.y0 + h;
        return r;
    };
    const auto clear = [&](const TipRect& r)
    {
        for (int i = 0; i < n; ++i)
            if (TipOverlaps(r, blocks[i]))
                return false;
        return true;
    };
    constexpr int kMax = 256;
    TipRect cand[kMax];
    int count = 0;
    cand[count++] = at(want.x0, want.y0);
    for (int round = 0, from = 0; round < 3; ++round)
    {
        const int to = count;
        for (int c = from; c < to; ++c)
            for (int i = 0; i < n && count + 4 <= kMax; ++i)
                if (TipOverlaps(cand[c], blocks[i]))
                {
                    const TipRect& b = blocks[i];
                    cand[count++] = at(b.x1 + gap, cand[c].y0);
                    cand[count++] = at(b.x0 - gap - w, cand[c].y0);
                    cand[count++] = at(cand[c].x0, b.y1 + gap);
                    cand[count++] = at(cand[c].x0, b.y0 - gap - h);
                }
        from = to;
    }
    int best = -1;
    float bestD = 0;
    for (int c = 0; c < count; ++c)
    {
        const float dx = cand[c].x0 - want.x0, dy = cand[c].y0 - want.y0, d = dx * dx + dy * dy;
        if (clear(cand[c]) && (best < 0 || d < bestD))
            best = c, bestD = d;
    }
    out = cand[best < 0 ? 0 : best];
    return best >= 0;
}

// ---- a HUD 2 word's help (6.6, GitHub issue 71): the help of the game control the word stands for - its ToolTip's short tip (the hint IDS, with the
// command's key: "Neural Net Log (F5)") and its Rollover's long hint ("The Bar is the place ..."). The short tip shows only where it says more than the word:
// it is left out when it reads as the word itself, letters and digits alike, case aside ("Bar" on BAR, "Ship Dealer" on SHIP DEALER). The game shows the
// help after the cursor rested on the control a quarter of a second (the ToolTip's +0x168, the Rollover's 0.25 s: docs\game "The hover help's fields").
constexpr float kHelpRest = 0.25f;
inline bool SameWords(const std::wstring& a, const std::wstring& b)
{
    const auto next = [](const std::wstring& s, size_t& i) -> wchar_t
    {
        for (; i < s.size(); ++i)
            if (iswalnum(s[i]))
                return str::Upper(std::wstring(1, s[i++]))[0];
        return 0;
    };
    for (size_t i = 0, j = 0;;)
    {
        const wchar_t x = next(a, i), y = next(b, j);
        if (x != y)
            return false;
        if (!x)
            return true;
    }
}
// The help's lines: the short tip unless it is the word, then the long hint; empty for none.
inline std::wstring WordHelpText(const std::wstring& word, const std::wstring& tip, const std::wstring& hint)
{
    std::wstring s = tip.empty() || SameWords(word, tip) ? std::wstring() : tip;
    if (!hint.empty())
        s += (s.empty() ? L"" : L"\n") + hint;
    return s;
}

// ---- CONTINUE (6.3, D9): one press loads the latest save
struct SaveStamp
{
    const char* file = nullptr;
    uint64_t time = 0; // FILETIME
    bool hidden = false;
};
// The newest listed save's index, -1 with none: no save, no CONTINUE. A later entry wins a tie, as the newest written.
inline int LatestSave(const SaveStamp* saves, int count)
{
    int best = -1;
    for (int i = 0; i < count; ++i)
        if (saves[i].file && saves[i].file[0] && !saves[i].hidden && (best < 0 || saves[i].time >= saves[best].time))
            best = i;
    return best;
}
// The six places of the menu: the game's five buttons keep the first and last native lines; CONTINUE takes the first, the five spread down to the
// last. `slot` 0 is CONTINUE, 1..5 the game's five.
inline float MenuSlotY(float firstY, float lastY, int slot) { return firstY + (lastY - firstY) * static_cast<float>(slot) / 5.0f; }
constexpr float kContinueTimeoutS = 6.0f; // the load screen's slide is 2.4 s: past this CONTINUE gives up and leaves it open

// ---- base text (rows 29-31, 41, 42; R1)
// One rung by resolution, 800 first: a rung doubles the stem at 800 lines, 1.35x at 4K. Rows at pitch 0.065 (the ship dealer's) take none.
constexpr float kRungHeight = 900.0f;
inline int NameRungs(float screenH, float rowPitch)
{
    if (rowPitch < 0.066f)
        return 0;
    return screenH <= kRungHeight ? 1 : 0;
}

// ---- one frame for the five windows (R8): one top line and left edge. x in fractions of W, y of H.
constexpr float kFrameTop = 0.115f;
constexpr float kFrameCentreY = 0.54f; // a NeuroNet window's centre: midway from the docked strip's tabs to the prompts
inline float FrameLeft(float sideW) { return sideW; }

// ---- the save lists (audit 139_ B): the game draws a fixed count of rows (20; 16 in save mode) at its font's line height into a
// box of fixed height, so HUD 2's larger text ran the rows past the box. The rows that fit: whole lines in the box, at least
// one, at most the game's own count (a box with room for more keeps the game's count). The small allowance absorbs the
// projection's rounding (the game's box at its own font holds its 20 lines to the pixel).
inline int RowsThatFit(float boxPx, int linePx, int gameRows)
{
    if (gameRows <= 0)
        return 0;
    if (linePx <= 0 || !(boxPx > 0))
        return gameRows;
    const int fit = static_cast<int>(std::floor(boxPx / static_cast<float>(linePx) + 0.05f));
    return std::max(1, std::min(fit, gameRows));
}
// The shared bar of a list showing `rows` of `count`: the first row it may stand on (the game's own UIScroll keeps value <= max - page).
inline int LastFirstRow(int count, int rows) { return std::max(0, count - rows); }
// The dates' column (the maintainer, card 14, 21 Nov 2026): the game's date box has a fixed width and its draw cuts what passes it, so
// HUD 2's larger text lost the minutes. A box narrower than its widest date grows to the left by what is missing (its right edge,
// beside the bar, stays), and the names' box ends a gap before it; the game cuts the names there as it cut them at the dates
// before. A box the dates fit keeps the game's place. All in the boxes' own units (x the left edge, w the width); the dates never
// start before the names do.
struct DateColumns
{
    float datesX = 0, datesW = 0, namesW = 0;
};
inline DateColumns FitDates(float namesX, float namesW, float datesX, float datesW, float needW, float gapW)
{
    DateColumns r{datesX, datesW, namesW};
    if (!(needW > datesW) || !(datesW > 0) || !(namesW > 0))
        return r;
    const float right = datesX + datesW;
    r.datesX = std::max(right - needW, namesX);
    r.datesW = right - r.datesX;
    r.namesW = std::max(0.0f, std::min(namesW, r.datesX - std::max(gapW, 0.0f) - namesX));
    return r;
}
// The names' column (the maintainer, 21 Nov 2026: "End with \"...\""): a save name its box cuts ends with "..." instead, so the player
// sees it goes on. `boxPx` the box's width as the game's draw compares it (a name no wider is whole: the game's text stays),
// `roomPx` where the "..." must end (a space before the dates); `width` measures a text in pixels with the column's own font (< 0:
// not measured). Returns the name's longest start that fits with "..." after it (its trailing spaces dropped), or "" when the name
// stays the game's: it fits, a measure failed, or not one character fits before the "...".
template <typename Width> std::wstring CutName(const std::wstring& name, int boxPx, int roomPx, Width width)
{
    const int whole = width(name);
    if (whole < 0 || whole <= boxPx || roomPx > boxPx || roomPx <= 0)
        return std::wstring();
    auto cut = [&](size_t n) {
        std::wstring s = name.substr(0, n);
        while (!s.empty() && s.back() == L' ')
            s.pop_back();
        return s.empty() ? s : s + L"...";
    };
    size_t lo = 0, hi = name.size(); // the widest start that fits lies in [lo, hi): a start's width never shrinks as it grows
    while (hi - lo > 1)
    {
        const size_t mid = (lo + hi) / 2;
        const std::wstring s = cut(mid);
        const int w = s.empty() ? 0 : width(s);
        if (w < 0)
            return std::wstring();
        (w <= roomPx ? lo : hi) = mid;
    }
    return cut(lo);
}

// ---- a NeuroNet page's card on the screen (audit 283_): the card (the game's rich box, `left` its left edge in pixels, `gameW` the width
// the game gave it, `perUnit` pixels a width unit) keeps the game's width where it ends on the screen; where it would run past the
// right edge (`screenW`), it narrows to end there with its scroll bar's room (`barPx`). In the setter's units. A card with no room left
// at all (its left past the edge less the bar) keeps the game's width: nothing here makes it whole.
inline float CardWidth(float left, float gameW, float perUnit, float screenW, float barPx)
{
    if (!(perUnit > 0) || !(gameW > 0) || left + gameW * perUnit <= screenW + 0.5f)
        return gameW;
    const float room = (screenW - barPx - left) / perUnit;
    return room > 0 ? std::min(gameW, room) : gameW;
}
// The pixels the game makes of a rich box `w` units wide whose left edge stands at `x` (exact), `perUnit` pixels a unit (the UI camera's
// scale over the box's depth): its layout (0x579E90) cuts each edge to a whole pixel (ftol) and takes the difference, so the same width
// is 278 or 279 px by where it stands (1024x768: 0.36 at x 772.509 is 278, at 770.940 is 279). 0 when nothing is given.
inline int GamePixels(float x, float w, float perUnit)
{
    if (!(w > 0) || !(perUnit > 0) || !(x >= 0))
        return 0;
    return static_cast<int>(x + w * perUnit) - static_cast<int>(x);
}
// Whether a card that runs off the screen keeps its text hidden (its hole shut) this pass: until its window is placed, and then until the
// reads it narrows by (the UI camera's scale, the box's place) come; it never shows at the wrong width. A read that fails `tries` passes
// running (`failedPasses`; an unresolved camera counts as all of them at once) gives the card back at the game's width with its text, as
// before the narrowing (audit 302_): hiding the player's text is worse than an overflow. A card that fits or has narrowed shows.
inline bool CardHold(bool runsOff, bool narrowed, bool placed, int failedPasses, int tries)
{
    if (!runsOff || narrowed)
        return false;
    return !placed || failedPasses < tries;
}
} // namespace skinrules
