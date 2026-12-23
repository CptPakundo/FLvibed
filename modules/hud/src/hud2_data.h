// What hud2.cpp (the frame), hud2_data.cpp (the model) and hud2_click.cpp (the contact list) share; hud2_impl.h is for the parts.
#pragma once
#include "game/flicons.h"

namespace hud2
{
// hud2.cpp: the frame's state the model reads and writes (the game's FrameState's ctx, m, L and sim: hud2_frame.h)
extern Context& g_ctx;
extern Model& g_m;
extern std::string& g_sim; // debug: a mock-up state painted over the live data (its name: hud2_sim.h)
bool FlightHud();             // HUD 2 is selected, so its flight HUD is the one drawn (core\ui\hud_door.h)
int ListPage(const Model& m); // how many of the picked filter's rows the drawn HUD's list shows (the wheel's and the fill's bound)

// hud2_data.cpp: the model's state the frame reads, and its steps
extern long long g_creditsTest; // debug `hud2 credits <n>`: the ship panel's number (-1: the player's)
extern u32 g_laneKey[2], g_laneFinal;
extern std::vector<u32> g_laneRings;
extern u32 g_objSeq;
extern std::vector<u32> g_objRefs;
extern bool g_combat;
extern Prompt g_torpedoBind; // the torpedo's (or a lone disruptor's) binding, whole - the torpedo row moves a key into its
                             // text (hud2_data.cpp TorpedoPrompt): HUD 2's core reads it (h2_reads.cpp CoreFrame)
extern float g_etaSec; // the maneuver chip's time left before the clock rounds it (s; -1 none): `hud2 state` (tests\game\lane_rings.ps1)
extern float g_etaRaw; // the model's time left this refresh, before the countdown (s; -1 none): `hud2 state` eta_raw
extern double g_flightSince; // when this flight began (hud2_frame.h FlightWatch)
extern double g_spaceSince; // when the ship last entered space (a load, from space too, a launch): the alerts arm after it
// debug (TEST ONLY): `hud2 simloot <n> <dist> <name>` - the `loot` sim with nothing targeted, n loot in reach, the nearest
// named (GitHub issue 78's scene); `hud2 simmark <x0> <y0> [<x1> <y1> <sec>]` - the sim target's place (fractions of the
// screen), still or moving to and fro in `sec` each way (issue 77's crossing)
extern int g_simLootN;
extern std::wstring g_simLootName, g_simLootDist;
struct SimMark
{
    bool on = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, sec = 0;
    double t0 = 0;
};
extern SimMark g_simMark;

std::wstring Upper(std::wstring s);
void Alert(const wchar_t* title, u32 col, int side = 0, int kind = -1); // kind: h2::EdgeAlert (h2\h2_edges_model.h), -1 not said
// what the current card [0] and the two held cards [1], [2] are about (h2::EdgeAlert as their Alert calls said; -1 none or
// not said): the new renderer's fill (h2_edgesfill.h)
void AlertKinds(int out[3]);
void AlertNone(const wchar_t* s);
void AlertPrompt(presets::Action a, const wchar_t* label);
bool AlertTractor(int reason); // core\game\tractorfail.h
void Fast(float dt);
void ProjectTarget(Model& m); // the target on the screen, at the moment of the call
void ProjectWaypoints(Model& m); // the waypoint marks and whether the target is one: once a frame, at the draw
void Slow();
bool PromptNames(int action, int cmd); // a context prompt names what the player did (hud2.h NoteAction)
// An object's shield and hull as the HUD shows them: the target card's bars and its row's in the target list, one rule. `shown`: it
// has bars at all (a ship; another object only once it is damaged, a planet never)
struct Bars
{
    bool shown = false;
    float shield = -1, hull = -1; // 0..1, -1 unread
    bool fitted = true;           // false: the game answered that it has no shield
};
Bars BarsOf(const space::Contact& c);
int ThingOf(const space::Contact& c);               // what it is (h2_model.h ThingKind), by its type bits
flicons::Icon IconOfThing(const space::Contact& c); // the game's icon of one that is no ship (a ship's: npcicons::ClassIcon)
u32 ProtectShip(); // the ship Model::protect is the hull of (Slow's pick), 0 none
u32 TailShip(); // the ship Model::tailAng stands on (Slow's rule: the game's tail alert names none), 0 none found
void NoticeForget(); // out of the flight (docked, a load, the menu): the credits watch primes again on the next one
void NoticeGameLoad(); // a game load (hud2_notice.h LoadWatch): the credits watch and the loot's first look prime again (armed 1.5 s on: g_spaceSince)
void Simulate(Model& m);
// The frame's surface ranges (core\game\surfacerange.h; hudinfo::SurfaceRange, the one reader): the target's, HUD 2's listed
// rows' and the threat facts' ships', each read once into `out`; the card's and the rows' range texts set from them, so every
// range drawn this frame is this frame's (the live game only: Render, before the target's projection).
void Ranges(Model& m, const threatmodel::Model& thr, std::vector<surfacerange::Range>& out);
std::wstring RangeText(const surfacerange::Range& r); // "" when unread
// The holographic reticle's facts: what this frame's model and its own reads (ai::ReadSelf, the game's last hit report)
// give them, so nothing is read twice; the frame's flags, loads and clock are the caller's (hud2.cpp).
void ReticleIn(reticlerules::HudIn& in);
// The threat sphere's facts: this frame's player pose (HUD 2's fl::PlayerKinematics) and ship (ai::ReadSelf), read once.
void ThreatIn(threatrules::In& in);
// How the ship flies this frame, in shares of its own best (h2\h2_model.h Own::pace, turn, slide); -1 unread. Fast reads it.
struct Flying
{
    float pace = -1, turn = -1, slide = -1;
};
const Flying& FlyingNow();
} // namespace hud2
