// HOW A PART THAT TAKES DAMAGE LOOKS: IT LOSES ITS SIGNAL (the maintainer, 11 Dec 00:36: "Signal loss", and for what stays "Red and
// crossed out"; the hit, the settling and the loss themselves: OW 1073, 1088, 1095, 1680): one rule by health and by event for
// every part of the flight HUD that stands for a part of the ship - today the weapons box's rows and the pad's droppers
// (h2_panels_weapons.cpp, h2_panels_pad.cpp).
//
// By its health it stands worn, hurt, failing, dying (DamageStage): lines of it are missing, a thin strip or two stand shifted, a
// failing one's every third line is weak, a dying one is nearly gone. By event: a hit tears it sideways in strips with red and
// blue copies beside it, and a bright bar scans it again from its inner end to its outer one; it stays restless for a second,
// then tears a little now and then, and rests after about ten. Its loss: it tears, is
// squeezed to one white line, and the line cools to the red line through its name, which comes up red and stays. Its health:
// a thin meter under its name (DamageGauge; the maintainer, 12 Dec: "A: thin meter under"), never a number.
//
// HOW IT IS DRAWN. Its picture - its marks, its words, its light - is cut once, with the chrome, into strips and columns
// (DamageTake), each a slot: at rest, restless, hit and lost they only stand elsewhere or dimmer, so nothing of it is sent again
// (h2_frame.h Slot::pose, Slot::light). Its numbers are none of it: live words of their own, whole at all times, and no strip
// reaches them (DamagePart::free0, free1).
//
// TO USE IT (a part of any shape; its strips lie as the screen's lines do)
//   1. DamageSet::Step for each part each frame, in the kind's measure (the same answer however often a frame asks).
//   2. with the chrome: a DamageHold, the part's own marks, pictures and words, then DamageTake (a lost one's only while
//      LossAge runs: its picture as it was); for a lost one another hold, its red name, DamageLeave and StrikeOut.
//   3. every frame: DamageStand, its DamageGauge, then the part's numbers, then DamageFlash. DamageSet::Key goes into the live
//      key: the same key, nothing is made or sent.
// REDUCED MOTION (Given::motion): 1 its new form fades in over DamageLook::fadeS; 2 it stands at once. No tear, no unrest.
// HOW STRONG the unrest is: one number at one place, h2_damage.cpp Unrest.
//
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lookfile.h"
#include "h2_paint.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
struct Ctx;
enum DamageStage : int
{
    kDamageNone = 0,
    kDamageWorn, // damaged at all
    kDamageHurt,
    kDamageFailing,
    kDamageDying, // nearly gone
    kDamageLost,  // destroyed
};
// The look, as data (modules\hud\data\looks\damage.tsv; the fields: h2_damage.cpp kSets). u: the panels' unit. The numbers of
// the mock-up he chose (c1_signal, 11 Dec) unless marked [P]
struct DamageLook
{
    std::string key, note;
    // ---- the stages: hurt, failing and dying under these shares of its health (worn: under kWornUnder)
    float hurt = 0.50f, failing = 0.25f, dying = 0.10f;
    // ---- at rest: its lines missing (worn, hurt) and how dark; a failing one's weak lines: one in so many u, how dark, a dying
    // one's; the first thin strip's shift at each stage and the second's (a share of it, the other way; none on a worn one), how
    // far a dying one's other strips stand off; its light at each stage
    int lines1 = 1, lines2 = 2;
    float missing = 0.88f, every = 3, weak = 0.70f, weaker = 0.85f;
    float shift1 = 2, shift2 = 3, shift3 = 5, shift4 = 8, second = 0.75f, adrift = 3;
    float light1 = 1, light2 = 0.96f, light3 = 0.88f, light4 = 0.45f;
    // its small letters kept readable: what stands at rest and restless goes from whole down to `least` of itself between
    // letters (their capitals) this high and this low (px) [P]
    float lettersFrom = 16, lettersTo = 8, least = 0.45f;
    // ---- what it is cut into: two thin strips (the two that shift at rest), so much of its letters' height each, their middles
    // so far in from the letters' heads and feet (a share of it too), and the three between and around them; columns along it
    // (the re-scan passes them one by one) [P]
    float thin = 0.125f, inset = 0.14f;
    int columns = 4;
    // ---- a hit: the least fall of its health in one frame that is one (a zone's slow wear is none); how long it shows, how far
    // its strips tear, how often a second they jump; its light and its colour copies until `copiesTo` of it, how far off, how
    // bright; the re-scan's bar from `scanFrom` of it on, its width, its light
    float hitLeast = 0.003f, hitS = 0.3f, tear = 20, rollHz = 20;
    float tornLight = 0.75f, copiesTo = 0.45f, copyOff = 5, copy = 0.42f, scanFrom = 0.25f, bar = 3, barLight = 0.9f;
    // ---- its unrest after a hit: how strong; it falls to a third every burstS and is over at `calm` of it; its two strips'
    // jitter, how far one of them jumps, how often a second anything does
    float strength = 1, burstS = 0.42f, calm = 0.08f, jitter = 7, jump = 10, jitterHz = 12;
    // ---- then a tear now and then, rarer until settleS ("settles after about 10 s", OW 29 Nov), and at rest from there on: at
    // most one in so many s (a hurt one twice, a failing one three times as many), how long, how far
    float settleS = 10, nowS = 1.6f, nowFor = 0.17f, now = 6;
    // ---- its loss (s from it): it tears, is squeezed to a line, the line stands white, then cools to the red one and its name
    // comes up; how far its strips tear; the line's thickness, how far it reaches past the name's ends (u)
    float tearS = 0.22f, squeezeS = 0.26f, whiteS = 0.14f, coolS = 0.38f, lossTear = 30, line = 2, over = 6;
    // ---- what stays: its name's light (dimmer than the line, so it reads through it [P]), a picture's, its count's
    float name = 0.72f, picture = 0.80f, count = 0.50f;
    float fadeS = 0.3f; // a reduced motion's fade
    // ---- its health: a thin meter under its name (the maintainer, 12 Dec: "A: thin meter under", OW 1810; he asked for
    // "Something tangible that doesn't replace the munition number"): `cells` cells across its name's room, `thick` u tall,
    // `off` u under its name's lowest ink (its descenders); in its family `fam`,
    // under `failing` in `low`. It takes no room and no number's place: a launcher's rounds stand always. Whole: none; lost:
    // none (red and crossed out says it). Drawn as its numbers are, whole at all times, in a slot of its own made again only
    // when its health moves a quarter cell [P]
    int cells = 10, fam = kFamHull, low = kFamRed;
    float thick = 4, off = 2;
};
// where a part's meter stands (px): its name's room x0 .. x1, its name's lowest ink, its row's top and the foot of the
// clear ground under its name it may take
struct DamageGaugeAt
{
    float x0 = 0, x1 = 0, foot = 0, top = 0, bottom = 0;
};
// a part's health as its meter (DamageLook: cells .. reach) in ONE slot, every frame for every part that may show one
// (health outside 0 .. kDamageWhole: an empty slot, so the slots after it keep theirs); `id` its own number (the part's)
void DamageGauge(Ctx& c, const DamageLook& k, const DamageGaugeAt& at, float health, uint32_t id);
bool ReadLook(const std::string& text, const std::string& key, DamageLook& out, std::string& why, Drafts drafts = Drafts::Refused);
uint64_t DamageLookKey(const DamageLook& k);

constexpr float kDamageWhole = 0.995f; // a part at this share of its health or over is whole
// ... and under this share it stands worn, its lines missing (DamageStageOf); between the two it stands as whole, so a
// scratch - a radiation zone's slow wear, 0.002 in 7 s (docs\game\ships_equipment.md) - shows nothing (the maintainer, 21 Dec
// 2026: "Only on real wear"). The game's own first band: its inventory's damage bar is green at 70 % and over, yellow under it,
// red under 30 (NN_Inventory::FillItemRow 0x47C740)
constexpr float kWornUnder = 0.70f;
int DamageStageOf(const DamageLook& k, float health);

// a part's life: what befell it and when (the model's clock)
struct DamageLife
{
    uint32_t id = 0;
    float health = 1, was = 0; // `was`: its last over 0, once it is lost (0: never seen so)
    float before = 1;          // its health before its last hit
    bool lost = false;
    double seen = -1e9;   // last stepped with a health over 0
    double hitAt = -1e9;  // its last hit
    double lostAt = -1e9; // destroyed while it was watched (a part first seen destroyed: no show)
};
struct DamageSet
{
    std::vector<DamageLife> parts;
    // `health` 0: destroyed. A part first met is as it stands: no hit, no loss (a new size, the HUD back after a while)
    void Step(const DamageLook& k, uint32_t id, float health, double t);
    const DamageLife* Find(uint32_t id) const;
    bool Losing(const DamageLook& k, double t, int motion) const; // a loss runs
    uint64_t Key(const DamageLook& k, double t, int motion) const; // all that moves on them now: the same while nothing does
    const DamageLife* Last(const std::vector<uint32_t>& ids) const; // of several on one row: the one something befell last
};
// seconds into its loss's show (below 0: none runs)
float LossAge(const DamageLook& k, const DamageLife& l, double t, int motion);

// Where a part is, px on the screen
struct DamagePart
{
    uint32_t id = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // its whole place: the bar scans it from its inner end to its outer one
    float name = 0;                       // where its name or picture starts (its key and its group before it: no colour copy of them)
    float free0 = 0, free1 = 0;           // how far its strips may reach: its panel's inset, its first number
    float letter = 0;                     // its capitals' height
    bool bare = false;                    // no panel behind it: a picture on free ground. Its lines follow the picture's own shape
};
// What stands on a part, as it was painted once
struct DamagePicture
{
    std::vector<Lists> cells;  // strip by strip, each its columns
    std::vector<float> column; // each column's middle (px)
    std::vector<V> under;      // the dark round its letters, whole (none: a bare part's is in its cells)
    std::vector<V> ink;        // its letters and its picture, uncut: what its lines and its colour copies are made of
    std::vector<std::pair<float, float>> runs; // where along it anything stands: its lines' stretches
    float x0 = 0, x1 = 0, mid = 0; // and from where to where; the height it is squeezed to
    uint64_t key = 0;
    Lists left;                // a lost one's name or picture, red
    uint64_t leftKey = 0;
    P a, b;                    // the line through it, from, to
};
struct DamageHold // from here on the painter's kept lists are the part's
{
    size_t from[kLayers];
    explicit DamageHold(const Painter& p);
};
// all that was painted since `hold`, out of the painter's lists and cut into `into` (`lost`: its light and dim go as well)
void DamageTake(Painter& p, const DamageHold& hold, const DamageLook& k, const DamagePart& part, bool lost, DamagePicture& into);
// the same, whole: a lost one's name, or its picture turned red (`picture`); the line through it from a to b
void DamageLeave(Painter& p, const DamageHold& hold, const DamageLook& k, bool picture, DamagePicture& into);
void StrikeOut(Painter& p, const DamageLook& k, P a, P b, DamagePicture& into);
// every frame: the part as it stands now (`life` null: at rest, or lost for good), under its numbers; then, after them, what
// only a hit or a loss shows: its colour copies, the bar, the white line (a panel that answers a loss asks DamageSet::Losing
// and DamageLife::lostAt: nothing of that is drawn here)
void DamageStand(Ctx& c, const DamageLook& k, const DamagePart& part, const DamageLife* life, const DamagePicture& pic);
void DamageFlash(Ctx& c, const DamageLook& k, const DamagePart& part, const DamageLife* life, const DamagePicture& pic);
} // namespace h2
