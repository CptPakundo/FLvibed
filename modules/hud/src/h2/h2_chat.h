// THE SIDE CHAT'S RULE (the maintainer, 21 Dec 2026: "I expected the side chat to behave like an actual, modern scrolling chat"):
// - its lines stand in the order said, the newest at the foot (core\ui\talk.h ToSide: a line never takes another's place);
// - with no room for all of them the oldest go over the top, one after the other: what is shown is always the last so many lines
//   on end, never one missing between two (ChatFirst). What a new line pushes out goes over the top edge while the rest move up
//   after it (h2_edges.cpp BodyTalk paints it there for kChatScrollS, the panels' glide moves and cuts it: h2_grow.h);
// - they leave together: after `quiet` seconds with nothing new they fade as one. What was said before such a quiet does not come
//   back with the next line (ChatRun) - but with the pointer over the chat's place, or while the player types: its history. That has
//   the lines said to the player at the top too, each once it was done there (core\ui\talk.h ToPast).
// Pure: no game, no clock; tests\unit\h2_chat_test.cpp.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <algorithm>
#include <cstddef>

namespace h2
{
constexpr float kChatGoS = 0.5f;      // all of it fading after the quiet (s)
constexpr float kChatScrollS = 0.25f; // what a new line pushed out, on its way over the top (s): the panels' glide's own time (core\ui\ease.h)
constexpr float kChatPastS = 0.15f;   // the history coming and going (s)
// a line's clock: seconds since it was said, seconds it is live (its voice and the reading time). Not clocked: it is being said
struct ChatTime
{
    bool clocked = false;
    float age = 0, live = 0;
    float Over() const { return clocked ? age - live : -1e30f; } // seconds since it ended (under 0: it still is live)
};
// the seconds since the last of `n` lines ended (under 0: one is live); `time(i)`: line i's, the oldest first
template <class Time> float ChatQuiet(size_t n, Time&& time)
{
    float q = 1e30f;
    for (size_t i = 0; i < n; ++i)
        q = std::min(q, time(i).Over());
    return q;
}
// the first line said since the chat last fell quiet and went
template <class Time> size_t ChatRun(size_t n, Time&& time, float quietS)
{
    size_t first = 0;
    float over = 1e30f; // (the last of the lines before: how long ago it ended)
    for (size_t i = 0; i < n; ++i)
    {
        const ChatTime t = time(i);
        if (i && t.clocked && over - t.age > quietS + kChatGoS)
            first = i;
        over = std::min(over, t.Over());
    }
    return first;
}
// the light left of them all after so long a quiet
inline float ChatGo(float quiet, float quietS) { return quiet > quietS ? std::max(0.0f, 1 - (quiet - quietS) / kChatGoS) : 1.0f; }
// of the lines [from, to), `rows(i)` high each, the first of the last ones `most` rows hold, on end; the newest always
template <class Rows> size_t ChatFirst(size_t from, size_t to, int most, Rows&& rows)
{
    size_t first = to;
    for (int used = 0; first > from; --first)
    {
        used += rows(first - 1);
        if (used > most && first < to)
            break;
    }
    return first;
}
// the light (1 .. 0) left of the line `i` on its way over the top: pushed out by the first of the lines [from, n) after it that left it
// no room, and going since that one came. So the lines a burst pushes out go together, each in its own time and none at once
template <class Rows, class Time> float ChatLeaves(size_t i, size_t from, size_t n, int most, Rows&& rows, Time&& time)
{
    for (size_t j = i + 1; j < n; ++j)
        if (ChatFirst(from, j + 1, most, rows) > i)
        {
            const ChatTime t = time(j);
            return t.clocked ? std::max(0.0f, 1 - t.age / kChatScrollS) : 0.0f;
        }
    return 0;
}
// the history's light `now`, `dt` seconds on
inline float ChatPast(float now, bool asked, float dt)
{
    const float step = std::max(0.0f, dt) / kChatPastS;
    return asked ? std::min(1.0f, now + step) : std::max(0.0f, now - step);
}
} // namespace h2
