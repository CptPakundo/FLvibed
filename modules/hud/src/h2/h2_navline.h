// THE NAVIGATION LINE as drawn: its own element `navline` (kElNavLine), first in the order so every panel draws over it. A
// ribbon in the world along the way our autopilot would fly (h2_model.h NavLine: the points, what hides them), in the approved
// treatment N4 LAYERED (OW 1090, 1274; navline_rnd\r5\README_r5.md:90): a dark bed, an under-glow below it with scan rows, a
// faint glass base between two neon edges, chevrons of light floating above it and running toward the waypoint. It dims
// round the crosshair and ends at the waypoint's diamond; a trade lane's rail behind it is fainter.
// WHAT MOVES IS LIGHT: the chevrons, the scan rows and the breath are texels of one sheet of the light map that lies along the
// line (h2_light.h LightPlace::Along, kLightNav); its vertices are made again only when the line itself moves.
// IT IS A THING IN SPACE (his words of 11 Dec 03:49; core\game\navway.h): the chevrons and the scan rows are counted from the
// waypoint's end, so they stand in the world where the line's beginning moves with the ship; the chevrons run along it at their
// own pace, the ship's speed takes no part (their gap, point and thickness are one; nav_flow_pace may add to their speed alone).
// Widths and heights in m (they stand in the world); their least and most on the screen in px at 1080 lines (b, the screen's
// scale alone: the HUD's size does not change the world's).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"

#include <cstdint>

namespace h2
{
// its look: the travel look's `nav_` rows (h2_travel.cpp kSets). The defaults: the builder's numbers, not approved ones (the
// clip N4 LAYERED was approved as a look: modules\hud\data\looks\travel.tsv)
struct NavLook
{
    bool on = true;                        // the player's option (OW 1228 4b: the default; off, the waypoint's arrow alone)
    // its beginning: so much farther over the ship along space's up, and behind it, than the game's chase camera stands (x the ship's
    // radius; the camera read from the game: h2_navread.cpp Begins, navway.h Hang); its end as high over the waypoint. His words of 12 Dec 03:13: "even
    // the third person view of the ship won't see its start point": it comes in over the picture's top in every view (the heights
    // tried before, 11-12 Dec, as ship radii over the ship: 0.9 edge-on at the camera's height, 0.35 rising from the ship, 2.5 in front
    // of the camera, its beginning on the screen)
    float above = 0.6f, behind = 0.6f;
    float startM = 15;                    // (m) it widens from its beginning to its full width over this
    float glide = 1;                       // (s) a change of its way glides into the new one over this (his 11 Dec words: every
                                           // change glides, never snaps; OW 1090's cross-fade of a jump gone with them)
    float half = 1.8f, lift = 0.95f;       // its half width; how far the layers stand apart (m)
    float minW = 11;                       // never narrower (px)
    float light = 1;                       // all its light
    float bed = 0.34f;                     // the dark under it
    float halo = 0.22f, haloW = 2.2f, haloPx = 16; // the light round it, its reach (half widths, and px past them)
    float under = 0.16f, underW = 0.8f;    // the under-glow, its width (half widths)
    float scan = 3.2f, scanK = 0.45f;      // its rows' period (m), how far they swing
    float glass = 0.12f;
    float edge = 1, edgeW = 0.14f, edgeMin = 1.3f, edgeMax = 3.2f, edgeWhite = 0.25f, edgeGlow = 0.55f; // the edges (m; px)
    float core = 0.9f, coreW = 0.05f, coreMin = 0.7f, coreMax = 1.4f; // their white cores (m; px)
    float chev = 1, chevW = 0.82f, chevWhite = 0.6f; // the chevrons, their width (half widths)
    float chevGap = 14;                    // one so far from the next (m: the approved clip's at about half cruise speed)
    float chevLen = 2.6f;                  // their point ahead of their ends (m)
    float chevThick = 0.8f;
    float chevFar = 520;                   // none past this (m along it; fading over the last 120)
    float flow = 1, flowPace = 0;          // chevrons a second, and so many more at cruise speed
    float breath = 0.07f, breathS = 4;     // the slow swell of its light, its period (s)
    // its edges' flicker where the line itself bends, at its tightest (OW 1090's shimmer in turns; on its own bends since 12 Dec,
    // on and stronger at his word, OW 1821: 0.12 was near noise; the strength the builder's, by eye)
    float shimmer = 0.6f;
    float nearM = 1300, nearOver = 600, nearLight = 0.5f, nearIce = 0.45f; // brighter and whiter toward the waypoint: from here, over so far
    float rail = 0.58f;                    // the trade lane's light beside the free flight's
    float middle = 0.22f, middlePx = 12, middleOver = 30; // its light at the crosshair, full so far from it (px)
    float markPx = 9;                      // how far it ends from the waypoint's diamond (px)
    // the line's shape (core\game\navway.h Begin: the way flown, the fixed path ahead, the join onto it). The builder's numbers (12 Dec)
    bool anchored = true; // (read by nothing: the row h2_travel.cpp names it; both go together)
    float lag = 0.5f;                      // (s) the join's change half shown after this
    float past = 0.4f, pastM = 3000;       // the way flown: its light (behind the ship, past pastEase m), gone over so far (m)
    float bend = 300, bendPer = 1.5f;      // the join's bend close to the ship (navway Begin::bend: m; times its step across)
    float driftFrom = 12, driftS = 1, driftMost = 80; // the path drifts back to a strayed ship (Begin::driftFrom: m, s, m/s)
};
// where it stands on the screen, for what keeps clear of it or stands in for it (the travel marks)
struct NavAt
{
    bool drawn = false; // enough of it is in the picture to be seen
    bool top = false;   // it comes in over the picture's top: there (px), so wide (its half width, px)
    float x = 0, half = 0;
};
NavAt NavLineAt(const Model& m, const NavLook& k, float b, float W, float H);
} // namespace h2
