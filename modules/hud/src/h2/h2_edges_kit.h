// What the files of the edges kind share (h2_edges.h): an element's state from its measure to its paint, the one pass that
// measures and paints (Env), and the few ways its words, marks and frames are set. The kind itself and most of its elements:
// h2_edges.cpp; the line spoken to the player and the typing box: h2_edges_talk.cpp; the objective's arrival and the
// speedrun clock: h2_edges_goal.cpp; the maneuver row: h2_edges_man.cpp. Included by those files alone.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_edges.h"
#include "h2_kinds.h"

#include <string>
#include <vector>

namespace h2
{
namespace edgekit
{
// ---- the kind's own state (Measure's: what Keys and Paint read)
struct EdgeState
{
    int el = -1;            // its element (EdgeEl)
    int maxRows = 0;        // its row's rows (fewer this frame: it gives way)
    uint64_t lookKey = 0;
    const EdgesLook* look = nullptr; // (the frame's: the keys read it)
    Look alarm;             // the frame's look with ALARM as its frame colour (kFamAlarm's painter)
    Look amber;             // ... with the used-up amber (kFamAmber's: the warnings at each gauge, h2_gauge.h)
    // what beats for a new warning: the answer's box, the Neural Net panel's new state rows
    struct Card
    {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool amber = false; // (the Neural Net's warning line: the used-up amber's beat, not the alarm red's)
        float a = 1, held = -1; // (its light, the spoken line's own: its words'; h2_gauge.h BeatLine's `held`)
    };
    std::vector<Card> cards;
    // (the Neural Net panel's last draw: its RADIATION row drawn, TRACTOR ACTIVE drawn whole in its info row - h2_game.cpp NnDrew)
    bool radiationRow = false, tractorRow = false;
    int modRows = 0; // (its rows of mods' own alerts)
    // who is talking (the chat, the spoken line): each line's light this frame (0 gone; its fade-in, live 1, heard), in
    // edges.chat's / edges.spoken's order, quantised to sixteenths (the kept block's key)
    std::vector<float> said;
    std::vector<int> leaf; // ... and, of the chat's, the page it shows (LayMsg: a line spoken to the player longer than its rows)
    // the chat (h2_chat.h): the first line it shows, its history's light (0 none .. 1: the pointer over its place, or the player
    // types) and when that was stepped last (< 0: never), and how high it stood at its last measure (px: its place under the pointer)
    size_t chatFirst = 0;
    float chatPast = 0, chatTall = 0;
    double chatT = -1;
    bool pressSaid = false; // (the prompts: ENEMIES NEARBY says the targeting press this frame, h2_lb.h LbNearestPress)
    // the room its place leaves it (ElementOut::roomW / roomH, px; 0: none asked)
    float roomW = 0, roomH = 0;
    bool atEdge = false; // (ElementOut::atEdge)
    bool hangs = false;  // (ElementOut::hangsW: a panel's drawer, as wide as its outline)
    float heldW = 0; // (the maneuver row: the width it took, held while the pointer is on it - MeasureEdges; px, 0 none)
    // the spoken line as laid out for its room (made again when `key` changes), the page it shows now and the head's rows
    // that stand (h2_comm.h HeadRows) and its light (HeadLight, in sixteenths)
    struct Spoken
    {
        uint64_t key = 0;
        uint64_t line = 0;   // who says what, and whether it had a head: its place stays empty once that is gone, so the words
        bool headed = false; // stand still while they are read; the next line is laid out anew
        uint64_t by = 0;     // its speaker's name
        float head = 0;      // its side (px; 0 none)
        bool above = false;  // it stands over the name, not left of it
        float col = 0;       // the words' column (px)
        float textW = 0;     // its widest row (every page's, the name's): the box holds still when a page turns
        int rows = 1;        // its tallest page's
        std::vector<std::wstring> who; // the speaker's name in the column, on as many rows as it needs (one at least)
        std::vector<std::vector<std::wstring>> pages;
        std::vector<float> turns; // each page's start (s of the line's age)
    } spoken;
    int page = 0;
    int headRows = -1;
    float headLight = 1;
    // the typing box's rows as laid out (made again when `key` changes): the text from where its end stays in view
    struct Typed
    {
        uint64_t key = 0;
        std::vector<std::wstring> rows;
        int caretRow = 0;
        float caretX = 0; // (px from its row's start)
    } typed;
    // the objective's arrival: the Neural Net panel announces it (0 no, 1 with its outline's white flash, 2 without); where
    // its row's diamond stands on the screen (px; the bare line's way there)
    int announce = 0;
    float goalX = 0, goalY = 0;
    std::vector<std::wstring> goalRows; // the bare line's rows as measured
    uint64_t goalLeft = 0;              // the bare line's: the objective it left to the panel (0: none)
    uint64_t sizeKey = 0;               // the Neural Net panel's size as measured last, and what it was measured for
    Size size;
    uint64_t mostKey = 0;               // ... its rows' height at most (px: NnMost), and what it was found for
    float most = 1e9f;
};
// ---- laying out and drawing: one pass that measures and, with `draw`, paints
struct Cap
{
    float top = 0, foot = 0;
    float H() const { return foot - top; }
};
Cap CapAt(Painter& p, int role, float px);
struct Env
{
    const Model& m;
    const FrameIn& in;
    const EdgesLook& k;
    const EdgeElLook& el;
    Painter& p;
    float u;
    int rows;             // its rows at most (the give-way's)
    bool draw;            // paint (the kept block): else only measured
    Ctx* c;               // the paint's context (null: measuring)
    EdgeState* st;
    const LifeNow& life;  // the light's moment (h2_life.h): whether a fade may run
    float need = 0;       // what its content asks across (its width by its words)
    float whole = 0;      // ... and what of it is never cut: the element is never narrower, over its row's width too
    float high = 1e9f;    // its rows' height at most (px; the Neural Net panel's: NnMost)
};
// a painter in a family: ALARM draws as the frame family of the alarm look (h2_edges.h kFamAlarm), into the same lists
template <class F> void Inked(Env& v, int fam, F&& f)
{
    if (!v.draw)
        return;
    if ((fam != kFamAlarm && fam != kFamAmber) || !v.c || !v.st)
        return void(f(v.p, fam == kFamAlarm || fam == kFamAmber ? kFamHostile : fam));
    Painter q = v.p.With(v.c->e.kept, fam == kFamAmber ? v.st->amber : v.st->alarm);
    q.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
    f(q, kFamFrame);
    if (!q.ok)
        v.p.ok = false, v.p.why = q.why;
}
// a row begins at `y`, the same one as the last frame's of its `id`: it goes to another place by the panels' glide (Lists::rows)
inline void RowFrom(Env& v, uint64_t id, float y)
{
    if (v.draw && v.c)
        v.c->e.kept.rows.push_back({id, y});
}
// a word on a row: its capital's ink centred on the row's middle (`anchor` "la" / "ra"); its width
constexpr int kToneTitle = -1; // (Say's tone of a panel's title: Painter::Title)
float Say(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, const char* anchor, float tier, int tone);
// a word on a tablet (r10's status word between two lit lines, the lines in `fam`, the word ICE): its width with the lines'
// reach either side
float Tablet(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, int fam, bool right, float lit = 1.0f, int rgb = 0);
float SayOwn(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, float tier, int rgb);
// the frame of a box in a form (a panel or a thin plate: the house's panel, in `fam`; bare: nothing)
void FrameBox(Env& v, int form, float x0, float y0, float x1, float y1, int fam = kFamFrame);
// a button's sign (Painter::SignH high) in its real shape (FrameIn::buttons and the pad family known: h2_buttons.h), else a keycap with its word; its
// width (0: no binding read)
float Chip(Env& v, const Binding& b, float x, float y);
// words of `s` into rows in one voice (the flight HUD's one wrap rule, h2_kinds.h WordLines): the first `first` px wide, the
// rest `room`, as many as it needs; `lines`: what its panel's room leaves it, the last then cut with "...", `end` px of it
// kept free at its right
std::vector<std::wstring> Wrap(Painter& p, int role, const std::wstring& s, float px, float first, float room, int lines = 0, float end = 0);
// writing in a colour of its own (kLookWhite: the look's white) at a light `a`, its dark outline at `edge`, into the kept
// block; its width
constexpr uint32_t kLookWhite = 0xFF000000u;
float SayIn(Env& v, float x, float rowTop, float rowH, const std::wstring& s, float px, uint32_t rgb, float a, float edge, const char* anchor = "la");

// ---- who is talking: a line's light, its speaker's name (h2_edges.cpp, with the side chat)
float Quant(float a); // (sixteenths)
float SpokenLight(const LifeNow& life, const ChatLine& l); // (the spoken line's at the top)
// a speaker's name and its colour (the words' white: kLookWhite)
struct Named
{
    std::wstring name;
    uint32_t rgb = kLookWhite;
};
Named NameOf(const Model& m, const ChatLine& l, bool full);

// the Neural Net panel's height at most, into `st` (h2_edges.cpp)
void NnMost(const Model& m, const FrameIn& in, Painter& p, float u, float H, float frame, EdgeState& st);

// ---- h2_edges_talk.cpp: the line spoken to the player, what the player types
bool HasHead(const Model& m, const LifeNow& life, const ChatLine& l); // the head that stands now (its light over 0) is this line's speaker's
float BodySpoken(Env& v, float x0, float y0, float x1);
constexpr int kTypedRows = 2; // (the typing box's rows of text at most)
constexpr float kTypedEdge = 5, kTypedAir = 6; // (... what its one thin edge under them takes, and its air under the chat's last line, u)
float BodyTyping(Env& v, float x0, float y0, float x1);
bool TypingOpen(const Model& m);

// ---- h2_edges_goal.cpp: the objective's arrival (h2_model.h Fin::objectiveAge) and the speedrun clock
// where the arrival stands now: `light` its fade-in (0: nothing arrived, or it is over), `fresh` its first quarter second,
// `go` its way to the Neural Net panel's row (0 standing, 1 there)
struct GoalPhase
{
    float light = 0, go = 0;
    bool fresh = false;
};
GoalPhase GoalNow(const Model& m, const LifeNow& life, const EdgesLook& k);
uint64_t GoalShowing(const Model& m); // which showing of which words it is
// the Neural Net panel says it instead where the line cannot: an objective, in flight, where that panel stands
bool GoalToPanel(const Model& m);
// the bare line at the top centre; 0 high with no room for it whole (`why`)
float BodyGoalLine(Env& v, float x0, float y0, float x1);
// the objective's diamond, `d` px across, its left corner at x, centred on `yc`
void GoalDiamond(Env& v, Painter& q, Lists& out, float x, float yc, float d, bool fresh);
// the clock: the Neural Net panel's foot row, its top at y; its height (0: no run)
float BodyClock(Env& v, float x0, float y, float x1);
void ClockKeys(const Model& m, Hash& kept, Hash& live);

// ---- h2_edges_man.cpp: the maneuver row, the Neural Net's windows' buttons under its panel's title
bool ManeuversShown(const Model& m); // the keyboard and mouse fly, and the game's bar is read
// its entries in lines as wide as x0..x1 holds, each line's middle on that room's; its height
float BodyManeuvers(Env& v, float x0, float y0, float x1);
void ManeuverKeys(const Model& m, Hash& k);
bool NnWindowsShown(const Model& m); // the keyboard and mouse fly, and the game's buttons are read (else the panel's one chip)
// in one line evenly across x0..x1, which the panel is never narrower than (Env::whole); its height
float BodyNnWindows(Env& v, float x0, float y0, float x1);
void NnWindowKeys(const Model& m, Hash& k);
} // namespace edgekit
} // namespace h2
