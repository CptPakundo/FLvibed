// FLvibed design bench - the rules over a sequence of frames (audit 321_ section 4, unit B4): what HUD 2 drew in each
// frame of a clip (recorded frames in a row) or a timeline (the frame stepped on the bench), as the kit's recorder gives
// it (core\ui\hud2_kit.h Drawn: kind, box, alpha, tag), judged as a sequence:
//   T1  anything visible for fewer than 3 frames (it appears and is gone again; the sequence's first and last frames
//       are not judged: what stands there may have stood before or after);
//   T3  a jump with no event: an item that stays drawn moves by more than 0.02 H in one frame while no event came in
//       that frame or the one before (an ease moves a little each frame; a placement that changes at once on its own
//       is the fault);
//   T4  never settles: in a stretch with no event, longer than the settle window (2 s), the frames after the window
//       still change (an item moves more than 0.5 px, or one comes or goes) up to the stretch's last second; the number
//       of distinct layouts met says whether it cycles;
//   T5  how fast things flash: TOLD, never a finding (Told: the maintainer knows no limit, OW 602, 882, 2357 "Nope, that's your
//       invented rule"): each part's (a tag's first word) most flashes in any one second, a flash being a pair of opposing
//       changes of 0.1 or more in opacity. An item's alpha is what its subject gives (the arch's: opacity x luminance over
//       the brightest quarter of its part, timeline.cpp ArchItems).
// Items tied to the scene (the target's and the other objects' marks: centre.h kTiedTags; the ring's marks at a world
// bearing: the last hit's, the tail's, the missiles') move with the world: T3 and T4 skip them. Pure: no kit, no file, no clock (tests\unit\bench_sequence_test.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace benchseq
{
// One drawn item of one frame.
struct Item
{
    char kind = 0;     // the recorder's: 'P' plate, 'T' text, 'G' glyph, 'K' keycap, 'A' arc, 'I' icon, 'S' shape
    std::string tag;   // the recorder's tag ("" none)
    int glyph = -1;    // a glyph's id
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float alpha = 0;   // as drawn, 0..1
    std::string text;  // (UTF-8; shown in findings, not part of the identity: a number that changes is the same item)
    std::string key;   // Keys() fills it: kind, tag, glyph and the item's place among those of its kind and tag
};
struct Frame
{
    double t = 0;                    // seconds from the sequence's start
    std::vector<Item> items;
    std::vector<std::string> events; // what came in this frame from outside (a timeline's event, a clip's input that changed)
    // what changed in the frame's input from inside the run (a timeline's modelled neighbour answering HUD 2's last frame:
    // the subtitles' panel moving). T3 lets these move things (an input changed); T4's stretches are not cut by them (a
    // loop between HUD 2 and its neighbour is what never settles)
    std::vector<std::string> inputs;
};
struct Rules
{
    float visibleAlpha = 0.02f; // drawn at least this opaque = visible
    float popAlpha = 0.25f;     // T1 and T4: an item that comes or goes counts when it stood at least this opaque (a fade
                                // in or out, a pulse's faint tail, is an animation)
    int shortFrames = 3;        // T1: visible for fewer frames than this
    float jumpH = 0.02f;        // T3: a move larger than this share of H in one frame
    double settleSec = 2.0;     // T4: the settle window after an event
    double settleSpread = 0;    // ... and the changes after it must lie this far apart to be no settling, first to last (a panel
                                // that closes by its own clock, seconds after what opened it, is one change and then still)
    float stillPx = 0.5f;       // T4: a move up to this is still
    float flashSwing = 0.1f;    // T5: an opacity change counted as one change of a flash
    // (centre.h kTiedTags, and the ring's marks set at a world bearing - the last hit's side, the tail ship's, the homing
    // missiles': they turn with the scene, as the engine's flight clips showed, bench E3 audit 338_)
    std::vector<std::string> tiedTags = {"target.mark", "target.others", "ring.hit", "ring.tail", "ring.missiles"};
    double judgeFrom = 0; // T1, T3 judge and T5 counts from this time on (a timeline drawn at another size than its stage: the
                          // first frames are the resize's settling, not the code's behaviour)
};
struct Finding
{
    std::string rule;  // "T1", "T3", "T4"
    int from = 0, to = 0; // frames (inclusive)
    std::string key;   // the item it is about
    std::string what;  // one line
};
// T5's: a part that flashes, its most flashes in any one second, the seconds of the first and the last of them
struct Told
{
    std::string part;
    int most = 0;
    double from = 0, to = 0;
};

// What an item is, whatever its place: its kind and tag, a glyph's id, and a text's words when they hold no digit (a
// prompt's label stays itself; a number that changes is the same read-out).
inline std::string BaseOf(const Item& it)
{
    std::string base = std::string(1, it.kind ? it.kind : '?') + ":" + it.tag;
    if (it.kind == 'G')
        base += "/g" + std::to_string(it.glyph);
    if ((it.kind == 'T' || it.kind == 'K') && !it.text.empty() && it.text.find_first_of("0123456789") == std::string::npos)
        base += ":" + it.text;
    return base;
}
inline float EdgeMoved(const Item& a, const Item& b);
// Links the frames' visible items into tracks: each visible item of a frame takes the track of the nearest unmatched
// visible item of the same base in the frame before (the closest pairs first, so a faint pulse beside a panel never takes
// the panel's track), else a new one. Fills each item's key "<base>@<track>"; an item drawn below `visibleAlpha` (a
// pulse's faint tail) gets "<base>~" and no track.
inline void Link(std::vector<Frame>& frames, float visibleAlpha = 0.02f)
{
    int next = 0;
    for (size_t k = 0; k < frames.size(); ++k)
    {
        std::vector<Item>& cur = frames[k].items;
        std::vector<std::string> base(cur.size());
        std::vector<int> track(cur.size(), -1);
        for (size_t i = 0; i < cur.size(); ++i)
            base[i] = BaseOf(cur[i]);
        if (k > 0)
        {
            const std::vector<Item>& prev = frames[k - 1].items;
            struct Pair
            {
                float d;
                size_t i, j;
            };
            std::vector<Pair> pairs;
            std::map<std::string, std::vector<size_t>> prevBy;
            for (size_t j = 0; j < prev.size(); ++j)
                if (prev[j].alpha >= visibleAlpha)
                    prevBy[BaseOf(prev[j])].push_back(j);
            for (size_t i = 0; i < cur.size(); ++i)
                if (cur[i].alpha >= visibleAlpha)
                    if (auto it = prevBy.find(base[i]); it != prevBy.end())
                        for (size_t j : it->second)
                            pairs.push_back({EdgeMoved(prev[j], cur[i]), i, j});
            std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.d < b.d || (a.d == b.d && (a.i < b.i || (a.i == b.i && a.j < b.j))); });
            std::vector<bool> usedPrev(prev.size(), false);
            for (const Pair& p : pairs)
                if (track[p.i] < 0 && !usedPrev[p.j])
                {
                    const std::string& pk = prev[p.j].key;
                    track[p.i] = atoi(pk.c_str() + pk.rfind('@') + 1), usedPrev[p.j] = true;
                }
        }
        for (size_t i = 0; i < cur.size(); ++i)
            cur[i].key = cur[i].alpha < visibleAlpha ? base[i] + "~" : base[i] + "@" + std::to_string(track[i] >= 0 ? track[i] : next++);
    }
}

inline std::string Num(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.4g", v);
    return b;
}
inline bool TiedTag(const Rules& r, const std::string& tag)
{
    for (const std::string& t : r.tiedTags)
        if (tag == t || (tag.size() > t.size() && tag.compare(0, t.size(), t) == 0 && tag[t.size()] == '.'))
            return true;
    return false;
}
inline std::string PartOf(const Item& it)
{
    const size_t dot = it.tag.find('.');
    return it.tag.empty() ? std::string("(untagged ") + it.kind + ")" : it.tag.substr(0, dot);
}
inline bool Visible(const Rules& r, const Item& it) { return it.alpha >= r.visibleAlpha && it.x1 > it.x0 - 1e-3f && it.y1 > it.y0 - 1e-3f; }
inline std::string Label(const Item& it) { return it.key + (it.text.empty() ? "" : " \"" + it.text + "\""); }

// The frame index of each item key, visible ones only: key -> item.
inline std::map<std::string, const Item*> VisibleMap(const Rules& r, const Frame& f)
{
    std::map<std::string, const Item*> m;
    for (const Item& it : f.items)
        if (Visible(r, it))
            m[it.key] = &it;
    return m;
}
// The largest of a move's translation in x and y (the smaller edge move of each axis: a text whose width changes moves one
// edge, not the item).
inline float Moved(const Item& a, const Item& b)
{
    const float dx = std::min(std::fabs(a.x0 - b.x0), std::fabs(a.x1 - b.x1));
    const float dy = std::min(std::fabs(a.y0 - b.y0), std::fabs(a.y1 - b.y1));
    return std::max(dx, dy);
}
inline float EdgeMoved(const Item& a, const Item& b)
{
    return std::max(std::max(std::fabs(a.x0 - b.x0), std::fabs(a.x1 - b.x1)), std::max(std::fabs(a.y0 - b.y0), std::fabs(a.y1 - b.y1)));
}
// T4's move: a readout (a text with digits, whose words are no part of its track: BaseOf) that shows a new value stays in its
// place while one of its anchors does - its left edge, its right edge or its centre - and its rows do: its box follows the
// digits' widths (the engine's cruise clip, bench E3: the target card's distance and the ring's speed counting). Else EdgeMoved.
inline float LayoutMoved(const Item& a, const Item& b)
{
    const bool readout = (a.kind == 'T' || a.kind == 'K') && a.kind == b.kind && a.text != b.text &&
                         a.text.find_first_of("0123456789") != std::string::npos && b.text.find_first_of("0123456789") != std::string::npos;
    if (!readout)
        return EdgeMoved(a, b);
    const float dy = std::max(std::fabs(a.y0 - b.y0), std::fabs(a.y1 - b.y1));
    const float dx = std::min(std::min(std::fabs(a.x0 - b.x0), std::fabs(a.x1 - b.x1)), std::fabs((a.x0 + a.x1) - (b.x0 + b.x1)) * 0.5f);
    return std::max(dx, dy);
}

// A light's changes of `swing` or more, each from its last extreme: the frame and whether it rose (1) or fell (-1)
struct Swing
{
    int frame, dir;
};
inline std::vector<Swing> Swings(const std::vector<double>& light, double swing)
{
    std::vector<Swing> out;
    double base = light.empty() ? 0 : light[0];
    int dir = 0;
    for (size_t k = 1; k < light.size(); ++k)
    {
        const double d = light[k] - base;
        const int way = d > 0 ? 1 : d < 0 ? -1 : 0;
        if (way != 0 && way == dir)
            base = light[k];
        else if (std::fabs(d) >= swing)
            out.push_back({static_cast<int>(k), way}), dir = way, base = light[k];
    }
    return out;
}
// The most of `at` (seconds, rising) in any one second, a second half open
inline Told MostInASecond(const std::string& part, const std::vector<double>& at)
{
    Told t;
    t.part = part;
    for (size_t i = 0; i < at.size(); ++i)
    {
        size_t j = i;
        while (j + 1 < at.size() && at[j + 1] - at[i] < 1.0 - 1e-6)
            ++j;
        if (static_cast<int>(j - i + 1) > t.most)
            t.most = static_cast<int>(j - i + 1), t.from = at[i], t.to = at[j];
    }
    return t;
}
inline std::string Words(const std::vector<Told>& told)
{
    std::string s;
    for (const Told& t : told)
        s += (s.empty() ? "" : ", ") + t.part + " " + std::to_string(t.most) + " (t " + Num(t.from) + ".." + Num(t.to) + ")";
    return "T5, the most flashes in one second, told, no limit: " + (s.empty() ? std::string("nothing flashes") : s);
}

// T1, T3, T4 over `frames` (keys filled) of a screen H high, and T5's numbers into `told`, the fastest first; `which` the rules
// asked ("T1".."T5"; empty: all).
inline void Check(const std::vector<Frame>& frames, int H, const Rules& r, const std::set<std::string>& which, std::vector<Finding>& out,
                  std::vector<Told>& told)
{
    auto asked = [&](const char* k) { return which.empty() || which.count(k) > 0; };
    const int n = static_cast<int>(frames.size());
    if (n == 0)
        return;
    std::vector<std::map<std::string, const Item*>> vis;
    vis.reserve(frames.size());
    for (const Frame& f : frames)
        vis.push_back(VisibleMap(r, f));
    std::set<std::string> keys;
    for (const auto& m : vis)
        for (const auto& kv : m)
            keys.insert(kv.first);
    auto eventAt = [&](int k) { return k >= 0 && k < n && !frames[k].events.empty(); };

    // ---- T1: a run of visible frames shorter than shortFrames, not touching the sequence's ends
    if (asked("T1"))
        for (const std::string& key : keys)
        {
            int k = 0;
            while (k < n)
            {
                if (!vis[k].count(key))
                {
                    ++k;
                    continue;
                }
                int e = k;
                while (e + 1 < n && vis[e + 1].count(key))
                    ++e;
                const int len = e - k + 1;
                float peak = 0;
                for (int q = k; q <= e; ++q)
                    peak = std::max(peak, vis[q].at(key)->alpha);
                if (k > 0 && e < n - 1 && len < r.shortFrames && peak >= r.popAlpha && frames[k].t >= r.judgeFrom - 1e-9)
                    out.push_back({"T1", k, e, key,
                                   "visible for " + std::to_string(len) + " frame" + (len > 1 ? "s" : "") + " (t " + Num(frames[k].t) +
                                       " s): " + Label(*vis[k].at(key))});
                k = e + 1;
            }
        }

    // ---- T3: a jump with no event or input change in that frame or the one before; a jump, not an ease: the item moves
    // in that frame by more than four times what it moved in the frame before and in the one after (an ease or a slide
    // moves alike from frame to frame)
    if (asked("T3"))
    {
        const float J = r.jumpH * static_cast<float>(H);
        auto changed = [&](int k) { return eventAt(k) || (k >= 0 && k < n && !frames[k].inputs.empty()); };
        auto stepOf = [&](int k, const std::string& key) -> float { // the move into frame k, 0 where the item is not in both
            if (k <= 0 || k >= n)
                return 0;
            auto a = vis[k - 1].find(key), b = vis[k].find(key);
            return a == vis[k - 1].end() || b == vis[k].end() ? 0.0f : Moved(*a->second, *b->second);
        };
        for (int k = 1; k < n; ++k)
        {
            if (changed(k) || changed(k - 1) || frames[k - 1].t < r.judgeFrom - 1e-9)
                continue;
            for (const auto& kv : vis[k])
            {
                auto was = vis[k - 1].find(kv.first);
                if (was == vis[k - 1].end() || TiedTag(r, kv.second->tag))
                    continue;
                const float d = Moved(*was->second, *kv.second);
                if (d > J && stepOf(k - 1, kv.first) * 4 < d && stepOf(k + 1, kv.first) * 4 < d)
                    out.push_back({"T3", k - 1, k, kv.first,
                                   "moved " + Num(d) + " px in one frame (t " + Num(frames[k].t) + " s) with no event: " + Label(*kv.second) +
                                       " from (" + Num(was->second->x0) + ", " + Num(was->second->y0) + ") to (" + Num(kv.second->x0) +
                                       ", " + Num(kv.second->y0) + ")"});
            }
        }
    }

    // ---- T4: every stretch with no event longer than the settle window: the frames after the window are still
    if (asked("T4"))
    {
        std::vector<int> starts{0};
        for (int k = 1; k < n; ++k)
            if (eventAt(k))
                starts.push_back(k);
        for (size_t s = 0; s < starts.size(); ++s)
        {
            const int a = starts[s], b = s + 1 < starts.size() ? starts[s + 1] - 1 : n - 1; // the stretch [a, b]
            int from = a;
            while (from <= b && frames[from].t - frames[a].t < r.settleSec)
                ++from;
            if (from >= b) // (shorter than the window, or nothing after it: not judged)
                continue;
            int moving = 0, firstMove = -1, lastMove = -1;
            std::map<std::string, int> movers;
            std::set<std::string> layouts;
            for (int k = from; k <= b; ++k)
            {
                std::string sig;
                std::vector<std::string> parts;
                for (const auto& kv : vis[k])
                    if (!TiedTag(r, kv.second->tag) && kv.second->alpha >= r.popAlpha)
                    {
                        const Item& it = *kv.second;
                        char bf[64];
                        snprintf(bf, sizeof bf, " %.0f %.0f %.0f %.0f;", it.x0, it.y0, it.x1, it.y1);
                        parts.push_back(BaseOf(it) + bf);
                    }
                std::sort(parts.begin(), parts.end());
                for (const std::string& p : parts)
                    sig += p;
                layouts.insert(sig);
                if (k == from)
                    continue;
                bool moved = false;
                for (const auto& kv : vis[k])
                {
                    if (TiedTag(r, kv.second->tag))
                        continue;
                    auto was = vis[k - 1].find(kv.first);
                    if (was == vis[k - 1].end() ? kv.second->alpha >= r.popAlpha : LayoutMoved(*was->second, *kv.second) > r.stillPx)
                        moved = true, ++movers[kv.first];
                }
                for (const auto& kv : vis[k - 1])
                    if (!TiedTag(r, kv.second->tag) && !vis[k].count(kv.first) && kv.second->alpha >= r.popAlpha)
                        moved = true, ++movers[kv.first];
                if (moved)
                {
                    ++moving;
                    if (firstMove < 0)
                        firstMove = k;
                    lastMove = k;
                }
            }
            // still changing at the stretch's end (in its last half settle window): never settled; a change after the
            // window that then stays still (an animation that ends late) is no finding
            if (!moving || frames[lastMove].t - frames[firstMove].t < r.settleSpread || frames[b].t - frames[from].t < r.settleSec * 0.5 || frames[b].t - frames[lastMove].t > r.settleSec * 0.5)
                continue;
            std::vector<std::pair<int, std::string>> top;
            for (const auto& kv : movers)
                top.push_back({kv.second, kv.first});
            std::sort(top.begin(), top.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
            std::string names;
            for (size_t i = 0; i < top.size() && i < 4; ++i)
            {
                std::string label = top[i].second;
                for (int k = firstMove; k <= lastMove; ++k)
                    if (auto it = vis[k].find(top[i].second); it != vis[k].end())
                    {
                        label = Label(*it->second);
                        break;
                    }
                names += (i ? "; " : "") + label + " (" + std::to_string(top[i].first) + " frames)";
            }
            out.push_back({"T4", from, b, top.empty() ? "" : top[0].second,
                           "never settles: " + Num(frames[from].t - frames[a].t) + " s after " + (a == 0 ? std::string("the start") : "the event at t " + Num(frames[a].t) + " s") +
                               ", " + std::to_string(moving) + " of " + std::to_string(b - from) + " frame steps still change (t " + Num(frames[firstMove].t) +
                               ".." + Num(frames[lastMove].t) + " s), " + std::to_string(layouts.size()) + " distinct layouts; moving: " + names});
        }
    }

    // ---- T5: how fast each part flashes, told
    if (asked("T5"))
    {
        std::map<std::string, std::vector<Swing>> byPart;
        std::vector<double> lights(static_cast<size_t>(n));
        for (const std::string& key : keys)
        {
            std::string part;
            for (int k = 0; k < n; ++k)
            {
                const auto it = vis[k].find(key);
                lights[static_cast<size_t>(k)] = it != vis[k].end() ? it->second->alpha : 0.0;
                if (it != vis[k].end() && part.empty())
                    part = PartOf(*it->second);
            }
            for (const Swing& s : Swings(lights, r.flashSwing))
                byPart[part].push_back(s);
        }
        for (auto& pc : byPart)
        {
            // (a part's items that change one way at once are one change of it)
            std::stable_sort(pc.second.begin(), pc.second.end(), [](const Swing& x, const Swing& y) { return x.frame < y.frame; });
            std::vector<double> at; // a flash: a pair of opposing changes (at its second)
            int dir = 0, changes = 0;
            for (const Swing& s : pc.second)
                if (s.dir != dir && frames[s.frame].t >= r.judgeFrom - 1e-9)
                    if (dir = s.dir, ++changes % 2 == 0)
                        at.push_back(frames[s.frame].t);
            if (const Told t = MostInASecond(pc.first, at); t.most)
                told.push_back(t);
        }
        std::stable_sort(told.begin(), told.end(), [](const Told& x, const Told& y) { return x.most > y.most; });
    }
}
} // namespace benchseq
