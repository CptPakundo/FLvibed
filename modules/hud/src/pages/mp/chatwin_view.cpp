// FLvibed - the CHAT page's view (audit 185_ U5, sheet 6 of the maintainer's card 5): two plates on the page's ground, the chat log at the
// left (a player's line in a name column and its text, every other line whole, wrapped, each piece in the game's colour; the newest at
// the foot, the wheel scrolls back), the channels and players at the right (the recipient lit, the pad's focus outlined). Draws its
// model (core\game\screens\mpchat_model.h) and nothing of the game: the rows are hit boxes, handed on by the runtime. Declared in
// chatwin_page.h.
#include "../page_kit.h"
#include "../page_view.h"
#include "game/screens/mpchat_model.h"

#include <cwctype>

namespace chatwinpage
{
using namespace pagekit;
using mpchat::LogLine;

// A piece's colour at character `at` of the line: the game's where it gives one, else `fallback`.
static u32 RgbAt(const LogLine& l, unsigned at, u32 fallback)
{
    u32 rgb = fallback;
    for (const LogLine::Piece& p : l.pieces)
        if (p.at <= at)
            rgb = p.coloured ? p.rgb : fallback;
    return rgb;
}

// `text` from `from` in lines that fit `width` (whole words, its own newlines kept): each line's first character and length.
struct Span
{
    unsigned at, n;
};
static int WrapSpans(const std::wstring& text, unsigned from, float size, float width, Span* out, int max)
{
    int k = 0;
    const unsigned n = static_cast<unsigned>(text.size());
    unsigned a = from;
    while (a < n && text[a] == L' ')
        ++a;
    while (a < n && k < max)
    {
        unsigned lineEnd = a;
        while (lineEnd < n && text[lineEnd] != L'\n')
            ++lineEnd;
        unsigned best = a, w = a;
        while (w < lineEnd)
        {
            unsigned e = w;
            while (e < lineEnd && text[e] != L' ')
                ++e;
            if (best > a && TextWidth(text.substr(a, e - a), size) > width)
                break; // (a first word longer than the line stands alone, cut by the marquee)
            best = w = e;
            while (w < lineEnd && text[w] == L' ')
                ++w;
        }
        out[k++] = {a, best - a};
        a = best;
        while (a < lineEnd && text[a] == L' ')
            ++a;
        if (a == lineEnd && a < n)
            ++a; // (the line's own newline)
    }
    return k;
}

static std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}

void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out)
{
    const mpchat::WindowModel& m = *static_cast<const mpchat::WindowModel*>(model);
    screens::List& list = const_cast<mpchat::WindowModel&>(m).list; // (the list's room is the view's: the rows that stand)
    const Frame f = {in.W, in.H, in.x0, in.x1, in.top, in.bottom, in.titleY};
    const float H = f.H, W = f.W;
    Cover(W, H, Box()); // (no hole: the window under it is the game's, every word of the page HUD 2's)
    Title(f, L"CHAT");
    const float y0 = f.top + 0.03f * H, y1 = f.bottom - 0.03f * H, gap = 0.012f * H;
    const float split = f.left + (f.right - f.left) * 0.645f;
    const float size = 0.030f * H, pitch = 0.046f * H, inner = 0.020f * H;

    // ---- the log
    RecordTag("chat.log");
    skinkit::Plate(f.left, y0, split - gap / 2, y1, kTL | kBR);
    std::wstring head = m.recipientName.empty() ? L"CHAT HISTORY" : Upper(m.recipientName);
    const std::wstring tag = m.recipient == mpchatrules::kSystem ? Upper(m.system) : std::wstring();
    float y = skinkit::Header(f.left, split - gap / 2, y0 + 0.016f * H, head, tag);
    const float lx0 = f.left + inner, lx1 = split - gap / 2 - inner - 0.012f * H;
    // the name column: as wide as the longest sender shown, at most a quarter of the panel
    float nameW = 0;
    for (int i = 0; i < m.log.count; ++i)
        if (m.log.lines[i].nameLen)
            nameW = std::max(nameW, TextWidth(m.log.lines[i].text.substr(0, m.log.lines[i].nameLen), size));
    nameW = std::min(nameW, 0.25f * (lx1 - lx0));
    const float textX = nameW > 0 ? lx0 + nameW + 0.03f * H : lx0;
    const int room = std::max(1, static_cast<int>((y1 - 0.012f * H - y) / pitch));
    // lay out from the newest up: `st.first` lines back from the foot (the wheel's)
    struct Row
    {
        int line;
        Span span;
        bool first;
    };
    std::vector<Row> rows;
    int total = 0;
    for (int i = m.log.count - 1; i >= 0; --i)
    {
        const LogLine& l = m.log.lines[i];
        const unsigned from = l.nameLen ? l.nameLen + 2 : 0;
        Span spans[12];
        const int n = WrapSpans(l.text, from, size, (l.nameLen ? lx1 - textX : lx1 - lx0), spans, 12);
        for (int k = n - 1; k >= 0; --k, ++total)
            rows.push_back({i, spans[k], k == 0});
    }
    int& back = const_cast<mpchat::WindowModel&>(m).logFirst; // (lines back from the foot: the wheel's and the stick's, clamped here)
    back = std::max(0, std::min(back, std::max(0, total - room)));
    st.room = room, st.scrolls = total > room, st.first = back;
    if (!m.log.read && m.log.multiplayer)
        Text(lx0, y + pitch / 2, L"THE CHAT LOG DOES NOT READ", size, Argb(kDim, 1));
    const int shown = std::min(room, total - st.first);
    for (int r = 0; r < shown; ++r)
    {
        const Row& row = rows[st.first + shown - 1 - r];
        const LogLine& l = m.log.lines[row.line];
        const float cy = y + pitch * (static_cast<float>(r) + 0.5f);
        if (row.first && l.nameLen) // the sender: the game's colour of the name where it gives one, HUD 2's name colour where it gives none
            TextMarquee(lx0, cy, l.text.substr(0, l.nameLen), size, nameW, Argb(RgbAt(l, 0, kChrome), 1));
        const float x = l.nameLen ? textX : lx0;
        TextMarquee(x, cy, l.text.substr(row.span.at, row.span.n), size, lx1 - x, Argb(RgbAt(l, row.span.at, kInk), 1));
    }
    if (total > room)
        skinkit::ScrollBar(split - gap / 2 - inner, y, y + room * pitch, static_cast<float>(total - room - st.first) / total, static_cast<float>(room) / total);

    // ---- the recipients: the channels, then the players
    RecordTag("chat.players");
    const float px0 = split + gap / 2, px1 = f.right;
    skinkit::Plate(px0, y0, px1, y1, kTL | kBR);
    y = skinkit::Header(px0, px1, y0 + 0.016f * H, L"PLAYERS", std::to_wstring(m.players));
    const float rx0 = px0 + 0.008f * H, rx1 = px1 - 0.008f * H;
    list.rows = std::max(1, static_cast<int>((y1 - 0.012f * H - y) / pitch));
    list.count = static_cast<int>(m.rows.size());
    list.Fit();
    if (!m.read)
        Text(rx0 + inner, y + pitch / 2, L"THE WINDOW'S LISTS DO NOT READ", size, Argb(kDim, 1));
    for (int i = 0; i < list.rows && list.first + i < list.count; ++i)
    {
        const int idx = list.first + i;
        const mpchat::ChatRow& c = m.rows[idx];
        const float top = y + i * pitch;
        const int hit = c.selectable ? HitAt(out, rx0, top, rx1, top + pitch, mpchat::kHitRow, idx) : -1;
        const bool current = c.id == m.recipient;
        if (current)
            skinkit::Focus(rx0, top + 0.002f * H, rx1, top + pitch - 0.002f * H);
        else if ((in.pad && idx == list.sel) || (hit >= 0 && hit == in.hover))
            Rect(rx0, top, rx1 - rx0, pitch, Argb(kChrome, 0.14f));
        if (idx > 0 && c.channel != m.rows[idx - 1].channel)
            skinkit::Rule(rx0, rx1, top); // (the channels above, the players under)
        TextMarquee(rx0 + 0.012f * H, top + pitch / 2, c.name.empty() ? L"?" : c.name, size, rx1 - rx0 - 0.024f * H,
                    Argb(current ? kInk : c.selectable ? kInk : kDim, 1));
    }
    if (list.count > list.rows)
        skinkit::ScrollBar(rx1 - 0.004f * H, y, y + list.rows * pitch, static_cast<float>(list.first) / list.count, static_cast<float>(list.rows) / list.count);
    if (!in.pad)
    {
        LaneRow row; // (page_kit.h: a row up while the chat line shares the lane and has no room beside it)
        row.Words(LaneRow::At, f.left, L"CLICK A NAME TO SEND TO IT, WHEEL SCROLLS THE LOG");
        DrawLane(in, out, row);
    }
}
} // namespace chatwinpage
