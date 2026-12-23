// FLvibed - the chat line's view (audit 185_ U5, sheet 5): the plate at the bottom left, the recipient's chip, the text and caret (the
// tail kept in view while the caret is at it), "n / max", the keys on the keyboard (a row under the line; in the prompt lane, over a
// page or the map, one row with the keys at its right end). Draws its model (core\game\screens\mpchat_model.h LineModel) and nothing
// of the game. Declared in chatline_page.h.
#include "../page_kit.h"
#include "../page_view.h"
#include "game/screens/mpchat_model.h"

#include <cwctype>

namespace chatlinepage
{
using namespace pagekit;

// The keys: ENTER SEND, TAB RECIPIENT (multiplayer: single player's line is the console's, no recipient to change), ESC CLOSE; `words`
// false: the keycaps alone (the shared lane's give-way, promptfit.h Share step 3). Drawn from x when `draw`; the x after the last.
static float KeyRow(const mpchat::LineModel& m, float H, float x, float y, bool words, bool draw)
{
    const float capH = skinkit::SignH();
    const wchar_t* caps[3] = {L"ENTER", L"TAB", L"ESC"};
    const wchar_t* what[3] = {L"SEND", L"RECIPIENT", L"CLOSE"};
    const bool shownKey[3] = {true, m.state.multiplayer && m.state.table, true};
    for (int i = 0; i < 3; ++i)
    {
        if (!shownKey[i])
            continue;
        const float w = Keycap(caps[i], 0, 0, capH, 0, true);
        if (draw)
            Keycap(caps[i], x + w / 2, y, capH, Argb(kChrome, 1));
        x += w + (words ? 0.008f * H : 0.024f * H);
        if (!words)
            continue;
        if (draw)
            Text(x, y, what[i], 0.022f * H, Argb(kInk, 1));
        x += TextWidth(what[i], 0.022f * H) + 0.024f * H;
    }
    return x;
}
// The recipient: the game's word ("System", "Console", a player's name), in capitals as HUD 2's chips.
static std::wstring Recipient(const mpchat::LineModel& m)
{
    std::wstring word = m.word;
    word = str::Upper(word);
    return word.empty() ? L"?" : word;
}
static constexpr float kChipSize = 0.028f, kCountSize = 0.024f;
// The room for the typed text in the lane (of H; its tail stays in view as it grows): with the keys' words, and at its least once they
// went (core\game\promptfit.h Share step 3: the line then takes all the row leaves, so this is reached only on the narrowest screens,
// 4:3 and 5:4 beside a page with four hints, where the typed text's last few letters show).
static constexpr float kTextRoom = 0.25f, kTextRoomLeast = 0.06f;
// At its least (Share step 5, audit 185_ U5 STATE 7: 4:3 and 5:4 beside STATUS, the commodity dealer, its final stage, the job board):
// no count, and the recipient's chip at the chips' least width, its word fitted by the kit's text-fit rule (a long player's name cut).
static constexpr float kChipLeast = 0.15f;
static float ChipW(const std::wstring& word, float H, bool least = false)
{
    return least ? kChipLeast * H : std::max(kChipLeast * H, TextWidth(word, kChipSize * H) + 0.05f * H);
}

float Need(const void* model, float H, bool pad, bool words, bool least)
{
    const mpchat::LineModel& m = *static_cast<const mpchat::LineModel*>(model);
    least = least && !words;
    wchar_t count[32]; // (the count at its widest: the limit reached)
    swprintf_s(count, m.maxChars > 0 ? L"%d / %d" : L"%d", std::max(m.chars, m.maxChars), m.maxChars);
    const float keys = pad ? 0 : 0.036f * H + KeyRow(m, H, 0, 0, words, false) - 0.024f * H;
    const float countW = least ? 0 : 0.03f * H + TextWidth(count, kCountSize * H);
    return 0.010f * H + ChipW(Recipient(m), H, least) + 0.016f * H + (words ? kTextRoom : kTextRoomLeast) * H + countW + keys + 0.022f * H;
}

void View(const page::ViewIn& in, const void* model, page::PageState&, page::ViewOut& out)
{
    const mpchat::LineModel& m = *static_cast<const mpchat::LineModel*>(model);
    const float H = in.H;
    // the plate's place as the shell gives it (chatline_page.h PlaceOf: the sheet's, or the prompt lane's over a page or the map)
    const float x0 = in.x0, x1 = in.x1, y0 = in.top, y1 = in.bottom;
    const bool keys = !in.pad, lane = in.laneTaken, words = in.share.words, least = lane && keys && !words && in.share.least;
    RecordTag("chatline.plate"); // (the layout sweep's owner "chatline": the CHAT page's own parts are "chat")
    skinkit::Plate(x0, y0, x1, y1, kTL | kBR);
    const float rowY = lane ? (y0 + y1) / 2 : y0 + 0.035f * H, size = 0.030f * H;
    // in the lane the keys stand at the plate's right end, the count left of them
    const float keysW = keys && lane ? KeyRow(m, H, 0, 0, words, false) - 0.024f * H : 0;
    const float right = keys && lane ? x1 - 0.022f * H - keysW - 0.036f * H : x1 - 0.022f * H;
    const std::wstring word = Recipient(m);
    const float chipH = (lane ? 0.043f : 0.0475f) * H, chipSize = kChipSize * H; // (in the lane: inside its lower plate)
    const navlayout::Rect chip{x0 + 0.010f * H, rowY - chipH / 2, x0 + 0.010f * H + ChipW(word, H, least), rowY + chipH / 2};
    if (least) // (the word fitted to the chip's least width: hud2_kit.h FitText, the legibility floor kept)
    {
        // a long player's name may be cut there (audit 185_ U5 STATE 7: the line at its least, Share step 5; every hint stays whole)
        const hud2kit::RecAllow cut(hud2kit::kMayCut);
        const textfit::Result& fit = hud2kit::FitText(word, chipSize, chip.x1 - chip.x0 - 0.05f * H);
        skinchip::Chip(chip, fit.text, fit.size, skinchip::Look::Plain);
    }
    else
        skinchip::Chip(chip, word, chipSize, skinchip::Look::Plain);
    // the count against the game's limit (none at its least)
    wchar_t count[32];
    swprintf_s(count, m.maxChars > 0 ? L"%d / %d" : L"%d", m.chars, m.maxChars);
    const float countW = least ? 0 : TextWidth(count, kCountSize * H) + 0.03f * H;
    if (!least)
        Text(right, rowY, count, kCountSize * H, Argb(kChrome, 1), Right);
    // the text: its tail in view when it is wider than the room (the caret at the end, where typing happens)
    const float tx = chip.x1 + 0.016f * H, room = std::max(0.0f, right - countW - tx);
    const int caret = std::max(0, std::min(m.caret, static_cast<int>(m.text.size())));
    size_t from = 0;
    while (from < static_cast<size_t>(caret) && TextWidth(m.text.substr(from, caret - from), size) > room)
        ++from;
    std::wstring shown = m.text.substr(from);
    while (!shown.empty() && TextWidth(shown, size) > room)
        shown.pop_back();
    Text(tx, rowY, shown, size, Argb(kInk, 1));
    const float cx = tx + TextWidth(m.text.substr(from, caret - from), size);
    Rect(cx + 0.002f * H, rowY - 0.34f * chipH, std::max(2.0f, 0.0025f * H), 0.68f * chipH, Argb(kActive, 1));
    if (keys && lane)
        KeyRow(m, H, x1 - 0.022f * H - keysW, rowY, words, true);
    else if (keys)
    {
        const float ry = y0 + 0.070f * H, hy = y0 + 0.088f * H;
        skinkit::Rule(x0 + 0.014f * H, x1 - 0.014f * H, ry);
        // (the keys with their words where the plate holds them, else as keycaps alone: the comm feed's band is 0.30 W, audit 310_)
        KeyRow(m, H, x0 + 0.014f * H, hy, KeyRow(m, H, 0, 0, true, false) <= x1 - x0 - 0.028f * H, true);
    }
    out.used = y1 - y0;
}
} // namespace chatlinepage
