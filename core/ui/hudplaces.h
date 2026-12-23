// The places on the game's own flight HUD (hud_style 0): who stands where, and who gives way to whom. What FLvibed draws there asks here for a
// free place and says where it stands; no drawer knows another. The right of way is the order of Who: one sees only what stands before it in
// that order, so two never push each other to and fro. The game's panels are measured from its live controls (hudplaces.cpp), each length in its
// anchor's own half height, so HudShift's places, a mod's and the 1.1's need no case. HUD 2 places its own parts (hud_bus.h): with it nothing
// stands here. The rules are pure (tests\unit\hudplaces_test.cpp); one board in the logic (core_all.h).
#pragma once
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace hudplaces
{
struct Box // pixels
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
inline bool Meets(const Box& a, const Box& b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }

enum class Who : int
{
    Panels,   // the game's flight panels
    Badges,   // the pad's signs on their frame lines
    Windows,  // a window over the flight: the game's (the map, the inventory, ...), another mod's, FLUF's
    Goals,    // the autopilot's goal panel
    Pad,      // the pad's own: the target picker, the wheel, the weapon groups
    Speech,   // who speaks to the player: the subtitles' panel with the picture
    Warnings, // the Neural Net's lines (RADIATION, DANGER)
    Status,   // the line under the maneuver bar
    Prompts,  // a pad screen's prompts
    Legend,   // the pad's list of buttons
    Count
};
constexpr uint64_t kFreshMs = 250; // what was not said again for this long stands no more

struct Board
{
    std::vector<Box> at[static_cast<int>(Who::Count)];
    uint64_t said[static_cast<int>(Who::Count)] = {};
};
inline Board board;
inline void Say(Who who, std::vector<Box> boxes, uint64_t nowMs, Board& b = board)
{
    b.at[static_cast<int>(who)] = std::move(boxes), b.said[static_cast<int>(who)] = nowMs;
}
// Where `who` itself stands now
inline std::vector<Box> Of(Who who, uint64_t nowMs, const Board& b = board)
{
    const int i = static_cast<int>(who);
    return nowMs - b.said[i] <= kFreshMs ? b.at[i] : std::vector<Box>();
}
// What has the right of way over `who` now
inline std::vector<Box> Before(Who who, uint64_t nowMs, const Board& b = board)
{
    std::vector<Box> out;
    for (int i = 0; i < static_cast<int>(who); ++i)
        if (!b.at[i].empty() && nowMs - b.said[i] <= kFreshMs)
            out.insert(out.end(), b.at[i].begin(), b.at[i].end());
    return out;
}

// ---- the game's panels
// One panel by the control it is anchored on: its edges from that control's centre, in the control's half heights (measured at 1920x1080, HD
// Edition 0.8, 23 Dec 2026, the controls by `uiitems`; HudShift moves a panel whole, a taller interface scales both). A side at kEdge ends at
// the screen's edge. More than one control: the box round what each gives (the bar's buttons, however many are shown).
constexpr float kEdge = FLT_MAX;
struct Panel
{
    const char* first; // the control's name, or the stem of a numbered row (count > 1)
    int count;
    float x0, y0, x1, y1;
};
inline constexpr Panel kPanels[] = {
    {"ManeuverButton", 4, -1.55f, -kEdge, 1.55f, 1.32f},         // the maneuver bar, the frame's ears with it
    {"FLvibedAutopilotButton", 1, -1.0f, -kEdge, 1.60f, 1.32f},  // its fifth button, ours
    {"ManeuverCruiseButton", 1, -1.95f, -2.0f, 1.95f, 2.05f},    // the box that hangs under it
    {"NNMissionLogButtonRoot", 1, -1.90f, -kEdge, 13.0f, 1.62f}, // the Neural Net's buttons, five of them
    {"NextEnemyButton", 1, -1.40f, -1.45f, 13.7f, 1.90f},        // the contacts' header
    {"TargetCloseButton", 1, -kEdge, -2.25f, 1.35f, kEdge},      // the contacts, or the target's picture
    {"TargetPreviousButton", 1, -13.1f, -5.3f, 1.40f, kEdge},    // the target's wireframe
    {"HudRepairButton", 1, -1.95f, -1.45f, 13.0f, 1.90f},        // the supplies' header
    {"StatusCloseButton", 1, -1.25f, -2.25f, kEdge, kEdge},      // the weapon list
    {"StatusCloseButton", 1, -18.9f, 1.90f, -1.60f, kEdge},      // the own ship's picture beside it
};
// The gauges' strip hangs on a control of another shape (HealthBar, no button): lengths in shares of the screen's height
constexpr float kGaugesHalfW = 0.224f, kGaugesAbove = 0.034f;

struct Control // a control as it stands: centre and half height, pixels
{
    const char* name;
    float x, y, hh;
};
// The panels of the controls that stand (a panel whose control does not, stands not); `gauges`: the strip's middle (x, y), null none
template <class List> // (a list of what has name, x, y, hh: ui::Item, Control)
std::vector<Box> PanelsOf(const List& controls, const float* gauges, float W, float H)
{
    std::vector<Box> out;
    for (const Panel& p : kPanels)
    {
        Box all;
        bool any = false;
        const size_t stem = strlen(p.first);
        for (const auto& c : controls)
        {
            const bool his = p.count == 1 ? !strcmp(c.name, p.first)
                                          : !strncmp(c.name, p.first, stem) && c.name[stem] >= '0' && c.name[stem] < '0' + p.count && !c.name[stem + 1];
            if (!his || c.hh <= 0)
                continue;
            const Box b{p.x0 == -kEdge ? 0 : c.x + p.x0 * c.hh, p.y0 == -kEdge ? 0 : c.y + p.y0 * c.hh, p.x1 == kEdge ? W : c.x + p.x1 * c.hh,
                        p.y1 == kEdge ? H : c.y + p.y1 * c.hh};
            all = any ? Box{(std::min)(all.x0, b.x0), (std::min)(all.y0, b.y0), (std::max)(all.x1, b.x1), (std::max)(all.y1, b.y1)} : b, any = true;
        }
        if (any)
            out.push_back({(std::max)(all.x0, 0.0f), (std::max)(all.y0, 0.0f), (std::min)(all.x1, W), (std::min)(all.y1, H)});
    }
    if (gauges)
        out.push_back({gauges[0] - kGaugesHalfW * H, gauges[1] - kGaugesAbove * H, gauges[0] + kGaugesHalfW * H, H});
    return out;
}
// The top edge of the panels at the screen's foot with their headers, 0 none: a panel of ours over them ends above it
inline float FootTop(const std::vector<Box>& panels, float H)
{
    float y = 0;
    for (const Box& b : panels)
        if (b.y0 > H * 0.5f)
            y = y > 0 ? (std::min)(y, b.y0) : b.y0;
    return y;
}

// ---- a free place
// A box of w x h as near to `want` (its top left) as it stands clear of `taken`, `gap` off each, inside `in`. False: there is no such place.
inline bool Free(const std::vector<Box>& taken, float w, float h, float wantX, float wantY, const Box& in, float gap, float& x, float& y)
{
    std::vector<float> xs{(std::max)(in.x0, (std::min)(wantX, in.x1 - w))}, ys{(std::max)(in.y0, (std::min)(wantY, in.y1 - h))};
    for (const Box& t : taken)
        xs.push_back(t.x0 - gap - w), xs.push_back(t.x1 + gap), ys.push_back(t.y0 - gap - h), ys.push_back(t.y1 + gap);
    float best = FLT_MAX;
    for (const float cx : xs)
        for (const float cy : ys)
        {
            const float off = std::fabs(cx - wantX) + std::fabs(cy - wantY);
            if (cx < in.x0 - 0.5f || cx + w > in.x1 + 0.5f || cy < in.y0 - 0.5f || cy + h > in.y1 + 0.5f || off >= best)
                continue;
            const Box b{cx - gap + 0.5f, cy - gap + 0.5f, cx + w + gap - 0.5f, cy + h + gap - 0.5f};
            if (std::none_of(taken.begin(), taken.end(), [&](const Box& t) { return Meets(b, t); }))
                best = off, x = cx, y = cy;
        }
    return best < FLT_MAX;
}
// The same for what can be narrower, about its `middle`: between w and `least`, a narrower one only where it saves more way than it gives up
inline bool FreeNarrower(const std::vector<Box>& taken, float& w, float least, float h, float middle, float wantY, const Box& in, float gap, float& x, float& y)
{
    const float step = (std::max)(1.0f, w * 0.02f), full = w;
    float best = FLT_MAX, fx = 0, fy = 0;
    for (float k = full; k >= least && full - k < best; k -= step)
        if (Free(taken, k, h, middle - k / 2, wantY, in, gap, fx, fy))
            if (const float cost = std::fabs(fx + k / 2 - middle) + std::fabs(fy - wantY) + (full - k); cost < best)
                best = cost, w = k, x = fx, y = fy;
    return best < FLT_MAX;
}

// A place that is kept: who speaks takes one narrower than it asked, grows taller in it for that, and asked again with the new height (or, gone back to
// the old place, with the old one) it swung to and fro. So while the same one stands (`subject`) his height counts at its largest, and while nothing
// he asks from has changed the answer stands, asked for no second time.
struct Kept
{
    std::wstring subject;
    std::vector<Box> taken;
    float w = 0, h = 0, middle = 0, wantY = 0; // as asked
    Box at;                                    // the place given
    bool have = false, found = false;
};
inline bool Same(const std::vector<Box>& a, const std::vector<Box>& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Box& p, const Box& q) {
        return std::fabs(p.x0 - q.x0) < 1.5f && std::fabs(p.y0 - q.y0) < 1.5f && std::fabs(p.x1 - q.x1) < 1.5f && std::fabs(p.y1 - q.y1) < 1.5f;
    });
}
// The height he counts with: the largest since he began
inline float KeptHeight(Kept& k, const std::wstring& subject, float h)
{
    if (k.subject != subject)
        k = Kept(), k.subject = subject;
    return k.have ? (std::max)(k.h, h) : h;
}
// FreeNarrower for one who keeps his place (`h` from KeptHeight)
inline bool FreeKept(Kept& k, const std::vector<Box>& taken, float w, float least, float h, float middle, float wantY, const Box& in, float gap, Box& at)
{
    if (!k.have || k.w != w || k.h != h || k.middle != middle || k.wantY != wantY || !Same(k.taken, taken))
    {
        k.taken = taken, k.w = w, k.h = h, k.middle = middle, k.wantY = wantY, k.have = true;
        float x = 0, y = 0;
        k.found = FreeNarrower(taken, w, least, h, middle, wantY, in, gap, x, y);
        k.at = {x, y, x + w, y + h};
    }
    return at = k.at, k.found;
}
// A list from x0 to x1, about the height `middle`: its place between y0 and y1, up or down alone; where the room is too short for all its rows
// under its head its last ones wait. False: not one row finds a place.
inline bool FreeRows(const std::vector<Box>& taken, int& rows, float rowH, float headH, float x0, float x1, float middle, float y0, float y1, float gap, float& y)
{
    for (float x = 0; rows > 0; --rows)
        if (const float h = headH + rowH * rows; Free(taken, x1 - x0, h, x0, middle - h / 2, {x0, y0, x1, y1}, gap, x, y))
            return true;
    return false;
}

// ---- the game's HUD as it stands now (hudplaces.cpp)
// What has the right of way over `who` now. What the game itself has on the screen, its panels and its open windows, is read here ten times a
// second and said to the board. Nothing with HUD 2.
std::vector<Box> Ask(Who who, float W, float H);
// FootTop of the game's panels now, with the signs that stand on their line; 0 none
float FootNow(float W, float H);
} // namespace hudplaces
