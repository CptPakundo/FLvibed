// A LIST'S POSITION BAR UNDER THE MOUSE, one rule for every screen's lists (h2\h2_window.h IsListBar; the maintainer, 21 Dec 2026: "laughably
// small and I couldn't even hold it with the mouse"): a press on its handle holds it where it was taken, one elsewhere on its lane brings
// the handle's middle there first; it stays held till the button is let go, wherever the pointer goes. By the last frame drawn.
#pragma once
#include "game/coreframe.h" // (the frame's number: h2::BarHold)
#include "h2/h2_model.h"
#include "h2_game.h"

namespace h2game
{
class ListBar
{
  public:
    bool Held() const { return held_.Now(coreframe::g_frame); }
    h2::WinHit At(float top) const { return {window_, h2::kPartTrack, at_, static_cast<int>(top)}; } // (the held one, its list to stand at `top`)
    // A frame: `went` the button went down now, `down` it is. True: the bar has the mouse, and `top` is the row its list is to stand at
    bool Step(bool went, bool down, float x, float y, float& top)
    {
        h2::WinHit at;
        const bool took = !held_.Step(coreframe::g_frame, down) && went && WindowAt(x, y, at) && h2::IsListBar(at);
        if (took)
            held_.on = true, window_ = at.window, at_ = at.at;
        Box lane, handle;
        if (!held_.on || !WindowBox(h2::kPartTrack, at_, -1, lane, window_))
            return held_.on = false;
        const int last = h2::WinHitOf(lane.subject).index & ~h2::kBarHandle;
        if (!WindowBox(h2::kPartTrack, at_, last | h2::kBarHandle, handle, window_))
            return held_.on = false;
        const float len = handle.y1 - handle.y0;
        if (took)
            grab_ = y >= handle.y0 && y < handle.y1 ? y - handle.y0 : len / 2;
        return top = static_cast<float>(h2::BarRowAt(lane.y0, lane.y1, len, y - grab_, last)), true;
    }
    // what of the window `w`, the frame's number `window`, the pointer lights (h2_window.h Window::pointed): the held bar, else what `at` is
    void Light(h2::Window& w, int window, const h2::WinHit& at, bool pressing) const
    {
        Box lane;
        if (Held() && window == window_ && WindowBox(h2::kPartTrack, at_, -1, lane, window_))
            w.pointed = lane.subject, w.pressing = true;
        else if (!Held() && at.window == window && at.part)
            w.pointed = h2::WinSubject(at), w.pressing = pressing;
    }

  private:
    h2::BarHold held_;
    int window_ = -1, at_ = 0;
    float grab_ = 0;
};
} // namespace h2game
