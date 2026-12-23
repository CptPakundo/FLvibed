// `flbench core` (HUD2CORE, plan_050 unit 2): HUD 2's new backend on the bench - a model from text in (h2_text.h; a fact
// the file does not name is unknown), the renderer (modules\hud\src\h2\h2_frame.h) run for it, its dry plan executed by
// the bench's rasteriser into a picture, and a report: the elements (shown, given way, failed alone and why), the
// facts drawn unknown, what is not drawn yet, the actions, the cost against design.md's bar, and each frame's account of
// the decisions (decided_map.h): each element drawn with the decisions that approved it (`element:` lines), and each row
// (`decided:` lines, decided\elements_map.tsv every decided and gone one, core_map.tsv the meter patterns' and faction looks')
// drawn, not in this scene, left out (of a look no option gave: the `left out:` line), pending with what builds it, off or a
// rule; an element or a row unaccounted, one the frame should draw and does not, no decided element drawn of the facts the
// model states, or an unreadable table: `decided_fail:` and exit 5 after the report).
// WHAT IT DRAWS: the HUD as the game draws it: every part whose look is data in its shipped look
// (modules\hud\data\looks\), the meters' patterns of the ship's equipment, the key chips in their buttons' shapes, the
// situation's colours, the good and the warnings' hold by the game's own rules where the model does not say them (h2_rules.h).
// An option swaps a part (--<part> <look.tsv>, --<part>-look <key>: another look of its file) or takes it away (--without
// <part>[,...]); one that is missing and was not named so fails the frame.
// --decisions <folder>: that judgement alone, no picture, of every scene its scenes.tsv lists
// (flight\decisions.cpp); --size and a scene's options apply to each. lane.ps1 verify runs it.
// This file is the command: what is written and measured. What is shown: flight\scene.h; the drawing: flight\draw.h.
//   flbench core --model <file.txt> --install <game folder> [--size WxH]... [--out <folder>] [--reference <png>]
// (--backdrop takes no picture: a design picture is the game's own frame, `flbench scene`; a stored picture only as --reference,
// named in the report: backdrop_gate.h)
//                [--fail <element>]... [--click x,y] [--cost] [--time [--repeat <n>] [--against <tsv>]]
// The type is the install's (its label face through GDI, as the game's kit asks it: gamefont); the arch's geometry is
// the approved arch's solve through the library's arch Build (the game's adapter will hand reticleview::Solve itself).
// The rasteriser is the plan's twin of a Direct3D 8 fixed-function back end (flight\raster.h says its rules).
// --cost: the bar's frames (unchanged, one number, a fight) on a copy of the model, with this program's allocations and
// timings (the area's count is off while timed); what is over the bar is named with the frame's ms, never a failure (Cost); --click: a press there, its action performed, the frame after;
// --before <file.txt>: a frame of that model (the same screen, house and clock) first, so the frame pictured keeps the
// blocks its keys say did not change (a target switch's: its picture equal to the model's own drawn fresh);
// --pad up|down|select[,...]: the pad's commands over the first frame, the frame pictured drawn with the focus they leave;
// the type roles' voices (Look::role) are tools\bench\type_scheme.tsv's role rows, --role "<role>=<voice>" a try over one;
// --time: the speed measure's scenarios through the game's device back end on a stand-in device (h2time.h), no picture
// (core_time.tsv; each frame's cost line core_time_frames.tsv); --replay <trace_models.txt>: a game trace's frames in their
// place (`hud2 core trace <n> models`, the game's own sequence; h2time.h RunReplay), without --time pictured and hashed
// (flight\clips.cpp ReplayPictures), with --replay-refill the rules' facts filled again and held to the trace's (ReplayRefill);
// --stream (with --time): every vertex the stand-in device draws hashed, a `# stream` line a row; --blocks-out <folder>: each size's frame as
// the device back end takes it, blocks_<WxH>.bin (h2time.h WriteBlocks), for `flbench classic lumgpu --blocks` on a real device;
// --insets: each outlined panel's ink against its outline and the screen space (flight\insets.cpp), core_<size>_ink.png.
// The key chips' shapes: h2_buttons.h; the pad family the model's input.family, unknown: a pad button the Xbox pad's (never
// its name in a keycap: OW 2573, ChipFace; the decisions fail a pad's frame with one), a key the plain chip.
// The meters' patterns: h2_pattern.h; the model's own ship_key, shield_key, engine_key, thruster_key resolved over the
// install's files through kitlist, each meter's line in the report; the arch's
// shield and hull bands draw theirs (slice 2, at rest; the report's `drew:` lines), the throttle the engine's by own.engine
// (slice 3); --motif <[shield.|hull.|engine.]key=value,...> a try of the meters' pattern values over the frame's own (the
// bands' h2_pattern.h BandMotif, the throttle's BaseMotif; archdress::Motif: trace, count, size, a, v, spread, pitchPx,
// alpha, white, gain, floor, clear, unlit, minStrokePx; FrameIn::patternMotif; no prefix: the two bands).
// --draft <name>: the live editor's draft (WP2 step 3) - tools\bench\drafts\<name>\<file>.tsv's lines over the shipped look file
// of that name (h2_lookfile.h's `draft` row: a line stands in the place of the same line; a refusal names the draft's line);
// a file there no part reads is refused; the picture is not the shipped HUD (the report's looks say which file had a draft).
// --look-draft <name>=<file> (with --draft): look file <name>'s draft lines from this file in place of the draft's own (the
// drafts' writer tries an edit so before it writes it). --places: no picture - the layout as read and the approved one as one
// JSON object (flight\places.h: the live HUD editor's read-back, serve.cpp /api/places). --numbers <name>: no picture, no
// model - every number of that look file, the draft's and the approved, as JSON (flight\looknumbers.h; /api/lookget).
// --ship <nickname>: the house the game picks for that ship (h2_shiphouse.h: the built-in table, --ship-houses <file> a
// mod's rows over it as the game's EXE\FLvibed\ship_houses.tsv, --hud-house auto|base|<id> the setting over the pick),
// the frame drawn in it and a `house:` line in the report saying which and why (not with --house, which sets it itself);
// and its outline in the arch's circle (else the model's own.ship_key's).
// The speaker's head (h2_comm.h): --picture 100=<png> hands a still of it as the host's texture, made in the edges look's form
// (h2::HeadTexel; the game draws its own live one: h2_head.h), the report says STAND-IN; none handed: the head's place
// is empty and the frame fails. A model may be several files (--model a.txt+b.txt). --crop x0,y0,x1,y1 (px at 1080) or <element>[+<u>]
// also writes core_<size>_crop.png (an element's box); --label <text> a title word at the top centre (the
// kit's Word; --label-y its top, px at 1080). A host texture's draw samples the picture (bilinear, clamped), premultiplied.
// The wash-out pass (h2_wash.h Wash: method, colour, ceiling, outline, ref) is executed here as the fixed-function states its
// method names; --wash key=value,... any other value of the set (method=off: the frame without it; method=ceiling: the fallback,
// as a renderer that gives no copy of the scene draws it).
// --arrow-sweep <n> --frames-out <folder>: the check of the edge arrow's path (the only one: PlaceEdgeArrow has no unit test
// yet, docs\STOPGAPS.md): the side rule of the target's edge arrow alone (HUD 2's own code, h2_edge.h PlaceEdgeArrow) with the
// travel look's numbers, its bearing turned once round in n frames over the frame as drawn, clockwise (a negative n:
// counter-clockwise) (flight\arrow_sweep.cpp: not the top edge's place, not the blocked bottom). No place in any frame: exit 5.
// --subtitle-study <spec> [--subtitle-box] --subtitle-out <folder>: the subtitles as their own element in HUD 2's look, a DESIGN
// STUDY (OW 1832; nothing of it in the game): the lines, rows, pages and times the subtitles module laid out in a world (world.cpp
// `subs <k> layout | pages`) drawn over the frame with HUD 2's type, light and motion, bare or in the house's panel, one size
// (flight\subtitle_study.cpp: the spec's format), frames f0000.png.. and subtitle_study_report.txt.
// --icon-study <folder>: the game's button pictures over their names as HUD 2's icon cells (h2\h2_iconcell.h), a DESIGN STUDY
// (the maintainer, 12 Dec 19:22; no element draws them yet): the mode bar and the K&M filter row at both name sizes and one
// picture for each of the icons plan's four questions, over each size's frame (flight\icon_study.cpp), with
// icon_study_report_<size>.txt.
// --standin <k=v,...>: HUD 2's data-unknown stand-in (h2_standin.h StandSet's names) over the model's unknown facts, its show
// edge FAKED (a frame with nothing standing a frame before the model's clock: no calm-hide rule exists yet); the picture
// --standin-at seconds after the edge (0.4); --standin-hide a span with nothing standing again (a second edge after it);
// --standin-clip the frames from the edge at that rate. --middle-clip <timeline.tsv>: any timeline over the model as a clip
// (flight\clips.cpp TimelineClip). Either into --film <file.mp4> (60 pictures a second, no picture file: film.h; several sizes:
// _<WxH> in its name) with <file.mp4>.tsv, each frame's cost. A PNG a frame only into a folder named for it (--standin-out,
// --middle-out: clip_<WxH>_<n>.png, clip_<WxH>.tsv).
// --timeline <file> --at <s>: the model as it stands <s> seconds into a timeline (h2timeline.h: facts changing over time), the
// frames before it built in turn, so a break, a hit or a battery stands in the picture as old as it is.
// --equip <A..E | shield=<nickname> | ship=<nickname>[,...]>: the meters' patterns of that equipment in place of the model's own
// keys (kitlist::LookAsked). --tune <id>=<value>: a live constant of the library for this run
// (`flbench tune-names`: the arch's geometry, reticle_geometry.h, is what a frame here reads of them).
// Exit 0 drawn and all that was asked done, 1 arguments (an option its run would not read too: Unread), 2 the model refused (the
// install: kitlist::Open's code), 5 a frame refused, its decisions failed, or something asked measured or wrote nothing (`not
// done:`, each named).
// (bench-only, compiled by core\h2_lib.cpp; nothing here is in the game)
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_kinds.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../core/clock.h"
#include "allocount.h"
#include "dockcase.h"
#include "dockpage.h"
#include "fldl_write.h"
#include "growcase.h"
#include "h2time.h"
#include "flight/clips.h"
#include "flight/draw.h"
#include "flight/looknumbers.h"
#include "flight/places.h"
#include "flight/program.h"
#include "flight/report.h"
#include "flight/studies.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace benchh2
{
using namespace flight;

// One drawing at a time in this library (Held, LivePicture): a held picture's statics (the install's type, houses, models;
// kitlist's one install) are the library's, whichever caller's thread asks (the server's is one)
std::mutex g_drawing;

// A size's frame as the command and the Live place both tell it and make its picture: its report lines after the size's
// header (the pad's and stand-in's lines, the wire view, the frame's report, its plan, the HUD's box) and its PNG with the
// command's text. One place, so a Live picture cannot drift from the command's
std::string FrameLines(const Host& host, const Drawn& d)
{
    return d.said + host.WireSaid() + d.frame.Report() + PlanLine(d.frame) + HudLine(d.frame, d.W, d.H);
}
std::string FramePng(const Drawn& d, const std::vector<uint32_t>& argb)
{
    return fldl::PngBytes(d.W, d.H, argb, "flbench core " + std::to_string(d.W) + "x" + std::to_string(d.H));
}

// The Live place's picture (live_model.h Picture): the model's text drawn as `flbench core` draws a model file - the same
// scene (every part in its shipped look: the cursor, travel, the edges, the LB layer), the same host, Draw and Paint, the PNG
// made the same way, so a text's first picture is the command's bytes for that text as a file at its own screen. The window polls
// (bench_live.js, 400 ms): a model and looks equal to the last answer the last picture; one frame is kept while the clock moves on
// (a live session's steps: its atlas and blocks kept, the hit hold carried), a clock that did not move on (another case or
// save) or another install gets a fresh frame, so no hold or block crosses from one source to another (two sources whose clocks
// rise across each other can still meet: not handled). `install`: the window's (its Setup); none: refused, the type is the install's.
bool LivePicture(const std::string& text, const std::string& install, std::string& png, std::string& report, std::string& why)
{
    static std::unique_ptr<Drawn> kept;
    static std::string lastKey, lastPng, lastReport, lastInstall;
    static double lastT = 0;
    const std::lock_guard<std::mutex> hold(g_drawing);
    if (install.empty())
        return why = "no install to draw with (the type and the pictures are the install's: the window's Setup)", false;
    Scene s;
    s.ask.given = text;
    if (ReadScene(s, why))
        return false;
    // the picture's key: the model as read (a comment that moved draws nothing new), what it says it draws, the looks' files as
    // read now (a saved look or draft draws anew), the install
    const std::string key = h2text::Write(s.model) + (s.nothing ? "nothing\n" : "") + s.looksText + install;
    if (kept && key == lastKey)
        return png = lastPng, report = lastReport, true;
    Host host;
    if (host.Open(install, s, why))
        return false;
    const h2::Given& g = s.model.given;
    if (!kept || !(g.t > lastT) || install != lastInstall)
        kept = std::make_unique<Drawn>();
    lastT = g.t, lastKey.clear(), lastInstall = install;
    Drawn& d = *kept;
    const int W = g.W > 0 && g.H > 0 ? g.W : 1920, H = g.W > 0 && g.H > 0 ? g.H : 1080; // (no screen in the text: the command's own size)
    d.said.clear();
    if (Draw(s, host, W, H, d, why))
        return kept.reset(), false;
    report = host.said + FrameLines(host, d);
    png = FramePng(d, Paint(host, d.frame, W, H, Behind()));
    if (png.empty())
        return kept.reset(), why = "the picture could not be made", false;
    lastKey = key, lastPng = png, lastReport = report;
    return true;
}

namespace
{
// the command's own options: what is written and measured of the scene
struct Command
{
    std::string install, out = "build\\bench\\core";
    std::vector<std::pair<int, int>> sizes;
    std::string click, crop, label, framesOut, clip, clipOut, film;
    float labelY = 12; // the title word's top, px at 1080
    int sweep = 0;
    std::string subStudy, subOut; // --subtitle-study <spec> --subtitle-out <folder> (flight\subtitle_study.cpp)
    bool subBox = false;          // --subtitle-box: in the house's panel
    std::string iconStudy;        // --icon-study <folder> (flight\icon_study.cpp)
    StandClip stand;
    bool cost = false, insets = false, liveHook = false, timed = false, stream = false;
    std::string decisions;          // --decisions' folder of models
    std::vector<std::string> scene; // the scene's options as given, for each of its scenes
    std::string blocksOut, replayFile, against;
    bool dockPage = false; // --dock-page: replayFile is a shop and its presses (dockpage.h), their frames run as a replay's
    Replay replay;
    int repeat = 0; // (0: not given, kRepeat)
    bool places = false; // --places: the layout as read (with a draft's lines over it) and the approved one, as JSON, no picture
    std::string numbers; // --numbers <look file's name>: its every number, the same way
    bool boxGate = false; // --box-gate: every box against its 1920x1080 box x s (BoxGate)
};
constexpr int kRepeat = 5;

// The one run a command is (Run), and the options only some of them read: one this run would not read is refused, so nobody
// takes its exit 0 for a check that never ran. "" none.
std::string Unread(const Command& c)
{
    enum : unsigned { kPictures = 1, kTime = 2, kReplay = 4, kDecisions = 8, kLive = 16 };
    const unsigned run = !c.decisions.empty() ? kDecisions : c.liveHook ? kLive : c.timed ? kTime : !c.replayFile.empty() ? kReplay : kPictures;
    const char* runs = run == kDecisions ? "--decisions" : run == kLive ? "--live-hook" : run == kTime ? "--time" : run == kReplay ? "--replay" : "the pictures' run";
    const struct
    {
        const char* name;
        bool given;
        unsigned readBy;
    } options[] = {{"--live-hook", c.liveHook, kLive},
                   {"--time", c.timed, kTime},
                   {"--replay", !c.replayFile.empty(), kTime | kReplay},
                   {"--repeat", c.repeat != 0, kTime},
                   {"--against", !c.against.empty(), kTime},
                   {"--stream", c.stream, kTime},
                   {"--replay-png", !c.replay.png.empty(), kReplay},
                   {"--replay-frames", c.replay.from != 0 || c.replay.to != INT_MAX, kReplay},
                   {"--replay-black", c.replay.black, kReplay},
                   {"--replay-refill", c.replay.refill, kReplay},
                   {"--cost", c.cost, kPictures},
                   {"--insets", c.insets, kPictures},
                   {"--box-gate", c.boxGate, kPictures},
                   {"--click", !c.click.empty(), kPictures},
                   {"--crop", !c.crop.empty(), kPictures},
                   {"--label", !c.label.empty(), kPictures},
                   {"--blocks-out", !c.blocksOut.empty(), kPictures},
                   {"--arrow-sweep", c.sweep != 0, kPictures},
                   {"--subtitle-study", !c.subStudy.empty(), kPictures},
                   {"--icon-study", !c.iconStudy.empty(), kPictures},
                   {"--middle-clip", !c.clip.empty(), kPictures},
                   {"--film", !c.film.empty(), kPictures},
                   {"--standin-clip", c.stand.secs > 0, kPictures}};
    for (const auto& o : options)
        if (o.given && !(o.readBy & run))
            return std::string(o.name) + " does nothing in " + runs;
    return std::string();
}

Took CommandOption(Command& c, const std::string& a, const std::function<std::string()>& next, std::string& why)
{
    const auto refused = [&](const char* w) { return why = w, Took::Refused; };
    struct Text
    {
        const char* name;
        std::string* to;
    };
    for (const Text& t : {Text{"--install", &c.install}, {"--out", &c.out}, {"--click", &c.click}, {"--crop", &c.crop}, {"--label", &c.label},
                          {"--frames-out", &c.framesOut}, {"--middle-clip", &c.clip}, {"--middle-out", &c.clipOut}, {"--standin-out", &c.stand.out.folder}, {"--film", &c.film},
                          {"--blocks-out", &c.blocksOut}, {"--against", &c.against}, {"--replay", &c.replayFile}, {"--decisions", &c.decisions},
                          {"--subtitle-study", &c.subStudy}, {"--subtitle-out", &c.subOut}, {"--icon-study", &c.iconStudy}, {"--numbers", &c.numbers}})
        if (a == t.name)
            return *t.to = next(), Took::Yes;
    if (a == "--size")
    {
        int w = 0, h = 0;
        if (sscanf_s(next().c_str(), "%dx%d", &w, &h) != 2 || w < 1 || h < 1)
            return refused("--size WxH");
        c.sizes.push_back({w, h});
    }
    else if (a == "--dock-page")
        c.replayFile = next(), c.dockPage = true;
    else if (a == "--places")
        c.places = true;
    else if (a == "--label-y")
    {
        c.labelY = static_cast<float>(atof(next().c_str()));
        if (!(c.labelY >= 0 && c.labelY <= 1080))
            return refused("--label-y 0..1080 (px at 1080)");
    }
    else if (a == "--arrow-sweep") // (the check of the edge arrow's path: flight\arrow_sweep.cpp)
    {
        c.sweep = atoi(next().c_str());
        if (c.sweep == 0 || std::abs(c.sweep) > 3600)
            return refused("--arrow-sweep 1..3600 (frames; negative: counter-clockwise)");
    }
    else if (a == "--standin-clip")
    {
        StandClip& s = c.stand;
        if (sscanf_s(next().c_str(), "%f,%f", &s.secs, &s.fps) < 1 || !(s.secs > 0) || s.secs > 60 || !(s.fps > 0) || s.fps > 240)
            return refused("--standin-clip <seconds 0..60>[,<fps 1..240>]");
    }
    else if (a == "--standin-hide")
    {
        if (sscanf_s(next().c_str(), "%f,%f", &c.stand.hide0, &c.stand.hide1) != 2 || !(c.stand.hide1 > c.stand.hide0))
            return refused("--standin-hide <from s>,<to s>");
    }
    else if (a == "--cost")
        c.cost = true;
    else if (a == "--insets")
        c.insets = true;
    else if (a == "--box-gate")
        c.boxGate = true;
    else if (a == "--subtitle-box")
        c.subBox = true;
    else if (a == "--live-hook")
        c.liveHook = true;
    else if (a == "--time")
        c.timed = true;
    else if (a == "--stream")
        c.stream = true;
    else if (a == "--repeat")
    {
        c.repeat = atoi(next().c_str());
        if (c.repeat < 1 || c.repeat > 100)
            return refused("--repeat 1..100");
    }
    else if (a == "--replay-png")
    {
        std::stringstream ss(next());
        for (std::string k; std::getline(ss, k, ',');)
            c.replay.png.push_back(atoi(k.c_str()));
    }
    else if (a == "--replay-black")
        c.replay.black = true;
    else if (a == "--replay-refill")
        c.replay.refill = true;
    else if (a == "--replay-over")
        c.replay.over = next();
    else if (a == "--replay-frames")
    {
        if (sscanf_s(next().c_str(), "%d-%d", &c.replay.from, &c.replay.to) != 2 || c.replay.from < 0 || c.replay.to < c.replay.from)
            return refused("--replay-frames <first>-<last>");
    }
    else
        return Took::NotMine;
    return Took::Yes;
}

constexpr const char* kUsage =
    "usage: flbench core --model <file.txt>[+<more.txt>] --install <game folder> [--size WxH]... [--out <folder>] "
    "[--reference <stored png>] [--fail <element>]... [--click x,y] [--before <file.txt>] [--pad up|down|select[,...]] [--cost] [--insets] [--box-gate] [--live-hook] [--picture <id>=<png>]... "
    "[--middle-clip <timeline.tsv> --film <file.mp4> | --middle-out <folder of a PNG a frame>] [--timeline <timeline.tsv> --at <s>] [--equip <A..E | shield=<nickname> | ship=<nickname>[,...]>] "
    "[--middle|--travel|--lb|--edges|--arch12|--sphere|--windows|--damage|--layout <look.tsv, in place of the shipped one>]... "
    "[--middle-look|--travel-look|--lb-look|--edges-look|--arch12-look|--sphere-look|--windows-look|--damage-look|--layout-look <key: another look of its file>]... "
    "[--without middle|travel|lb|edges|arch12|sphere|windows|damage|layout|patterns[,...]] [--draft <name> [--look-draft <look file's name>=<file>]...] [--places | --numbers <look file's name>][--motif <[shield.|hull.|engine.]key=value,...>] "
    "[--crop x0,y0,x1,y1 | <element>[+<grow u>]] [--label <text> [--label-y <px at 1080>]] "
    "[--house <id> | --ship <nickname> [--hud-house auto|base|<id>] [--ship-houses <file>]] [--situation <name>] [--wash key=value,...] [--role \"<role>=<voice>\"]... [--arrow-sweep <n, negative: counter-clockwise> --frames-out <folder>: the check of the edge arrow's path] "
    "[--subtitle-study <spec> [--subtitle-box] --subtitle-out <folder>: the subtitles in HUD 2's look, a design study] "
    "[--icon-study <folder>: the game's button pictures over their names as icon cells, a design study] "
    "[--standin style=A|B|C,<name>=<value>,... [--standin-at <s>] [--standin-hide <from>,<to>] [--standin-clip <s>[,<fps>] --film <file.mp4> | --standin-out <folder>]] "
    "[--time [--repeat <n>] [--against <tsv>] [--replay <trace_models.txt>] [--stream]] [--replay <trace_models.txt> [--replay-png <k,...>] [--replay-frames <a>-<b>] [--replay-black | --replay-over <folder of the recorded frames' pictures>] | --replay-refill] "
    "[--dock-page <shop.tsv>+<presses.tsv> [--replay-png ...] [--replay-frames ...] [--replay-black]: the dealers' page pressed without a game, dockpage.h] "
    "[--blocks-out <folder>]\n"
    "       flbench core --decisions <folder of models> --install <game folder> [--size WxH]... [a scene's options]\n";

// --live-hook: the Live place's hook without the window - the model, the same again, then a clock not moved on. Each answer is
// held to what it must be; one that is not fails the run. Its pictures drawn with `install` (the command's)
int LiveHook(const h2::Model& model, const std::string& install, const std::string& out, std::string& why)
{
    const auto keyAfter = [](const std::string& j, const char* tag) {
        const size_t at = j.find(tag);
        return at == std::string::npos ? std::string() : j.substr(at + strlen(tag), 16);
    };
    const auto expect = [&](bool ok, const std::string& what) {
        if (!ok)
            why += (why.empty() ? "FAILED, --live-hook: " : "; ") + what;
    };
    std::string keys[3];
    for (int k = 0; k < 3; ++k)
    {
        h2::Model lm = model;
        // (k 0: drawn; k 1: equal, the last picture answered; k 2: one fact moved, the clock not: a fresh frame)
        if (k == 2 && lm.own.speed.Has())
            lm.own.speed.v += 10;
        const long long t0 = flclock::CostTicks();
        const std::string j = benchlive::Picture(h2text::Write(lm), install);
        const double ms = 1000.0 * (flclock::CostTicks() - t0) / flclock::CostTicksPerSec();
        const bool drawn = j.find("\"drawn\": true") != std::string::npos;
        printf("live hook %d: %zu bytes, %s, %.1f ms: %.90s\n", k, j.size(), drawn ? "drawn" : "NOT drawn", ms, j.c_str());
        expect(drawn, "picture " + std::to_string(k) + " not drawn");
        keys[k] = keyAfter(j, "\"key\": \"");
    }
    expect(keys[1] == keys[0], "the same model, another picture");
    expect(keys[2] != keys[0], "a speed moved by 10, the same picture");
    // the window's poll (live.h StateJson, every 400 ms) on a session folder holding this model as the game writes it:
    // no keys held (every answer before the keys), the last answer's keys held (the same frame), a text that moved
    // with the same picture (only its comment line)
    const std::string dir = out + "\\live_hook";
    CreateDirectoryA(dir.c_str(), nullptr);
    auto gameText = [&](const char* note) {
        std::string t = std::string("# ") + note + "\n" + h2text::Write(model);
        size_t lines = 0, at = 0;
        for (size_t nl; at < t.size(); at = nl + 1)
        {
            nl = t.find('\n', at);
            if (nl == std::string::npos)
                nl = t.size();
            const size_t a = t.find_first_not_of(" \t\r", at);
            lines += a < nl && t[a] != '#';
        }
        return t + "# end lines=" + std::to_string(lines) + "\n";
    };
    const auto game = [&](const char* file, const std::string& text) { expect(fldl::WriteFile(dir + "\\" + file, text), "cannot write " + dir + "\\" + file); };
    game("status.txt", "state=held frame=1\n");
    game("model.txt", gameText("frame 1"));
    benchlive::Current().out = dir;
    auto poll = [&](const char* what, const std::string& have, const std::string& pic, bool same, bool sent) {
        const long long t0 = flclock::CostTicks();
        const std::string j = benchlive::StateJson(install, have, pic);
        const double ms = 1000.0 * (flclock::CostTicks() - t0) / flclock::CostTicksPerSec();
        const bool isSame = j.find("\"same\": true}") != std::string::npos, png = j.find("\"png\":") != std::string::npos;
        printf("live poll, %s: %zu bytes, %.1f ms%s%s\n", what, j.size(), ms, isSame ? ", same" : "", png ? ", png sent" : "");
        expect(isSame == same && png == sent && (same || j.find("\"picture\": {\"drawn\": true") != std::string::npos),
               std::string("the poll with ") + what + ": " + (same ? "the same frame" : sent ? "the picture sent" : "the picture named, not sent") + " expected");
        return j;
    };
    const std::string first = poll("no keys held", "", "", false, true);
    const std::string key = keyAfter(first, "\"key\": \""), pic = keyAfter(first, "\"picture\": {\"drawn\": true, \"key\": \"");
    poll("the same frame, its keys held", key, pic, true, false);
    game("model.txt", gameText("frame 2"));
    poll("a moved text, the same picture, the keys held", key, pic, false, false);
    poll("a moved text, no keys held", "", "", false, true);
    benchlive::Current().out.clear();
    return why.empty() ? 0 : 5;
}

// --time (h2time.h): the scenarios at each size, or a game trace's frames, a TSV row each; no picture. A row that measured nothing
// to go by (benchtime::Faults) or, with --against, has no row in the baseline fails the run, the tables written and said first
int Timed(const Command& c, const Scene& s, const h2::FrameIn& in, std::string& why)
{
    // the stand-in's show edge is faked only on the picture's path: a timed row of it would measure no stand-in (its
    // frames REFUSED, or the same as without it) - its cost is --standin-clip's per-frame tsv
    if (s.ask.standIn)
        return why = "--time does not measure --standin (no show edge on its path): use --standin-clip <s> --film <file.mp4> "
                     "(<file.mp4>.tsv: each frame's draws, sent, kept)",
               1;
    // the row's model: each file's name (a+b), then what differs from the HUD as the game draws it (the house, a
    // part's other look, the parts taken away), so every scene has a row of its own in the baseline (fight+comm,without=arch12+lb)
    const auto stem = [](const std::string& file) {
        const std::string one = file.substr(file.find_last_of("\\/") + 1);
        return one.substr(0, one.rfind('.'));
    };
    const int repeat = c.repeat ? c.repeat : kRepeat;
    std::string rows, name, stamp, prior, lines;
    for (const std::string& file : s.ask.models)
        name += (name.empty() ? "" : "+") + stem(file);
    if (!s.model.given.house.empty())
        name += ",house=" + s.model.given.house;
    if (!s.ask.motif.empty())
        name += ",patterns=" + s.ask.motif;
    name += s.notShipped;
    if (!c.replayFile.empty())
    {
        std::vector<h2::Model> frames;
        if (const int bad = ReadReplay(c.replayFile, frames, why))
            return bad;
        rows += benchtime::RunReplay(stem(c.replayFile), frames, in, repeat, FontsCold, &lines, c.stream, BakeModels);
    }
    else
        for (const auto& [W, H] : c.sizes)
        {
            h2::Model m = s.model;
            m.given.W = W, m.given.H = H;
            rows += benchtime::Run(name, m, in, repeat, FontsCold, &lines, c.stream);
        }
    ReadText(ExeDir() + "build_info.txt", stamp);
    while (!stamp.empty() && (stamp.back() == '\n' || stamp.back() == '\r'))
        stamp.pop_back();
    const std::string head = "# flbench core --time (tools\\bench\\h2time.h): " + std::string(stamp.empty() ? "no build_info" : stamp) + "; " +
                             benchtime::Machine() + "; ms are this machine's, counts exact\n" + benchtime::kHeader + "\n";
    printf("%s%s", head.c_str(), rows.c_str());
    std::string undone = benchtime::Faults(rows);
    if (!fldl::WriteFile(c.out + "\\core_time.tsv", head + rows) ||
        !fldl::WriteFile(c.out + "\\core_time_frames.tsv", std::string(benchtime::kFrameHeader) + "\n" + lines)) // (each frame's cost line)
        undone += "cannot write core_time.tsv and core_time_frames.tsv into " + c.out + "; ";
    if (!c.against.empty())
    {
        if (!ReadText(c.against, prior))
            return why = "--against " + c.against + " does not read", 1;
        int missing = 0;
        printf("\nagainst %s:\n%s", c.against.c_str(), benchtime::Against(rows, prior, missing).c_str());
        if (missing)
            undone += std::to_string(missing) + " rows have none in the baseline " + c.against + "; ";
    }
    return undone.empty() ? 0 : (why = "FAILED, --time: " + undone, 5);
}

// a word of the kit (Painter::Word) in lists and an atlas of its own (the frame's is not touched: a glyph placed there could
// grow it and move the frame's v)
std::wstring Wide(const std::string& s)
{
    std::wstring w;
    for (unsigned char ch : s)
        w += static_cast<wchar_t>(ch);
    return w;
}
// --label: the title word at the top centre; its box, px
Box TitleWord(const Command& c, const Drawn& d, const h2::FontSource& fonts, Title& title, std::string& report)
{
    const float u = d.frame.U(), x = d.W / 2.0f, y = c.labelY * d.H / 1080.0f;
    if (c.label.empty())
        return {x, y, x, y};
    h2::Painter p(title.lists, title.atlas, fonts, h2::BaseLook(), u, 17 * u);
    p.Into({0, 0, static_cast<float>(d.W), static_cast<float>(d.H)});
    const std::wstring word = Wide(c.label);
    p.Word(x, y, word, 24 * u, "ma");
    const float w = p.Width(word, 24 * u);
    if (!p.ok)
        report += "  (the label could not be drawn: " + p.why + ")\n";
    return {x - w / 2, y, x + w / 2, y + p.LineHeight(24 * u)};
}

// --crop: x0,y0,x1,y1 at 1080 (scaled to this size), or an element's box grown by <u>; with a label the cut carries it at its
// foot (a sheet's tile)
void Crop(const Command& c, const Drawn& d, const h2::FontSource& fonts, const std::vector<uint32_t>& argb, const std::string& tag, std::string& report,
          std::string& undone)
{
    const float u = d.frame.U(), b = d.H / 1080.0f;
    float box[4] = {};
    bool ok = sscanf_s(c.crop.c_str(), "%f,%f,%f,%f", &box[0], &box[1], &box[2], &box[3]) == 4;
    if (ok)
        for (float& v : box)
            v *= b;
    else
    {
        const size_t plus = c.crop.find('+');
        const float grow = plus == std::string::npos ? 0 : static_cast<float>(atof(c.crop.c_str() + plus + 1)) * u;
        const h2::ElementOut* e = d.frame.Find(c.crop.substr(0, plus).c_str());
        if (e && e->shown) // (with a label: room below for it, the cut's own title - above, a neighbour may stand)
            box[0] = e->x0 - grow, box[1] = e->y0 - grow, box[2] = e->x1 + grow, box[3] = e->y1 + grow + (c.label.empty() ? 0 : 40 * u), ok = true;
    }
    const int x0 = std::max(0, static_cast<int>(floorf(box[0]))), y0 = std::max(0, static_cast<int>(floorf(box[1])));
    const int x1 = std::min(d.W, static_cast<int>(ceilf(box[2]))), y1 = std::min(d.H, static_cast<int>(ceilf(box[3])));
    if (!ok || x1 <= x0 || y1 <= y0)
        return void(undone += "--crop " + c.crop + ": nothing to cut (not shown, or outside); ");
    const int w = x1 - x0, h = y1 - y0;
    std::vector<uint32_t> cut = CutOut(argb, d.W, x0, y0, x1, y1);
    if (!c.label.empty())
    {
        Title foot;
        h2::Painter p(foot.lists, foot.atlas, fonts, h2::BaseLook(), u, 17 * u);
        p.Into({0, 0, static_cast<float>(w), static_cast<float>(h)});
        const std::wstring word = Wide(c.label);
        const float wide = p.Width(word, 24 * u), px = wide > 0.92f * w ? 24 * u * 0.92f * w / wide : 24 * u;
        p.Word(w / 2.0f, h - 22 * u, word, px, "mm");
        Image im;
        im.W = w, im.H = h, im.px.resize(cut.size() * 3);
        for (size_t i = 0; i < cut.size(); ++i)
            im.px[i * 3] = ((cut[i] >> 16) & 0xFF) / 255.0f, im.px[i * 3 + 1] = ((cut[i] >> 8) & 0xFF) / 255.0f, im.px[i * 3 + 2] = (cut[i] & 0xFF) / 255.0f;
        ExecuteLists(foot.lists, foot.atlas, im);
        for (size_t i = 0; i < cut.size(); ++i)
        {
            auto q = [&](int k) { return static_cast<uint32_t>(im.px[i * 3 + k] * 255.0f + 0.5f); };
            cut[i] = 0xFF000000u | q(0) << 16 | q(1) << 8 | q(2);
        }
    }
    const std::string file = c.out + "\\core_" + tag + "_crop.png";
    char buf[512];
    snprintf(buf, sizeof buf, "  crop %d,%d-%d,%d: %s\n", x0, y0, x1, y1, file.c_str());
    report += buf;
    if (!fldl::WriteFile(file, fldl::PngBytes(w, h, cut, "flbench core crop " + tag)))
        undone += "cannot write " + file + "; ";
}

// the one number --cost moves: a launcher's rounds (the bar's own case, tests\unit\h2_frame_test.cpp), without one the speed;
// which, null: the model states neither
const char* MoveOneNumber(h2::Model& m)
{
    for (h2::Launcher& l : m.weapons.launchers)
        if (l.rounds.Has() && l.rounds.v > 0)
            return --l.rounds.v, "a launcher's rounds";
    return m.own.speed.Has() ? (m.own.speed.v += 1, "the speed") : nullptr;
}

// --cost: the bar's frames (design.md section 4) on a copy of the model, timed with the area's count off (a measure, not a
// frame's work). What a frame has over the bar stands on its line with its ms: a HINT, never a failure (OW 10 Dec 04:24: his
// expectations come before the cost). What fails is a step that measured nothing: a frame not built, or the one number or the
// fight with the frame drawn as before.
void Cost(Drawn& d, const h2::FrameIn& in, std::string& report, std::string& undone)
{
    using h2::CostBar;
    constexpr size_t kAny = SIZE_MAX; // (the bar names none)
    h2::Frame& fr = d.frame;
    h2::Model mc = d.model;
    h2::FrameIn quiet = in;
    quiet.area = false;
    char buf[512];
    std::string why;
    bool built = true;
    auto step = [&](const char* name, size_t sentBar, size_t lookupBar, const char* moved = "") {
        const long long a = flclock::CostTicks();
        const unsigned long long n = benchalloc::News();
        const bool ok = fr.Build(mc, quiet, why);
        const double ms = 1000.0 * (flclock::CostTicks() - a) / flclock::CostTicksPerSec();
        const unsigned long long news = benchalloc::News() - n;
        if (!ok && built)
            undone += std::string("--cost, ") + name + ": the frame refused: " + why + "; ";
        built = built && ok;
        snprintf(buf, sizeof buf, "  %-12s sent %5zu  block bytes %7zu  allocations %4llu  glyph lookups %4zu  draws %2zu  kept %6zu  %.3f ms  ", name,
                 fr.cost.sent, fr.cost.blockBytes, news, fr.cost.lookups, fr.cost.draws, fr.cost.kept, ms);
        report += buf + fr.Made() + moved;
        std::string over;
        const struct
        {
            const char* what;
            size_t is, bar;
        } held[] = {{"sent", fr.cost.sent, sentBar},       {"glyph lookups", fr.cost.lookups, lookupBar}, {"draws", fr.cost.draws, CostBar::draws},
                    {"kept", fr.cost.kept, CostBar::kept}, {"block bytes", fr.cost.blockBytes, 0},        {"allocations", static_cast<size_t>(news), 0}};
        for (const auto& h : held)
            if (h.is > h.bar)
                over += (over.empty() ? "" : ", ") + std::string(h.what) + " " + std::to_string(h.is) + " of " + std::to_string(h.bar);
        if (!over.empty())
            snprintf(buf, sizeof buf, "  over the bar in %.3f ms: ", ms), report += buf + over;
        report += "\n";
    };
    snprintf(buf, sizeof buf,
             "cost (bar, h2_frame.h CostBar: unchanged sent <= %zu, one number <= %zu and <= %zu lookups, fight <= %zu and <= %zu lookups; 0 "
             "block bytes, 0 allocations; draws <= %zu; kept <= %zu; area <= 0.9: the first frame's cost line):\n",
             CostBar::unchangedSent, CostBar::oneNumberSent, CostBar::oneNumberLookups, CostBar::fightSent, CostBar::fightLookups, CostBar::draws, CostBar::kept);
    report += buf;
    step("unchanged", CostBar::unchangedSent, kAny);
    mc.given.t += 1.0 / 60;
    step("unchanged", CostBar::unchangedSent, kAny);
    if (!mc.windows.empty()) // (a docked page has no number that counts and no fight: its own steps, held to its own bar)
    {
        if (!dockcase::Steps(mc, fr, report, [&](const char* name) { step(name, kAny, kAny); }))
            undone += "--cost: no list of the page has two rows to go between; ";
        return;
    }
    const unsigned long long still =benchtime::FrameHash(fr); // (the clock stands from here to the fight's end: what moves is the facts)
    const char* number = MoveOneNumber(mc);
    step("one number", CostBar::oneNumberSent, CostBar::oneNumberLookups, number ? (std::string(" (") + number + ")").c_str() : "");
    const unsigned long long counted = benchtime::FrameHash(fr);
    if (!number || counted == still)
        undone += std::string("--cost, one number: ") + (number ? std::string(number) + " moved and the frame drew the same" : "the model states none to move") + "; ";
    for (int f = 0; f < 5; ++f)
    {
        if (mc.own.shield.Has())
            mc.own.shield.v = std::max(0.0f, mc.own.shield.v - 0.013f);
        if (mc.own.hull.Has())
            mc.own.hull.v = std::max(0.0f, mc.own.hull.v - 0.007f);
        if (mc.own.speed.Has())
            mc.own.speed.v += 1;
        if (mc.target.range.Has())
            mc.target.range.v -= 3;
        if (mc.target.shield.Has())
            mc.target.shield.v = std::max(0.0f, mc.target.shield.v - 0.009f);
        for (h2::Contact& c : mc.contacts) // (every one of them under fire: the list's meters at their worst)
        {
            if (c.range.Has())
                c.range.v -= 2;
            if (c.shield.Has())
                c.shield.v = std::max(0.0f, c.shield.v - 0.009f);
            if (c.hull.Has())
                c.hull.v = std::max(0.0f, c.hull.v - 0.005f);
        }
        auto turn = [](h2::Vec3& v) { // (the own ship turns 50 degrees a second: every threat and every shot moves)
            constexpr float a = 0.8f * 3.14159265f / 180;
            const float x = v.x.v, z = v.z.v;
            if (v.x.Has() && v.z.Has())
                v.x.Set(x * cosf(a) + z * sinf(a)), v.z.Set(z * cosf(a) - x * sinf(a));
        };
        for (h2::ThreatBody& b : mc.threats.bodies)
            turn(b.pos), turn(b.nose), turn(b.up);
        for (h2::ThreatShot& x : mc.threats.shots)
            turn(x.pos), turn(x.vel);
        const auto fires = [](auto& weapon) { // (every weapon fires as often as it can: its reload's ring goes round)
            if (weapon.refire.Has() && weapon.refire.v > 0 && weapon.since.Has())
                weapon.since.v = std::fmod(weapon.since.v + 1 / 60.0f, weapon.refire.v);
        };
        for (h2::Gun& g : mc.weapons.guns)
            fires(g);
        for (h2::Launcher& l : mc.weapons.launchers)
            fires(l);
        step("fight", CostBar::fightSent, CostBar::fightLookups);
    }
    if (benchtime::FrameHash(fr) == counted)
        undone += "--cost, fight: five steps and the frame drew the same; ";
    if (mc.comm.head.Has() && mc.comm.t.Has()) // the head's opening, by its clock
    {
        const float settled = mc.comm.t.v;
        mc.comm.t.v = 0.1f;
        step("comm opening", kAny, kAny);
        mc.comm.t.v = settled;
        step("comm open", kAny, kAny);
    }
    // the panels growing and shrinking (growcase.h), each change's worst frame against the bar of its own
    for (const growcase::Worst& w : growcase::Run(d.model, fr, [&](const h2::Model& m) { return fr.Build(m, quiet, why); }))
    {
        snprintf(buf, sizeof buf, "  %-14s at most sent %5zu (a panel first drawn: %5zu)  draws %2zu  kept %6zu  in %d frames%s%s\n", w.name, w.sent, w.came, w.draws, w.kept, w.frames,
                 w.rests ? "" : ", NOT AT REST after it", w.sent > h2::GrowBar::sent ? "  OVER THE BAR (h2_frame.h GrowBar)" : "");
        report += buf;
    }
}

// --click: a press there on the given model's frame, its action performed, the frame after it pictured
void Click(const Command& c, const Host& host, const Behind& behind, Drawn& d, const std::string& tag, std::string& report, std::string& undone)
{
    h2::Frame& fr = d.frame;
    float x = 0, y = 0;
    h2::Action a;
    std::string why;
    char buf[512];
    const auto refused = [&] { undone += "--click " + c.click + ": the frame refused: " + why + "; "; };
    if (!fr.Build(d.model, host.in, why))
        return refused();
    if (sscanf_s(c.click.c_str(), "%f,%f", &x, &y) != 2 || !fr.Press(x, y, a))
        return void(undone += "--click " + c.click + ": no button there; ");
    const h2::Outcome o = h2::Perform(d.model, a);
    snprintf(buf, sizeof buf, "click %.0f,%.0f: action %s subject %u from %s (seq %u): %s%s\n", x, y, h2::ActionName(a.kind), a.subject, a.from.c_str(), a.seq,
             o.answer == h2::Answer::Done ? "done" : "refused: ", o.why.c_str());
    report += buf;
    if (!fr.Build(d.model, host.in, why))
        return refused();
    const std::string file = c.out + "\\core_" + tag + "_after_click.png";
    if (!fldl::WriteFile(file, fldl::PngBytes(d.W, d.H, Paint(host, fr, d.W, d.H, behind), "flbench core after the click")))
        undone += "cannot write " + file + "; ";
    report += "  after the click: " + file + "\n" + fr.Report();
}

// THE BOX GATE (--box-gate; HUDSPACE build step 2, the flight HUD on ONE 1920x1080 base, OW 2074-2080): every flight box at a
// size is its 1920x1080 box times s = H / 1080, within 1 px on each edge. Up and down scale by H alone; across, each box keeps
// its anchor's side: a left home's x times s, a right home's distance from the right edge times s, a centred home's distance
// from the middle times s (an element on, beside or under another takes that one's anchor). The whole-screen marks and another
// module's windows have no box of their own here. Unrounded boxes (ElementOut's), so the 1 px is the gate's alone. The mapping
// is the one base's own (h2_onebase.h FromRef), shared with every screen that takes the base. Beside it, each screen against
// the first one before it of the same shape (`same shape as`): the scale alone, apart from what a narrower shape changes (the
// 5:4 / 4:3 fit, build step 5) - said, not failing
// THE ARCH RULE (the maintainer, 18 Dec 17:25, OW 2157, of the prompts: "raised dynamically to avoid the arch if necessary.
// One rule that handles any aspect ratio, no per-case numbers"): the arch's outline is a circle at the bottom centre whose
// size is H's alone, while a corner's panel keeps its distance from its own edge - so what stands beside a bottom panel
// meets the arch at one aspect and not at another. An element that slid off the arch alone (ElementOut::slidOff a circle)
// is judged from its home: the base's box with the base's own rise off the arch taken out, x s; where that home keeps the
// outline's room from the arch's circle it stands there, else it stands risen straight up, its box the home's but for the
// rise, its nearest corner the circle's radius and the room (Frame::OutlineRoom, the element's own gap) from the circle's
// middle, within the 1 px - a distance, not the frame's slide again. A rise off anything else is judged as any box
// THE TOP RULE (19 Dec): what stands at the middle of the top edge takes the width this screen leaves it there, so a wide
// screen's strip is one line where a narrow one's folds. Where it is not the base's box x s it is judged by this screen's other
// boxes (the edge's room on both sides, from the middle to the nearest box of the strip): its top the base's x s (under another
// of the top's: as far under it as on the base); on the middle, else its moved side against that room's end; inside the room; and
// as wide as the base's x s unless the room is narrower than that, or wider than the base's own was
// THE SIDE RULE (19 Dec): what grows down from a top corner and leaves rather than stand in the clear centre (Row::leaves: the
// notices) is no wider than the room beside that on this screen: in the base's corner x s, at its top, and where the base's x s is
// wider than that room inside it, its words folded there: as wide as their lines and no shorter than the base's x s
struct GateBox
{
    std::string id;
    bool shown = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    h2::BaseAnchor anchor = h2::BaseAnchor::None; // (Home::Screen, Given: none)
    float rose = 0;                               // its rise off the arch alone (px; 0: none)
    float cx = 0, cy = 0, reach = 0;              // ... that arch's circle's middle and its radius and the room (px)
    bool top = false;                             // it stands at the middle of the top edge (the top rule)
    bool aside = false;                           // it keeps beside the clear centre (the side rule)
    float room = 0, side = 0;                     // the room two outlines keep, the edge's own (px)
};
// the top edge's room round the middle for box `b` of `all` (in the order they are placed: those before it), px
std::pair<float, float> TopRoom(const std::vector<GateBox>& all, const GateBox& b, float W, float H)
{
    float l = b.side, r = W - b.side;
    for (const GateBox& o : all)
    {
        if (&o == &b)
            break;
        if (!o.shown || o.top || o.anchor == h2::BaseAnchor::None || o.y1 + b.room <= b.y0 || o.y0 - b.room >= H / 4)
            continue;
        if (o.x0 + o.x1 < W)
            l = std::max(l, o.x1 + b.room);
        else
            r = std::min(r, o.x0 - b.room);
    }
    return {l, r};
}
// the box of the top's that `b` stands under (the lowest over it), or null
const GateBox* TopOver(const std::vector<GateBox>& all, const GateBox& b)
{
    const GateBox* over = nullptr;
    for (const GateBox& o : all)
    {
        if (&o == &b)
            break;
        if (o.shown && o.top && o.y1 <= b.y0 && (!over || o.y1 > over->y1))
            over = &o;
    }
    return over;
}
h2::BaseAnchor GateAnchor(const h2::Frame& fr, const h2::Row* r)
{
    for (int depth = 0; r && depth < 16; ++depth)
        switch (r->home)
        {
        case h2::Home::TopLeft:
        case h2::Home::BottomLeft:
            return h2::BaseAnchor::Left;
        case h2::Home::TopRight:
        case h2::Home::BottomRight:
            return h2::BaseAnchor::Right;
        case h2::Home::TopCentre:
        case h2::Home::BottomCentre:
            return h2::BaseAnchor::Centre;
        case h2::Home::Parent:
        case h2::Home::LeftOf:
        case h2::Home::RightOf:
        case h2::Home::Under:
        {
            const h2::ElementOut* p = r->parent ? fr.Find(r->parent) : nullptr;
            r = p ? p->row : nullptr;
            break;
        }
        default:
            return h2::BaseAnchor::None;
        }
    return h2::BaseAnchor::None;
}
std::vector<GateBox> GateBoxes(const h2::Frame& fr, const h2::Layout* layout, float H)
{
    std::vector<GateBox> out;
    float side = 0;
    if (layout)
        h2::EdgeGap(*layout, h2::Home::TopLeft, H, side);
    for (const h2::ElementOut& e : fr.els)
        if (e.row)
        {
            GateBox g{e.row->id, e.shown && e.ok, e.x0, e.y0, e.x1, e.y1, GateAnchor(fr, e.row)};
            if (g.shown && e.slid > 0 && e.slidOff && e.slidOff->circle) // (risen off the arch alone: the arch rule)
                g.rose = e.slid, g.cx = e.slidOff->cx, g.cy = e.slidOff->cy, g.reach = e.slidOff->r + fr.OutlineRoom() + e.gap;
            g.top = e.row->home == h2::Home::TopCentre, g.room = fr.OutlineRoom(), g.side = side;
            g.aside = e.row->leaves && (e.row->home == h2::Home::TopLeft || e.row->home == h2::Home::TopRight);
            out.push_back(g);
        }
    return out;
}
// the gate's lines for one size against a reference size (the base 1920x1080, or one of its own shape); `off`: the boxes off
std::string BoxGate(const std::vector<GateBox>& base, int refW, int refH, const std::vector<GateBox>& here, int W, int H, int& off, int& seen)
{
    const float s = static_cast<float>(H) / static_cast<float>(refH);
    const bool atBase = refW == static_cast<int>(h2::kOneBaseW) && refH == static_cast<int>(h2::kOneBaseH);
    std::string lines;
    char buf[300];
    off = 0, seen = 0;
    for (const GateBox& b : base)
    {
        if (b.anchor == h2::BaseAnchor::None)
            continue;
        const auto h = std::find_if(here.begin(), here.end(), [&](const GateBox& x) { return x.id == b.id; });
        const bool hereShown = h != here.end() && h->shown;
        if (!b.shown && !hereShown)
            continue;
        ++seen;
        if (b.shown != hereShown)
        {
            ++off;
            snprintf(buf, sizeof buf, "  %-9s %s at %dx%d, %s here\n", b.id.c_str(), b.shown ? "shown" : "not shown", refW, refH, hereShown ? "shown" : "not shown");
            lines += buf;
            continue;
        }
        // (its home: the reference's box with the reference's own rise off the arch taken out - the arch rule, GateBox)
        const h2::BaseBox want = h2::FromRef({b.x0, b.y0 + b.rose, b.x1, b.y1 + b.rose}, b.anchor, static_cast<float>(refW), static_cast<float>(W), s),
                          got{h->x0, h->y0, h->x1, h->y1};
        if (h->rose > 0)
        {
            // (from the circle's middle to a box's nearest point)
            const auto far = [&](const h2::BaseBox& x) {
                const float dx = std::max({x.x0 - h->cx, 0.0f, h->cx - x.x1}), dy = std::max({x.y0 - h->cy, 0.0f, h->cy - x.y1});
                return sqrtf(dx * dx + dy * dy);
            };
            const float home = far(want), now = far(got), rise = want.y1 - got.y1;
            const bool straight = fabsf(got.x0 - want.x0) <= 1.0f && fabsf(got.x1 - want.x1) <= 1.0f && fabsf((got.y1 - got.y0) - (want.y1 - want.y0)) <= 1.0f;
            const bool needed = home < h->reach - 1.0f, exact = fabsf(now - h->reach) <= 1.0f;
            // (a home within the 1 px of the circle may rise as much: the gate's own 1 px, not a rise off a clear home)
            const bool fine = straight && (needed || rise <= 1.0f) && exact && rise > 0;
            off += fine ? 0 : 1;
            snprintf(buf, sizeof buf, "  %-9s %c %s: risen %.1f px off the arch from its home %.1f,%.1f-%.1f,%.1f; its nearest corner %.1f px from the arch's middle, "
                     "the radius and the room %.1f (its home's %.1f)%s\n", b.id.c_str(), static_cast<char>(b.anchor), fine ? "said" : "OFF", rise, want.x0, want.y0, want.x1,
                     want.y1, now, h->reach, home, fine ? "" : !straight ? ": not straight up from its home" : !needed ? ": its home was clear of the arch" : !exact ? ": not just clear of it" : ": not risen");
            lines += buf;
            continue;
        }
        if (h2::BaseBoxOff(want, got) <= 1.0f)
            continue;
        if (b.top && h->top) // (the top rule)
        {
            const auto [l, r] = TopRoom(here, *h, static_cast<float>(W), static_cast<float>(H));
            const auto [bl, br] = TopRoom(base, b, static_cast<float>(refW), static_cast<float>(refH));
            const GateBox *over = TopOver(here, *h), *bover = TopOver(base, b);
            const float top = over && bover ? over->y1 + (b.y0 - bover->y1) * s : want.y0, wide = got.x1 - got.x0, asked = want.x1 - want.x0;
            const float mid = (got.x0 + got.x1) / 2 - static_cast<float>(W) / 2;
            const bool stands = fabsf(got.y0 - top) <= 1.0f, inside = got.x0 >= l - 1.0f && got.x1 <= r + 1.0f;
            const bool aside = fabsf(mid) <= 1.0f || (mid > 0 ? fabsf(got.x0 - l) <= 2.0f : fabsf(got.x1 - r) <= 2.0f);
            const bool width = fabsf(wide - asked) <= 1.0f ? fabsf((got.y1 - got.y0) - (want.y1 - want.y0)) <= 1.0f : wide < asked ? r - l < asked + 1.0f : r - l > (br - bl) * s + 1.0f;
            const bool fine = stands && inside && aside && width;
            off += fine ? 0 : 1;
            snprintf(buf, sizeof buf, "  %-9s C %s: the top rule: %.1f wide, the base's x s %.1f; the room %.1f (the base's x s %.1f); %+.1f from the middle%s\n", b.id.c_str(), fine ? "said" : "OFF",
                     wide, asked, r - l, (br - bl) * s, mid, fine ? "" : !stands ? ": not at its top" : !inside ? ": out of the room" : !aside ? ": neither on the middle nor at the room's end" : ": its width is not the room's doing");
            lines += buf;
            continue;
        }
        if (b.aside && h->aside) // (the side rule)
        {
            const float room = h2::CentreClear(static_cast<float>(W), static_cast<float>(H), h->room).x0 - h->side, wide = got.x1 - got.x0, asked = want.x1 - want.x0;
            const float edge = b.anchor == h2::BaseAnchor::Left ? got.x0 - want.x0 : got.x1 - want.x1;
            const bool stands = fabsf(edge) <= 1.0f && fabsf(got.y0 - want.y0) <= 1.0f, width = asked > room - 1.0f && wide <= room + 1.0f && got.y1 - got.y0 >= want.y1 - want.y0 - 1.0f;
            off += stands && width ? 0 : 1;
            snprintf(buf, sizeof buf, "  %-9s %c %s: the side rule: %.1f wide, the base's x s %.1f; the room beside the clear centre %.1f%s\n", b.id.c_str(), static_cast<char>(b.anchor),
                     stands && width ? "said" : "OFF", wide, asked, room, !stands ? ": not in its corner" : !width ? ": its width is not the room's doing" : "");
            lines += buf;
            continue;
        }
        ++off;
        snprintf(buf, sizeof buf, "  %-9s %c box %.1f,%.1f-%.1f,%.1f, the %s x s %.1f,%.1f-%.1f,%.1f: off by %+.1f %+.1f %+.1f %+.1f\n", b.id.c_str(),
                 static_cast<char>(b.anchor), got.x0, got.y0, got.x1, got.y1, atBase ? "base's" : "shape's", want.x0, want.y0, want.x1, want.y1, got.x0 - want.x0,
                 got.y0 - want.y0, got.x1 - want.x1, got.y1 - want.y1);
        lines += buf;
    }
    if (atBase)
        snprintf(buf, sizeof buf, "box gate: %dx%d (s %.4f): %d of %d boxes off by more than 1 px\n", W, H, s, off, seen);
    else
        snprintf(buf, sizeof buf, "box gate, same shape as %dx%d: %dx%d (x %.4f): %d of %d boxes off by more than 1 px\n", refW, refH, W, H, s, off, seen);
    return buf + lines;
}

// one size: the frame, its report and its pictures, then what else was asked of it (`undone`: of that, what was not done, each
// "<what>; "). 0, else the exit code and `why`
int OneSize(const Command& c, const Scene& s, const Host& host, int W, int H, std::string& report, std::string& decidedFail, std::string& undone, std::string& why,
            std::vector<GateBox>* gate = nullptr)
{
    const std::string tag = std::to_string(W) + "x" + std::to_string(H), png = c.out + "\\core_" + tag + ".png";
    Behind behind;
    if (!BehindOf(s, W, H, behind))
        undone += "--reference: it does not read as a picture of this size, black behind; ";
    Drawn d;
    if (const int refused = Draw(s, host, W, H, d, why))
        return refused;
    const h2::Frame& fr = d.frame;
    if (gate)
        *gate = GateBoxes(fr, host.in.layout, static_cast<float>(H));
    char buf[512];
    snprintf(buf, sizeof buf, "\n== %s: %s (first frame %.2f ms, %llu allocations; timings report-only)\n", tag.c_str(), png.c_str(), d.ms, d.news);
    report += buf + FrameLines(host, d);
    if (!c.blocksOut.empty()) // (the frame for the real device's probe, lumgpu8.cpp --blocks)
    {
        const std::string file = c.blocksOut + "\\blocks_" + tag + ".bin";
        if (benchtime::WriteBlocks(file, fr, W, H))
            report += "blocks: " + file + " written\n";
        else
            undone += "--blocks-out: " + file + " not written (nothing to draw, or the file); ";
    }
    const Verdict v = Judged(s, host, d);
    report += v.lines;
    if (!v.problems.empty())
        report += "decided_fail: " + v.problems + "\n", decidedFail += tag + ": " + v.problems + " ";
    if (c.insets)
        report += Insets(fr, W, H, host.fonts, host.in.pictures, c.out + "\\core_" + tag + "_ink.png", undone);
    report += HouseTypeLine(fr, host.in.houses, d.model.given.house, host.fonts);

    Title title;
    const Box titleBox = TitleWord(c, d, host.fonts, title, report);
    const std::vector<uint32_t> argb = Paint(host, fr, W, H, behind, c.label.empty() ? nullptr : &title);
    if (!fldl::WriteFile(png, FramePng(d, argb)))
        undone += "cannot write " + png + "; ";
    if (c.sweep != 0) // (the edge arrow's sweep; its label PX4's: the name, the range)
    {
        const h2::Model& m = d.model;
        const std::wstring name = m.target.name.Has() ? m.target.name.v : std::wstring(L"TARGET");
        const std::wstring range = m.target.range.Has() ? h2::Dist(m.target.range.v) : std::wstring();
        const bool hostile = m.target.attitude.Has() && m.target.attitude.v == h2::kHostile;
        const float b = H / 1080.0f;
        int placed = 0;
        const std::string tr = EdgeArrowSweepFrames(s.travel, placed, fr, argb, W, H, c.sweep, name, range, hostile, host.fonts, fr.U(), b,
                                                    (c.labelY + 40) * b, titleBox, c.framesOut, undone);
        if (!fldl::WriteFile(c.framesOut + "\\arrow_sweep_report.txt", tr))
            undone += "cannot write " + c.framesOut + "\\arrow_sweep_report.txt; ";
        report += "arrow sweep: " + std::to_string(c.sweep) + " frames into " + c.framesOut + " (arrow_sweep_report.txt), the arrow in " + std::to_string(placed) + "\n";
    }
    if (!c.subStudy.empty()) // (the subtitles' design study: flight\subtitle_study.cpp)
    {
        int frames = 0;
        const std::string sr = SubtitleStudyFrames(c.subStudy, c.subBox, fr, argb, W, H, host.fonts, H / 1080.0f, c.subOut, frames, undone);
        if (!sr.empty() && !fldl::WriteFile(c.subOut + "\\subtitle_study_report.txt", sr))
            undone += "cannot write " + c.subOut + "\\subtitle_study_report.txt; ";
        report += "subtitle study (DESIGN STUDY, not in the game): " + std::to_string(frames) + " frames into " + c.subOut + "\n";
    }
    if (!c.iconStudy.empty()) // (the icons' design study: flight\icon_study.cpp)
    {
        const std::string ir = IconStudyPictures(c.iconStudy, fr, d.model, host.in, argb, W, H, host.fonts, undone);
        if (!fldl::WriteFile(c.iconStudy + "\\icon_study_report_" + tag + ".txt", ir))
            undone += "cannot write " + c.iconStudy + "\\icon_study_report_" + tag + ".txt; ";
        report += "icon study (DESIGN STUDY, not in the game): into " + c.iconStudy + " (icon_study_report_" + tag + ".txt)\n";
    }
    if (!c.crop.empty())
        Crop(c, d, host.fonts, argb, tag, report, undone);
    std::string film = c.film; // (a size's own: film.mp4, film_1920x1080.mp4 when there are several)
    if (!film.empty() && c.sizes.size() > 1)
        film.insert(std::min(film.size(), film.rfind(".")), "_" + tag);
    if (s.ask.standIn && c.stand.secs > 0)
    {
        StandClip stand = c.stand;
        stand.out.film = film;
        if (const int refused = StandInClip(s, host, d, behind, stand, report, why))
            return refused;
    }
    if (!c.clip.empty())
        if (const int refused = TimelineClip(s, host, d, behind, c.clip, {c.clipOut, film}, report, why))
            return refused;
    if (c.cost)
        Cost(d, host.in, report, undone);
    if (!c.click.empty())
        Click(c, host, behind, d, tag, report, undone);
    return 0;
}

// the command's run. `said`: null, its report printed (the command); else the report kept there (Held), nothing printed
int Run(Command& c, Scene& s, std::string& why, std::string* said = nullptr)
{
    const auto say = [&](const std::string& t) {
        if (said)
            *said += t;
        else
            printf("%s", t.c_str());
    };
    if (c.sizes.empty())
        c.sizes.push_back({1920, 1080});
    if (why = Unread(c); !why.empty())
        return 1;
    if (!c.numbers.empty()) // (the live HUD editor's list, flight\looknumbers.h: no scene of it)
    {
        std::string json;
        if (!flight::NumbersJson(s.ask, c.numbers, json, why))
            return 1;
        return say(json), 0;
    }
    if (!c.decisions.empty())
        return c.install.empty() || !s.ask.models.empty() ? (why = "--decisions <folder> needs --install <game folder>, and draws the folder's own models (no --model)", 1)
                                                          : Decisions(c.decisions, c.install, c.sizes, c.scene, why);
    if (s.ask.models.empty() || s.ask.models.front().empty() || c.install.empty())
        return why = "--model <file.txt> and --install <game folder> (the type is the install's)", 1;
    if ((c.sweep != 0) != !c.framesOut.empty())
        return why = "--frames-out <folder> and --arrow-sweep <n> go together", 1;
    if (c.sweep != 0 && c.sizes.size() > 1)
        return why = "--arrow-sweep draws one size (one --size)", 1;
    if (c.subStudy.empty() != c.subOut.empty() || (c.subBox && c.subStudy.empty()))
        return why = "--subtitle-study <spec> and --subtitle-out <folder> go together (--subtitle-box with them)", 1;
    if (!c.subStudy.empty() && c.sizes.size() > 1)
        return why = "--subtitle-study draws one size (one --size)", 1;
    if (!c.film.empty() && c.clip.empty() == !(c.stand.secs > 0))
        return why = "--film <file.mp4> is one clip's: --middle-clip's or --standin-clip's", 1;
    if (!c.clip.empty() && c.clipOut.empty() && c.film.empty())
        return why = "--middle-clip <timeline.tsv> needs --film <file.mp4> (or --middle-out <folder>: a PNG a frame)", 1;
    if (!c.clip.empty() && !s.ask.timeline.empty())
        return why = kTimelineAlone, 1;
    if (c.stand.secs > 0 && c.stand.out.folder.empty() && c.film.empty())
        return why = "--standin-clip needs --film <file.mp4> (or --standin-out <folder>: a PNG a frame)", 1;
    if (const int refused = ReadScene(s, why))
        return refused;
    if (c.places) // (the live HUD editor's read-back, flight\places.h: the places, nothing drawn)
    {
        std::string json;
        if (!flight::PlacesJson(s, json, why))
            return 1;
        return say(json), 0;
    }
    say(s.shipSaid);
    Host host;
    if (const int refused = host.Open(c.install, s, why))
        return refused;
    std::error_code ec;
    std::filesystem::create_directories(c.out, ec);
    if (!std::filesystem::is_directory(c.out, ec))
        return why = "--out: the folder " + c.out + " cannot be made", 1;
    if (c.liveHook)
        return LiveHook(s.model, c.install, c.out, why);
    if (c.timed)
        return Timed(c, s, host.in, why);
    if (!c.replayFile.empty())
    {
        std::vector<h2::Model> frames;
        if (c.dockPage)
        {
            h2::Model base = s.model;
            base.given.W = c.sizes.front().first, base.given.H = c.sizes.front().second;
            std::vector<dockpage::Shot> shots;
            if (!dockpage::Frames(c.replayFile, base, frames, shots, why))
                return 2;
            std::string tsv = "name\tframe\n";
            for (const dockpage::Shot& shot : shots)
                tsv += shot.name + "\t" + std::to_string(shot.frame) + "\n", c.replay.png.push_back(shot.frame), c.replay.named = true;
            if (!fldl::WriteFile(c.out + "\\dock_page.tsv", tsv))
                return why = "cannot write " + c.out + "\\dock_page.tsv", 5;
        }
        else if (const int refused = ReadReplay(c.replayFile, frames, why))
            return refused;
        if (c.replay.refill)
        {
            std::string told;
            const int failed = ReplayRefill(frames, told, why);
            return say(told), failed;
        }
        return ReplayPictures(frames, host, c.replay, c.out, why);
    }
    std::string decidedFail, undone; // (each fails the run, the report written first)
    std::string report = "flbench core: model " + s.ask.models.front() + " (" + std::to_string(s.unknown) + " facts unknown), install " + c.install + "\n" + host.said;
    if (c.boxGate && std::find(c.sizes.begin(), c.sizes.end(), std::make_pair(1920, 1080)) == c.sizes.end())
        return why = "--box-gate measures each size against 1920x1080: give --size 1920x1080", 1;
    std::vector<std::vector<GateBox>> gates(c.sizes.size());
    for (size_t i = 0; i < c.sizes.size(); ++i)
    {
        const auto [W, H] = c.sizes[i];
        std::string here;
        if (const int refused = OneSize(c, s, host, W, H, report, decidedFail, here, why, c.boxGate ? &gates[i] : nullptr))
            return refused;
        if (!here.empty())
            report += "not done: " + here + "\n", undone += std::to_string(W) + "x" + std::to_string(H) + ": " + here;
    }
    std::string gateFail;
    if (c.boxGate)
    {
        const size_t b = static_cast<size_t>(std::find(c.sizes.begin(), c.sizes.end(), std::make_pair(1920, 1080)) - c.sizes.begin());
        int offAll = 0, screens = 0, offScreens = 0;
        report += "\n";
        for (size_t i = 0; i < c.sizes.size(); ++i)
        {
            if (i == b)
                continue;
            int off = 0, seen = 0;
            report += BoxGate(gates[b], c.sizes[b].first, c.sizes[b].second, gates[i], c.sizes[i].first, c.sizes[i].second, off, seen);
            offAll += off, ++screens, offScreens += off > 0 ? 1 : 0;
        }
        // (each against the first of its own shape before it, the base's shape aside: the scale alone)
        int offShape = 0, shapes = 0;
        for (size_t i = 0; i < c.sizes.size(); ++i)
            for (size_t j = 0; j < i; ++j)
                if (j != b && i != b && static_cast<long long>(c.sizes[i].first) * c.sizes[j].second == static_cast<long long>(c.sizes[j].first) * c.sizes[i].second)
                {
                    int off = 0, seen = 0;
                    report += BoxGate(gates[j], c.sizes[j].first, c.sizes[j].second, gates[i], c.sizes[i].first, c.sizes[i].second, off, seen);
                    offShape += off, ++shapes;
                    break;
                }
        char buf[300];
        snprintf(buf, sizeof buf, "box gate, same shape (said, not failing): %d boxes off at %d pairs\n", offShape, shapes);
        report += buf;
        snprintf(buf, sizeof buf, "box gate: %s: %d boxes off at %d of %d screens\n", offAll ? "FAILED" : "passed", offAll, offScreens, screens);
        report += buf;
        if (offAll)
            gateFail = buf;
    }
    say(report);
    if (!fldl::WriteFile(c.out + "\\core_report.txt", report))
        undone += "cannot write " + c.out + "\\core_report.txt; ";
    if (!undone.empty())
        why = "FAILED, not done: " + undone;
    if (!decidedFail.empty())
        why += (why.empty() ? "FAILED, " : "") + std::string("the decisions (tools\\bench\\decided\\elements_map.tsv, core_map.tsv): ") + decidedFail;
    if (!gateFail.empty())
        why += (why.empty() ? "FAILED, " : " ") + std::string("the box gate (core_report.txt's `box gate:` lines)");
    return why.empty() ? 0 : 5;
}
} // namespace

int Main(int argc, char** argv)
{
    Command c;
    Scene s;
    std::string why;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        const int at = i;
        const auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        Took took = SceneOption(s, a, next, why);
        if (took == Took::Yes)
            c.scene.insert(c.scene.end(), argv + at, argv + i + 1);
        if (took == Took::NotMine)
            took = CommandOption(c, a, next, why);
        if (took == Took::NotMine)
            return fprintf(stderr, "%sflbench core: %s is no option of it\n", kUsage, a.c_str()), 1;
        if (took == Took::Refused)
            return fprintf(stderr, "flbench core: %s\n", why.c_str()), 1;
    }
    const int code = Run(c, s, why);
    fflush(stdout); // (the reason is a line of its own, after the report)
    if (!why.empty())
        fprintf(stderr, "flbench core: %s\n", why.c_str());
    return code;
}

// The command's pictures' run held in a caller's process (core_api.h h2Held; the program's side: core_run.h Run): the Design
// place's server and `flbench sheet` draw by the very code the command runs - the same options, files and exit codes, the same
// bytes - with no process of its own: the install's type, houses and models stay read between pictures (the library's statics,
// until a reload). `args` as after `flbench core` (no --tune: the caller sets the live constants); `said`: what the command
// would print, its reason last as its own `flbench core: ` line. The runs that measure or judge (--time, --replay, --decisions,
// --live-hook) are the command's alone: refused. One at a time (g_drawing).
int Held(const std::vector<std::string>& args, std::string& said)
{
    Command c;
    Scene s;
    std::string why;
    said.clear();
    const auto refused = [&](int code) { return said += "flbench core: " + why + "\n", code; };
    for (size_t i = 0; i < args.size(); ++i)
    {
        const std::string& a = args[i];
        const auto next = [&]() -> std::string { return i + 1 < args.size() ? args[++i] : std::string(); };
        Took took = SceneOption(s, a, next, why);
        if (took == Took::NotMine)
            took = CommandOption(c, a, next, why);
        if (took == Took::NotMine)
            return why = a + " is no option of it", refused(1);
        if (took == Took::Refused)
            return refused(1);
    }
    if (!c.decisions.empty() || c.liveHook || c.timed || !c.replayFile.empty())
        return why = "--decisions, --live-hook, --time and --replay are the command's own runs (flbench core), not a held picture's", refused(1);
    const std::lock_guard<std::mutex> hold(g_drawing);
    const int code = Run(c, s, why, &said);
    return why.empty() ? code : refused(code);
}
} // namespace benchh2
