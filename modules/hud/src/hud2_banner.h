// HUD 2's objective banner, the pure half (the plan's D7 / unit S1, 28 Nov 2026; the look: tag proto-banner-1,
// proto86.cpp DrawObjective, "kept as built", docs\design\hud2.md "Objective banner"): a new objective arrives as a banner
// at the top centre - struck (kStrikeS), held (kHoldS), then sliding into the objectives panel (kSlideS) - and gives way to
// the subtitles (pushed under their panels, sent to the panel at once past a quarter of the screen). This file holds what
// the banner keeps from frame to frame (State) and its time (Step); the drawing is S4's (behind a default-off switch).
// It reads only the Model's objective, timer and protect (hud2_impl.h, recorded) and the host's clock: `now` is FrameHost
// `seconds` (HostNow), never perf::Now. Nothing calls it in the game yet. No game call, no mutable static:
// tests\unit\hud2_banner_test.cpp runs the same code.
#pragma once
#include "common.h"

#include <algorithm>
#include <string>

namespace hud2banner
{
constexpr double kStrikeS = 0.25; // the rim struck white from the middle out
constexpr double kHoldS = 4.0;    // held at the top centre
constexpr double kSlideS = 0.30;  // sliding into the panel
constexpr double kEndS = kStrikeS + kHoldS + kSlideS;
constexpr double kWhiteS = 1.0;  // the strike's white back to the chrome over the hold's first second
constexpr float kReach = 0.12f;  // a subtitle panel reaching above this share of H (plus the push so far) pushes it down
constexpr float kCut = 0.25f;    // pushed past this share of H: it leaves for the panel at once
constexpr float kGap = 0.008f;   // its gap under a subtitle panel (x H x k)

// What the banner keeps from one frame to the next (the caller owns it: FrameState::banner, recorded; nothing steps it yet).
struct State
{
    std::wstring text;  // the objective last taken in
    bool seen = false;  // a first text was taken in (the first one, a load's, is no arrival)
    bool run = false;   // a banner runs
    double t0 = 0;      // its start (the host's seconds; a cut moves it back)
    float by = 0;       // its top (pixels), pushed under the subtitles; never back up while it shows
    int arrivals = 0;   // banners started (a test's read)
    int cut = 0;        // banners sent to the panel early
};

// Every member once (modules\hud\src\hud2_state_io.h's writer and reader; pinned there).
template <class V> void Fields(V& v, State& x)
{
    v("text", x.text), v("seen", x.seen), v("run", x.run), v("t0", x.t0), v("by", x.by), v("arrivals", x.arrivals),
        v("cut", x.cut);
}

// A rectangle the banner gives way to (pixels: x0 y0 x1 y1): the subtitles' dialogue panel and comm feed as placed.
struct Keep
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// The banner's frame, for the draw.
struct Out
{
    bool up = false;   // a banner runs
    double age = -1;   // its age (seconds), -1 none
    float strike = 0;  // the strike's reach, 0..1 (the rim lit from the middle out)
    float white = 0;   // the white's way back to the chrome, 0..1 (0 white, 1 chrome)
    float slide = 1;   // 0 at the top centre .. 1 in the panel (1 with no banner: the panel alone)
    float ease = 1;    // the slide eased (smoothstep)
    float alpha = 0;   // the banner's own opacity (in with the strike, out with the slide)
    float by = 0;      // its top (pixels), at most kCut x H
};

// The host's clock: FrameHost `seconds` (hud2_frame.h; the game's flclock::WallSec). Missing: -1, and Step runs no banner.
using Seconds = double (*)(); // (FrameHost::seconds' type)
inline double HostNow(Seconds seconds) { return seconds ? seconds() : -1; }

inline float Clamp01(double v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : static_cast<float>(v); }

// One frame. `objective` the Model's; `on` the banner's switch; `now` HostNow; H, k the screen's height and HUD scale; the
// banner's span x0..x1 (pixels: its width is the draw's, from the text); the subtitles' rectangles. Fails closed: no clock,
// a clock gone back, an empty objective or the switch off -> no banner (the text still taken in, so none fires later).
inline Out Step(State& s, const std::wstring& objective, bool on, double now, float H, float k, float x0, float x1,
                const Keep* keep, int nKeep)
{
    // a new objective: the text changed to one not empty (the first one is no arrival)
    if (!objective.empty() && objective != s.text)
    {
        if (s.seen && on && now >= 0)
            s.run = true, s.t0 = now, s.by = 0, ++s.arrivals;
        s.seen = true;
    }
    s.text = objective;
    if (objective.empty() || !on || now < 0 || (s.run && now < s.t0))
        s.run = false;
    if (s.run)
    {
        const float sc = H * k;
        float need = 0;
        for (int i = 0; keep && i < nKeep; ++i)
        {
            const Keep& kp = keep[i];
            if (kp.x1 > x0 && kp.x0 < x1 && kp.y0 < kReach * H + need && kp.y1 > kp.y0)
                need = std::max(need, kp.y1 + kGap * sc);
        }
        s.by = std::max(s.by, need);
        if (s.by > kCut * H && now - s.t0 < kStrikeS + kHoldS)
            s.t0 = now - (kStrikeS + kHoldS), ++s.cut;
    }
    if (s.run && now - s.t0 > kEndS)
        s.run = false;
    Out o;
    o.by = std::min(s.by, kCut * H);
    if (!s.run)
        return o;
    o.up = true, o.age = now - s.t0;
    o.strike = Clamp01(o.age / kStrikeS);
    o.white = Clamp01((o.age - kStrikeS) / kWhiteS);
    o.slide = o.age <= kStrikeS + kHoldS ? 0.0f : Clamp01((o.age - kStrikeS - kHoldS) / kSlideS);
    o.ease = o.slide * o.slide * (3 - 2 * o.slide);
    o.alpha = (o.age < kStrikeS ? o.strike : 1.0f) * (1 - o.ease);
    return o;
}

// The panel's title: the objective in capitals (ASCII and Latin-1 letters: the game's objective texts).
inline std::wstring Upper(const std::wstring& t)
{
    std::wstring u = t;
    for (wchar_t& c : u)
        if ((c >= L'a' && c <= L'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
            c = static_cast<wchar_t>(c - 0x20);
    return u;
}

// The panel's progress line: only what the game gives - the mission timer, the protected ship's hull (under 0 none).
inline std::wstring Progress(const std::wstring& timer, float protect)
{
    std::wstring p = timer;
    if (protect >= 0)
        p += (p.empty() ? L"" : L"     ") + std::wstring(L"ALLY HULL ") +
             std::to_wstring(static_cast<int>(Clamp01(protect) * 100 + 0.5f)) + L"%";
    return p;
}
} // namespace hud2banner
