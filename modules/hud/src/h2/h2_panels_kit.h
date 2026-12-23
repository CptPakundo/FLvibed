// What HUD 2's four panels share (h2_kinds.h: the target card, the contact list, the weapons box, the pad's supplies), a file a
// panel: h2_panels_card.cpp, h2_panels_list.cpp, h2_panels_weapons.cpp, h2_panels_pad.cpp. Its functions: h2_panels.cpp, with the
// parts every kind may draw with (the meter, the bar cells, the moving parts). Included by those files alone.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lb.h" // (BandRoom)
#include "h2_damage.h" // a damaged or lost weapon's row, the pad's droppers: how they lose their signal
#include "h2_kinds.h"

#include <string>
#include <vector>

namespace h2
{
namespace panelkit
{
// a binding's word: the pad's button, else the key's name; empty: none or unknown (`unknown` set)
std::wstring KeyWord(const Binding& k, bool& unknown);
// a binding's chip in its button's own shape, drawn or only measured; false: the caller's Painter::Chip
bool ButtonChip(Painter& p, const FrameIn& in, const Model& m, const Binding& b, float x, float y, bool draw, float& w);
// a fact's word: its value, or nothing (unknown: noted; none)
std::wstring Said(Ctx& c, const Fact<std::wstring>& f, const char* path, bool upper = false);

constexpr float kCardBarH = 15; // (u: the target card's bars, whose slant the list's meters take)

// a voice's flat capital at a size: its cap top and its baseline from the line's top (InkRows of "H"; no font: the em).
// A mixed-case row against the outline's top counts its ascenders too (kAscend: a face's b d h k l can stand over its
// capital - the Order's name 1.8 u, PANELPAD 5 Dec); a row between rows lets them hang into the gap, as its descenders
constexpr const wchar_t* kAscend = L"Hbdhkl";
struct Cap
{
    float top = 0, foot = 0;
    float H() const { return foot - top; }
};
Cap CapOf(Painter& p, int role, float px, const wchar_t* letters = L"H");
// the ends a live word stands at where a cut corner moves it in (KeepIn over the outline): found when the panel's chrome is
// made, kept in the element for the live frames between (an outline made every frame would allocate: the cost bar's
// unchanged and one-number frames)
// THE TRIM (the maintainer, 6 Dec 01:09: "there's empty horizontal space in each panel that could just be removed outright
// to make room"): a panel is as wide as its widest row needs and no wider - each row's parts at their sizes in their voices,
// the rooms its live values may take at their widest forms ("000 m", "888": a value moving never moves the box), the
// spacing's inset between a row's groups, the spacing's two insets, and each row's ends moved further in off the house's cut
// corners as the paint moves them (KeepIn) - never wider than the most it may stand at (RowMost; longer words go on under
// themselves, h2_kinds.h WordLines). The card is as wide as its own target's words (CardWidth), the list as every contact's name
// in its wider voice (ListWidth). Measured once per what it reads (its key: the words, the sizes, the type and voices), kept in
// the element: a frame that measures again looks up no glyph; a few keys kept, so each of a panel's sizes measured in one place
// is found again; `n` a count and `x` a number kept with it (the weapons box's rows drawn, the unit its rows stand in).
struct Trim
{
    static constexpr int kKept = 16;
    uint64_t key[kKept] = {};
    float w[kKept] = {}, h[kKept] = {}, x[kKept] = {};
    int n[kKept] = {};
    int next = 0;
    bool Find(uint64_t k, float& wo, float& ho, int* no = nullptr, float* xo = nullptr) const
    {
        for (int i = 0; i < kKept; ++i)
            if (key[i] == k && k)
            {
                if (no)
                    *no = n[i];
                if (xo)
                    *xo = x[i];
                return wo = w[i], ho = h[i], true;
            }
        return false;
    }
    float Put(uint64_t k, float wi, float hi, int ni = 0, float xi = 0)
    {
        key[next] = k, w[next] = wi, h[next] = hi, n[next] = ni, x[next] = xi, next = (next + 1) % kKept;
        return wi;
    }
};
struct LiveEnds
{
    float x[4] = {};
    Trim trim;
    Trim own; // (the card's: its target's own width, CardWidth)
    // (... its target's name and faction in the lines they take there, as its measure last made them, and what for: CardLines)
    std::vector<std::wstring> name, faction;
    uint64_t linesKey = 0;
    BandRoom lbRoom; // (the card's: what room its actions have beside it, DrawerRoom)
    // (the weapons box, PaintWeapons: each counted row's count anchor and its source - a launcher's index or a
    // supply's - kept from the chrome for the live frames between)
    static constexpr int kCounts = 24;
    float countX[kCounts] = {}, countY[kCounts] = {};
    int countSrc[kCounts] = {}, countAt[kCounts] = {}, counts = 0;
    bool countDim[kCounts] = {}; // (a lost launcher's)
    float ringX[kCounts] = {}, ringY[kCounts] = {}, ringR[kCounts] = {}; // (each weapon's ring and whose it is)
    int ringSrc[kCounts] = {}, ringAt[kCounts] = {}, rings = 0;
    // (and what its damage needs, h2_damage.h: its weapons' lives, the look of the frame - set at every measure - and the rows
    // damaged or lost as the chrome laid them: each one's picture, and where a damaged one's health meter stands)
    struct Hurt
    {
        DamagePart part;
        std::vector<uint32_t> ids; // the weapons on it: it shows the one hit or lost last
        DamagePicture picture;     // its key's marks, its group's, its name; a lost one's red name
        int src = 0, at = -1;      // whose health its meter shows
        DamageGaugeAt gauge;       // where its meter stands (DamageGauge)
    };
    DamageSet damage;
    const DamageLook* damageLook = nullptr;
    std::vector<Hurt> hurt;
    // (the card's part camera - h2_panels_card.cpp: whose target, the mounted thing it stands on and the one it came from
    // (-1: the target whole), and the model's moment it set out)
    struct PartCam
    {
        uint32_t id = 0;
        int to = -1, from = -1;
        double t0 = -1e9;
    };
    PartCam cam;
    bool drawer = false;     // (the card's drawer as last painted: open; and the model's moment it last opened or shut)
    double drawerAt = -1e9;
};
LiveEnds& EndsOf(ElementOut& e);
// how far inside its right end a word's ink ends, px: its last letters `tail` in the voice of `role`
float EndBearing(Painter& p, int role, const std::wstring& tail, float px);
// a word's width in a role's voice (empty: 0)
float WidthAs(Painter& p, int role, const std::wstring& s, float px);
// THE RELOAD RING (the maintainer, 23 Dec 2026: "why don't we make it a circle that fills up clockwise?", "Every weapon should have the refire ring. Yes,
// even ones that shoot fast"): every weapon whose refire time is read has a ring that fills from twelve o'clock as it reloads - round a dropper's picture
// at the D-pad's supplies; in the weapons box at the weapon group number's place, round the number where the row has one. A shot starts it empty, a
// faint whole circle; full, the weapon may fire. While it keeps firing the circle stands and only its fill starts anew; once it has not fired for
// kRingRests past that, the ring goes as a panel's light does (h2_elements.h kFadeOut; the motion setting off: at once). The times are the game's own
// (Gun::refire, since), each frame's share that frame's; the middle's launcher symbols refill by the same two (Launcher::reload). Nothing is kept: a pause holds it
constexpr float kRingRests = 0.1f;
struct Reload
{
    float share = 1, light = 0; // how much of it, 0..1; the ring's light (0: none)
};
Reload ReloadOf(const Fact<float>& refire, const Fact<float>& since, int motion);
int ReloadKey(const Fact<float>& refire, const Fact<float>& since, int motion); // (what a frame's ring is made from, in steps no eye sees)
// the ring of this moment, live, its outer edge `r` px round (x, y); its slot is there with none to draw too
void PaintReload(Ctx& c, const Fact<float>& refire, const Fact<float>& since, float x, float y, float r);
// how much further in than the insets a row's two ends stand on the house's outline of a box w x h
float CornerIn(Painter& p, const std::vector<P>& outline, float w, float y0, float y1, float in);
// a key chip's width as the panels draw it; none or unknown: 0
float ChipW(Painter& p, const FrameIn& in, const Model& m, const Binding& b);
// THE CAP (h2_elements.h Row::cap, any panel's): the widest its content may stand at, px - its row's width (Row::w, u) and its
// cap (whole base px times s, the same at every HUD size) less its frame's reach either side; no cap: its row's width. `least`:
// what its content needs with every name on as many lines as it has words (WidestWord): the cap gives way to it, so a name
// goes on under itself only at its spaces, never inside a word (at HUD size Large a name's one word can ask more than the cap)
float RowMost(const Row& row, Painter& p, float u, float least = 0);
// THE WIDEST A BOTTOM CORNER'S CONTENT MAY STAND (px, its frame's reach left out) with its box in its corner, beside the arch as this look draws it
// (ElementOut::rim; h2_drawer.h BoxFoot: a wider one would stand on the arch's rim, higher); no rim: no end to it
float BesideArch(Painter& p, const FrameIn& in, const Model& m, const Row& row, const ElementOut& e);
// the widest of `s`'s words (cut at its spaces), px
float WidestWord(Painter& p, int role, const std::wstring& s, float px);

// a weapon's own number, its life's (h2_damage.h DamageLife)
uint32_t WeaponId(const Fact<int>& sub, bool launcher, int at);
// the look of the frame, or (none given) its numbers as they stand in the code
const DamageLook& DamageOf(const DamageLook* look);
// a weapon's name in more lines than two (ElementOut::pending: `flbench core` fails a scene with it, as with kHoldLost)
inline constexpr const char* kNameLines = "a weapon's name in more than two lines: ";
// a standing's word (Attitude)
const wchar_t* StandingWord(int attitude);
} // namespace panelkit
} // namespace h2
