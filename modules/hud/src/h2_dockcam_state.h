// The dealer camera's own state, shared by its two files alone: h2_dockcam.cpp, which flies and draws, and h2_dockcam_test.cpp, the
// recorder and the test verb over it. What the rest of the module calls: h2_dockcam.h.
#pragma once
#include "h2_dockcam.h"

#include "common.h"
#include "game/render.h"
#include "game/roomship.h"
#include "h2/h2_shipwire.h"
#include "h2_dockroom.h"
#include "h2_picread.h"
#include "modelslot.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace h2dockcam
{
using dockcam::V3;
using roomship::Pose;

// a model, the hull's or a mounted thing's, read and its lines made on the looks' worker
struct Body
{
    shipshape::Kind kind = shipshape::Kind::Ship;
    u32 arch = 0;
    // the worker's alone until `back`
    std::shared_ptr<const shipshape::Model> model;
    std::unique_ptr<h2::ShipLinesMake> make;
    h2picread::JobTime time;
    bool done = false;
    std::atomic<bool> back{true};
    bool ok() const { return done && model && model->ok(); }
};

enum Stage : int
{
    kOff = 0, // the camera is the game's
    kFlies,   // ours: on a hardpoint, or on its way
    kHome,    // ... on its way back to where it was taken
};
struct Mount // a thing on the ship (the considered one too)
{
    int point = -1; // its hardpoint's number
    u32 arch = 0;
    int instance = -1;
    std::shared_ptr<Body> body;
};
constexpr int kTrace = 3600; // TEST ONLY (`path`): the last frames' eyes
struct Trace
{
    float eye[3], at[3];
    int stage;
    float dt;
    float wallCut, shipCut, wallNear, hand[3]; // the near plane's box cut by the room, by the ship; the nearest wall; the hand's turn, tilt, zoom
    int behind;                                // a wall between the eye and the aimed point
    int crossed;                               // the eye went through a wall since the frame before
    float apart, reaches;                      // the eye from the ship's middle; the ship's support toward it
    int steered;                               // the game's own move flown by us on its own straight way (1), on our way round (2), by itself (0); ours: 0;
                                               // 3: a move of the game's whose start and goal are one pose (nothing to fly: a still is its own)
    int flying;                                // a view change under way: ours not at rest, or the game's move
    int moved;                                 // the pose differs from the frame before's, to the last bit (1), the same (0); 2: that frame not traced
    float drift;                               // m between the pose asked of the game's move the frame before and the one it then had; -1 none asked
    float wallCut1, shipCut1;                  // the same box with ours as deep as before 18 Dec 23:00 (our near plane never under 1 m, kOldNear)
};

struct State
{
    Ask ask;
    bool fed = false, test = false; // (test: the verb stands in for the page)
    Ask testAsk;
    dockcam::HandIn testHand;

    Stage stage = kOff;
    roomship::Now now;                   // this frame's
    u32 room = 0, camera = 0, ship = 0, shipArch = 0; // whose camera was taken
    Pose home, wrote;                    // where it was taken; what was written last
    float homeNear = 0;                  // its near plane then (ours: OwnNear)
    bool written = false;
    dockcam::Room space;
    dockcam::Ship body;
    std::vector<roomship::Hardpoint> points;
    std::vector<Mount> mounts;
    std::vector<int> builtOf;            // the ship as it was built: its instances and the summary
    u32 builtItem = 0;
    int builtPoint = -1;
    std::string key;                     // the pick the shot was made for
    std::string blocked;                 // another hand took the camera during this pick: left alone until another
    int point = -1;                      // the hardpoint in hand; -1 the whole ship
    dockcam::Shot shot;
    dockcam::Mover mover;
    dockcam::Hand hand;
    float light = 0;                     // the wire's, coming up

    std::vector<std::shared_ptr<Body>> bodies;
    std::shared_ptr<Body> out; // the worker has it
    std::shared_ptr<h2dockroom::Read> walls; // the room's, and whose
    std::string wallsOf;
    double wallsAsked = 0;
    // our flight where the spring's straight way is not open (dockcam.h PlanWay): the eye along the way, the aimed point and its place
    // on the picture from `from` to the mover's goal, eased over `length` s
    struct Flight
    {
        bool on = false;
        dockcam::Path way;
        float from[dockcam::Mover::kN] = {};
        float t = 0, length = 0;
    } flight;
    // the game's own move of the camera in a room with the player's ship (opening, CHANGE VIEW, closing): its straight way where nothing
    // is cut open on it, else flown on ours (roomship.h SteerMove)
    struct Steer
    {
        bool seen = false;   // a move runs and was looked at
        bool on = false;     // ... flown on our way
        roomship::Move move; // as it began
        dockcam::Path way;
        float t = 0, length = 0;
        float tanX = 0, tanY = 0;   // the lens's tangents over those of the view's angle (the wide screen's fit)
        dockcam::Quat restFrom, restTo; // the start's and the goal's turn about the line to the aimed point (roll)
        dockcam::Quat from, to;         // the start's and the goal's turn
        bool straight = false;          // its own straight way, its turn slerped and its planes eased as the game's step does
        bool landed = false;            // its goal's place drawn in from the game's (Land): `move.to` is where it lands
        bool nothing = false;           // its start and goal one pose (under 1 mm, its turn under 0.1 degree): nothing to fly
        V3 atFrom, atTo;
        int bad = 0;         // its way's pictures that cut (the least bad was flown)
        int count = 0;       // moves seen, steered (TEST status)
        int steered = 0;
    } steer;
    Pose asked;                         // the pose asked of the game's move this frame (TEST: drift)
    bool askedOn = false;
    float drift = -1;                   // ... against the one it had at the next update; -1 none asked
    float steerNear = 0, steerTan[2] = {}; // the near plane and the lens's tangents asked of it this frame
    int steerDrawn = 0, steerElse = 0;  // TEST (status): its frames drawn while steered, and of them from another pose than asked
    long tick = 0;                      // TEST (`path`): updates counted
    struct Glide                        // the eye drawn never leaves its line in one frame (h2_dockcam.cpp Glide)
    {
        long tick = -9;                 // the update it last drew in
        V3 drawn, v, e, ve;             // the eye drawn, its speed (m/s), the eye asked, its speed
        V3 off, offV;                   // the drawn eye's offset from the asked one and its speed, sprung to 0
        int caught = 0;                 // TEST (status): jumps caught
    } glide;
    float share = 1;                    // of the player's turn and zoom, as the walls let it
    dockcam::Window window;             // the page's at the last frame, and how long it has stood still
    float windowStill = 0;
    dockcam::Window shotFor;            // the window the shot was made for
    int gave = -1;                      // the mounted thing a considered one stands in for; -1 none
    int gone = -1;                      // ... the one that is out of it now, its joint's height and its place as they were
    float goneY = 0;
    Pose goneAt;
    modelslot::World world;             // the considered item's
    bool trigSeen = false;              // the page asked for the triggers this frame
    bool blind = false;                 // TEST: the hand turns the view behind the room's walls too (is the mark hidden there?)
    bool straight = false;              // TEST (`straight 1`): the game's own moves flown on their own straight way (the old way, judged)
    float testNear = 0;                 // TEST (`near <m>`): the near plane ours writes instead of OwnNear's (0: OwnNear)
    float wroteNear = 0;                // the near plane of our last write (TEST trace)
    std::shared_ptr<Body> hull; // the player's ship
    dockcam::Triggers triggers; // whose each press is
    float pull = 0;             // ... the camera's, this frame

    // the considered item: our own engine instance
    bool camReady = false;
    u32 ghost = 0;
    int ghostInst = -1;
    bool ghostFailed = false;
    render::Image under; // the room behind it
    const char* broken = nullptr;

    // the mouse's right button
    bool turning = false, wasDown = false, release = false;
    float downX = 0, downY = 0, lastX = 0, lastY = 0;

    const char* why = "nothing in hand";
    const char* drew = "";
    std::vector<h2::WireVtx> lines;
    std::vector<h2::WirePiece> pieces;
    std::vector<uint32_t> before;
    std::vector<roomship::Hardpoint> hung; // (the buffer of one look)
    std::vector<Trace> trace;
    size_t traceAt = 0;
    int way = 0; // the last pick's
    double usUpdate = 0, usUpdateMost = 0, usUnder = 0, usUnderMost = 0, usShot = 0, usBuild = 0, usWay = 0;
    long frames = 0, under_ = 0;
};
extern State g;

inline V3 At(const Pose& p) { return {p.p[0], p.p[1], p.p[2]}; }
// ---- h2_dockcam.cpp's
// where the engine has an instance now (docs\game\bases.md: Engine slot 40)
bool PlaceNow(const modelslot::Engine& e, int inst, Pose& out);
// where a hardpoint is now
bool PointNow(const modelslot::Engine& e, const roomship::Hardpoint& h, Pose& out);
// the room's walls as read so far, none before
const dockcam::Walls& WallsNow();
// the near plane our picture has (the camera's when taken, never deeper than dockcam.h kNearMost), and its lens
float OwnNear();
dockcam::Lens LensNow();
// ---- h2_dockcam_test.cpp's
void Say(float dt); // TEST ONLY: this frame's row of `path`, under the verb alone
} // namespace h2dockcam
