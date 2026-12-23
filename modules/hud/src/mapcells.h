// HUD 2 map's influence cells (GitHub #61, the maintainer's design v2B): on the political layer with the filter ALL, who operates where in the shown system as
// hex cells (core\game\influence.h), with the legend "POLITICAL MAP". The system's data is loaded and the cells computed off the game's thread, once per
// system for the session (kept per system: mapcells_keep.h, GitHub 95; the player's system's from the moment the player enters it: Background) and again when the player's relation to one of its factions flips; until then the game's zones stay (core\host\uihooks.cpp). Classic HUD:
// nothing here runs.
#pragma once
#include "common.h"
#include "navmap_layout.h"

#include <string>

namespace mapcells
{
// Once a frame HUD 2's map shows: starts or picks up the work for the shown system. Returns the flags for hostcalls SetQuietZones (uihooks::kZoneCells
// when the cells stand in for the political fill this frame).
int Frame(u32 root);
// Once a frame while HUD 2 is selected (its Skin place, whatever shows; GitHub 95 option B): while the map does not show, the work goes to the
// player's system as soon as the player is in it (a game load, a jump or a hole, docked or in space), so the map shows its cells on open or as soon
// as that work ends; the map never starts a second one for it. The game's thread only reads the system and the standings, starts and picks up.
// `docked`: the player is on a base (no ship, the base's system).
void Background(bool docked);
// The cells over the map's port and the legend in `legend` (from its top, under every keep-out it would meet; none when it does not fit), when the
// political layer's filter is ALL and the cells are ready. The legend grows rightwards up to `edge` to show each line whole, its lines wrapping where
// it cannot (navlayout::GrowOrWrap).
void Draw(u32 root, const navlayout::Rect& port, float H, const navlayout::Rect& legend, float edge, const navlayout::Rect* keep = nullptr, int nKeep = 0);
// HUD 2 leaving (its give-back list: a hud_style switch, a fault): the cells dropped, the running work cancelled and whatever it still hands in
// ignored; the worker is not waited for (it stays, parked, for HUD 2's next ask). Never blocks the game's thread.
void Drop();
// The module's stop (the logic unloads): Drop, then the worker joined (its code goes with the logic).
void Shutdown();
// Debug: the state line (`navnew cells`).
std::string Status();
} // namespace mapcells
