// flbench core's part for HUD 2's windows (plan_050 unit 13, h2_window.h): the cost frames of a page under --cost (the row in
// hand one step down, the hand to the other side, the list one row on, a row bought), each against the page's bar
// (h2_frame.h PageBar). Included by h2core.cpp alone.
#pragma once
#include "../../modules/hud/src/h2/h2_frame.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace dockcase
{
// `step(name)` builds a frame of `m` and reports it; false: no list with a row to go to, nothing measured
template <class F> bool Steps(h2::Model& m, const h2::Frame& fr, std::string& report, F&& step)
{
    h2::WinList* list = nullptr;
    for (h2::Window& w : m.windows)
        for (h2::WinList& l : w.lists)
            if (!list && !l.resting && l.rows.size() > 1)
                list = &l;
    if (!list)
        return false;
    const float scroll = list->scroll;
    const int n = static_cast<int>(list->rows.size());
    // (`most`: the vertices the step may send; a page opened sends all it keeps)
    auto to = [&](const char* name, int row, float at, size_t most) {
        list->focus = row, list->scroll = at, step(name);
        const h2::Cost& c = fr.cost;
        char b[256];
        snprintf(b, sizeof b, "      sub-blocks painted %zu, moved %zu; atlas %d of %d rows\n", c.subsMade, c.subsMoved, fr.atlas.Filled(), fr.atlas.Height());
        report += b;
        if (c.sent > most || c.kept > h2::CostBar::kept || c.draws > h2::CostBar::draws || c.atlasGrew)
        {
            snprintf(b, sizeof b, "      OVER THE PAGE'S BAR (h2_frame.h PageBar): sent %zu of %zu, kept %zu of %zu, draws %zu of %zu%s\n", c.sent, most, c.kept, h2::CostBar::kept,
                     c.draws, h2::CostBar::draws, c.atlasGrew ? ", the texture grew after the page opened" : "");
            report += b;
        }
    };
    const size_t hand = h2::PageBar::handSent, move = h2::PageBar::scrollSent, still = h2::CostBar::unchangedSent;
    // the card of the row gone to: every word of it another one, sent a part a frame (h2_window.h WinCard::parts)
    h2::WinCard* card = nullptr;
    for (h2::Window& w : m.windows)
        for (h2::WinCard& k : w.cards)
            card = card ? card : &k;
    auto turned = [](std::wstring& s) { std::reverse(s.begin(), s.end()); };
    auto walk = [&](const char* name, int row) {
        if (!card)
            return to(name, row, 0, hand);
        for (h2::WinText* t : {&card->name, &card->kind, &card->verb, &card->price, &card->said})
            turned(t->s);
        for (h2::WinPara& a : card->paras)
            turned(a.text.s);
        turned(card->against);
        for (h2::WinStat& s : card->stats)
            turned(s.label), turned(s.value.s), turned(s.change.s);
        for (h2::Window& w : m.windows) // (its price beside the credits too: that window's words, not its panel)
            for (h2::WinStat& s : w.facts)
                turned(s.change.s);
        for (card->parts = 1; card->parts < h2::kCardParts; ++card->parts)
            to((name + std::string(", card part ") + std::to_string(card->parts)).c_str(), row, 0, hand);
        card->parts = -1, to((name + std::string(", the rest")).c_str(), row, 0, still);
    };
    to("page open", 0, 0, h2::CostBar::kept);
    walk("hand down", 1);
    walk("hand down", 2);
    walk("hand up", 1);
    // the hand to the other side and back: that side's row in hand, its card, what tells the two sides apart
    h2::WinList* other = nullptr;
    for (h2::Window& w : m.windows)
        for (h2::WinList& l : w.lists)
            if (!other && &l != list && l.resting && !l.rows.empty())
                other = &l;
    if (other)
    {
        other->resting = false, list->resting = true;
        walk("to the other side", 1);
        other->resting = true, list->resting = false;
        walk("and back", 1);
        // ... and with the clock going: the widths on their way to the list in hand (h2_winlook.h handGrow), each frame of it, the
        // last one sending nothing. Held to the same bar, which a look that grows breaks in each of them, as in the change made at
        // once above: the panels, the card and one list stand elsewhere, so they are sent again (docs\design\base_rooms.md)
        auto glide = [&](const char* name, int upTo) {
            std::swap(other->resting, list->resting);
            for (int i = 0; i < upTo && (!i || fr.cost.sent > still); ++i)
                m.given.t += 1 / 60.0, to((name + std::string(", frame ") + std::to_string(i + 1)).c_str(), 1, 0, hand);
        };
        glide("widths over", 90);
        glide("widths back", 90);
        glide("widths over", 4);
        glide("widths turned", 90);
        // a place being chosen: the other list's row breathes (h2_window.h kMarkPlacing), a light that changes each frame and
        // sends nothing
        other->rows[0].marks |= h2::kMarkPlacing, to("a place is chosen", 1, 0, hand);
        size_t sent = 0;
        for (int i = 0; i < 12; ++i) // (a breath)
        {
            m.given.t += h2::kPlacingS / 12, step("breathing");
            sent = std::max(sent, fr.cost.sent);
        }
        char b[96];
        snprintf(b, sizeof b, "      the most sent in a frame of it: %zu%s\n", sent, sent > still ? " OVER THE PAGE'S BAR" : "");
        report += b;
        other->rows[0].marks &= ~h2::kMarkPlacing, to("chosen", 1, 0, hand);
    }
    // the card folded and whole again, every frame of the way (WinCard::folded): its panel and what it holds stand elsewhere
    if (card)
        for (const bool fold : {true, false})
        {
            card->folded = fold;
            for (int i = 0; i < 90 && (!i || fr.cost.sent > still); ++i)
                m.given.t += 1 / 60.0, to((std::string(fold ? "card folds" : "card opens") + ", frame " + std::to_string(i + 1)).c_str(), 1, 0, hand);
        }
    to("scroll one", 1, 1, move);
    to("scroll one", 1, 2, move);
    to("scroll back", 1, 1, move);
    to("scroll half", 1, 1.5f, move);
    to("to the end", n - 1, static_cast<float>(n), move);
    to("unchanged", n - 1, static_cast<float>(n), still);
    list->rows[static_cast<size_t>(n - 1)].sub.s += L"1";
    to("a row says", n - 1, static_cast<float>(n), hand);
    list->scroll = scroll;
    return true;
}
} // namespace dockcase
