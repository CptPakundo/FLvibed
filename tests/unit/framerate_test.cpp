// The same behaviour at 30, 60, 144 and 240 frames a second (audit 164_ bundle 9 idea 1b): the pure timing models stepped at
// each rate must give the same result in seconds. Players run at 30-60 fps (vsync, a Steam Deck, an old PC), the test games
// uncapped (150-190 fps), and each model's own test steps at one rate only. Tolerance: one frame of the coarsest rate where an
// event lands on a frame, else a small share. The sites that are frame-rate dependent on purpose or as a known debt are
// tools\test\framerate_marks.tsv's (tools\test\framerate_lint.py).
#include "test.h"

#include "../../modules/hud/src/hud2_bars.h"

#include <cmath>
#include <cstdio>

namespace
{
const float kRates[] = {30, 60, 144, 240};

// The breath's rate as a viewer sees it: rising crossings of half the peak, after `settle` seconds, over `seconds`.
float BreathHz(float fps, float v, float seconds)
{
    hud2bars::Breath b;
    const float dt = 1 / fps;
    float was = 0;
    int rises = 0;
    double t = 0;
    for (int i = 0; t < seconds; ++i, t = i * static_cast<double>(dt))
    {
        const float g = b.Step(dt, v, false, 0);
        if (t > 0.5 && was < 0.5f && g >= 0.5f)
            ++rises;
        was = g;
        b.quiet = 0;
    }
    return rises / (seconds - 0.5f);
}

// The breath's eased rate 0.2 s after the value drops from 25 % to 0 (the ease toward the faster rate).
float RateAfterDrop(float fps)
{
    hud2bars::Breath b;
    const float dt = 1 / fps;
    const int settle = static_cast<int>(std::lround(2.0 * fps)), after = static_cast<int>(std::lround(0.2 * fps));
    for (int i = 0; i < settle; ++i)
        b.Step(dt, 0.25f, false, 0);
    for (int i = 0; i < after; ++i)
        b.Step(dt, 0.0f, false, 0);
    return b.rate;
}

// The quiet breath's depth after `sec` seconds at a steady value.
float DepthAfter(float fps, float sec)
{
    hud2bars::Breath b;
    const float dt = 1 / fps;
    const int n = static_cast<int>(std::lround(sec * fps));
    for (int i = 0; i < n; ++i)
        b.Step(dt, 0.2f, false, 0);
    return b.depth;
}

// How long a bloom stays active, in seconds.
float BloomSeconds(float fps)
{
    hud2bars::Bloom m;
    const float dt = 1 / fps;
    m.Start();
    int frames = 0;
    while (m.Active() && frames < 100000)
        m.Step(dt), ++frames;
    return frames * dt;
}

template <typename F> void Same(const char* what, F at, double tol, bool relative)
{
    const double ref = at(kRates[3]);
    for (float fps : kRates)
    {
        const double v = at(fps);
        const double err = relative ? std::fabs(v - ref) / std::max(1e-9, std::fabs(ref)) : std::fabs(v - ref);
        if (err > tol)
            printf("  framerate: %s at %.0f fps %.4f, at 240 fps %.4f\n", what, fps, v, ref);
        CHECK(err <= tol);
    }
}
} // namespace

void Test_framerate()
{
    Same("breath Hz at 10 %", [](float f) { return BreathHz(f, 0.10f, 20); }, 0.06, false);   // (a crossing counted per frame)
    Same("breath Hz at 0 %", [](float f) { return BreathHz(f, 0.0f, 20); }, 0.06, false);
    Same("breath rate 0.2 s after a drop", RateAfterDrop, 0.05, true);
    Same("quiet depth", [](float f) { return DepthAfter(f, hud2bars::kQuietAfter + hud2bars::kQuietFall * 0.5f); }, 0.02, true);
    Same("bloom seconds", BloomSeconds, 1 / 30.0 + 1e-4, false);
}
