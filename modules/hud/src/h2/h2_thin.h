// A LINE'S PLACES THE PICTURE DOES NOT MISS, LEFT OUT (h2_navline.cpp Shape::Thin): as many as the straight way from one kept to the next passes within
// `off` px of, on both edges of the ribbon. Each place is looked at once or twice, however long and straight the run: what the straight way may be is
// carried along as a wedge of directions from the last one kept - a place `r` px off (over `off`) allows those within asin(off / r) of its own - , and the
// next end serves when it lies in both edges' wedges, no nearer than the farthest place before it (a fold is kept).
// (Until 23 Dec 2026 every place between was tested again for every end tried: a straight way of 60 km seen end-on took 0.9 s a frame.)
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_paint.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace h2
{
struct ThinPlace
{
    P mid, edge[2];   // on the screen, px: the line's middle there, the ribbon's two edges
    float step = 0;   // the farthest a kept one may stand from the next (px)
    float depth = 1;  // ahead of the camera (m)
    bool deep = false; // ... and none so much deeper than the one before it as `ratio` says
};
// the directions from an anchor that pass every place so far within `off`
class ThinWedge
{
  public:
    void From(P at, float off)
    {
        // (an end a small share of `off` nearer than the farthest place still passes it within `off`: the wedges are that much narrower)
        at_ = at, slack_ = 0.1f * off, off_ = off * 0.99499f, far_ = 0, any_ = none_ = false;
    }
    void Take(P q)
    {
        const P o{q.x - at_.x, q.y - at_.y};
        const float r2 = o.x * o.x + o.y * o.y, r = sqrtf(r2);
        far_ = std::max(far_, r);
        if (r <= off_ || none_)
            return;
        const float s = off_ / r, c = sqrtf(1 - s * s);
        const P lo{o.x * c + o.y * s, o.y * c - o.x * s}, hi{o.x * c - o.y * s, o.y * c + o.x * s};
        if (!any_)
            return lo_ = lo, hi_ = hi, any_ = true, void();
        if (Dot(o, {lo_.x + hi_.x, lo_.y + hi_.y}) <= 0) // (back past the anchor)
            return none_ = true, void();
        if (Cross(lo_, lo) > 0)
            lo_ = lo;
        if (Cross(hi, hi_) > 0)
            hi_ = hi;
        none_ = Cross(lo_, hi_) < 0;
    }
    bool Serves(P q) const // (the straight way from the anchor to q)
    {
        const P d{q.x - at_.x, q.y - at_.y};
        if (none_ || sqrtf(d.x * d.x + d.y * d.y) < far_ - slack_)
            return false;
        return !any_ || (Cross(lo_, d) >= 0 && Cross(d, hi_) >= 0 && Dot(d, {lo_.x + hi_.x, lo_.y + hi_.y}) > 0);
    }

  private:
    static float Cross(P a, P b) { return a.x * b.y - a.y * b.x; }
    static float Dot(P a, P b) { return a.x * b.x + a.y * b.y; }
    P at_, lo_, hi_;
    float off_ = 0, slack_ = 0, far_ = 0;
    bool any_ = false, none_ = false;
};
// the places kept, in order, the first and the last among them; `looks`: how many ends were tried (a test's)
inline std::vector<size_t> Thinned(const std::vector<ThinPlace>& v, float off, float ratio, size_t* looks = nullptr)
{
    std::vector<size_t> out;
    if (v.empty())
        return out;
    out.push_back(0);
    size_t tried = 0;
    for (size_t i = 0; i + 1 < v.size();)
    {
        ThinWedge way[2];
        for (int z = 0; z < 2; ++z)
            way[z].From(v[i].edge[z], off);
        size_t j = i + 1;
        for (; j + 1 < v.size(); ++j) // (is v[j] needed between v[i] and v[j + 1]?)
        {
            const ThinPlace& to = v[j + 1];
            ++tried;
            if (hypotf(v[i].mid.x - to.mid.x, v[i].mid.y - to.mid.y) > std::min(v[i].step, to.step) ||
                (v[i].deep && std::max(v[i].depth, to.depth) > ratio * std::min(v[i].depth, to.depth)))
                break;
            way[0].Take(v[j].edge[0]), way[1].Take(v[j].edge[1]);
            if (!way[0].Serves(to.edge[0]) || !way[1].Serves(to.edge[1]))
                break;
        }
        out.push_back(j), i = j;
    }
    if (looks)
        *looks = tried;
    return out;
}
} // namespace h2
