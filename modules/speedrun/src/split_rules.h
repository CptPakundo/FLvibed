// The split detector's rules, pure (audit 164_ bundle 11 idea 3): which checkpoint row of checkpoints_gen.h an observation
// reaches, and which commands LiveSplit gets. livesplit.cpp keeps the state's owner, the clock, the socket and the reads of
// the game (the objective step, the mode, the result, the saves, the marked solars); it calls these with what it read.
// Tested by tests\unit\livesplit_replay_test.cpp, which replays the 14 legs' newest full PASS logs through them.
//
// The matching mirrors tools\research\splits.py our_splits: exact objective ids, the mode kinds only against the very next row, kill
// rows by the count of kills in the leg, a LOOKBACK of 5 s for an objective that showed just before the previous
// checkpoint, and a missed objective / kill row skipped when a later objective row's id shows within three rows (a softer
// rule than offline: the offline tool can look back over the whole log).
#pragma once
#include "checkpoints_gen.h"

#include <deque>
#include <string>
#include <utility>

namespace splitrules
{
constexpr u32 kAwaitingObjective = 21660;      // "Awaiting Mission Objective": no checkpoint
constexpr unsigned long long kLookbackMs = 5000; // LOOKBACK
constexpr unsigned long long kClearPairMs = 50;  // two clears this close = the mission's result (the older host's fallback)

// The detector's state.
struct Detector
{
    int cp = -1;      // the last checkpoint reached (-1 none); the next expected is cp + 1
    int legKills = 0; // marked solars destroyed since the leg's first row
    std::deque<std::pair<unsigned long long, u32>> recentObj; // (tick, text id) of the objectives shown lately
};

// A split at `index`: the index moves; kills are counted per leg (a new leg's first row, or a control row, starts again).
inline void Advance(Detector& d, int index)
{
    d.cp = index;
    const checkpoints::Row& r = checkpoints::kRows[index];
    if (index == 0 || strcmp(checkpoints::kRows[index - 1].leg, r.leg) != 0 || r.kind == checkpoints::Control)
        d.legKills = r.kind == checkpoints::Kill ? d.legKills : 0;
}

// One observation against the next rows. `Sink` gives `void Split(int index, const char* how)` (called after the index
// moved: the clock, LiveSplit's `split`, the log) and `unsigned long long Now()` (the tick for LOOKBACK).
template <class Sink> void Event(Detector& d, checkpoints::Kind kind, u32 value, const char* how, Sink& sink)
{
    using namespace checkpoints;
    const int next = d.cp + 1;
    if (next >= kCount)
        return;
    auto split = [&](int index, const char* by) {
        Advance(d, index);
        sink.Split(index, by);
    };
    const Row& row = kRows[next];
    if (kind == Kill)
    {
        ++d.legKills;
        if (row.kind == Kill && static_cast<u32>(d.legKills) >= row.value)
            split(next, how);
        return;
    }
    if (row.kind == kind && ((kind != Obj && kind != Save) || row.value == value))
    {
        split(next, how);
    }
    else if (kind == Obj && (row.kind == Obj || row.kind == Kill))
    {
        // a missed soft row (an objective the script replaced in the same instant, a kill the log did not see): the
        // exact id of a later objective row within reach says where the story is. Only obj / kill rows are skipped: a
        // control / land / launch / cutscene / success / save row waits for its own event (the next objective showing
        // first - the race's banner before the HUD returns - counts at that row's time by LOOKBACK below)
        for (int j = next + 1; j < kCount && j <= next + 3; ++j)
        {
            const Row& r = kRows[j];
            if (r.kind != Obj && r.kind != Kill)
                break;
            if (r.kind == Obj && r.value == value)
            {
                for (int k = next; k < j; ++k)
                    split(k, "skipped");
                split(j, how);
                break;
            }
        }
    }
    // LOOKBACK: the next row's objective showed shortly before this checkpoint (the race's "Beat Hovis" banner 3 s
    // before the HUD returns) - it counts at this checkpoint's time
    bool more = true;
    while (more && d.cp + 1 < kCount)
    {
        more = false;
        const Row& r = kRows[d.cp + 1];
        if (r.kind != Obj)
            break;
        const unsigned long long now = sink.Now();
        for (const auto& o : d.recentObj)
            if (o.second == r.value && now - o.first <= kLookbackMs)
            {
                split(d.cp + 1, "lookback");
                more = true;
                break;
            }
    }
}

// The game mode's change `prev` -> `mode` as observations, in the order they are matched (at most two: a launch's
// docked -> space is `launch` then `control`). Returns how many it wrote into `out`.
inline int ModeEvents(const std::string& prev, const std::string& mode, checkpoints::Kind out[2])
{
    using namespace checkpoints;
    int n = 0;
    if (mode == prev)
        return 0;
    if (mode == "docked" && prev != "menu")
        out[n++] = Land;
    else if (prev == "docked" && mode != "menu")
        out[n++] = Launch;
    if (prev == "space" && mode == "cutscene")
        out[n++] = Cutscene;
    if ((mode == "space" || mode == "space-ui") && (prev == "cutscene" || prev == "docked"))
        out[n++] = Control;
    return n;
}

// A new objective step (the host's sequence moved by `jump`; `textId` its entry 0, 0 = the list cleared). With the host's
// MissionResult (`hostResult`) a clear is nothing; without it a mission's result clears the objectives TWICE in one
// instant (every full PASS log of the 14 legs, 25 Oct 2026: two SetObjectives count=0 at the SUCCESS message's
// millisecond), while a script's own mid-mission clear (M03 after the Willard battle, M04 at the Magellan gate, a
// save's load) is a single call: `success` = a second clear within the same poll (the sequence jumps by two) or within
// 50 ms. `lastClear` is the caller's: the last single clear's tick.
template <class Sink>
void Objective(Detector& d, u32 textId, u32 jump, bool hostResult, unsigned long long now, unsigned long long& lastClear,
               Sink& sink)
{
    if (textId == 0)
    {
        if (hostResult)
            lastClear = 0; // the host's message decides
        else if (jump >= 2 || (lastClear && now - lastClear <= kClearPairMs))
            Event(d, checkpoints::Success, 0, "success", sink), lastClear = 0;
        else
            lastClear = now;
    }
    else if (textId != kAwaitingObjective)
    {
        d.recentObj.push_back({now, textId});
        while (d.recentObj.size() > 8)
            d.recentObj.pop_front();
        Event(d, checkpoints::Obj, textId, "objective", sink);
    }
}

// Every objective step since the last frame, oldest first (HostApi ObjectiveSince), each its own observation: a mission
// script sets a checkpoint's objective and replaces it with 21660 in the same call chain (M04.hunters 22670, M10.wing
// 23885, M12.hole 24260; audit 193_ / 202_), which the current step alone never shows. Two clears among them are the
// older host's result as two in one poll were (the second within kClearPairMs of the first).
template <class Sink>
void Objectives(Detector& d, const u32* textIds, int count, bool hostResult, unsigned long long now,
                unsigned long long& lastClear, Sink& sink)
{
    for (int i = 0; i < count; ++i)
        Objective(d, textIds[i], 1, hostResult, now, lastClear, sink);
}

// ------------------------------------------------------------------ LiveSplit's commands
// The New Game click: a speedrun session starts LiveSplit's timer.
inline const char* NewGameCommand(bool speedrun) { return speedrun ? "starttimer" : nullptr; }
// The game time paused around loads (the menu), when `livesplit_gametime` is on.
inline const char* GameTimeCommand(const std::string& prev, const std::string& mode, bool gametime)
{
    if (mode == prev || !gametime)
        return nullptr;
    if (mode == "menu")
        return "pausegametime";
    if (prev == "menu")
        return "unpausegametime";
    return nullptr;
}
// The session over (the main menu: no session mode) while a speedrun ran: LiveSplit's run is reset.
inline const char* SessionEndCommand(bool sessionNone, bool speedrun) { return sessionNone && speedrun ? "reset" : nullptr; }
// Every checkpoint reached.
constexpr const char* kSplitCommand = "split";
} // namespace splitrules
