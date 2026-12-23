// FLvibed design bench - sequences (audit 321_ section 4, unit B4): a clip (recorded frames in a row, `hud2 bench record
// <n>` or the kept last seconds, `hud2 bench record keep`) replayed frame by frame, and a pure timeline (`*.timeline.json`: a
// stage, a time step, timed events, expectations) stepped on the bench with its own clock; then the sequence's rules
// (sequence.h: T1, T3, T4, T5) and the timeline's expectations. The command line (`flbench seq`) and the window's time
// strip (`flbench serve`, /api/seq*) run the same functions.
//
// A timeline's subject is one of HUD 2's game-free parts:
//   "hud2"     the flight HUD's frame (hud2_frame.h StepStart, Step, Draw) from a recorded state (its `stage`), at its
//              size or another, every frame Step and Draw on the bench's clock (the record's first answers plus the time
//              stepped). Events set what the frame reads (FrameIn "in.<member>", the carried state "st.<member>", the pass's
//              input "draw.<member>", a setting by its name as `--set`). `couple.subtitles` lets the subtitles' dialogue
//              panel stand where the subtitles place it over HUD 2's published layout (modelled: display.cpp PlaceHud2's
//              space_position 0 and Hud2Publish; the subtitles' code is not linked), one frame later as in the game.
//   "reticle"  the reticle's facts (core\game\screens\reticle_rules.h Step): HudIn's members by name, the falls each
//              frame classified (a hit or a drain), checked against each event's `expect`.
#pragma once
#include "game/screens/reticle_model.h"
#include "replay.h"
#include "sequence.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace benchtime
{
struct Event
{
    double t = 0;                // seconds from the start
    double every = 0, until = -1; // repeated every `every` s up to `until` (0: once)
    std::string label;
    std::vector<std::pair<std::string, std::string>> set; // name = value
    std::vector<std::pair<std::string, double>> add;      // name += value (numbers)
    double ease = 0; // reticle / arch: the `add` spread over this many seconds from the frame it fires, smoothstep (0: at once)
    std::vector<std::pair<std::string, std::string>> expect; // reticle: band ("shield" / "hull") -> "hit" / "drain" / "none"
};

struct Timeline
{
    std::string file, about, subject; // subject: "hud2" or "reticle"
    std::string stage;                // hud2: the record (a path from the FLvibed folder or from the timeline's folder)
    double dt = 1.0 / 60.0;
    int frames = 0;
    int w = 0, h = 0; // 0: the stage's
    std::vector<std::pair<std::string, std::string>> set; // at the start (settings, or members as events name them)
    std::vector<Event> events;
    bool coupleSubs = false;
    float subsTextW = 0.40f, subsTextH = 0.10f; // the dialogue's text block: a share of W (capped by the room) and of H
    double subsFrom = 0;                        // the panel shows from this time (an event: the line starts)
    double judgeFrom = -1; // T1 / T3 / T5 from this time (-1: 0.5 s when drawn at another size than the stage, else 0)
    std::set<std::string> rules;                // asked ("T1", "T3", "T4", "T5"); empty: all four (hud2), none (reticle)
    benchseq::Rules r;
    std::vector<std::pair<std::string, std::string>> base; // reticle: the first frame's HudIn (members by name; `now` the clock's start)
    // an arch timeline's equipment look, set by the caller (`flbench seq --look`; not a key of
    // the file): null the plain bands; `pictures` its pattern pictures (reticleview::Settings::pictures)
    const reticlelook::Look* look = nullptr;
    std::string lookName;
    bool pictures = false;
};
// Reads a timeline file. False with the reason (an unknown key, a wrong kind: a timeline that does not read never runs).
bool ReadTimeline(const std::string& text, const std::string& file, Timeline& out, std::string& why);

// One frame of a hud2 timeline kept to be drawn again (the window's time strip): the pass's input and the state Draw took.
struct Snap
{
    std::unique_ptr<hud2::DrawIn> draw;
    std::unique_ptr<hud2::FrameState> st;
    double t = 0;
    bool panel = false;   // the modelled subtitles' panel this frame read (coupled timelines), a share of the screen
    HudRect dialogue = {};
};

struct Result
{
    bool ok = false;            // it ran (false: `error`, exit 5; `cannotJudge`: exit 6)
    bool cannotJudge = false;   // ran but proves nothing (a partial record, nothing drawn)
    std::string error, kind;    // kind: "timeline" or "clip"
    int w = 0, h = 0;
    bool resized = false; // a hud2 timeline drawn at another size than its stage
    std::vector<benchseq::Frame> frames;
    std::vector<benchseq::Finding> findings;
    std::vector<std::string> notes;  // what is modelled, what was not read, what cannot be true
    std::vector<std::string> checks; // the expectations, one line each ("PASS ..." / "FAIL ...")
    std::vector<benchseq::Told> told; // T5: how fast each part flashes, told, never a finding
    std::set<std::string> judged;    // the rules run over the frames (T1, T3, T4, T5): the window's lanes, a clean one too
    int checksFailed = 0;
    // a clip: per frame its record and level 1's word ("EQUAL", "DIFFERS", "NOT COMPARED", "FAILED")
    std::vector<std::string> records, frameVerdict;
    std::vector<std::string> frameFacts; // a reticle timeline: per frame its falls and their classes
    int framesEqual = 0, framesDiffer = 0, framesUncompared = 0, framesFailed = 0;
    std::vector<std::unique_ptr<Snap>> snaps; // hud2 timelines when asked (keepSnaps)
    // an arch timeline when asked (keepSnaps): each frame's arch model (reticle_rules.h Step's) and clock, to build again
    std::vector<reticlemodel::Model> archModels;
    std::vector<double> archNow;
    bool Red() const { return !findings.empty() || checksFailed > 0 || framesDiffer > 0; }
};

// Runs a timeline. `root` the FLvibed folder (with a trailing backslash). keepSnaps: every frame's draw input and state
// kept (the window draws any frame again).
void RunTimeline(const Timeline& tl, const std::string& root, bool keepSnaps, Result& out);
// Runs a clip: the records (paths, one state's frames in order) replayed one by one, each compared with the game's list
// beside it where there is one, the drawn items gathered; the events are the frames whose discrete inputs changed.
void RunClip(const std::vector<std::string>& records, const benchseq::Rules& r, const std::set<std::string>& rules, Result& out);
// The clips in a folder: every state's records <state>_<W>x<H>_f<k>.flstate.json with at least `minFrames` frames, by
// state, frames in order (the window lists 3 or more: bench_record's 2-frame fixtures are states, not clips).
std::vector<std::pair<std::string, std::vector<std::string>>> ClipsIn(const std::string& folder, size_t minFrames = 2);

// A hud2 timeline's frame drawn again from its snap (the window): Draw into a pass at the result's size. False: why.
bool DrawSnap(const Snap& s, benchreplay::Run& run, std::string& why);

// The report: one verdict line ("GREEN ..." / "RED ..." / "FAILED ..." / "CANNOT JUDGE ..."), the findings, the checks,
// the notes; json: the same as one object (machine-readable: verdict, exit, findings, checks, notes, frames).
std::string Report(const Result& r, const std::string& name);
// itemsOf: with perFrame, each frame's drawn items whose key holds it ("" none; "*"... any text: "A:" every arc), as
// [key, x0, y0, x1, y1, alpha, text]
std::string ReportJson(const Result& r, const std::string& name, bool perFrame, const std::string& itemsOf = "");
int ExitOf(const Result& r); // 0 green, 4 red, 5 failed, 6 cannot judge
} // namespace benchtime
