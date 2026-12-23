// The target's wire view: the model of the held target - a ship's, a station's, any solar's (core\game\shipshape.h reads the
// file) - as its own wire lines, the ones the game's target view draws, seen from the player's ship with the player's up, in
// HUD 2's light (OW 1274: wireframes "shown in HoloHUD design language"). It stands at the target card's left end
// (h2_panels_card.cpp PaintCard).
// How it is drawn: the lines are laid into texels once for what is seen (BakeWire: off the game's thread, h2_pics.cpp) and
// shown by one quad of the card's kept block; the card asks for a size and tones (h2_frame.h WireLook), the host bakes when the
// target turned, was hurt or is another one, and the sheet's texels are written in place (Atlas::SheetShow). At rest nothing is
// made or sent; a turn sends texels, no vertex. (Live lines would be four points each: 1,244 for the middle fighter of HD
// Edition, 10,000 for its largest battleship, every frame of a turn; the bar for a whole fight is 1,500: CostBar::fightSent.)
// What the game's own view does, followed here (Freelancer.exe 0x4E3C90 TargetViewDraw): the eye 1.1 x the radius over tan 35
// degrees from the model's middle, so near ends look larger; a planet, a moon, a sun a wire ball of 16 x 16; a part hurt in its
// own colour by the share it lost (0x45A1A0: under a quarter none, to a half, to three quarters, past it beating); a part shot
// off gone; what is mounted (0x4E6EC0: guns, pods, a station's annexes) with its own model and colour. A model whose file has no wire lines shows nothing there; here its hard edges stand in (BakeWire's WireModelOf).
// Pure (BENCH_CORE): no game, no device, no clock; meant for a worker thread.
#pragma once
#include "game/shipshape.h"
#include "h2_frame.h"
#include "h2_model.h"
#include "h2_sphere.h"

#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
// A model's lines, in its own frame (metres); made whole (WireWhole): about its middle, the farthest point at 1
struct WireModel
{
    std::vector<shipshape::P3> points;
    std::vector<uint32_t> lines;    // two points a line
    std::vector<uint16_t> partOf;   // a line's part
    std::vector<std::string> part;  // the parts' names, lower case ("": a thing mounted)
    std::vector<int> parent;        // the part each hangs on; -1 none
    std::vector<int> mounted;       // a part that is a thing mounted: which (WireAsk::mounts); -1 the hull's own
    std::vector<shipshape::Mount> mounts; // where things are mounted on it
    uint32_t child = 0;             // the one of them it hangs by itself; 0 none
    bool ownLines = false;          // the file's own; false: its hard edges, or a ball
    bool ok() const { return !lines.empty(); }
};
WireModel WireModelOf(const shipshape::Model& m, bool hull); // (a mounted thing's hard edges: fewer at most)
WireModel WireBall();
// The target whole: its hull and each thing mounted on it, at its place (`models`: one each, null none), ready to be baked
WireModel WireWhole(const WireModel& hull, const std::vector<TargetMount>& mounts, const std::vector<const WireModel*>& models);

// What the host made last for the card (FrameIn::wire)
struct WireShot
{
    uint32_t id = 0;            // the target it shows (Target::id)
    bool none = false;          // nothing of it can be drawn (no model, or none that reads): the card without the view
    int n = 0;                  // its side (WireLook::n)
    std::vector<uint32_t> still; // n x n, colour x light: the view
    std::vector<uint32_t> beat;  // ... its parts past three quarters lost alone, drawn over it at the warnings' beat; empty: none
    // (TARGETINFO's contender, a bench switch: h2_panels_card.cpp kCardChosen) the part the player chose alone (WireAsk::sub), white,
    // a little wider than its own lines, drawn over the view at a breath of its own; empty: none chosen, or none of its lines
    // seen; its box in the view (texels)
    std::vector<uint32_t> chosen;
    float box[4] = {};
    uint64_t serial = 0;        // another number for every shot made
    bool beats() const { return !beat.empty(); }
};
// What a part is drawn in by the share of its health left, as the game's steps (0x45A1A0); `whole` its colour while it is whole
struct PartTone
{
    WireTone tone = kWireWhole;
    bool beats = false, gone = false; // (gone: shot off, it and all that hangs on it not drawn)
    bool operator==(const PartTone& o) const { return tone == o.tone && beats == o.beats && gone == o.gone; }
};
PartTone ToneOf(const Fact<float>& health, WireTone whole);
PartTone ToneOf(const TargetMount& t); // (whole: a gun's colour or another thing's)
// The card keeps the view's room: from the moment a target has a shape to show, its picture made yet or not, so the card does
// not move; a target with none - loot, a waypoint, a model that does not read - has the card without it
bool WireRoom(const Model& m, const FrameIn& in);
// how far the game's view stands from the model's middle, over the model's radius (its perspective: the live card's too)
float WireEyeAt();

// Eye::roll with the player's own up at the view's top, as the game's view stands (Common.dll 0x6303C10 GetDirectionMatrix:
// the up made square to the sight, or, the sight within about 11 degrees of it, the player's right at the view's right):
// `right` and `up` the player's, in the target's frame (h2_sphere.h ShipDir's axes)
float WireRoll(float yaw, float pitch, const V3& right, const V3& up);

// What the card wants to show now: the host makes it when it is not what the last one was made for (WireSame)
struct WireAsk
{
    uint32_t id = 0, arch = 0;
    int shape = kShapeShip; // ShapeKind
    Eye eye;
    WireLook look;
    std::vector<TargetPart> parts;
    std::vector<TargetMount> mounts;
    int sub = -1; // the mounted thing the player chose (Target::sub); -1: none
};
// the frame's card shows the view and the model knows how its target is seen; false: nothing asked
bool WireAsked(const Frame& f, const Model& m, WireAsk& out);
bool WireSame(const WireAsk& a, const WireAsk& b); // (no part in another colour, and a turn that moves no point by a third of a pixel: the same)
bool WireFits(const std::vector<TargetMount>& a, const std::vector<TargetMount>& b); // the same things at the same places
// the view asked for, of the target whole; false: no line to draw (`out` left empty but for its id)
bool BakeWire(const WireModel& whole, const WireAsk& ask, WireShot& out);
} // namespace h2
