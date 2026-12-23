// HUD 2's threat sphere (the element `sphere`, h2_elements.cpp; MeasureSphere, KeysSphere, PaintSphere in h2_kinds.h): every
// threat to the own ship in its place round it, every shot it fires flying from it to us, and the one ring the warnings with a
// side light - a missile homing, the side a hit came from, the ship on the tail (docs\design\hud2_reticle.md rows 63-82, 113,
// 114; OW 932, 1037, 1054, 1162, 1163, 1230, 1478; its design since 10 Dec 20:39: "A: real shots"). It reads the fight's facts
// alone (Model::threats, h2_threats.h); which is a threat, and what it does, is threat_rules.h's answer.
//
// Where: third person, round the own ship with no surface of its own (OW 1054), each mark on the side its threat truly is, seen
// as the camera sees the ship but from higher up (lift): the usual camera looks so flat along the ship that what is ahead and what
// is behind fell on one low band; two faint hoops on the ship's own level, at the shell and inside it, are its frame (OW 1756,
// 1850). The cockpit, or a ship too large on the screen: the small globe over the arch's crown.
// Nothing of it lies over a panel or the arch's numbers (OW 1659): its whole circle stands clear of them, off the ship itself
// where that flies behind one, and a mark that would meet one slides in along its own way until it clears it.
// A threat's mark is the threat itself as it lies (h2_threatmark.h: the one place that draws one), on a stalk to its own ring on
// the ship's level (broken: hostile): its size and light say how urgent it is against the most urgent, its size how near it is; a white line ahead of its nose, it aims at us; a ring
// round it, we are in its gun reach; a white bracket, it is the player's target; white, it launched; red, its hit landed. Who is
// marked: every ship that threatens; a station from its first deed until it has been quiet a while, so no shot starts from nothing.
// The shots and the missiles: h2_spherefire.h. Colours: the threats' orange (h2_house.h SitEnds), the alarm red for hits and the
// ring's warnings alone.
#pragma once
#include "h2_lookfile.h"

#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
// The look, as data (modules\hud\data\looks\sphere.tsv; h2_lookfile.h; the fields: h2_sphere.cpp kSets). x H: a share of the
// screen's height; u: a mark's unit, MarkU. Approved (hud2_reticle.md row 114; OW 10 Dec 20:39) unless marked [P]
struct SphereLook
{
    std::string key, note;
    // ---- the place (x H): the shell off the ship's box; the gap from every panel and from the arch's plate (its room over the
    // crown, always kept: Size::over) to the ring's and the globe's foot; the globe's radius
    // (0.12, the approved one's 0.08: the maintainer, 10 Dec, of the cockpit: "a somewhat bigger threat sphere with more space
    // for its information to breath"; its marks keep their size)
    float shellGap = 0.020f, stageGap = 0.014f, globeR = 0.120f;
    // the shell round the ship [P] (the approved one fits its hull: core\game\shipshape.h, no reader in the game yet): the
    // game's physical sphere reaches twice as far as the hull it holds (SaveG004's ship, 394 px against about 200), so half of
    // it; its least half width (x H: the smallest ship's fitted shell); its height, of its half width
    float hullK = 0.50f, shellLeast = 0.10f, flat = 0.55f;
    float bigR = 0.24f, bigHold = 0.03f; // a shell wider than this (x H): the globe; back under it by the hold
    // it is seen from this much higher than the camera stands over the ship (degrees; less the steeper that looks down or up: none
    // straight from above or below) [P]
    float lift = 35;
    float depth = 0.15f; // the near side drawn larger and further out, as a thing in the room: 1 / the eye's distance (of the shell's half width)
    float depthG = 0.15f; // ... the cockpit's globe's
    // in third person each threat seen along its own line of sight from that eye (the side it would turn to it: OW 1756), not all
    // from one far eye (off here: sphere.tsv)
    bool eyeEach = false;
    // the globe's dark disc (its radius of the globe's), outline, equator; their widths (the HUD's u; a red line on the ring never under rimPx)
    float bedA = 0.45f, bedR = 1.12f, ringA = 0.70f, equatorA = 0.40f, ringW = 1.5f, equatorW = 1.0f, rimPx = 2;
    // the cues' unit, of the HUD's (so they follow the screen and the HUD size as the panels do): the approved marks'
    // own, a 1080th of the height, at 1080 (1.0 of 1.32 px); the globe's a step smaller
    float markU = 0.76f, globeMarkU = 0.80f;
    // ---- how urgent a threat is (0 .. 1): it only stands near; the player is its target (and more the nearer); it fires; it has
    // a missile in the air; it hits: 1. Near: full at nearLeast, none at the scanner's range (unread: SenseRule::scanFull). Ahead, before the
    // player's eyes (within these degrees): x seen
    float nearUrg = 0.10f, aims = 0.20f, aimsNear = 0.25f, fires = 0.70f, firesNear = 0.10f, launched = 0.85f;
    float nearLeast = 300, seen = 0.60f, seenYaw = 30, seenPitch = 22;
    // its loudness: against the most urgent's (never under floorU), the marks' sum held to the budget by contrast, the least a
    // mark keeps; the seconds it rises and falls in
    float budget = 2.5f, least = 0.10f, floorU = 0.50f, rise = 0.12f, fall = 0.80f;
    // ---- a threat's length: base x (its radius / 12 m) ^ 0.30, between least and most (x H; least px), x (sizeL0 + sizeL1 L); the
    // globe's; its light at the least loudness (1 at the loudest), x back on the far side; a station's mark stays this long after
    // its last deed (s)
    float modelBase = 0.042f, modelLeast = 0.034f, modelMost = 0.075f, modelPx = 20;
    float modelBaseG = 0.030f, modelMostG = 0.055f, modelPxG = 18, sizeL0 = 0.75f, sizeL1 = 0.50f;
    float modelA = 0.80f, back = 0.75f, quiet = 4;
    // ... x how much larger the near side draws things (SphereAt::Near) to this power, never over nearMost (here: its square root,
    // uncapped; sphere.tsv's: the stage's true perspective); the globe's: its square root
    float nearPow = 0.5f, nearMost = 4;
    // ... and by its distance off its surface (m; OW 1849; OW 1895 "shrink to almost nothing when they're at the very edge of
    // contact range"): whole within sizeNear, sizeEdge px at the game's contact range for it (h2_sense.h SenseRange: a ship's the
    // scanner's), between them along the doublings' share to the power sizeBend (1: the same ratio each doubling; over 1 the near
    // ones keep more, the fall steepest at the edge); one no longer than sizeEdge stays as it is. Off here: sphere.tsv's numbers
    float sizeNear = 0, sizeEdge = 0, sizeBend = 1;
    // its live picture (h2_threatmark.h) asked so many times its length at rest: the picture holds the ship whole however it turns,
    // so the ship as seen is shorter in it than the baked model in its own
    float liveFill = 1.55f;
    float aimDeg = 8, tick = 0.5f; // its nose within this of us: a line ahead of it, of its length (0 none)
    float reachA = 0.16f;          // the light of the ring round one in whose gun reach we are
    float stalkA0 = 0.45f, stalkA1 = 0.35f, foot = 4, footPx = 3; // its stalk's light by L; its foot's half width (u, px)
    // ---- the hoops (the stage he approved 11 Dec 01:41, OW 1756 "Yes, all of it"; OW 1850): in third person, round the ship on its
    // own level, the shell's ring and one inside it at levelIn of it, in ice: their light, their width (u); under each threat, on that
    // level round its stalk's foot, its own ring, footRing of its length across its half (never under the foot's half width),
    // broken into footDash dashes for a hostile (0: whole), whole for any other, footW wide (u; the globe's foot tick too); it and the stalk shrink with the
    // mark by the size by distance (OW 1915). Off here (no light): sphere.tsv's
    float levelA = 0, levelIn = 0.5f, levelInA = 0, levelW = 1.0f, footRing = 0.30f, footW = 1.8f;
    float levelStep = 1; // the level rings painted again each this many degrees of the eye's pitch (deg; the pose stretches between)
    int footDash = 4;
    // how long a hit counts as urgent; how long it stands red, its launch white (one just come: h2_newcomer.h); how fast it steps
    // aside (s)
    float hitHold = 1.5f, flashS = 0.30f, launchS = 0.45f, moveS = 0.12f;
    // ---- the ring's warnings [P]: an arc's degrees and width (u) - a missile's, a hit's, the tail's - and how far one on
    // a ring seen aslant is turned by its pose, either way, before it is painted again; a hit's light: full, then gone; hits within hitSame degrees are one side's
    float arcSpan = 50, arcW = 2.2f, arcCore = 0.9f, arcHold = 6, hitW = 4, hitWPx = 3, tailSpan = 24, tailW = 3.5f;
    float hitS = 0.43f, hitFull = 0.08f, hitSame = 15;
    // ---- the shots (h2_spherefire.h): how many bolts at once, of one ship; where they land (of the shell); how bright one is that
    // passes near, that goes wide (1 one that lands); how far past us one is followed (of the shell)
    int shotCap = 32, shotCapGlobe = 20, shotOwner = 4;
    float hullLine = 0.22f, hullLineGlobe = 0.50f, nearA = 0.35f, wideA = 0.22f, pastOut = 0.50f;
    // a bolt: its length (and more of it by its speed, a km/s), its width (and more by its damage, full at `heavy` points)
    float boltL0 = 0.018f, boltL1 = 0.020f, boltPx = 10, boltW0 = 0.004f, boltW1 = 0.008f, boltWPx = 2, heavy = 22;
    float sparkH = 0.014f, sparkS = 0.16f; // what lands: its star, the seconds it stands
    // a missile (x H: OW 1162 "3.4% of height"; the globe's of it), it starts this far out (of the shell)
    float headH = 0.034f, headGlobe = 0.80f, headOut = 1.12f;
    // the missiles' flash: its beat (of the time left, s), the light between beats, how fast it falls (of the beat); the ring off it
    // (how far, of its mark; of the beat); steady from
    float pingK = 0.30f, pingLeast = 1 / 6.0f, pingMost = 1.20f, pingLow = 0.35f, pingDecay = 0.30f, pingRing = 2.2f, pingRingS = 0.6f, pingNow = 1.13f;
    // ---- THE SCOPE IN THE CONTACT LIST'S PANEL (OW 1163 "a larger, more spacious ... version that would befit an entire panel";
    // the maintainer, OW 2518: "tack on the scope above the target list, and integrate them"; the default, OW 2536): the globe in
    // the list's panel, its upper part - one frame, the list's own (h2_panels_list.cpp asks ScopeHigh below for the height it
    // keeps over its rows, in its column's budget too). It extends while a threat is in range and retracts when none is (OW 2535);
    // while it stands the list stands at its cap's height and its widest, so the globe never moves. Its size is the HUD size's,
    // as every panel's (ScopeK), and never larger than the approved one. No look row says where it stands: the player's choice does (SphereWorn)
    float scopeR = 0.07f; // the globe's radius its room is made for (x H at the Normal size); the marks' sizes follow it (of
                          // globeR's). The globe drawn fills that room (h2_sphere.cpp ScopeRoomOf)
    // (worn, not look rows: SphereWorn sets them) in the list's panel, and the HUD size's scale on it (the panels' unit over theirs
    // at the Normal size: 1 at Normal)
    bool scope = false;
    float scopeK = 1;
    // ---- CLOSING AND LEAVING (OW 932 "Is an enemy getting closer to me? Getting away from me?", OW 955 "Build both readers";
    // approved with its three fixes, OW 2519 "Right, fix the three", OW 2531; ON, OW 2118; decided.tsv sphere.rate): 1: chevrons outside a threat's mark, on its
    // line to the own ship - filled arrowheads pointing in and marching in while it closes, open chevrons pointing out and
    // marching out, dimmer, while it leaves, none while it holds its range. Its range rate: the game's own read by contact (Contact::closing, m/s, positive closing), else the
    // threat's way against ours along its line (ThreatBody::pos, vel); neither read: none. Shown from rateLeast (m/s:
    // threat_rules.h kLeastClosing's 30, under which the game takes a closing speed to say nothing), kept down to rateOff; two
    // chevrons from rateFast; a chevron's half height (of the mark's length, px at least), their light closing and leaving,
    // the seconds one marches its step in
    int rate = 1;
    float rateLeast = 30, rateOff = 20, rateFast = 120;
    float rateH = 0.26f, ratePx = 7, rateIn = 1.0f, rateOut = 0.75f, rateS = 0.55f;
    // (the maintainer's "fix the three", OW 2519) a mark shorter than rateTickUnder (px at 1080) gets one thin pointed tick
    // rateTick px high in the arrowhead's place (never larger than the ship); of two marks whose reads would mix only the more
    // urgent shows its read; closing is white-hot (rateHot of white in the threat's orange), leaving the house's ice white, and
    // the stalk and the foot's tick keep rateStalk of their light while a read shows
    float rateTickUnder = 12, rateTick = 4, rateHot = 0.7f, rateStalk = 0.4f;
};
// the look `key` (empty: the first, the one worn) of its file's text (sphere.tsv; h2_lookfile.h); false (and why, with the line)
// on anything it does not read. Its rows: `set key name value`
bool ReadLook(const std::string& text, const std::string& key, SphereLook& out, std::string& why, Drafts drafts = Drafts::Refused);
uint64_t SphereLookKey(const SphereLook& k);
// THE SCOPE IN THE CONTACT LIST'S PANEL (SphereLook::scope): the height it takes over the list's rows (px; `k` null or the sphere
// round the ship: 0): the globe with its marks' room and the panel's inset. The one answer of the list's measure and of the
// sphere's place
// (`whenever`: the form is the one worn, a threat in range or not - what the list's column keeps for it; else what it takes this
// frame: the scope extends when a threat comes in range and retracts when none is, OW 2535, by the panels' one glide, h2_grow.h)
struct Model;
float ScopeHigh(const SphereLook* k, const Model& m, float H, bool whenever = false);
// a threat in range this frame, of the model alone (so the list and the sphere find the one answer): a threat's body that is
// here - a ship, or whatever fires or hits -, a shot in the air, a ship on the tail
bool ThreatsInRange(const Model& m);
// THE LOOK AS WORN this frame: the look's own, with the player's choice of the sphere's place over it - the HUD parts' one row
// (hudparts.h "orb"; the maintainer, OW 2536: "let's keep the scope default instead of the threat sphere that surrounds the
// ship"): ABOVE TARGETS, the default, is the scope in the contact list's panel (`scope`, at the HUD size's scale: ScopeK);
// AROUND SHIP ("orb:ship", Given::partsSecond) round the ship, the globe over the arch's crown with no ship to stand round
SphereLook SphereWorn(const SphereLook& k, const Model& m);
// the HUD size's scale on the scope: the panels' unit (h2_elements.h LiftU, as the frame's) over the panels' unit at the Normal
// size, so at Normal it is the approved scope (OW 2544); never larger than that: the panel it stands in is no wider at Large (its row's
// cap), and the rows under it, whose letters grow, need the height. 1 with no screen read
float ScopeK(const Model& m);

// a direction in the own ship's frame: x right, y up, z ahead; as an eye sees it: x right, y down, z toward the eye
struct V3
{
    float x = 0, y = 0, z = 0;
};
V3 ShipDir(float yaw, float pitch); // from a yaw (clockwise from ahead) and a pitch (up), degrees
// How an eye sees the ship: where the eye is in the ship's frame, and how far the ship's up leans on its screen (clockwise)
struct Eye
{
    float yaw = 180, pitch = 25, roll = 0; // (the globe's: behind the ship, 25 degrees above it)
};
V3 SeenBy(const Eye& e, const V3& v);
// Eye::roll from the screen's right and up in the ship's frame (the game's adapter: the camera's axes)
float EyeRoll(float yaw, float pitch, const V3& right, const V3& up);

// The sphere's in-world list (OW 1894 "Yes, hull hides it": the own ship's hull hides the far half of its hoops; h2_game.cpp
// WorldPass, on the world pass's return in the chase camera, before the frame is built): its place solved NOW from `a` (this
// frame's camera) into the element's state - the frame's measure takes it, one solve a frame - and the hoops the last frame
// painted posed there, each vertex's z the world's depth of the shell's point it stands for (`v`). False, and why: nothing for
// the world (the frame draws them as ever). Where it solved the place (third person, the hook and the world's depth there; else the
// frame solves its own, nothing late) that is ONE FRAME LATE in what it keeps clear of: the panels and the arch of the frame
// before (its camera is this frame's; its unit and screen the frame before's, the frame solving again when they changed); a
// refusal after the solve leaves the place to the frame all the same (the hoops' slots, too, are the frame before's, posed for
// this frame's camera)
struct WorldView
{
    float depth = 0, sx = 0; // the ship's middle along the camera's view (m); the camera's x scale (px a m at 1 m)
    V3 view;                 // the camera's view axis in the ship's frame (either sign: turned away from the camera's place here)
    float p10 = 0, p14 = 0;  // the world's projection: a depth z (m) lies at p10 + p14 / z in the depth buffer
    float opacity = 1;       // the frame's own alpha (h2_frame.h Frame::Opacity): the hoops are no draw of its plan
    float shift = 0;         // (out) how far the sphere's middle stands from the ship's box's, px (moved clear of the arch / a panel)
};
struct ElementOut;
struct Aim;
struct V;
bool SphereWorld(ElementOut& e, const SphereLook& k, const Aim& a, WorldView& v, uint32_t frameNo, std::vector<V>& out, const char*& why);
bool HoopsPainted(const ElementOut& e); // its last frame painted hoops (third person), whoever draws them
// the sphere's element `e` stands in the contact list's panel this frame (the scope, open), and its room there (px: left, top,
// right, foot), if asked
bool ScopeStands(const ElementOut& e, float* room = nullptr);
} // namespace h2
