// The pad's keyboard as a window's pane (h2_window.h kPaneLetters, LetterPad; h2_winkeys.cpp draws it): how large it is and where it stands.
// Pure measures over px: tests\unit\padboxes_test.cpp.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_winkit.h"

#include <algorithm>
#include <vector>

namespace h2
{
// how many rows of `cols` columns its keys fill, and where key `at` stands: its row and its first column
struct LetterSeat
{
    int row = 0, col = 0;
};
inline LetterSeat SeatOf(const LetterPad& k, size_t at)
{
    LetterSeat s;
    for (size_t i = 0; i < k.keys.size(); ++i)
    {
        const int span = std::clamp(k.keys[i].span, 1, std::max(1, k.cols));
        if (s.col + span > k.cols)
            ++s.row, s.col = 0;
        if (i == at)
            return s;
        s.col += span;
    }
    return s;
}
inline int LetterRowsOf(const LetterPad& k) { return k.keys.empty() ? 0 : SeatOf(k, k.keys.size() - 1).row + 1; }

// WHERE IT STANDS: it must never cover the field it types into (`field`, empty: none known). Under it, its middle under the field's; with no room
// there over it; then beside it, right and left: the first that has all the room it asks. None has: where it keeps the most of its size, at
// `share` of it. No field: at the foot, in the middle. Whole pixels, inside the screen's edges
struct LettersPlace
{
    Box4 box;
    float share = 1;
};
inline LettersPlace PlaceLetters(float W, float H, float edge, float gap, float w, float h, const Box4& field)
{
    const auto at = [&](const Box4& room, float cx, float cy, float share) {
        const float bw = floorf(w * share), bh = floorf(h * share);
        const float x = roundf(std::clamp(cx - bw / 2, room.x0, std::max(room.x0, room.x1 - bw))), y = roundf(std::clamp(cy - bh / 2, room.y0, std::max(room.y0, room.y1 - bh)));
        return LettersPlace{{x, y, x + bw, y + bh}, share};
    };
    const Box4 all{edge, edge, W - edge, H - edge};
    const auto shareIn = [&](const Box4& r) { return std::max(0.0f, std::min({1.0f, (r.x1 - r.x0) / w, (r.y1 - r.y0) / h})); };
    if (!(field.x1 > field.x0 && field.y1 > field.y0))
        return at(all, W / 2, H, shareIn(all));
    const float cx = (field.x0 + field.x1) / 2, cy = (field.y0 + field.y1) / 2;
    const Box4 rooms[] = {{all.x0, field.y1 + gap, all.x1, all.y1}, {all.x0, all.y0, all.x1, field.y0 - gap}, {field.x1 + gap, all.y0, all.x1, all.y1}, {all.x0, all.y0, field.x0 - gap, all.y1}};
    // (under it and over it close to it; beside it by its middle)
    const float mids[][2] = {{cx, field.y1}, {cx, field.y0}, {field.x1, cy}, {field.x0, cy}};
    int best = 0;
    for (int i = 1; i < 4; ++i)
        if (shareIn(rooms[i]) > shareIn(rooms[best]) + 0.001f)
            best = i;
    const float share = shareIn(rooms[best]);
    return at(rooms[best], mids[best][0], mids[best][1], share);
}
} // namespace h2
