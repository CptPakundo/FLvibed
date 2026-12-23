// The game's windows out of sight: sight.h.
#include "sight.h"

#include "ui/winplates.h"

#include <algorithm>
#include <sstream>
#include <unordered_map>

namespace sight
{
using namespace winplates;

constexpr u8 kShownBit = 1, kDrawnBit = 2, kPickBit = 8;
constexpr u32 kPos = 0x60, kSetPos = 0x14;

struct Hosted
{
    u32 ctl, vt;
    bool moved;
    float home[3]; // where it stood (+0x60), and what its setter adds to what it is told
    float adds[3];
};
static std::vector<Window> g_out;
static std::vector<Hosted> g_hosted;
static std::unordered_map<u32, u32> g_unpicked; // a control whose pick bit we cleared -> its class
struct Undrawn
{
    u32 root, vt;
    u8 shown; // its shown bit then: the draw asks the drawn bit alone (the character create's CREATE loses the other one by itself)
};
static std::vector<Undrawn> g_undrawn; // ... whose drawn bit, for this pass

static bool Set(u32 ctl, u8 bit, bool on)
{
    u8 st = 0;
    return R8(ctl + kState, st) && ((st & bit) != 0) != on && W8(ctl + kState, static_cast<u8>(on ? st | bit : st & ~bit));
}
static bool SetPosition(u32 ctl, const float* p)
{
    __try
    {
        reinterpret_cast<void(__thiscall*)(u32, const float*)>((*reinterpret_cast<u32**>(ctl))[kSetPos / 4])(ctl, p);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
static bool IsHosted(u32 ctl)
{
    return std::any_of(g_hosted.begin(), g_hosted.end(), [&](const Hosted& h) { return h.ctl == ctl; });
}
static bool HoldsHosted(u32 ctl)
{
    return std::any_of(g_hosted.begin(), g_hosted.end(), [&](const Hosted& h) { return IsAncestor(ctl, h.ctl); });
}
static std::vector<u32> Children(u32 ctl)
{
    std::vector<u32> v;
    u32 c = 0;
    for (R32(ctl + kChild, c); c && v.size() < 1024; )
    {
        v.push_back(c);
        if (!R32(c + kSibling, c))
            break;
    }
    return v;
}

// What of the window goes: `parts` the largest pieces that hold nothing hosted (the whole window when nothing is), `all` every
// control the pointer must not find: theirs, and what leads to a hosted one.
static void Parts(u32 ctl, bool inPart, std::vector<u32>& parts, std::vector<u32>& all, int depth = 0)
{
    if (depth > 12 || all.size() > 4000 || IsHosted(ctl))
        return;
    all.push_back(ctl);
    if (!inPart && !HoldsHosted(ctl))
        parts.push_back(ctl), inPart = true;
    for (u32 c : Children(ctl))
        Parts(c, inPart, parts, all, depth + 1);
}

static void GiveHome(const Hosted& h)
{
    if (!h.moved || !Valid(h.ctl, h.vt))
        return;
    const float p[3] = {h.home[0] - h.adds[0], h.home[1] - h.adds[1], h.home[2] - h.adds[2]};
    SetPosition(h.ctl, p);
}

void Drawn()
{
    for (const Undrawn& d : g_undrawn)
    {
        u8 st = 0; // (one the game hid meanwhile lost both bits by its hide and gets both by its next show)
        if (Valid(d.root, d.vt) && R8(d.root + kState, st) && !(st & kDrawnBit) && ((st & kShownBit) || !d.shown))
            Set(d.root, kDrawnBit, true);
    }
    g_undrawn.clear();
}

void Step(const std::vector<Window>& out)
{
    Drawn(); // (a pass that was skipped)
    g_out = out;
    for (size_t i = g_hosted.size(); i-- > 0;)
    {
        const Hosted h = g_hosted[i];
        if (Valid(h.ctl, h.vt) && std::any_of(g_out.begin(), g_out.end(), [&](const Window& w) { return IsAncestor(w.root, h.ctl); }))
            continue;
        GiveHome(h);
        g_hosted.erase(g_hosted.begin() + static_cast<std::ptrdiff_t>(i));
    }
    std::vector<u32> parts, all;
    for (const Window& w : g_out)
        Parts(w.root, false, parts, all);
    std::unordered_map<u32, u32> keep;
    for (u32 c : all)
    {
        u32 vt = 0;
        const auto had = g_unpicked.find(c);
        if (R32(c, vt) && (Set(c, kPickBit, false) || (had != g_unpicked.end() && had->second == vt)))
            keep[c] = vt;
    }
    for (const auto& u : g_unpicked)
        if (!keep.count(u.first) && Valid(u.first, u.second))
            Set(u.first, kPickBit, true);
    g_unpicked.swap(keep);
    for (u32 c : parts)
    {
        u32 vt = 0;
        u8 st = 0;
        if (R32(c, vt) && R8(c + kState, st) && Set(c, kDrawnBit, false))
            g_undrawn.push_back({c, vt, static_cast<u8>(st & kShownBit)});
    }
}

bool Host(u32 ctl, bool on, const float* at)
{
    for (size_t i = g_hosted.size(); i-- > 0;)
        if (g_hosted[i].ctl == ctl)
            GiveHome(g_hosted[i]), g_hosted.erase(g_hosted.begin() + static_cast<std::ptrdiff_t>(i));
    if (!on)
        return true;
    Hosted h = {ctl, 0, false, {}, {}};
    if (!ctl || !R32(ctl, h.vt) || !Valid(ctl, h.vt) || !RBytes(ctl + kPos, h.home, sizeof(h.home)) ||
        std::none_of(g_out.begin(), g_out.end(), [&](const Window& w) { return w.root != ctl && IsAncestor(w.root, ctl); }))
        return false;
    if (at)
    {
        const float told[3] = {at[0], at[1], 0};
        float is[3] = {};
        if (!SetPosition(ctl, told) || !RBytes(ctl + kPos, is, sizeof(is)))
            return false;
        for (int i = 0; i < 3; ++i)
            h.adds[i] = is[i] - told[i];
        const float p[3] = {at[0] - h.adds[0], at[1] - h.adds[1], h.home[2] - h.adds[2]};
        h.moved = SetPosition(ctl, p); // (its depth as it was)
    }
    g_hosted.push_back(h);
    return true;
}

bool Out(u32 root)
{
    return std::any_of(g_out.begin(), g_out.end(), [&](const Window& w) { return w.root == root; });
}

std::string Report()
{
    std::ostringstream o;
    const auto line = [&](const char* what, u32 c)
    {
        char name[33] = {};
        float p[3] = {};
        u8 st = 0;
        RBytes(c + kName, name, 32), RBytes(c + kPos, p, sizeof(p)), R8(c + kState, st);
        o << "\n" << what << " " << name << " 0x" << std::hex << c << " state=0x" << static_cast<int>(st) << std::dec << " at " << p[0] << " " << p[1] << " " << p[2];
    };
    o << "out=" << g_out.size() << " hosted=" << g_hosted.size() << " unpicked=" << g_unpicked.size();
    for (const Window& w : g_out)
        line("window", w.root);
    for (const Hosted& h : g_hosted)
        line("hosted", h.ctl);
    return o.str();
}
} // namespace sight
