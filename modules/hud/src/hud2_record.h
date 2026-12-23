// HUD 2's frame recorder (audit 71b B4b; the test verb `hud2 bench record`): the next n live frames as the design bench
// replays them - per frame one state file (hud2_state_io.h StateDoc, flstate/0: Update's input and the state Step took,
// Render's input and the state Draw took, the under pass's, what each half asked of the host, the host's answers each
// half used as a tape) and one display list (core\ui\hud2_kit_fldl.h, fldl/0: the under and over passes as the kit
// submitted them, with their cut marks), tied together by fingerprints (the list's hash and its inputs' hash in the
// record, the inputs' hash in the list, each font set's fingerprint, each layer's kitdump hash). Host code, outside the
// game-free core: it wraps the game's FrameHost and copies the kit's open passes. Off (the default), hud2.cpp tests one
// flag per Update / Render and nothing of this file runs; on, the frames are drawn exactly as without it (the wrappers
// return the game's own answers) and only the writing costs time.
#pragma once
#include "hud2_frame.h"
#include "hud2_state_io.h"
#include "ui/hud2_kit_fldl.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <deque>
#include <iosfwd>
#include <string>
#include <utility>

namespace hud2rec
{
// The kept seconds' ring (Keep below): items with each frame's time; pure (no clock is read here: each frame brings its own
// reading, the game's answer its Step took, or none), tested by tests\unit\hud2_keep_ring_test.cpp.
// - The span decides what goes: an item older than the newest by more than the asked seconds. The frame bound is only
//   a memory cap, kFramesPerSecond a second of the span and kMostFrames in all: a background game draws ~200 frames a
//   second, and the earlier 60 a second kept 0.6 s of the 2 asked (audit 325_ "FIX 22 Nov"); `keep save` says the span.
// - A frame with no clock reading is the last frame's time plus its dt. Frames with none before the first reading are
//   placed back from it by their dts when it comes, so a reading never makes them all look old and empties the ring.
template <class T> class KeepRing
{
  public:
    static constexpr int kFramesPerSecond = 240; // (the fastest common refresh; a background game draws ~200)
    static constexpr size_t kMostFrames = 3600;  // (as `hud2 bench record`'s most; a record is ~16 KB and more: ~60 MB)

    // Keeps the last `seconds` (0: none, the ring emptied).
    void Span(int seconds)
    {
        sec_ = seconds > 0 ? seconds : 0;
        if (!sec_)
            Clear();
    }
    int Span() const { return sec_; }
    void Clear() { ring_.clear(), clocked_ = false; }

    // A frame's item: its clock reading (ms; clocked false: it took none) and its dt (s).
    void Add(bool clocked, unsigned long long clockMs, float dt, T item)
    {
        if (!sec_)
            return;
        const unsigned long long dtMs = static_cast<unsigned long long>(dt > 0 ? dt * 1000.0f + 0.5f : 0.0f);
        unsigned long long now;
        if (clocked)
        {
            if (!clocked_ && !ring_.empty())
            {
                // the frames before the first reading, placed back from it by their dts (their stamps count from 0)
                const unsigned long long last = ring_.back().first + dtMs;
                const unsigned long long shift = clockMs > last ? clockMs - last : 0;
                for (auto& e : ring_)
                    e.first += shift;
            }
            now = clockMs, clocked_ = true;
        }
        else
            now = ring_.empty() ? 0 : ring_.back().first + dtMs;
        ring_.emplace_back(now, std::move(item));
        const size_t most = (std::min)(static_cast<size_t>(sec_) * kFramesPerSecond, kMostFrames);
        const unsigned long long spanMs = static_cast<unsigned long long>(sec_) * 1000;
        while (!ring_.empty() && (ring_.size() > most || (now > ring_.front().first && now - ring_.front().first > spanMs)))
            ring_.pop_front();
    }

    size_t Size() const { return ring_.size(); }
    bool Empty() const { return ring_.empty(); }
    // the time between the oldest and the newest item, s
    double Seconds() const { return ring_.size() > 1 ? (ring_.back().first - ring_.front().first) / 1000.0 : 0.0; }
    std::deque<std::pair<unsigned long long, T>>& Items() { return ring_; }

  private:
    int sec_ = 0;
    bool clocked_ = false; // a frame with a clock reading came since the ring was last empty
    std::deque<std::pair<unsigned long long, T>> ring_;
};

extern bool g_on; // a recording is armed (frames left) or the last seconds are kept: hud2.cpp's one test per frame half
inline bool On() { return g_on; }

// `hud2 bench record keep [<seconds> | save <folder> [<name>] | 0]` (Command passes it on; audit 321_ unit B4, "keep the
// last 10 seconds"): <seconds>
// (1..30) keeps every live frame's record of the last <seconds> in memory, a ring (KeepRing above: at most 240 frames a
// second of it, 3600 in all), the
// lists not copied (the frame costs one record's copy); `save` writes the ring's records as a clip into <folder> (made):
// <name>_<W>x<H>_f<k>.flstate.json, k from 0 the oldest, no display list beside them (the bench draws them and judges the
// sequence; level 1 has no game list to hold them against); the ring keeps running. 0 stops and frees it; bare: the state.
std::string Keep(std::istream& in, const std::string& defaultName);
// `hud2 bench record [<n> <folder> [<name>] | keep ...]`: arms n frames (1..3600) into <folder> (made), files
// <name>_<W>x<H>_f<k>.flstate.json and .fldl.json (<name>: the sim's or "live", then _pad / _kbm); 0 stops; bare: the
// state (left, written, skipped, failed, the last file, the last error).
std::string Command(std::istream& in, const std::string& defaultName);
// Stops a recording and the kept seconds (HUD 2 gives its things back): a frame half recorded is dropped.
void Stop(const char* why);
// The build that runs (FLvibed.build.txt's first word beside the DLL, deploy.ps1's; "unknown" without it): every recording's.
std::string BuildId();

// The game's host with each answer also put on the tape of the half being recorded (Step's, Draw's).
hud2::FrameHost Host(const hud2::FrameHost& game);
enum class Half
{
    None,
    Step,
    Draw
};
void Tape(Half half);

// Update, a live frame: the input and the state Step takes, what StepStart decided; then what Step asked.
void BeforeStep(const hud2::FrameIn& in, const hud2::FrameState& st, hud2::Phase phase, const hud2::StartOut& start);
void AfterStep(const hud2::StepOut& out);
// RenderUnderHud: the under pass (drawn: called with its pass open, before End).
void Under(bool drawn, int sw, int sh, int px, const bool back[2], const hud2::FrameState& st);
// Render: the input and the state Draw takes, the pass's size and text sizes; then the over pass, before End; then the
// frame's files written.
void BeforeDraw(const hud2::DrawIn& in, const hud2::FrameState& st, int sw, int sh, int askPx, int drawPx, bool iconsReady);
// Render, after BeforeDraw: the arch's looks' print when the arch drew with the ship's looks this frame ("": not drawn,
// or drawn plain), the record's render.look_print.
void LookPrint(const std::string& print);
void BeforeEnd();
void FrameDone();

// ---- the kit's passes (`hud2 bench passes`; hud2_state_io.h PassDoc, flpass/0; audit 326_ "HUD 2 MENUS")
// `hud2 bench passes <n> <folder> [<name>]`: every pass the draw kit ends in the next n frames (1..600; a frame starts at HUD 2's
// under pass, hud2_entry.cpp UnderBegin: PassFrame), whoever drew it - the skin over the front end, the windows and the pause
// menu, the strip, the dialogs, the prompts, the flight HUD - one file per pass,
// <name>_<W>x<H>_f<frame>_p<pass>.flpass.json; a pass whose drawn content equals one already written in this recording (a
// still menu) is counted, not written again. 0 stops; bare: the state (left, written, same, failed, the last file, the last error).
std::string Passes(std::istream& in, const std::string& defaultName);
// The pass recorder records (frames left): what bypasses render::End and the kit draws their way meanwhile.
bool PassesOn();
// HUD 2's frame starts (its under pass's begin, every mode): the pass recorder counts its frames here.
void PassFrame();

// A kit pass (fldl::CopyOpenPass's) as a recorded pass's layers: each drawn layer's vertices as hex and its texture described;
// `ship` (may be null) the open pass's ship-outline layer (hud2kit::LShip: its atlas is the game's bake, described by name only).
// Pure: the recorder's and the unit test's (tests\unit\bench_hud2_passes_test.cpp).
inline void PassLayersOf(const fldl::Pass& p, const std::vector<hud2kit::Vertex>* ship, std::vector<hud2state::PassLayer>& out)
{
    out.clear();
    auto add = [&](int li, const std::vector<hud2kit::Vertex>& v, const fldl::Texture* t) {
        hud2state::PassLayer l;
        l.layer = li, l.count = static_cast<unsigned>(v.size());
        char h[24];
        snprintf(h, sizeof h, "%016llx", fldl::LayerHash(v));
        l.hash = h;
        if (t)
        {
            l.tex.set = t->set, l.tex.font = t->font, l.tex.w = t->w, l.tex.h = t->h, l.tex.face = t->face;
            l.tex.px = t->px, l.tex.weight = t->weight, l.tex.print = t->print, l.tex.chars = t->chars;
        }
        else
            l.tex.set = "ships";
        l.verts = hud2state::HexOf(v.data(), v.size() * sizeof(hud2kit::Vertex));
        out.push_back(std::move(l));
    };
    for (int li = 0; li < hud2kit::LCount; ++li)
        if (!p.v[li].empty() && p.tex[li])
            add(li, p.v[li], p.tex[li]);
    if (ship && !ship->empty())
        add(hud2kit::LShip, *ship, nullptr);
}
} // namespace hud2rec
