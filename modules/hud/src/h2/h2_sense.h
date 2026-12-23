// HUD 2's "entered sensor range" cue (lane sensecue; the design and its sources: ..\.flvibed\lane_scratch\sensecue\design.md).
// The ask (OW 9 Dec): "a notification or a side-chat line about a solar/ship/player/etc entering sensor range ... one of the
// game's own thresholds for 'nearby'", sensory information "in an impermanent way". DECIDED (OW 9 Dec 11:34, a card of four
// contenders in live frames): "If it's a passing notice we're talking about, how about a bracket and a bare list row?" - the
// cue is the list's one row, bare, at the list's home (h2_panels_list.cpp; the list hidden in calm) AND a hollow bracket at the
// object, or a chevron at the screen's edge off it (the element `sense`, h2_sense.cpp), passing together. Its name and range are
// said once: by the row, or with the list turned off at the object (ElementOut::rowSays). Always on in HUD 2 (the game hands the look in: FrameIn::sense).
// The RULE (SenseStep, pure; the caller keeps the carry): on the contact list's own beat (1.5 s, Freelancer.exe 0x5D7964) the set
// of objects inside the game's own "near" for their kind is compared with the last look; what joined it is an event:
// - a ship or loot: inside the scanner's range as the game reports it (CEScanner::GetRadarRange: the archetype's range less
//   the zone's interference; the stock scanner 2500 m) - the set the danger music and the list's ship rows use (design G1-G4);
// - a station, planet, gate, hole or lane ring: inside 14 000 m (the list's own "near" constant, 0x5D7968: G6), and inside the
//   scanner's range instead when that is under 2500 m (the game's own cut in interference: G7); an object the game calls
//   "Unknown" is never named (the host leaves its name empty: no cue);
// - another player: any range (the game lists players without one: G5).
// Calm only: in danger or a fight no cue is made and the one showing ends; what arrives then is taken as known. Nothing for
// `silence` s after a launch, a load, a jump or a lane's end (the set taken as known), and none while in a lane or a jump.
// Once per object (a ship while it lives; a solar again only after `retell` s outside). One cue at a time: a higher class
// replaces it; an equal or lower one merges into it (the same group: its count, else "+n") and renews its hold once, never
// past `cap` s; a cue that reached the cap is followed by `quiet` s of none.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_house.h"
#include "h2_model.h"

#include <cmath>
#include <string>
#include <vector>

namespace h2
{
// the classes, the game's Important filter first (design 1.3 rule 5): the higher wins
enum SenseClass : int
{
    kSClsLoot = 0,
    kSClsSolar,    // a known solar near
    kSClsShip,     // a ship of any attitude but hostile
    kSClsMet,      // a solar met for the first time (its "Unknown" lifted while near: the game's visit flip, G8)
    kSClsWaypoint, // the mission's object or the waypoint's
    kSClsHostile,
    kSClsPlayer,
};
// one object the host read this frame
struct SenseObj
{
    uint32_t id = 0;
    int kind = kSenseShip;  // SenseKind
    int attitude = -1;      // Attitude; -1 unread
    std::wstring name;      // as the list names it; "" unread or "Unknown": never told
    bool unknown = false;   // a solar the game calls Unknown now
    bool waypoint = false;  // the mission's object or the waypoint's
    float range = -1;       // its centre, m; < 0 unread
    uint32_t group = 0;     // a group's key (its arrivals in one beat merged into one count); 0: its own
    std::wstring groupName; // the group's name (its faction): a cue of several says it ("Liberty Navy x5")
    float x = NAN, y = NAN; // on the screen (shares); NaN: off it
    float ang = NAN;        // off the screen: its bearing, degrees clockwise from right
    float yaw = NAN, pitch = NAN; // round the own ship, degrees
};
struct SenseIn
{
    double t = 0;
    bool flying = false; // in space, the player's ship there
    bool travel = false; // in a trade lane or a jump: no cue, then the silence
    bool cruise = false; // (the host leaves loot out at speed)
    int situation = kSitCalm;
    float scan = 0;      // the scanner's range as the game reports it (m); 0 unread: no ship or loot cue (fails closed)
    std::vector<SenseObj> objs;
};
struct SenseRule
{
    float beat = 1.5f;       // the list's rebuild beat (0x5D7964)
    float silence = 3.0f;    // after an arrival: two beats
    float nearSolar = 14000; // the list's "near" (0x5D7968)
    float scanFull = 2500;   // the stock scanner: under it the solars cut to the scanner's range (G7)
    float retell = 30;       // a solar told again after this long outside (the list's name refresh, 0x5D3E40)
    float hold = 4.625f;     // the cue's life (the design's row: rise 0.125 + hold 4 + fade 0.5) ...
    float cap = 8;           // ... renewed once by a merge, never past this
    float quiet = 30;        // after a cue that reached the cap
};
struct SenseCue
{
    bool on = false;
    SenseObj subject;
    int cls = 0, count = 1, more = 0;
    double t0 = 0, renewed = 0, end = 0;
    bool merged = false;
    // its group's ships on the screen this frame (the subject and every one of its group: SenseObj::group), their extent in shares;
    // `inView` how many (under 2: the subject's own bracket)
    float gx0 = 0, gy0 = 0, gx1 = 0, gy1 = 0;
    int inView = 0;
};
// THE GROUP'S BRACKET (OW 1609 "a bracket and a bare list row"; the row names the group, "LIBERTY NAVY x8": the bracket frames what it
// names): the extent on the screen of the cue's subject and of every ship of its group there now
inline void SenseGroupBox(const std::vector<SenseObj>& objs, SenseCue& q)
{
    q.inView = 0;
    for (const SenseObj& o : objs)
    {
        if (!(o.id == q.subject.id || (q.subject.group && o.group == q.subject.group)) || !std::isfinite(o.x) || !std::isfinite(o.y))
            continue;
        if (!q.inView++)
            q.gx0 = q.gx1 = o.x, q.gy0 = q.gy1 = o.y;
        q.gx0 = std::fmin(q.gx0, o.x), q.gx1 = std::fmax(q.gx1, o.x), q.gy0 = std::fmin(q.gy0, o.y), q.gy1 = std::fmax(q.gy1, o.y);
    }
}
struct SenseSeen
{
    uint32_t id = 0;
    bool told = false, in = false, wasUnknown = false;
    double lastIn = -1e300, lastSeen = -1e300;
};
struct SenseCarry
{
    double t = -1e300, beat = -1e300, silentUntil = -1e300, quietUntil = -1e300;
    std::vector<SenseSeen> seen;
    SenseCue cue;
    const char* why = "no frame yet"; // (a literal: what the last beat found)
    int beats = 0, events = 0, cues = 0, merges = 0, swallowed = 0;
    size_t inSet = 0;
};

inline int SenseClassOf(const SenseObj& o, bool met)
{
    if (o.kind == kSensePlayer)
        return kSClsPlayer;
    if (o.kind == kSenseShip && o.attitude == kHostile)
        return kSClsHostile;
    if (o.waypoint)
        return kSClsWaypoint;
    if (o.kind == kSenseSolar)
        return met ? kSClsMet : kSClsSolar;
    if (o.kind == kSenseShip)
        return kSClsShip;
    return kSClsLoot;
}
// the game's "near" for a solar or for a ship or loot (above; m, a centre's distance; 0: none, the scanner unread); the threat
// sphere's far size end too (h2_sphere.cpp FarLength)
inline float SenseRange(bool solar, float scan, const SenseRule& k)
{
    if (solar)
        return scan > 0 && scan < k.scanFull ? scan : k.nearSolar;
    return scan > 0 ? scan : 0;
}
// inside the game's "near" for its kind (above)
inline bool SenseNear(const SenseObj& o, float scan, const SenseRule& k)
{
    if (o.kind == kSensePlayer)
        return true;
    return o.range >= 0 && o.range < SenseRange(o.kind == kSenseSolar, scan, k);
}

// One frame of the rule; the cue showing now in c.cue (on false: none)
inline void SenseStep(const SenseIn& in, const SenseRule& k, SenseCarry& c)
{
    const double t = in.t;
    if (!(t >= c.t)) // (a clock gone back, or not a number: no carry)
        c = SenseCarry();
    if (c.t < -1e299) // (the carry's first frame - a load, the look switched on: what is near is known)
        c.silentUntil = t + k.silence;
    c.t = t;
    const bool calm = SitPeace(in.situation);
    if (!in.flying || in.travel)
    {
        c.cue.on = false, c.silentUntil = t + k.silence, c.why = !in.flying ? "not flying" : "in a lane or a jump";
        if (!in.flying)
            c.seen.clear();
        return;
    }
    if (!calm && c.cue.on)
        c.cue.on = false; // (its subject is a list row now: no second telling)
    // the subject's place this frame (gone: the cue ends)
    if (c.cue.on)
    {
        bool found = false;
        for (const SenseObj& o : in.objs)
            if (o.id == c.cue.subject.id)
            {
                const std::wstring name = c.cue.subject.name, groupName = c.cue.subject.groupName;
                c.cue.subject = o, found = true;
                if (o.name.empty())
                    c.cue.subject.name = name;
                if (o.groupName.empty())
                    c.cue.subject.groupName = groupName;
            }
        if (!found)
            c.cue.on = false;
        else
            SenseGroupBox(in.objs, c.cue);
    }
    if (c.cue.on && t >= c.cue.end)
    {
        c.cue.on = false;
        if (c.cue.end >= c.cue.t0 + k.cap - 1e-6)
            c.quietUntil = c.cue.end + k.quiet;
    }
    if (t - c.beat < k.beat)
        return;
    c.beat = t, ++c.beats;
    const bool silent = t < c.silentUntil;
    // the set: each object in or out; the new ones of this beat
    std::vector<SenseObj> fresh;
    std::vector<int> freshCls;
    size_t inSet = 0;
    for (const SenseObj& o : in.objs)
    {
        if (!o.id)
            continue;
        SenseSeen* s = nullptr;
        for (SenseSeen& x : c.seen)
            if (x.id == o.id)
                s = &x;
        if (!s)
        {
            c.seen.push_back(SenseSeen()), s = &c.seen.back();
            s->id = o.id;
        }
        s->lastSeen = t;
        const bool near = SenseNear(o, in.scan, k);
        if (!near)
        {
            if (s->in && o.kind == kSenseSolar)
                s->lastIn = t;
            s->in = false;
            if (o.kind == kSenseSolar && s->told && t - s->lastIn > k.retell)
                s->told = false; // (a solar: once per approach)
            s->wasUnknown = s->wasUnknown || o.unknown;
            continue;
        }
        ++inSet;
        s->in = true, s->lastIn = t;
        if (o.unknown || o.name.empty())
        {
            s->wasUnknown = s->wasUnknown || o.unknown;
            continue; // (never named early; told when the game names it)
        }
        if (s->told)
            continue;
        s->told = true;
        if (silent || !calm)
        {
            ++c.swallowed;
            continue; // (taken as known)
        }
        fresh.push_back(o), freshCls.push_back(SenseClassOf(o, s->wasUnknown));
    }
    c.inSet = inSet;
    // objects gone a while: forgotten (a ship that left the system; its id may come back as another)
    for (size_t i = 0; i < c.seen.size();)
        if (t - c.seen[i].lastSeen > 60)
            c.seen.erase(c.seen.begin() + static_cast<long>(i));
        else
            ++i;
    if (silent)
    {
        c.why = "the arrival's silence";
        return;
    }
    if (!calm)
    {
        c.why = "not calm";
        return;
    }
    if (fresh.empty())
    {
        c.why = c.cue.on ? "a cue shows; nothing new" : "nothing new";
        return;
    }
    c.events += static_cast<int>(fresh.size());
    // the beat's top event (the highest class; of those the largest group - a convoy over a lone ship - then the nearest);
    // its group's count; the rest "+n"
    auto groupOf = [&](size_t i) {
        int n = 1;
        for (size_t j = 0; j < fresh.size(); ++j)
            n += j != i && fresh[i].group && fresh[j].group == fresh[i].group && freshCls[j] == freshCls[i];
        return n;
    };
    size_t top = 0;
    for (size_t i = 1; i < fresh.size(); ++i)
    {
        const int gi = groupOf(i), gt = groupOf(top);
        if (freshCls[i] > freshCls[top] || (freshCls[i] == freshCls[top] && (gi > gt || (gi == gt && fresh[i].range < fresh[top].range))))
            top = i;
    }
    int count = 1, more = 0;
    for (size_t i = 0; i < fresh.size(); ++i)
        if (i != top)
            (fresh[top].group && fresh[i].group == fresh[top].group ? count : more) += 1;
    if (c.cue.on && freshCls[top] <= c.cue.cls)
    {
        // merged: the same group counts, the rest "+n"; the hold renewed once, never past the cap
        if (c.cue.subject.group && fresh[top].group == c.cue.subject.group)
            c.cue.count += count, c.cue.more += more;
        else
            c.cue.more += count + more;
        if (!c.cue.merged)
            c.cue.merged = true, c.cue.renewed = t, c.cue.end = std::fmin(c.cue.t0 + k.cap, t + k.hold);
        ++c.merges;
        c.why = "merged into the cue";
        return;
    }
    if (!c.cue.on && t < c.quietUntil)
    {
        c.swallowed += static_cast<int>(fresh.size());
        c.why = "the quiet after a capped cue";
        return;
    }
    SenseCue q;
    q.on = true, q.subject = fresh[top], q.cls = freshCls[top], q.count = count, q.more = more;
    q.t0 = q.renewed = t, q.end = t + k.hold;
    SenseGroupBox(in.objs, q);
    c.cue = q, ++c.cues;
    c.why = "a new cue";
}
// "forget": the known set and the clocks emptied, as at a load - what is near now is taken as known after the silence, so
// an object that leaves and crosses in again tells again; never an event of its own
inline void SenseForget(SenseCarry& c) { c = SenseCarry(); }
// the cue into the model's facts (none: no cue)
inline void SenseFacts(const SenseCarry& c, double t, Sense& out)
{
    out = Sense();
    if (!c.cue.on)
    {
        out.id.SetNone();
        return;
    }
    const SenseObj& o = c.cue.subject;
    out.id.Set(o.id), out.kind.Set(o.kind), out.cls.Set(c.cue.cls);
    if (o.attitude >= 0)
        out.attitude.Set(o.attitude);
    if (c.cue.count > 1 && !o.groupName.empty())
        out.name.Set(o.groupName); // (a group: its faction's name, as the design's "LIBERTY NAVY x8")
    else if (!o.name.empty())
        out.name.Set(o.name);
    out.count.Set(c.cue.count), out.more.Set(c.cue.more);
    if (o.range >= 0)
        out.range.Set(o.range);
    if (std::isfinite(o.x) && std::isfinite(o.y))
        out.x.Set(o.x), out.y.Set(o.y);
    else
        out.x.SetNone(), out.y.SetNone();
    if (c.cue.count > 1 && c.cue.inView > 1) // (a group with two or more of it on the screen: the bracket round them)
        out.gx0.Set(c.cue.gx0), out.gy0.Set(c.cue.gy0), out.gx1.Set(c.cue.gx1), out.gy1.Set(c.cue.gy1);
    if (std::isfinite(o.ang))
        out.ang.Set(o.ang);
    else
        out.ang.SetNone();
    if (std::isfinite(o.yaw))
        out.yaw.Set(o.yaw), out.pitch.Set(std::isfinite(o.pitch) ? o.pitch : 0.0f);
    // (its age from its start: a merge renews its end, never its rise - a renewed age blinked the bracket out, clip k10 9 Dec)
    out.age.Set(static_cast<float>(t - c.cue.t0));
    out.left.Set(static_cast<float>(c.cue.end - t));
}

// The cue's look (the bracket's numbers; lengths in u, the panels' unit). The row and the bracket live the cue's life
// (SenseRule::hold, renewed once by a merge, never past the cap): the bracket rises in `rise` s and fades over the cue's last
// `out` s; the row goes with the cue's end, fading as any element that leaves (h2_frame.cpp Fade)
struct SenseLook
{
    float rise = 0.2f, out = 0.5f;
    float dHalf = 14, dArm = 0.45f, dLine = 1.6f; // the bracket's half size (u), a corner's arm (share), its line (u)
    float dPx = 20, dChev = 12;                   // its words (u); the edge chevron's half size (u: half the target arrow's 24)
};
// the bracket's light at the cue's age with `left` s of its life to go (its rise, then whole, then fading over the last `out`;
// 0 gone)
inline float SenseLight(float age, float left, float rise, float out)
{
    if (!(age >= 0) || !(left > 0))
        return 0;
    float f = rise > 0 && age < rise ? age / rise : 1;
    if (out > 0 && left < out)
        f = std::fmin(f, left / out);
    return f;
}
// a cue shows this frame: calm, its subject known, its life not over
bool CueLives(const Model& m);
// the living cue's row for the list, in the list's own row form (its name with its group's count); false: no cue lives. The
// model's contacts stay as they are: which of the two the list shows is the calm layer's (ElementOut::bare)
bool CueRow(const Model& m, Contact& row);
// what the list can show a row for (a click's or the pad's subject): the contact of that id, else the living cue's row, made in
// `cue` (its subject may be a station or loot, no contact of the list); null: neither
const Contact* ListRowOf(const Model& m, uint32_t id, Contact& cue);

// THE CALM LAYER: what calm flight hides, and the pointer's reveal.
// - Hidden in calm: the elements asleep (h2_elements.h FadeOf: their part not awake, Given::wake) stand where they stand at
//   no light; the contact list is hidden whole (decided 9 Dec "the target list is hidden in calm"; the maintainer 12 Dec 21:16
//   "Hide it all", "Hide in calm": a picked filter's rows and tabs too), but for a living cue's bare row (ElementOut::bare) at
//   the foot of its place: the list's one calm path (its FadeOf row wakes nothing: the bare row says something new, never asleep).
// - ITS PLACE IS KEPT (ElementOut::base; the maintainer, 17 Dec, OWNER_WORDS:1930: "Chat keeps its spot"): all through calm,
//   where the pointer can bring the list back (CalmReveals), what stands on it - the chat, the typing box - stands on its place
//   at the most rows this screen gives it (KindFns::most, by the list's own room search), whatever it holds and whether it
//   shows: so no contact that comes or goes and no hover moves the chat. Nothing else gives way to a list not shown. In a fight
//   they stand on the list as it is.
// - THE REVEAL (the maintainer 12 Dec 21:21, OWNER_WORDS:1902: "fade in HUD elements when we hover the mouse over where they
//   would be, and then fade them out if we move the mouse away"): with the keyboard and mouse, an element hidden in calm shows
//   while the pointer is over its placed outline (its circle or its box: the outline the others keep clear of; the list: the
//   box it would stand in and a line's room round it, with nothing listed too - its header and filters then, h2_frame.cpp
//   CalmOverOutline, h2_panels_list.cpp MeasureList) and goes
//   when it leaves, by the panels' one fade (h2_elements.h kFadeIn, kFadeOut; h2_frame.cpp Fade), no dwell. Only while the
//   mouse does not steer (21:32, OWNER_WORDS:1907: "Only if the player holds left mouse click or presses space to toggle
//   mouse flight ... I obviously mean the actions themselves"): the game's own mouse flight, Input::mouseFlightOn. The pad,
//   any device unknown, the pointer or the mouse flight unread: no reveal (fails closed).
// the reveal is there: calm, the keyboard and mouse the device (the mouse steering or not: what it hides keeps its place then too)
bool CalmReveals(const Model& m);
// the pointer's place (px) where the reveal acts this frame; false: it does not act (not there, the mouse steering, or the
// mouse flight or the pointer unread)
bool CalmPointer(const Model& m, float& x, float& y);
// the pointer's place (px) where it points at the HUD, in calm or a fight: the keyboard and mouse the device and the mouse not
// steering (Input::mouseFlightOn read false); false: the pad, a device unknown, the mouse steering or anything unread (fails
// closed). What it is over may show more (the list's tabs: the one under it names itself, h2_panels_list.cpp TabHovered)
bool FreePointer(const Model& m, float& x, float& y);
// the pointer over an outline (px; a circle: cx, cy, r, else the box x0..x1, y0..y1)
bool CalmOver(const Model& m, bool circle, float cx, float cy, float r, float x0, float y0, float x1, float y1);
// an element of kind `kind` (h2_elements.h ElementKind) the calm layer hides whole this frame (placed to know where it
// stands, then not shown unless CalmOver): the contact list in calm
bool CalmHides(const Model& m, int kind);
// ... but for the list woken by what crossed our weapons' range (h2_wake.h): shown then, its place kept as ever
bool CalmWakes(const Model& m);
} // namespace h2
