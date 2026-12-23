// FLvibed Subtitles: the cutscene bars switched off (cutscene_bars 0; OW 18 Nov 2026 "an option to completely remove the
// letterboxing altogether"). The game's two letterbox steps (room scenes 0x41A140, flight 0x41A420: docs\game\input.md) frame
// the camera's rectangle to bar = floor((H - W / (A + (K - A) * amount)) / 2 + 0.5), A = W / H, K the cinematic aspect
// (exe::CinematicAspect, 1.85 shipped; JFLP writes 1.39 x A at each resolution, the view fit its own). With K = A the bar is 0
// at every amount: the same value FLUF's and ChaosMod's widescreen write (research\repos\FLUF\...\WidescreenSupport.cpp:128).
// The amount itself is left alone: HUD 2, the HUD and the subtitles read it as "a scene is on".
// K has one owner, and this is not it: switched off, K is set to A each frame it differs (a resolution change: the new A);
// switched on again, or the logic going, K goes back to its owner - the Display module's view fit writes it for the current
// resolution (router::CinemaRefit), else the value found here before the first write is put back (the game's 1.85, or JFLP's,
// which JFLP writes anew at each resolution change: then that is the value found). Another writer that keeps changing K (a
// plugin writing it every frame) is left to it after three changes within 10 s: logged once, the bars stay as it has them.
// The rectangle is rebuilt when the amount moves or the camera changes, so a change takes effect at the next scene, never in
// the middle of one. Pure (Next, unit-tested: tests\unit\radio_rules_test.cpp); the step: bars.cpp.
#pragma once

namespace bars
{
struct State
{
    bool wrote = false;    // K holds `ours`
    float ours = 0;        // the value written here
    float theirs = 0;      // K before the first write (put back when no owner refits it)
    int fights = 0;        // another writer changed K over ours, within the window
    double fightSince = 0; // the window's start
    bool yielded = false;  // left to the other writer (until the bars are switched on again)
};

enum Act
{
    kNone,   // K stays
    kWrite,  // write the returned value (A: no bars)
    kGiveBack, // hand K back: its owner refits it, else write the returned value (theirs)
};

// What to do with K this frame for `barsOn` at the screen's aspect `a`, K now `k`, at `now` seconds
inline Act Next(State& s, bool barsOn, float k, float a, double now, float& value)
{
    value = k;
    if (s.wrote && k != s.ours)
    {
        // another writer since (a resolution change, a plugin): its value is the one found now
        s.wrote = false;
        s.theirs = k;
        if (now - s.fightSince > 10.0)
            s.fights = 0, s.fightSince = now;
        if (++s.fights >= 3)
            s.yielded = true;
    }
    if (!barsOn)
    {
        if (s.yielded || !(a > 0.0f) || k == a)
            return kNone;
        if (!s.wrote)
            s.theirs = k;
        s.ours = a, s.wrote = true;
        value = a;
        return kWrite;
    }
    s.yielded = false, s.fights = 0;
    if (!s.wrote)
        return kNone;
    s.wrote = false;
    value = s.theirs;
    return kGiveBack;
}

// Each frame (impl.cpp's frame): K kept to the setting. `refit`: the owner's hand-back (HostApi CinemaRefit; null: none)
void Step(bool barsOn, bool (*refit)());
// The logic going (a reload, the shutdown): K back to its owner
void Restore(bool (*refit)());
// debug: "bars on|off, K now, the screen's aspect, the bar now, theirs"
const char* Report();
} // namespace bars
