// The HUD's positions per install and the rebase of a capture's records (layout.h). HudShift's rules are read in its source,
// research\repos\HudShift\HudShift.cpp v2.12 (Jason Hood): the line numbers below are that file's.
#include "layout.h"
#include "model.h"
#include "../safefmt.h"
#include "runtime.h" // (PluginLoads: the routes the game loads a plugin on)

#include <cmath>
#include <set>
#include <sstream>

namespace classic
{
namespace
{
std::string LTrim(std::string s)
{
    s.erase(0, s.find_first_not_of(" \t"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    return s;
}
std::string LLower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::vector<std::string> Fields(const std::string& v)
{
    std::vector<std::string> out;
    std::stringstream ss(v);
    std::string f;
    while (std::getline(ss, f, ','))
        out.push_back(LTrim(f));
    return out;
}
float ExeFloat(const std::string& root, u32 addr, bool& ok)
{
    u32 d = 0;
    ok = ExeDword(root, addr, d);
    float f = 0;
    memcpy(&f, &d, 4);
    if (ok && (!std::isfinite(f) || std::fabs(f) > 16))
        ok = false;
    return f;
}
} // namespace

HudShiftIni ParseHudShift(const std::string& text)
{
    HudShiftIni hs;
    std::stringstream in(text);
    std::string line, header, group;
    bool inGroup = false, inShift = false;
    int lineNo = 0;
    while (std::getline(in, line))
    {
        ++lineNo;
        const size_t semi = line.find(';');
        const std::string comment = semi == std::string::npos ? "" : LLower(LTrim(line.substr(semi + 1)));
        line = LTrim(line.substr(0, semi));
        if (line.empty())
            continue;
        if (line[0] == '[')
        {
            header = LLower(LTrim(line.substr(1, line.find(']') - 1)));
            inGroup = header == "group", inShift = header == "hudshift"; // ("[;HUDShift]" is another header: ignored)
            group.clear();
            if (inGroup) // a group's nickname comes inside it: items are tagged once it is read (lines 196-201)
                group = "#" + std::to_string(hs.items.size());
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = LLower(LTrim(line.substr(0, eq)));
        const std::vector<std::string> f = Fields(line.substr(eq + 1));
        auto empty = [&](size_t i) { return i >= f.size() || f[i].empty(); };
        if (inGroup)
        {
            if (key == "nickname" && !empty(0))
            {
                const std::string temp = group;
                group = LLower(f[0]);
                // a later group of the same nickname replaces the earlier in the map (line 243): the earlier's values stay
                // written but are no longer shifted, so its items are renamed out of the way
                for (HudShiftItem& it : hs.items)
                    if (it.group == group)
                        it.group += "#replaced";
                hs.location.erase(group), hs.subgroups.erase(group);
                for (HudShiftItem& it : hs.items) // the items read before the nickname line
                    if (it.group == temp)
                        it.group = group;
                if (auto l = hs.location.find(temp); l != hs.location.end())
                    hs.location[group] = l->second, hs.location.erase(temp);
                if (auto s = hs.subgroups.find(temp); s != hs.subgroups.end())
                    hs.subgroups[group] = s->second, hs.subgroups.erase(temp);
            }
            else if (key == "location") // (lines 202-213)
                for (const std::string& loc : f)
                {
                    const std::string l = LLower(loc);
                    hs.location[group] |= l == "top" ? 1 : l == "bottom" ? 2 : l == "left" ? 4 : l == "right" ? 8 : 0;
                }
            else if (key == "group" && !empty(0))
                hs.subgroups[group].push_back(LLower(f[0]));
            else if (key == "position") // x address, x, y address, y, scale (lines 220-241)
            {
                const float scale = empty(4) ? 1.0f : static_cast<float>(atof(f[4].c_str()));
                if (!empty(0))
                    hs.items.push_back({static_cast<u32>(strtol(f[0].c_str(), nullptr, 16)), empty(1) ? 0.0f : static_cast<float>(atof(f[1].c_str())), scale, true, group, comment, lineNo});
                if (!empty(2))
                    hs.items.push_back({static_cast<u32>(strtol(f[2].c_str(), nullptr, 16)), empty(3) ? 0.0f : static_cast<float>(atof(f[3].c_str())), scale, false, group, comment, lineNo});
            }
        }
        else if (inShift) // (lines 250-283)
        {
            HudShiftIni::Directive d;
            d.name = key;
            d.emptyDx = empty(0);
            d.dx = d.emptyDx ? 0.0f : static_cast<float>(atof(f[0].c_str()));
            d.dy = empty(1) ? 0.0f : static_cast<float>(atof(f[1].c_str()));
            d.hasLimit = !empty(2);
            d.limit = d.hasLimit ? static_cast<float>(atof(f[2].c_str())) : 0.0f;
            d.hasHeight = d.hasLimit, d.height = d.hasLimit ? atoi(f[2].c_str()) : 0; // (a group's third field is a height: GaugeBars)
            hs.directives.push_back(d);
        }
    }
    hs.read = true;
    return hs;
}

HudShiftIni ReadHudShift(const std::string& root)
{
    HudShiftIni hs;
    // loaded on any route the game has (runtime.cpp): dacom.ini [Libraries] on DACOM's path (its shifts once, at start), or
    // freelancer.ini [Initial SP DLLs] (its readme: "the shifts will be applied every time a game is loaded"; its
    // CreateInstance calls Shift: research\tools\adoxa\hudshift\HudShift.cpp:306); either way in force in flight
    std::string route;
    const bool loaded = PluginLoads(root, "hudshift.dll", &route);
    std::ifstream f(Wide(root + "\\DATA\\INTERFACE\\HudShift.ini")); // (HudShift.cpp line 157: "../data/interface/hudshift.ini")
    if (loaded && f)
    {
        hs = ParseHudShift(std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
        hs.loaded = true;
        int groups = 0;
        std::set<std::string> g;
        for (const HudShiftItem& it : hs.items)
            g.insert(it.group);
        groups = static_cast<int>(g.size());
        hs.how = "HudShift.dll loaded (" + route + "): DATA\\INTERFACE\\HudShift.ini, " + std::to_string(groups) + " groups, " +
                 std::to_string(hs.items.size()) + " addresses, " + std::to_string(hs.directives.size()) + " [HUDShift] entries";
    }
    else
        hs.how = loaded ? "HudShift.dll loaded (" + route + ") but no DATA\\INTERFACE\\HudShift.ini: the exe's own positions"
                        : "HudShift.dll not loaded by the game (not listed, or not found where the game looks: the plugins' lines say which): the exe's own positions";
    return hs;
}

void LiveValues(const std::string& root, const HudShiftIni& hs, int w, int h, const std::vector<u32>& addrs, std::map<u32, float>& out,
                std::string& how)
{
    out.clear();
    int unknown = 0;
    std::string firstUnknown;
    for (const u32 a : addrs)
    {
        bool ok = false;
        float v = 0;
        if (a == 0x4D8BEC) // the filler HudShift moves the bar's shared x into (lines 168-172); the exe's own reads [0x4D8B5F]
        {
            if (hs.loaded)
                v = 0.02f, ok = true;
            else
            {
                u32 p = 0;
                if (ExeDword(root, 0x4D8B5F, p))
                    v = ExeFloat(root, p, ok);
            }
        }
        else
            v = ExeFloat(root, a, ok);
        if (ok)
            out[a] = v;
        else if (!unknown++)
        {
            char b[16];
            sprintf_s(b, "0x%X", a);
            firstUnknown = b;
        }
    }
    if (hs.loaded)
    {
        // first pass: every position's absolute value written (lines 225-239)
        for (const HudShiftItem& it : hs.items)
            out[it.addr] = it.value;
        // the shifts, in the [HUDShift] entries' order (lines 248-283); each `*addr += delta * scale` (line 96)
        auto shiftGroup = [&](const std::string& g, float dx, float dy, auto& self, int depth) -> void {
            if (depth > 16)
                return;
            for (const HudShiftItem& it : hs.items)
                if (it.group == g && (it.x ? dx : dy) != 0)
                    out[it.addr] += (it.x ? dx : dy) * it.scale;
            if (auto s = hs.subgroups.find(g); s != hs.subgroups.end())
                for (const std::string& sub : s->second)
                    self(sub, dx, dy, self, depth + 1);
        };
        std::set<std::string> groups;
        for (const HudShiftItem& it : hs.items)
            groups.insert(it.group);
        for (const auto& l : hs.location)
            groups.insert(l.first);
        for (const HudShiftIni::Directive& d : hs.directives)
        {
            if (d.name == "horizontal")
            {
                float dx = d.dx;
                if (dx == 0)
                {
                    dx = (static_cast<float>(w) / h - 4.0f / 3) * 0.3825f; // (line 263)
                    if (d.hasLimit)
                        dx = (std::min)(dx, d.limit);
                }
                for (const std::string& g : groups)
                {
                    auto l = hs.location.find(g);
                    const int loc = l == hs.location.end() ? 0 : l->second;
                    if (dx != 0 && (loc & (4 | 8)))
                        for (const HudShiftItem& it : hs.items)
                            if (it.group == g && it.x)
                                out[it.addr] += ((loc & 4) ? -dx : dx) * it.scale;
                }
            }
            else if (d.name == "vertical")
            {
                for (const std::string& g : groups)
                {
                    auto l = hs.location.find(g);
                    const int loc = l == hs.location.end() ? 0 : l->second;
                    if (d.dx != 0 && (loc & (1 | 2)))
                        for (const HudShiftItem& it : hs.items)
                            if (it.group == g && !it.x)
                                out[it.addr] += ((loc & 1) ? d.dx : -d.dx) * it.scale;
                }
            }
            else if (d.name != "gaugebars" || !d.hasHeight || d.height == h) // (lines 277-280; GaugeBars' own double is not a position item)
                shiftGroup(d.name, d.dx, d.dy, shiftGroup, 0);
        }
    }
    how = hs.how + "; " + std::to_string(out.size()) + " addresses known" +
          (unknown ? ", " + std::to_string(unknown) + " not readable as the exe's own position (first " + firstUnknown + ")" : std::string());
}

RebaseResult Rebase(Capture& cap, const std::string& fromRoot, const std::string& toRoot, int w, int h)
{
    RebaseResult r;
    const HudShiftIni a = ReadHudShift(fromRoot), b = ReadHudShift(toRoot);
    std::map<u32, bool> axis;        // address -> x
    std::map<u32, std::string> note; // address -> its line's comment (lower case)
    std::map<u32, u32> pair;         // address -> the other component's address on the same `position` line
    for (const HudShiftIni* hs : {&a, &b})
        for (size_t i = 0; i < hs->items.size(); ++i)
        {
            const HudShiftItem& it = hs->items[i];
            axis.emplace(it.addr, it.x);
            note[it.addr] += it.note;
            if (it.x && i + 1 < hs->items.size() && !hs->items[i + 1].x && hs->items[i + 1].line == it.line)
                pair[it.addr] = hs->items[i + 1].addr, pair[hs->items[i + 1].addr] = it.addr;
        }
    std::vector<u32> addrs;
    for (const auto& x : axis)
        addrs.push_back(x.first);
    std::map<u32, float> va, vb;
    std::string howA, howB;
    LiveValues(fromRoot, a, cap.w, cap.h, addrs, va, howA);
    LiveValues(toRoot, b, w, h, addrs, vb, howB);
    std::ostringstream rep;
    rep << "rebase from " << fromRoot << " at " << cap.w << "x" << cap.h << " (" << howA << ")\n  to " << toRoot << " at " << w << "x" << h << " ("
        << howB << ")\n";
    int zero = 0;
    std::map<u32, std::array<float, 2>> moved; // control -> how far its place (frame + position) moved
    for (Control& k : cap.controls)
    {
        bool refuse = false;
        std::string why;
        // each field on its own (the position +0xA8, the frame's translation +0x60, the engine pose): a value that equals the
        // source's value at an address takes that address's move; the engine pose (the frame's translation plus the position,
        // 0x5A0880 / 0x55B4A0) moves with its parts when it matches nothing itself
        float d[3][2] = {};
        bool hit[3][2] = {};
        // the candidates: per field and component, every address whose source value the record's value equals, with its move
        std::vector<std::pair<u32, float>> cand[3][2];
        float vals[3][2] = {};
        for (int c = 0; c < 2 && !refuse; ++c)
        {
            vals[0][c] = k.pos[c], vals[1][c] = k.m[9 + c], vals[2][c] = k.hasPose ? k.epos[c] : 0.0f;
            for (int fi = 0; fi < 3 && !refuse; ++fi)
            {
                const float v = vals[fi][c];
                if (std::fabs(v) < 1e-6f)
                {
                    ++zero; // (a 0 is every centred or relative control's: not attributed to an address)
                    continue;
                }
                for (const auto& x : va)
                    if (axis[x.first] == (c == 0) && std::fabs(x.second - v) <= 2e-6f)
                    {
                        auto t = vb.find(x.first);
                        if (t == vb.end())
                        {
                            char buf[120];
                            sprintf_s(buf, "its %s %.6f is the source's 0x%X, which the target's exe does not give", c ? "y" : "x", v, x.first);
                            why = buf, refuse = true;
                            break;
                        }
                        cand[fi][c].push_back({x.first, std::round((t->second - x.second) * 1e6f) / 1e6f});
                    }
            }
        }
        const std::string lname = LLower(k.name);
        auto distinct = [](const std::vector<std::pair<u32, float>>& v) {
            std::set<float> s;
            for (const auto& x : v)
                s.insert(x.second);
            return s;
        };
        for (int c = 0; c < 2 && !refuse; ++c)
            for (int fi = 0; fi < 3 && !refuse; ++fi)
            {
                std::set<float> deltas = distinct(cand[fi][c]);
                if (deltas.size() > 1)
                {
                    // several addresses hold the value and move differently. (1) The one on the same `position` line as an
                    // address the other component's value matched (a line is one control's x and y: HudShift.ini's own pairing)
                    std::set<float> paired;
                    for (const auto& x : cand[fi][c])
                        for (const auto& y : cand[fi][1 - c])
                            if (pair.count(x.first) && pair[x.first] == y.first)
                                paired.insert(x.second);
                    // (2) the one whose ini comment names the control (the install's own annotation, "; NNBackground (nnbox5)")
                    std::set<float> named;
                    for (const auto& x : cand[fi][c])
                        if (auto nt = note.find(x.first); !lname.empty() && nt != note.end())
                        {
                            const size_t at = nt->second.find(lname); // (a whole name: not followed by a letter or digit)
                            if (at != std::string::npos && (at + lname.size() >= nt->second.size() || !isalnum(static_cast<unsigned char>(nt->second[at + lname.size()]))))
                                named.insert(x.second);
                        }
                    // (3) the one that moves as the control's parent moved (a child stays with its parent's group; the tree is
                    // in depth-first order, so the parent is met first)
                    auto p = moved.find(k.parent);
                    const float pd = p == moved.end() ? 0.0f : std::round(p->second[c] * 1e6f) / 1e6f;
                    if (paired.size() == 1)
                        deltas = paired, ++r.byPair;
                    else if (named.size() == 1)
                        deltas = named, ++r.byNote;
                    else if (p != moved.end() && deltas.count(pd))
                        deltas = {pd}, ++r.byParent;
                }
                if (deltas.size() > 1)
                {
                    char buf[64];
                    sprintf_s(buf, " %.6f", vals[fi][c]);
                    why = std::string("its ") + (c ? "y" : "x") + buf + " matches addresses that move differently:";
                    for (const auto& x : cand[fi][c])
                    {
                        sprintf_s(buf, " 0x%X %+.4f", x.first, x.second);
                        why += buf;
                    }
                    refuse = true;
                }
                else if (deltas.size() == 1)
                    d[fi][c] = *deltas.begin(), hit[fi][c] = true;
            }
        if (refuse)
        {
            r.refusedCtl.push_back(k.name);
            ++r.refused;
            rep << "  refused " << k.name << ": " << why << "\n";
            k.drawn = false; // (left out of the picture: fail closed)
            continue;
        }
        moved[k.ctl] = {d[0][0] + d[1][0], d[0][1] + d[1][1]};
        for (int c = 0; c < 2; ++c)
        {
            if (!hit[2][c])
                d[2][c] = d[0][c] + d[1][c];
            if (d[0][c] == 0 && d[1][c] == 0 && d[2][c] == 0)
            {
                ++r.kept;
                continue;
            }
            k.pos[c] += d[0][c], k.m[9 + c] += d[1][c];
            if (k.hasPose)
                k.epos[c] += d[2][c];
            if (k.drawHasPose) // (the mesh draw's pose, capture.h Control::drawPos: the same instance's, the same move)
                k.drawPos[c] += d[2][c];
            ++r.moved;
            rep << benchfmt::Fmt("  moved %s %s: position %+.6f, frame %+.6f\n", k.name.c_str(), c ? "y" : "x", d[0][c], d[1][c]);
        }
    }
    rep << "rebase: " << r.moved << " components moved, " << r.kept << " kept, " << r.refused << " controls refused (" << r.byParent
        << " values several addresses held decided by the parent's move, " << r.byNote << " by the ini's comment naming the control, " << r.byPair
        << " by the other component's address on the same position line); " << zero
        << " zero values not attributed\n";
    r.report = rep.str();
    return r;
}

void ScreenMap::Point(float& x, float& y, float z, float dx, float dy) const
{
    const float d = z < 0 ? -z : 1.0f;
    const float X = (2.0f * x / static_cast<float>(fw) - 1.0f) * d / from[0] + dx;
    const float Y = (1.0f - 2.0f * y / static_cast<float>(fh)) * d / from[5] + dy;
    x = (to[0] * X / d + 1.0f) * 0.5f * static_cast<float>(tw);
    y = (1.0f - to[5] * Y / d) * 0.5f * static_cast<float>(th);
}
float ScreenMap::ScaleX() const { return to[0] / from[0] * static_cast<float>(tw) / static_cast<float>(fw); }
float ScreenMap::ScaleY() const { return to[5] / from[5] * static_cast<float>(th) / static_cast<float>(fh); }
} // namespace classic
