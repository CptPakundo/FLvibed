// HUD 2's facts for the top left and the edges (plan_050 unit 10; lane_scratch\unit10): the Neural Net panel's lines, the
// danger warnings with their answer, the flight notice and the short notices, the context prompts (and the pad prompt bar
// folded into them, unit 4 card 7, OW 1287), the own ship's tag and the tooltip. Facts only, as h2_model.h:
// no word shaped for a panel, no place. Included ONLY by h2_model.h (between its own structs and Given): Fact, Binding and
// fields.h are its; this file opens no namespace of its own beyond h2's.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once

#include <string>
#include <vector>

namespace h2
{
// what a warning or a short notice is about (the game's own events: hud2_data.cpp's danger rules feed them in the game).
// The dangers (OW 1232 19a "Keep, with the answer") are warnings; the short notices (19c: CARGO HOLD FULL, TRACTOR FAILURE,
// LOCKED BY THE MISSION, RADIATION - "Keep, with flight notice") stand with the flight notice; CRUISE DISRUPTED left the
// short notices (19c) for a warning (OW 1234) at its gauge, the arch's slot (h2_gauge.h)
enum EdgeAlert : int
{
    kAlertShield = 0, // SHIELD FAILING (its answer: a battery)
    kAlertHull,       // HULL CRITICAL (nanobots)
    kAlertMissile,    // MISSILE INCOMING (a countermeasure)
    kAlertDisrupted,  // CRUISE DISRUPTED (recharge the cruise)
    kAlertHoldFull,   // CARGO HOLD FULL
    kAlertTractor,    // TRACTOR FAILURE (its reason in the game's words: ShortNote::detail)
    kAlertLocked,     // LOCKED BY THE MISSION
    kAlertRadiation,  // RADIATION
    kAlertInvite,     // GROUP INVITATION (who asks: ShortNote::detail; they stand as long as the request does)
    kAlertTrade,      // TRADE REQUEST
    kAlerts
};
inline bool IsWarning(int kind) { return kind >= kAlertShield && kind <= kAlertDisrupted; }

// the Neural Net's spoken line in its panel (the maintainer, 12 Dec 18:27: "In the Neural Net panel", under the place name,
// one at a time): the subtitles' line as they post it (core\ui\talk.h Said; which lines and when are theirs). none: no line
struct NnSaid
{
    Fact<std::wstring> text;
    Fact<int> severity; // 0 info, 1 warning, 2 danger
    Fact<float> age;    // seconds since it entered (the frame's clock)
    Fact<float> live;   // seconds it is live; then it fades
};
// one of the Neural Net's windows as the game's own button for it: the panel's for the player at the mouse
struct NnWindow
{
    Fact<int> tab;           // its place in the game's order (core\game\nntabs.h kTabs): what a press names
    Fact<std::wstring> word; // its short name (h2_buttonnames.h)
    Binding key;             // the key really bound (none: the mouse alone)
    Fact<std::string> icon;  // its picture's file, as Maneuver::icon
};
constexpr int kNnWindows = 5; // LOG .. INFO, in multiplayer too (the maintainer, 17 Dec: "the five icons"): its chat and group have their keys
// the Neural Net panel (OW 1232 18a "Keep, top left"; 18b "By context, as today": the old nav block's lines, hud2_parts.cpp
// DrawNav; 18c "Keep, HoloHUD chip" with the news dot). none: the line has nothing to say now
struct NeuralNet
{
    std::vector<NnWindow> windows;        // read while the keyboard and mouse fly: in the chip's place
    Fact<int> hover;                      // the tab of the one under the pointer (none: no one)
    Binding key;                          // the Neural Net's button (the chip: a controller's way to them all)
    Fact<bool> news;                      // the game's own flash state: the dot beside the chip
    Fact<std::wstring> objective;         // the mission's headline as the game gives it
    Fact<float> protect;                  // the protected ship's hull (0..1); shown with its name: h2_edges.h ProtectShown
    Fact<std::wstring> protectName;       // ... its name as the game shows it
    Fact<uint32_t> protectArch;           // ... and its archetype's id: what its bar wears (h2_barlook.h)
    Fact<std::wstring> maneuver, dest;    // the game's maneuver chip: its word and its object
    Fact<float> progress;                 // its progress 0..1
    Fact<std::wstring> eta;               // its time left as words ("0:48", "9 RINGS - 0:48", QUEUED: core\game\eta.h)
    Fact<std::wstring> view, flies;       // in turret view: its word and who flies meanwhile (OW 1971)
    Fact<std::wstring> place;             // an arrival / a zone edge (the game's line, a few seconds)
    Fact<std::wstring> where;             // the standing system and zone
    Fact<std::wstring> event;             // the dock / lane / jump answer
    Fact<std::wstring> time;              // the mission's time (its word and figures)
    Fact<std::wstring> info;              // the contextual line (tractor, formation)
    Fact<int> infoTractor;                // ... its characters up to TRACTOR ACTIVE's last (none: not in it): EdgeState::tractorRow
    Fact<bool> radiation;                 // the zone damages the ship (the game's RadiationAlert)
    Fact<bool> lag;                       // the game's LagAlert (multiplayer)
    Fact<bool> request;                   // another player asks for something (multiplayer): the game lights its GROUP button
    NnSaid said;                          // the Neural Net's spoken line
};
// a danger warning (newest first)
struct Warning
{
    Fact<int> kind;    // EdgeAlert (a warning's)
    Binding answer;    // the button that answers it (none: no answer fitted)
    Fact<bool> out;    // its answer used up or not fitted (the card says so instead of the button)
    Fact<float> left;  // seconds it still holds
};
// a short notice (newest first)
struct ShortNote
{
    Fact<int> kind;              // EdgeAlert (a short notice's)
    Fact<std::wstring> detail;   // the game's own words for it (the tractor's reason), none: no words of the game's
    Fact<float> left;
    Binding key;                 // what opens the window that answers it (none: no button, or nothing to answer)
    int wordRgb = 0, detailRgb = 0; // its words and the game's in colours of their own (0xRRGGBB: the group's, a player's), 0 the look's
    Fact<std::string> icon;      // its picture's file (as ModWarning's); none: its words alone
};
// a line of loot the flight notice holds (hud2_notice.h Item)
struct Loot
{
    Fact<std::wstring> name;
    Fact<int> count;
    Fact<bool> full; // the take brought the ship to its limit for it
};
// the flight notice (OW 1232 20a "Keep, payouts and loot"): none while no notice stands
struct Notice
{
    Fact<int> gain;          // credits paid in while it shows
    Fact<int> cash;          // the balance after it
    std::vector<Loot> loot;
    Fact<int> more;          // the kinds past its lines ("+n MORE")
    Fact<float> alpha;       // its fade 0..1
};
// a context prompt (OW 1232 22a "Keep, by context"): its button in the real button's shape and the action in the player's words
struct Prompt
{
    Binding key;
    Fact<std::wstring> word;
    Fact<int> lane; // its kind (OW 2215 "Split by kind"): 0 movement (right of the target list), 1 use (left of the weapons);
                    // not known: the use lane's, the one slot there was
};
// the own ship's name and class (OW 1232 21b "IF I chose to keep it"; its picture: FrameIn::pictures id 5)
struct OwnTag
{
    Fact<std::wstring> name, cls;
};
// the tooltip (unit 4 card 6: right of the cursor): the game's own hover help (h2_reads.h HelpUnder), or a maneuver button's
struct Tooltip
{
    Fact<std::wstring> text;
    Fact<float> x, y; // where it points (shares of the screen)
};
// a line of who is talking (core\ui\talk.h: the subtitles' lines in flight, the one-speaker rule S10): a side-chat message
// (the room between the Neural Net panel and the contact list is the side chat's, OW 9 Dec 06:15) or the top slot's one
// spoken line. Facts as the game gives them; the drawing (short name, mark, colour, live / heard / gone) is the kind's
// (h2_edges.cpp). A bench file's lines with `who` and `text` alone draw as live chatter from no known speaker
struct ChatLine
{
    Fact<std::wstring> who, text;
    Fact<uint32_t> id;           // the speaker's object (a ship on the contact list: its row's short name and mark)
    Fact<std::wstring> faction;  // its faction's short name
    Fact<int> rel;               // talk::Rel (0 neutral, 1 friendly, 2 hostile, 3 the player, 4 another player)
    Fact<uint32_t> rgb;          // the character's own colour (0xRRGGBB: the subtitles' today)
    Fact<int> cls;               // talk::Class (0 story, 1 spoken to the player, 2 chatter, 3 typed)
    Fact<float> age;             // seconds since it entered (the frame's clock)
    Fact<float> live;            // seconds it is live (its voice and the reading tail); then heard
    Fact<bool> portrait;         // the game opens its comm window for it
    Fact<bool> own;              // `rgb` is the character's identifying colour (talk::Line::own): kept by N2
    Fact<bool> past;             // said to its end at the top: in the side chat's history alone (talk::Line::past)
    Fact<std::wstring> starts;   // when each of its words is said (ms, commas between; talk::Starts): the spoken line's pages turn on it
    Fact<uint32_t> ink;          // its words' colour, a typed line's channel's (talk::Line::ink); none: the look's white
};
// what the player types (the game's own chat line while it is open: its text and caret are the game's); the pad's letter block
// beside it (core\ui\typeblock.h: shares of the screen; none on the keyboard)
struct Typing
{
    Fact<bool> open;
    Fact<std::wstring> to;   // who receives it, as the game names it (multiplayer; none in single player)
    Fact<std::wstring> text;
    Fact<int> caret;         // the letters before the caret
    Fact<float> x0, y0, x1, y1;
    Binding send, close;     // the keys that send it and close it (none: no hint; the letter block has its own)
};
// the lasting states the warnings stand for, each at its gauge (his card of 9 Dec 11:29, "At each gauge";
// lane_scratch\gaugewarn\design.md): the shield failing or down, the hull critical, a missile homing, the cruise disrupted,
// the zone's radiation. Each its time held: none, it does not hold now; unknown, its facts were not read. Read from the own
// ship's facts, the shots' (h2_threats.h MissileHoming) and the zone's by h2_gauge.h GaugeFill (the game's adapter), or handed in (the bench)
enum GaugeKind : int
{
    kGaugeShield = 0,
    kGaugeHull,
    kGaugeMissile,
    kGaugeDisrupted,
    kGaugeRadiation,
    kGaugeKinds
};
struct GaugeState
{
    Fact<float> since; // seconds it has held
};
// a warning another mod declares with no gauge of its own (design.md section 6): its name, how long it has held, the button
// that answers it (none: no answer), its own picture's file. In the game: an alert a mod put beside the game's own (core\game\screens\
// modwindows.h Alert), never with an answer: the mod says none
struct ModWarning
{
    Fact<std::wstring> name;
    Fact<float> since;
    Binding answer;
    Fact<std::string> icon; // its picture's file under the install's folder (h2_picread.h GameIcon); none: its name alone
    // the colour the game's draw adds to that picture (0xRRGGBB: core\game\screens\modwindows.h DrawTint), which a picture whose model's
    // material takes it (Picture::tinted) wears as its own (h2_gauge.h AlertMark); none: not read
    Fact<uint32_t> tint;
};
// a maneuver the player can order with the mouse: the game's own bar's buttons in their order (core\game\maneuverbar.h), then
// the autopilot's (kManAutopilot, while its setting puts it on the bar). Read while the keyboard and mouse fly
struct Maneuver
{
    Fact<int> op;            // the game's number for it (what a press names), or kManAutopilot
    Fact<std::wstring> word; // as the game names it
    Binding key;             // the key really bound (none: the mouse alone)
    Fact<bool> on;           // it runs now
    Fact<bool> possible;     // the game would take it now
    Fact<std::string> icon;  // its picture's file under the install's folder, lit (h2_picread.h GameIcon; the game's: hud.ini
    Fact<std::string> gray;  // [Maneuvers] as its bar reads it), and grey (the game's when it would refuse it); none: no picture
};
constexpr int kManAutopilot = 1000; // (past every op of the game's)
struct Edges
{
    NeuralNet nn;
    std::vector<Warning> warnings;
    std::vector<ShortNote> notes;
    Notice notice;
    std::vector<Prompt> prompts;
    Fact<bool> promptsRest;        // they rest, faded out where they stand (HUD 2's own rule: h2_rules.h PromptsRest)
    OwnTag ship;
    Tooltip tip;
    std::vector<ChatLine> chat;    // the side chat, oldest first
    std::vector<ChatLine> spoken;  // the top slot: none or one line (one speaker)
    Typing typing;
    GaugeState gauge[kGaugeKinds]; // the warnings at each gauge: each state's time held
    std::vector<ModWarning> mods;  // the mods' declared warnings with no gauge
    std::vector<Maneuver> maneuvers;
    Fact<int> manHover;            // the op of the one under the pointer (none: no one)
};
// THE SPOKEN LINE'S PANEL STANDS at the top centre (its own measure's rule, h2_edges.cpp; switched off by the player it keeps
// its place, h2_model.h Given::partsOff). No panel's drawer shuts for it: it lies over them (OW 2578; h2_frame.h kPassAtop)
inline bool SpokenStands(const Edges& x) { return !x.spoken.empty(); }

template <class V> void Fields(V& v, NnSaid& x) { v("text", x.text), v("severity", x.severity), v("age", x.age), v("live", x.live); }
template <class V> void Fields(V& v, NnWindow& x) { v("tab", x.tab), v("word", x.word), v("key", x.key), v("icon", x.icon); }
template <class V> void Fields(V& v, NeuralNet& x)
{
    v("key", x.key), v("news", x.news), v("objective", x.objective), v("protect", x.protect), v("protect_name", x.protectName), v("protect_arch", x.protectArch), v("maneuver", x.maneuver), v("dest", x.dest),
        v("progress", x.progress), v("eta", x.eta), v("view", x.view), v("flies", x.flies), v("place", x.place), v("where", x.where), v("event", x.event), v("time", x.time), v("info", x.info), v("info_tractor", x.infoTractor),
        v("radiation", x.radiation), v("lag", x.lag), v("request", x.request), v("said", x.said), v("windows", x.windows), v("hover", x.hover);
}
template <class V> void Fields(V& v, Warning& x) { v("kind", x.kind), v("answer", x.answer), v("out", x.out), v("left", x.left); }
template <class V> void Fields(V& v, ShortNote& x) { v("kind", x.kind), v("detail", x.detail), v("left", x.left), v("key", x.key), v("word_rgb", x.wordRgb), v("detail_rgb", x.detailRgb), v("icon", x.icon); }
template <class V> void Fields(V& v, Loot& x) { v("name", x.name), v("count", x.count), v("full", x.full); }
template <class V> void Fields(V& v, Notice& x) { v("gain", x.gain), v("cash", x.cash), v("loot", x.loot), v("more", x.more), v("alpha", x.alpha); }
template <class V> void Fields(V& v, Prompt& x) { v("key", x.key), v("word", x.word), v("lane", x.lane); }
template <class V> void Fields(V& v, OwnTag& x) { v("name", x.name), v("cls", x.cls); }
template <class V> void Fields(V& v, Tooltip& x) { v("text", x.text), v("x", x.x), v("y", x.y); }
template <class V> void Fields(V& v, ChatLine& x)
{
    v("who", x.who), v("text", x.text), v("id", x.id), v("faction", x.faction), v("rel", x.rel), v("rgb", x.rgb), v("cls", x.cls),
        v("age", x.age), v("live", x.live), v("portrait", x.portrait), v("own", x.own), v("past", x.past), v("starts", x.starts), v("ink", x.ink);
}
template <class V> void Fields(V& v, Typing& x)
{
    v("open", x.open), v("to", x.to), v("text", x.text), v("caret", x.caret), v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1),
        v("send", x.send), v("close", x.close);
}
template <class V> void Fields(V& v, GaugeState& x) { v("since", x.since); }
template <class V> void Fields(V& v, ModWarning& x) { v("name", x.name), v("since", x.since), v("answer", x.answer), v("icon", x.icon), v("tint", x.tint); }
template <class V> void Fields(V& v, Maneuver& x) { v("op", x.op), v("word", x.word), v("key", x.key), v("on", x.on), v("possible", x.possible), v("icon", x.icon), v("gray", x.gray); }
template <class V> void Fields(V& v, Edges& x)
{
    v("nn", x.nn), v("warnings", x.warnings), v("notes", x.notes), v("notice", x.notice), v("prompts", x.prompts), v("prompts_rest", x.promptsRest),
        v("ship", x.ship), v("tip", x.tip), v("chat", x.chat), v("spoken", x.spoken), v("typing", x.typing), v("gauge", x.gauge),
        v("mods", x.mods), v("maneuvers", x.maneuvers), v("man_hover", x.manHover);
}
static_assert(fields::MemberCount<Maneuver>() == 7, "h2::Maneuver changed");
static_assert(fields::MemberCount<GaugeState>() == 1, "h2::GaugeState changed");
static_assert(fields::MemberCount<ModWarning>() == 5, "h2::ModWarning changed");
static_assert(fields::MemberCount<NnWindow>() == 4, "h2::NnWindow changed");
static_assert(fields::MemberCount<NeuralNet>() == 24, "h2::NeuralNet changed: update its Fields list and this pin");
static_assert(fields::MemberCount<NnSaid>() == 4, "h2::NnSaid changed");
static_assert(fields::MemberCount<Warning>() == 4, "h2::Warning changed");
static_assert(fields::MemberCount<ShortNote>() == 7, "h2::ShortNote changed");
static_assert(fields::MemberCount<Loot>() == 3, "h2::Loot changed");
static_assert(fields::MemberCount<Notice>() == 5, "h2::Notice changed");
static_assert(fields::MemberCount<Prompt>() == 3, "h2::Prompt changed");
static_assert(fields::MemberCount<OwnTag>() == 2, "h2::OwnTag changed");
static_assert(fields::MemberCount<Tooltip>() == 3, "h2::Tooltip changed");
static_assert(fields::MemberCount<ChatLine>() == 14, "h2::ChatLine changed");
static_assert(fields::MemberCount<Typing>() == 10, "h2::Typing changed");
static_assert(fields::MemberCount<Edges>() == 19, "h2::Edges changed"); // (gauge[] counts its kGaugeKinds elements: core\fields.h)
} // namespace h2
