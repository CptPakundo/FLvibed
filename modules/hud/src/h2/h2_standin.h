// HUD 2's data-unknown stand-in (the maintainer, 4 Dec 22:11: when a panel shows, "a dynamic, contextual and neat looking
// "data unknown" stand-in for the unknown elements ... show up, flash a bit, and then fade away"; design and critic:
// ..\.flvibed\lane_scratch\unknown\design.md, critic.md). Off unless the host hands a StandIn whose style is not kStandOff
// (FrameIn::dataUnknown; the game hands none but by its TEST verb). Its default look is C, the sweep (his card, OW 5 Dec
// 17:21: "C: a sweep + the word", the band's lines smoothed, the words reworded).
// One rule, its numbers data: an element's show edge (it would stand now and did not the frame before: its first show and
// every unhide alike) starts a life; the parts it then cannot draw (each kind names them where it names an unknown fact:
// Ctx::UnknownAt, their kind, box and colour family) are drawn ONCE, at that edge, by the style into a list of the element's
// own; through the life only one light factor changes (the plan's Draw::light: no vertex is sent again), the sweep's
// moving bar alone excepted (style C). After the life nothing is drawn: the frame is today's.
// An element whose every fact is unknown (today hidden whole, h2_frame.cpp Place) shows for its life with the panel's word
// (`TARGET DATA PENDING`): room kRoomBump places it as a shown panel (the others give way for the life), kRoomFixed draws it
// as a strip of its outline and the word that gives way to every shown panel (no known part moves).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_paint.h"

#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
enum StandStyle : int
{
    kStandOff = 0, // today's frame
    kStandGhost,   // A: the part's own silhouette in scan rows (an arc: one continuous band of rows along it)
    kStandTablet,  // B: one tablet a panel, naming what is missing ("NO RANGE DATA")
    kStandSweep,   // C: a scan passes each part once and leaves plain end ticks
    kStandStyles
};
enum StandRoom : int
{
    kRoomFixed = 0, // an all-unknown panel as a strip that gives way to every shown panel: no known part moves
    kRoomBump,      // an all-unknown panel placed as a shown one for its life (the others give way, then come back)
};
// a part's kind: how a style draws it
enum PartKind : int
{
    kPartName = 0, // a word set from its left
    kPartNumber,   // a short value set from its right
    kPartBar,      // a straight meter (its cells' box)
    kPartArc,      // a meter along a path (the arch's bands): `path` its middle line, `width` across it
};
// a part an element could not draw this time (h2_frame.h Ctx::UnknownAt; collected with its chrome)
struct UnknownPart
{
    int kind = kPartName;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // its ink box (px; an arc: its path's box)
    int fam = kFamIce;                    // its colour family (h2_paint.h Fam)
    const char* label = "";               // what it is, in the stand-in's words ("RANGE"): parts of one label are one fact group
    std::vector<P> path;                  // an arc's middle line, one end to the other
    float width = 0;                      // an arc's width (px)
    float keepX = 0, keepY = 0, keepR = 0; // a circle its shapes stay out of (the arch's ship circle: its own geometry; 0 none)
    // the element's place for the stand-in's word, clear of its outline (the arch's: over its crown, h2_arch.cpp WordSlot):
    // the tablet centred on slotX, its lower line on slotY, at most slotW wide; slotW 0: none (the host part's own place)
    float slotX = 0, slotY = 0, slotW = 0;
};

// The stand-in's numbers (the host's tuning; the design's names). The defaults are the approved look (OW 5 Dec 17:21): C,
// the sweep, with the part word, no rearm, the fixed room (A and B keep the critic's one dip, critic.md).
struct StandIn
{
    int style = kStandSweep;
    bool partWord = true;  // a partly unknown panel: one tablet naming what is missing (A, C; B is this alone)
    bool panelWord = true; // an all-unknown panel: its word (`TARGET DATA PENDING`)
    int room = kRoomFixed;
    // the light's life (t: seconds since the element's start): appear tIn (C: the sweep's sweepDur), nFlash dips of flashDur
    // to flashLow (A and B: C's sweep is its flash, no dips - the critic's; StandDips), hold tHold, fade tOut; all x peak
    float tIn = 0.10f, flashDur = 0.20f, flashLow = 0.35f, tHold = 0.45f, tOut = 0.45f;
    int nFlash = 1;
    float peak = 0.75f;   // of a word's light: a stand-in is never brighter than real text
    float stagger = 0;    // seconds between elements starting in one frame (reading order), at most staggerMax
    float staggerMax = 0.20f;
    float rearm = 0;      // seconds before an element may start again (0: every show starts one, as he said)
    float redMix = 0.35f; // a hull-red part mixed this far toward white (no saturated red flashes)
    // A
    float nameW = 0.55f;  // a name's bar: this share of its room
    float numDigits = 3;  // a number's bar: this many digit widths
    float cut = 6;        // the bar's far end cut at this slant (u)
    float ghostLit = 0.55f; // the rows' light
    // B and the words
    float wordPx = 17;    // the tablet's text (u: the smallest step)
    // C
    float sweepDur = 0.30f, sweepW = 3, sweepLit = 0.9f, tick = 5;
};
// the dips a life makes (nFlash; C none: its sweep is its flash)
int StandDips(const StandIn& s);
// how long a life lasts at the light's moment (h2_life.h LifeNow: it moves, it only fades, or it is still)
struct LifeNow;
float StandLife(const StandIn& s, const LifeNow& life);
// the light at t seconds after the start (0 before it and after the life)
float StandLight(const StandIn& s, float t, const LifeNow& life);
// a named set of numbers over the defaults (the bench's --standin: "style=A,nFlash=2,..."; "on": the defaults as they are):
// false and why on a name or value it does not know (nothing changed then)
bool StandSet(StandIn& s, const std::string& text, std::string& why);
const char* StandStyleName(int style);

struct StandBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// An element's stand-in across frames (h2_frame.h ElementOut::stand)
struct StandLifeState
{
    bool wanted = false;    // it would stand last frame
    bool live = false;      // a life runs
    double t0 = 0, last = -1e30; // its start, the last start
    float delay = 0;        // its place in the cascade (s)
    bool all = false;       // an all-unknown panel standing for its life (placed: room bump)
    bool strip = false;     // ... drawn as a strip (room fixed)
    float sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0; // the strip's box
    std::string said;       // what the report says of it (why a strip was not drawn)
    uint64_t key = 0;       // what its lists were made from (made again only when it changes)
    Lists lists;            // its shapes
    Lists sweep;            // C's moving bars (made each frame they move)
    uint64_t sweepKey = 0;
    bool fresh = false, sweepFresh = false; // made this frame
    uint32_t made = 0, sweepMade = 0; // move on whenever `lists`, `sweep` are made (a back end's stamps)
    float light = 0;        // this frame's light
    float at = 0, life = 0; // this frame's seconds into its life, and the life's length (the report)
    int style = kStandOff;  // the style it was made in (the report)
    std::string word;       // the tablet's word drawn ("" none)
    StandBox tab;           // the tablet's box (empty: none; C's sweep passes the parts under it by)
    float sw = 0, sh = 0;   // the strip's word width and height, measured once for swKey (no glyph lookups a frame)
    uint64_t swKey = 0;
    int parts = 0;          // the parts it drew
};
// Every stand-in word by one rule: "<FACT> DATA PENDING" - one or two facts ("RANGE DATA PENDING", "SHIELD . SPEED DATA
// PENDING"), none or more than two: "DATA PENDING". No word says NO: over the red arch "NO SHIELD" read as the shield gone
// (the maintainer's card, OW 5 Dec 17:21 "Reword the words")
std::wstring PendingWord(const std::vector<std::string>& facts);
// an all-unknown panel's word by its element kind (h2_elements.h ElementKind: "TARGET DATA PENDING")
std::wstring PanelWord(int elementKind);
// a partly unknown panel's tablet for its parts' labels (PendingWord)
std::wstring PartWord(const std::vector<std::string>& labels);

// The stand-in's shapes for an element's parts into `out` (made once at its start, or when its parts change): the style's
// form of each part, the tablet (the panel's word on an all-unknown panel, else the part word; in the element's slot when its
// parts name one - the whole word, else the short form, else none - else on its widest non-arc part), `strip`: the strip's
// outline and the panel's word alone. `box` the element's (its panel word's place); returns the parts drawn, the word and
// the tablet's box (empty: none)
void StandMake(Painter& p, const StandIn& s, const std::vector<UnknownPart>& parts, int elementKind, bool all, bool strip, const StandBox& box,
               float u, Lists& out, int& drawn, std::wstring& word, StandBox& tab);
// C's moving bars at `t` seconds after the start into `out`, past every part but those under the tablet `tab` (it stands
// in for them); false: none (the sweep has passed)
bool StandSweep(Painter& p, const StandIn& s, const std::vector<UnknownPart>& parts, const StandBox& tab, float t, float u, Lists& out);
// the strip's height for its word (px)
float StripHeight(Painter& p, const StandIn& s, float u);
} // namespace h2
