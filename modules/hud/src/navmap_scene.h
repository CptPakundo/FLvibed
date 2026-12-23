// The full-screen nav map's furniture as a scene (the Map tab of HUD 2's NeuroNet; docs\MAP_PLAN.md, modules\hud\docs\UI_HUD2_SKIN.md 6.1):
// where its title, LAYERS chip, cards, chips, the line at its foot, the influence legend and the world's PAUSED stand, and their drawing,
// as functions of what the host read for them (SceneIn, LegendIn, PausedIn). Pure: no game header, no global it writes, no clock of its own;
// it draws through core\ui\hud2_kit and returns what the host keeps (the keep-outs, the chips for the pad's walk and the clicks). The
// hosts: navskin.cpp (the furniture), mapcells.cpp (the legend), nnpage.cpp (PAUSED). The layout sweep lays the same scene out with no game.
#pragma once
#include "common.h"
#include "navmap_layout.h"
#include "ui/hud2_kit.h"

#include <string>
#include <vector>

namespace navscene
{
using Rect = navlayout::Rect;

// A chip the host offers: its id (navskin's table; the host's click answers it), its word, whether the game enables it, whether it is the
// view or layer in force.
struct ChipIn
{
    int id = -1;
    const wchar_t* word = L"";
    bool enabled = false, current = false;
};
// One row of the left card's route: "1  Planet Manhattan" and its distance ("12.3 K"; empty when the player's place does not read).
struct RouteRow
{
    std::wstring label, distance;
};

// What the furniture is laid out from, pixels unless named.
struct SceneIn
{
    float W = 0, H = 0;
    float side = 0;  // the margin in force (navlayout::MapOut side x W)
    float panel = 0; // a card's width (MapOut panel x H)
    float top = 0;   // the chips' row (deckmode EdgeH)
    float laneTopH = 0, laneBottomH = 0; // the bottom lane, fractions of H (deckmode LaneTopH / LaneBottomH)
    float size = 0;  // a chip's word
    hud2kit::GlyphStyle glyphs; // the pad's family and glyph_look (the foot's line)
    float signH = 0; // how high a button's sign stands (px: hudsize::SignH)
    bool pad = false;           // the pad's form; else the keyboard-and-mouse form
    bool laneTaken = false;     // the open chat line stands in the lane (chatline.h): on the pad the on-screen keyboard has the pad, the foot's lines close up
    // the keyboard's lane shared with the open chat line (audit 185_ U5 STATE 6; chatline.h Share): the mouse's line from the left, the
    // chat line at the right end (core\game\promptfit.h Share; SceneOut line* the plan)
    bool share = false;
    float shareRight = 0, shareNeed = 0, shareNeedMin = 0, shareNeedLeast = 0, shareLineTop = 0;
    int view = 1;              // 0 the universe (Sirius), 1 a system, 2 a sector
    bool zoomed = false;        // a system view not at its widest
    bool inSpace = false;       // the player's ship is in space
    bool listOpen = false;      // the pad's destination list stands
    int focus = -1;             // the pad's focused chip id, -1 none (the layers' card is open while it is not)
    bool layersOpen = false;    // the mouse's LAYERS card is open
    int hover = -1;             // the click box's hovered slot (skinchip::Hovered)
    int openLayersId = -1;      // the id of the mouse's LAYERS chip
    // the title: the game's word for the system on show, at the pages' title place (nnpage_kit.h Bounds)
    std::wstring system;
    float titleLeft = 0, titleY = 0;
    // drawn after the map in the pass, their places from the last: the strip, the mouse's CLOSE, the pad's prompt pills
    std::vector<Rect> after;
    // the left card: the objective, the route, what the mission offers
    std::wstring objective;
    std::vector<RouteRow> route;
    std::vector<ChipIn> mission;
    // the right card: the selection (`card`: an object is selected; `selName` empty: its name does not read), what it offers on the mouse
    bool card = false;
    u32 selEdge = 0; // the accent edge's colour: the selection's relation to the player
    bool selRead = false; // its name reads: the card's lines stand
    std::wstring selName, selLine;
    bool selHasId = false; // the second line (faction, distance) stands
    std::vector<ChipIn> select;
    // the layers' card: the two views, then the layers and the filters the game shows
    ChipIn views[2];
    std::vector<ChipIn> layers;
    // the mouse (the card opens where the click was)
    float mouseX = 0, mouseY = 0;
    bool clicked = false; // the left button is down
    float dt = 0;         // seconds since the last frame's furniture (the cards' plates ease), at most 0.05
    // the click box: a clickable chip, its slot back (-1 none). Null: nothing clicks (the sweep).
    int (*hot)(void* ctx, const Rect& r, int id) = nullptr;
    void* hotCtx = nullptr;
};
// What the furniture carries from frame to frame.
struct SceneState
{
    float panelH[3] = {}; // the left card's, the right card's, the layers' card's plate (eases to what it holds)
    float cardAt[2] = {}; // the mouse's card: where it opened
    bool cardUp = false, clickWas = false;
};
// A chip as placed this frame (the pad's walk, the views' chips): drawn or, in a closed layers' card, placed only.
struct PlacedChip
{
    int id = -1;
    Rect r;
    bool enabled = false, stepper = false;
};
struct SceneOut
{
    std::vector<Rect> keepOut; // what the map's labels and the legend keep out of, next frame
    std::vector<Rect> keep;    // the cards and the foot's lines: the prompt lane's keep-outs (winplates::g_keep) too
    std::vector<PlacedChip> chips;
    bool lineSet = false;   // SceneIn share: the chat line's left edge, its keys' words, Share's step
    float lineX0 = 0;
    bool lineWords = true, lineLeast = false;
    int lineStep = 0;
};

// A plate's height eases to `target` (kMoveSec's rule: a change of height travels); `dt` seconds since the last step.
void Ease(float& h, float target, float dt);
// The furniture, drawn in the pass over the map: the title, LAYERS (mouse), the left and right cards, the layers' card, the foot's line.
void Furniture(const SceneIn& in, SceneState& state, SceneOut& out);

// The influence legend (GitHub 61, 94): its column, under the selection's card, a third down the right panel at least.
inline Rect LegendColumn(const Rect& right, float H, bool card)
{
    Rect c = right;
    c.y0 = std::max(c.y0 + (card ? 0.130f * H : 0) + 0.018f * H, c.y0 + 0.30f * c.H());
    return c;
}
struct LegendIn
{
    Rect column;         // LegendColumn
    float edge = 0;      // how far right it may grow: the screen's narrowest margin
    float H = 0;
    u32 colour[3] = {};  // friendly, neutral, hostile: the game's zone colours (hostcalls MapZoneIds)
    const Rect* keep = nullptr; // the last frame's keep-outs (SceneOut keepOut)
    int nKeep = 0;
};
// The legend from its column's top, under every keep-out it would meet, grown or wrapped to show each line whole; none when it does not fit.
void Legend(const LegendIn& in);

// PAUSED (the world's pause in space), where the eye looks for the time: on the map's mouse form left of the LAYERS chip on the title row
// (clear of the card that opens under the chip: GitHub 94), else at the title row's right end (on the map's mouse form with no chip, a row lower).
struct PausedIn
{
    float right = 0, titleY = 0, H = 0; // the page frame's (nnpage_kit.h Bounds)
    bool mapMouse = false;              // the map, keyboard-and-mouse form
    bool chip = false;                  // the LAYERS chip stands: its left edge and the chips' gap
    float chipLeft = 0, gap = 0;
};
void Paused(const PausedIn& in);
} // namespace navscene
