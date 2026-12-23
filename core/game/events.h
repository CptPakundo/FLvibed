// Game event log for tests and the logic DLL: mission objectives, popups, mission messages,
// comm lines (hooked from Content.dll, which runs the mission scripts) plus events pushed by the
// logic DLL (mode changes, death...). Exposed to tools through the "events" debug command. The record is the host's
// (core\host\events.cpp); the logic has Push, IdsText and forwarders (core\game\events_log.cpp).
#pragma once
#include "common.h"

#include <string>

// The current objective step (ObjectiveNow): the objective's text id, its 'R' values (reputation instances:
// space::ObjectiveObject resolves them) and its navmarker (the HUD's "Mission Waypoint").
struct ObjectiveStep
{
    u32 textId;
    u32 refs[4];
    int refCount;
    bool hasNav;
    float nav[3];
    u32 navSystem;
};

// A ship Content.dll spawned (SpawnedShips): its space id, archetype id and exact spawn position - a mission script's ships
// spawn at their [MsnShip] / [MsnFormation] position (mission::MapSpawns).
struct SpawnRec
{
    u32 id;
    u32 arch;
    float pos[3];
};

// One line of a radio message as the client receives it (CommLinesSince, host API v58; exe::Comm, of every ship's: core\host\router.cpp)
struct CommLine
{
    u32 seq;      // counts from 1
    u32 from, to; // the space ids of who sends and who is meant
    u32 line;     // the line's id (CreateID of its name)
};

// A hit report on the player ship (PlayerHitsSince, host API v53): one input of the game's damage indicator, as PlayerHit
// counts them, with the object the game was reporting at that moment (audit 299_ R6, docs\game\README.md
// HUD_DamageIndicator): a round's or a colliding missile's hit (the client ship's slot 105) or a blast (Action_Explode).
struct HitReport
{
    u32 seq;        // PlayerHit's sequence of this report
    u32 kind;       // 1 a source point (a round or a blast), 2 a contact point (a bump)
    u32 via;        // 0 no source seen, 1 a munition's hit, 2 a blast
    u32 cls;        // the source object: 0 other or none, 1 a gun round (CBeam), 2 a missile or torpedo (CGuided), 3 a mine (CMine)
    u32 owner;      // the space id of the ship or solar that fired, launched or dropped it (CProjectile::get_owner), 0 none
    u32 object;     // the projectile's own space id (CSimple::get_id; a missile's is space::Missile's id), 0 none
    float point[3]; // the indicator's input (kind 1: the hit point - 1000 x the round's velocity, or the blast's centre)
};

namespace events
{
// Install the Content.dll hooks once the DLL is loaded (call every frame; cheap).
void Update();
// Append an event (thread-safe). Lines are "<seq> <ms> <text>".
void Push(const char* fmt, ...);
// Events with a sequence number greater than `after`, oldest first, newline separated.
std::string Since(u32 after, int maxLen);
u32 LastSeq();
// Host only (host API v10): the objects the mission points the player at, newest first (marked + objective targets).
int MissionObjects(u32* out, int max);
int MissionMarks(u32* out, int max);
int ObjectiveRefs(u32* out, int max);
u32 ObjectiveNow(ObjectiveStep* out);
// v52: every objective step after sequence `after` (ObjectiveNow's), oldest first: entry 0's text id each (0 = the list
// cleared), the newest `max` (at most 32) when more; `count` (may be null) = how many written. Returns the sequence. A step
// the script replaced in the same frame is here though ObjectiveNow shows only the last.
u32 ObjectiveSince(u32 after, u32* textIds, int max, int* count);
u32 ObjectiveTitle();
// v24: the current step's text as the game formats it (values filled in, codes without a handler dropped); returns the
// objective sequence (ObjectiveNow's). "" when the game's formatter was unavailable.
u32 ObjectiveText(wchar_t* out, int max);
// v25: re-read the current objective from the game's client copy (exe::ClientObjective) and take it over when it differs
// (a save load restores it without a SetMissionObjectives call); returns the objective sequence.
u32 ObjectiveReread();
// v15: every entry of the last SetObjectives (route steps), each with its R values and navmarker; returns the count.
int ObjectiveSteps(ObjectiveStep* out, int max);
u32 DockReply(u32* ship, u32* kind, u32* response);
// v56: the server's last answer to RequestPlayerStats (exe::ClientPlayerStats, slot 94 of the exe's Client object), copied whole:
// its 0x34-byte block, then the kill rows and the reputation rows. Returns a sequence that grows with each answer (0 none yet), or
// 0xFFFFFFFF when the hook is not in; `size` the answer's bytes; `out` written only when `max` holds them.
u32 PlayerStats(u8* out, int max, int* size);
// v51: how the player ship's last maneuver ended, in the game's own words (exe::ManeuverResult: 0 dock too far, 1 trade
// lane disrupted, 5 formation lost). Returns a sequence that grows with every result (0 = none yet), or -1 cast to u32
// (0xFFFFFFFF) when the listener is not in (the symbol or its one vtable slot not found): callers then keep their guess.
// `disrupted` (optional): the count of code-1 results so far, kept when other codes follow (code 4 every frame after one).
u32 ManeuverResult(int* code, u32* disrupted);
unsigned long long CommHeardAt(u32 line);
// v17: the ships spawned this session, oldest first (the newest `max` when more); returns the count.
int SpawnedShips(SpawnRec* out, int max);
// v20: the mission results received (DisplayMissionMessage SUCCESS / FAILURE): a growing sequence, 0 none yet; `type`
// (may be null) = 1 success / 2 failure of the latest.
u32 MissionResult(u32* type);
// v34: the game loads seen (each loads a fresh Content.dll; the host's title, marks and heard comms start over there).
u32 GameLoads();
// v35: the mission checkpoint saves made (pub::Save, the log's `mission-save`): a growing sequence, 0 none yet; `ids`
// (may be null) = the latest save's description id (M01b's "Criminal Base Destroyed" 32120, at GAME SAVED).
u32 MissionSave(u32* ids);
// v45: a base's live job offers in key order (the board's order): reward and the difficulty the detail prints (0 unknown); returns the count.
int OfferDifficulties(u32 base, u32* rewards, int* difficulties, int max);
// Text of a Freelancer string resource id (resources.dll + [Resources] DLLs), UTF-8.
std::string IdsText(u32 ids);
} // namespace events
