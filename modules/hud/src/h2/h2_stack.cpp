// The place of the held target's block (h2_stack.h).
#include "h2_stack.h"

#include <algorithm>
#include <cmath>

namespace h2
{
bool ClearOf(const EdgeBox& q, const std::vector<KeepOut>& keep, float off, float edge, float W, float H)
{
    if (q.x0 < edge || q.y0 < edge || q.x1 > W - edge || q.y1 > H - edge)
        return false;
    return std::none_of(keep.begin(), keep.end(), [&](const KeepOut& o) {
        return o.circle ? hypotf(o.cx - std::min(q.x1, std::max(q.x0, o.cx)), o.cy - std::min(q.y1, std::max(q.y0, o.cy))) < o.r + off
                        : q.x0 < o.x1 + off && q.x1 > o.x0 - off && q.y0 < o.y1 + off && q.y1 > o.y0 - off;
    });
}
namespace
{
// a disc of radius `r` (its clearance `g` in it) as a block `len` px long from `from` on along one axis meets it: its two ends on the other
// axis, the clearance out again. `along`, `across`: its middle on the two
void HalfAt(float along, float across, float r, float from, float len, float g, float& lo, float& hi)
{
    const float d = std::max(0.0f, std::max(from - along, along - (from + len))), half = d < r ? sqrtf(r * r - d * d) - g : 0;
    lo = across - half, hi = across + half;
}
} // namespace

bool OnBracket(const StackAsk& a, float x0, float y0)
{
    return x0 < a.x + a.half + a.gap && x0 + a.w > a.x - a.half - a.gap && y0 < a.y + a.half && y0 + a.h > a.y - a.half;
}
StackAt PlaceStack(const StackAsk& a, const std::vector<KeepOut>& keep, const StackAt& was)
{
    const float w = a.w, h = a.h, mid = a.x - w / 2, above = a.y - a.half - a.gap - h, under = a.y + a.half + a.gap;
    auto clear = [&](float x0, float y0, float more) { return ClearOf({x0, y0, x0 + w, y0 + h}, keep, a.off + more, a.edge + more, a.W, a.H); };
    auto at = [&](float x0, float y0) { return StackAt{y0 == above ? kStackAbove : y0 == under ? kStackUnder : kStackFree, x0, y0, x0 - mid, y0 - above}; };
    // how far a place is from the one over the bracket's middle: its way there; under the bracket no farther than half the block and half
    // the bracket (it reads there as it does above)
    auto far = [&](const StackAt& p) {
        const float d = hypotf(p.to, p.down);
        return p.side == kStackUnder ? std::min(a.half + w / 2 + fabsf(p.to), d) : d;
    };
    // the place it has, the target a step on: it stands where it stood, on the screen or from the target, on each axis
    auto same = [&](const StackAt& p) {
        return was.side != kStackNone && std::min(fabsf(p.to - was.to), fabsf(p.x0 - was.x0)) <= a.back && std::min(fabsf(p.down - was.down), fabsf(p.y0 - was.y0)) <= a.back;
    };
    const StackAt over = at(mid, above);
    if (clear(mid, above, 0) && (was.side == kStackNone || same(over))) // (nothing in its way: nearly always)
        return over;
    // the nearest free place with `more` px to spare, on the bracket only over a large one's lower part (h2_stack.h ON THE BRACKET): over its
    // middle, beside it, or right against an outline or an edge of the screen, so it stands still there as the target flies along it. `mine`: of the one it has alone
    auto nearest = [&](float more, bool mine) {
        const float g = a.off + more, rim = a.edge + more;
        StackAt out;
        float best = 0.5f * std::min(a.W, a.H);
        auto put = [&](float x0, float y0) {
            const StackAt p = at(x0, y0);
            const float d = far(p);
            const bool on = OnBracket(a, x0, y0) && a.y + a.half - (y0 + h) < (mine && a.half > h ? 1.5f : 2.0f) * h;
            if (d < best && !on && (!mine || same(p)) && clear(x0, y0, more))
                out = p, best = d;
        };
        auto row = [&](float y0) {
            put(mid, y0), put(ceilf(a.x + a.half + a.gap), y0), put(floorf(a.x - a.half - a.gap - w), y0), put(ceilf(rim), y0), put(floorf(a.W - rim - w), y0);
            for (const KeepOut& o : keep)
            {
                float x0 = o.x0, x1 = o.x1;
                if (o.circle)
                    HalfAt(o.cy, o.cx, o.r + g, y0, h, g, x0, x1);
                put(floorf(x0 - g - w - 0.01f), y0), put(ceilf(x1 + g + 0.01f), y0);
            }
        };
        row(above), row(under), row(ceilf(rim)), row(floorf(a.H - rim - h));
        for (const KeepOut& o : keep)
        {
            float y0 = o.y0, y1 = o.y1;
            if (o.circle)
                HalfAt(o.cx, o.cy, o.r + g, mid, w, g, y0, y1);
            row(floorf(y0 - g - h - 0.01f)), row(ceilf(y1 + g + 0.01f));
        }
        if (mine)
            put(mid + was.to, above + was.down), put(was.x0, was.y0);
        return out;
    };
    // the one it has, unless another is `back` nearer with `back` to spare on every side; that one lost, the nearest
    if (const StackAt held = nearest(0, true); held.side != kStackNone)
    {
        const StackAt other = far(held) <= a.back ? StackAt() : nearest(a.back, false);
        if (other.side == kStackNone || far(other) + a.back >= far(held))
            return held;
    }
    return nearest(0, false);
}
} // namespace h2
