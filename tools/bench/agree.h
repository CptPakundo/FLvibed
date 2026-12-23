// FLvibed design bench - `flbench agree` (U12b, agree.cpp): each state of a made set (madeset.h, `flbench made`) held
// against the game's record of the same case (tests\game\bench_record.ps1's run, e.g. research\experience\bench\record\
// ud_run2_arch): both records read whole (hud2_state_io.h Read; a member the game's record lacks - written after it was
// made - is named, never compared), written again by the current writer and compared member by member; every member that
// differs is named as an INPUT the bench does not make the game's way (its path with the array places dropped, cut to
// the part it belongs to: frame_state.m.<field>, frame_in.parts.<group>, ...) with the number of states it differs in.
// (An array's item behind its count on both sides, the model's `n_<name>`, is an earlier state's: compared and reported in
// a section of its own, per input with its states and items, never dropped.)
// The plan's known gaps are labels on those names, never a filter: the keyboard's keys (the live keymap: kbm_keys.h reads
// the install's defaults), the ship's reads (a situation flies with no ship: situation.h FillFrame), the tape's answers
// (the bench's clocks); a name under none of them is NOT A KNOWN GAP. The members a run's own clock and identity
// make (build, frame, dt, the tapes) are listed apart as volatile. And each state's picture: the two lists compared as
// sets of vertices (replay.h DiffLists). Pure but the folder walk (tests\unit\hudbench_replay_test.cpp).
#pragma once
#include "../../modules/hud/src/hud2_state_io.h"

#include <map>
#include <string>
#include <vector>

namespace benchagree
{
// A record's text as member path -> its value's text ("frame_state.m.ctx[0].key" -> "\"X\""). False with the reason.
bool Flatten(const std::string& json, std::map<std::string, std::string>& out, std::string& error);
// The input a member belongs to: the path without its array places, cut after the part ("frame_state.m.ctx[0].key" ->
// "frame_state.m.ctx", "frame_in.dt" -> "frame_in.dt", "render.st.m.hull" -> "render.st.m.hull").
std::string InputOf(const std::string& path);
// The member is the run's own (identity, its clock's answers): build, frame, frame_in.dt, the tapes, the subtitles' and
// the bus's frame counters (frame_in.subs.frame, frame_in.subs.rec.frame).
bool Volatile(const std::string& input);
// What a member is to the frame: "volatile" (above); "input" - what the host hands Step and Draw: the frame's and the
// pass's inputs (frame_in, draw_in), the model as the host refreshed it before Step (frame_state.m, the debug state's
// name), the under pass's and Render's own (under.drawn / back / size, render's size, text sizes, icons, the kit's added
// characters, the looks' print), Update's phase; or "carried" - what the frames before made of them and what this one
// made (the rest of the frame state, the state Draw took, StepStart's and Step's results, the hotspots): it follows from
// the inputs, the run's length and the code's build (a record of an older build carries the older code's numbers).
std::string KindOf(const std::string& path);
// The known gap a member falls under ("keys", "ship", "tape", "history": the run's history - wake and its fades, breaths
// and their beat, prompts' hold, the alert's side and eased place, the eased panels, the target form's place; a made case
// runs on what the cases before left, madeset.h's session - "age": the case's own clock at its record, the game's own per
// case against the made run's one, madeset.h kRecordedAgeS), "" none;
// `kbm` the state's form. (Members written as a fixed fact of the recordings' save, madeset.h kRecordedShip, are listed
// as MADE BY DATA: a label, compared as any.)
std::string GapOf(const std::string& path, bool kbm);
// Two values alike: the same text, or two numbers within 1e-4 of the larger's size (at least 1).
bool Alike(const std::string& a, const std::string& b);

struct Diff
{
    std::string path, made, recorded;
};
struct StateAgree
{
    std::vector<Diff> diffs;               // every member that differs (volatile ones too; one side only: "(default)")
    std::vector<std::string> notRecorded;  // members the game's record lacks (its Read's `missing`), not compared
    std::vector<std::string> onlyMade;     // the members only the made record writes (in `diffs` too; none behind a count)
    // array items behind their count (`n_<name>`) on both sides: compared apart - those that differ in `behind` (never in
    // `diffs`), all of them counted, in all and per input (InputOf: "frame_state.m.cue" -> items)
    std::vector<Diff> behind;
    int behindCount = 0;
    std::map<std::string, int> behindBy;
};
// The made record against the game's (their texts). False with the reason (a record that does not read).
bool Compare(const std::string& madeText, const std::string& recordedText, StateAgree& out, std::string& error);

// `flbench agree [--records <run folder>] [--made <made set folder>] [--out <file>] [--root <FLvibed folder>]`
int Main(int argc, char** argv, const std::string& root);
} // namespace benchagree
