// HUD 2's arch (hud_arch 1): the flown ship's looks (core\game\screens\reticle_look.h, docs\design\hud2_reticle.md row 108)
// resolved on a worker thread from the install the game runs from, so the game's thread reads no file for them. Asked
// for by key each frame the arch is built; until the worker has resolved that key the answer is null (the plain bands in
// HUD 2's colours), never a wait. The worker starts at the first ask (hud_arch 0 asks nothing: no thread, no file read).
// A fault in the readers ends the worker for the session (workerguard.h), said once in the log; the arch then draws plain.
#pragma once
#include "common.h"
#include "game/screens/reticle_look.h"
#include "h2/h2_barlook.h"
#include "h2/h2_shiphouse.h"

#include <functional>
#include <memory>
#include <string>

namespace archlook
{
// The mods' and players' rows over the built-in ship -> house table (h2\h2_shiphouse.h), under the install's folder
inline constexpr const char* kShipHousesFile = "EXE\\FLvibed\\ship_houses.tsv";
// The resolved looks for `key`, or null while the worker has not resolved it (or cannot: the install's tables did not
// read, the worker faulted). `print`, when given and the answer is not null: its reticlelook::Print (a record's
// render.look_print). Game thread only.
const reticlelook::Look* For(const reticlelook::Key& key, std::string* print = nullptr);
// The worker set to work for the ship of `key`, for whoever needs the ship alone (its house, the tables read, the look asked ahead):
// the last answer of that ship does, or the job of it that runs, whatever else the key asked with; `key` is asked only when there is
// neither (never a second key of one ship beside the first: the two would take turns at the worker's one job). Game thread only.
void ForShip(const reticlelook::Key& key);
// The flown ship's automatic house (h2\h2_shiphouse.h PickShipHouse by the nickname of key.ship's [Ship]; the table: the
// built-in rows, then kShipHousesFile's, read once by the worker), made in the same resolve as For's looks, asked as ForShip does. False
// while the worker has not answered for the ship (or cannot: it faulted, or did not start); a ship the install's files do not
// name picks the base, said. Game thread only.
bool ShipHouse(const reticlelook::Key& key, h2::ShipHousePick& out);
// The house of the faction that owns a base (PickFactionHouse, the same table), by its reputation group's nickname, lower case
// (gamedata::BaseFacts owner's form): who flies what is read once by the worker at its first job (`key` as ForShip's: it
// starts that job only when the ship has neither an answer nor a job of its own). False until then. Game thread only.
bool FactionHouse(const reticlelook::Key& key, const std::string& group, h2::ShipHousePick& out);
// `key` is the one asked last and the worker has not answered it yet (a faulted worker answers nothing: not waited for).
// Game thread only.
bool Waiting(const reticlelook::Key& key);
// Another job on the same worker, in the order asked, after the looks asked for (HUD 2's pictures: h2_pics.cpp; its frame
// made off the game's thread: h2_game.cpp Making): `job` runs there once with the install's files, calls nothing of the
// game, holds what it needs (its owner may let go of it meanwhile) and hands its result over itself. False: no worker (it
// faulted, or did not start): never run. Drop leaves it queued; Shutdown forgets it. A fault in it ends the worker as one
// in the readers does. Game thread only.
using Job = std::function<void(const reticlelook::Files& files)>;
// `what` names it for Jobs (a literal).
// `last`: a job nothing waits for (a standing frame's parts): it runs only while no other is asked.
bool Read(const char* what, Job job, bool last = false);
// What a bar of another ship wears (h2\h2_barlook.h): `one`'s picture and nickname for its band and archetype, resolved by the worker
// (reticlelook::ResolveBands) once for all archetypes of the same hit effects, kept for the session. False: still being read; a worker
// that does not work answers a picture that did not come, with why. Game thread only.
bool Worn(h2::BarLooks::One& one);
// What the worker did last, for the test verb `hud2 core jobs [clear]`: each job's name, when it was asked, begun and ended
// and its CPU time (a job far longer than its CPU was held up by the disk or the PC), between them the moments the game's
// thread noted (Note, a literal). Game thread only.
void Note(const char* what);
std::string Jobs(bool clear);
// The most anything waits for the worker, seconds (its longest job, a first frame with every letter made, took 0.35 s; what
// comes later than this is still taken in when it comes)
inline constexpr double kStuckS = 2;
// The worker runs and moves: false when it faulted, did not start, or has been in one job for over kStuckS (false until it moves
// again) - what can be done without it then is (a frame's rails, its pictures); the flight HUD's wait for its frame does not end
// by this, but by Gone and WaitOver (below). DoesNotWork: which of these, in words; null: it works.
bool Works();
const char* DoesNotWork();
// No worker to wait for: it faulted, was left behind, or never started. One long in a job is not that: on a busy PC a job of 0.25 s took
// 3.3 s (22 Dec 2026), and one begun while the game loaded had used up the deadline before the flight's first frame. So whoever waits gives
// it kStuckS from its OWN start (WaitOver), then goes on without.
bool Gone();
constexpr bool WaitOver(bool gone, double waited) { return gone || waited > kStuckS; }
// The flight's HUD waits for the worker, or the game loads: it works at the game's own priority, else below it (the frame first). Under it on a
// busy PC the worker gets next to no time, and the game's HUD stood in for five seconds (a save loaded, 22 Dec 2026). Game thread only.
void Hurry(bool on);
// HUD 2 gives back (hud2_entry.cpp GiveBack): the job and the result dropped, never waited for.
void Drop();
// The module's stop: the worker joined, everything freed; one whose job does not end in 2 s is left to itself, with what it
// uses, and none starts after it.
void Shutdown();
// One line for `hud2 core status`: the worker's state and the last result.
std::string Status();
} // namespace archlook
