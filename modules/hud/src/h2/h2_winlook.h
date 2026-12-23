// The windows' look (plan_050 unit 13; kElWindow, h2_window.h): how large their words, rows, panels and panes are, how dark the
// scene behind a page, how strong a quiet word - numbers of a file (modules\hud\data\looks\windows.tsv), read by the one
// reader (h2_lookfile.h). Lengths in u, the panels' unit: what u is on a screen and at a HUD size is h2_elements.h SizesFor's
// alone, the flight HUD's table (OW 2172); the words' sizes are this file's, a step over the flight's. The colours are not here:
// h2_winkit.h InkOf.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lookfile.h"

#include <cstdint>
#include <string>

namespace h2
{
struct WinLook
{
    std::string key, note;
    // the words (u)
    // (a step over the flight HUD's own - 24, 17, 22, 31: the maintainer, 20 Dec 2026 08:30, "The text looks a bit too small overall")
    float name = 27;      // a row's name and number
    float label = 27;     // a row's second line, a label and its figure, a head's count, a foot, a prompt, a key's size (a card's stat rows: readMost)
    float tab = 20.5f;    // the name under a tab's picture, which says the same: the one small word
    float title = 30;     // a panel's title, a row of tabs that is one, a button
    float cardName = 42;  // the item's name on its card
    float readMost = 35;  // the largest a card's long words and its stat rows are written (h2_winkit.h WinSizes::read, fact: from name to this)
    float line = 1.3f;    // a line's room, x its words' size: one share in every house (a face's own line runs from 1.2 to 1.8)
    float bigPic = 69;    // the card's picture (u)
    // AN ENTRY'S PLATE, one rule for every list and table (the maintainer, 20 Dec 2026 01:46, OW 2348: "properly plated at all sizes"), in
    // pixels of a screen 1080 high and whole ones on every screen (h2_winkit.h WinSizes): the gap between two, nothing in it (2 at least);
    // its edge all round (1); the clear room between the edge and its words, over and under (4) and at the sides (6); the bar of the one
    // in hand (3). Where the room is short there are fewer entries, never less gap
    float cellGap = 4, cellEdge = 1.3f, cellPad = 6, cellSide = 10, cellBar = 4;
    // ... and its colours, shares of the way from the panel's dark to the house's colour (the one in hand's edge: to the hand's yellow), each
    // raised until it stands apart on every house (h2_winparts.cpp WinPlateOf): its edge, its ground
    float cellLine = 0.72f, cellGround = 0.23f, handLine = 0.95f;
    // THE ONE PLATE'S ACCENTS (h2_plate.h; OW 2526, 2538): 1: everything that is pressed wears today's plate with a small share of foot
    // light, top light and side shade, and corner lines over it; 0: today's plate alone
    float plate = 1;
    // the panels (u)
    float inset = 14;     // clear room inside an outline
    float between = 9;    // between two panes
    float under = 33;     // a window under another: clear of both their rails, in every house
    float foot = 73;      // a page's foot over the screen's, the prompt line's room
    float barLane = 16;   // the position bar's lane at a list's or a text's right side: the bar (h2_winkit.h kBarU) and its gap to them
    // (how wide and how high a pane: no number of the look's, its words' and its rows' - h2_window.h WinPaneBy, the sizing rule)
    // the item card (u): between its picture and its name; under its head's words, and from its numbers' rule to its text; from
    // a line to the rule under it; under its first rule; under what the item fits; over and under a number; between two
    // things on one line; and the least of its width the changes' column takes (a share)
    float cardPic = 10, cardHead = 6, cardRule = 4, cardUnder = 8, cardSaid = 5, cardStat = 2.5f, cardCol = 12;
    float cardChange = 0.16f;
    // a pop-up with lists in it: its clear room inside the outline (u); how dark it makes the page behind it (the design's: a third
    // of its light left), and under its own panel on top of that (shares)
    float popInset = 20;
    float popDim = 0.66f, popBody = 0.97f;
    // the light of a card's ground in a row of cards (kPaneRow); how lit every other number of the item card stands (shares)
    float cellBed = 0.12f, cardBand = 0.13f;
    // (1 on; the maintainer, 17 Dec 2026 17:29: "Yes, like that" to both) what you have and what is left, over the item's action;
    // the gun the numbers are against marked in your list, and an arrow at each number that is better or worse
    float cardPurse = 1, compareMark = 1;
    // the side not in hand recedes as a whole, so that no outline has to say it: how dark its pictures, cells and lines, how dark
    // its words (shares; the maintainer took the dimming, 17 Dec 2026 18:27, and asked for handGrow beside it)
    float restVeil = 0.45f, restWords = 0.1f;
    // under the veil its cells keep a ground of their own, darker than the list's in hand (the least that stands apart), and only their
    // words and pictures dim (their light times restDim): the maintainer, 18 Dec 2026 07:12, "2 Cells keep ground" (OW 2137)
    float restDim = 0.5f;
    // a page's list in hand wider by this share of its own width, the other narrower (the maintainer, 17 Dec 2026 19:44: "10 percent";
    // 0: none), the item panel between them as wide as ever; how long the way takes (ms, its landing soft; 0: at once)
    float handGrow = 0.1f, handMs = 180;
    // both sides written alike (the veil alone says which is in hand, so a change of sides sends that alone)
    bool Even() const { return restVeil > 0; }
    // the light (shares)
    float dim = 0.45f;    // how dark the scene behind a page (the maintainer, 9 Dec 2026 23:16: "The room, dimmed")
    float quiet = 0.72f;  // a label beside its value
    float row = 0.86f;    // the rows not in hand
    float rest = 0.8f, restHead = 0.85f; // the side not in hand: its rows, its head
};
// the look `key` (empty: the first, the one worn) of its file's text; false (and why, with the line) on anything it does not read
bool ReadLook(const std::string& text, const std::string& key, WinLook& out, std::string& why, Drafts drafts = Drafts::Refused);
uint64_t LookKey(const WinLook& k);
} // namespace h2
