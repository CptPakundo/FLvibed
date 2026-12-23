// modules\subtitles\src\impl\name_lines.h (pure): who speaks is told whole and beside the picture, at every width.
#include "test.h"

#include "../../modules/subtitles/src/impl/name_lines.h"

void Test_name_lines()
{
    using namelines::Panel;
    using namelines::Rows;
    const std::wstring dot = L" \x00B7 ";
    // the longest the game makes: a prefix, a rank, a first and a last name; a transport's; the longest factions
    const std::wstring names[] = {L"Off. Kristina Odegard", L"Escort 12 Rookie Christopher Kirkpatrick", L"Armored Transport LPU Rio Grande", L"Ens. Darren Hagelstein", L"King"};
    const std::wstring factions[] = {L"Police", L"Bounty Hunters", L"Deep Space Engineering", L"Universal"};
    for (const std::wstring& n : names)
        for (const std::wstring& f : factions)
            for (int room = 13; room < 80; ++room) // (characters: 13 holds the longest single word)
                for (const bool apart : {false, true})
                {
                    const std::vector<std::wstring> rows = Rows(n + dot + f, apart, [&](const std::wstring& s) { return s.size() <= static_cast<size_t>(room); });
                    std::wstring all;
                    bool wide = false;
                    for (const std::wstring& r : rows)
                        wide = wide || r.size() > static_cast<size_t>(room) || r.empty(), all += (all.empty() ? L"" : L" ") + r;
                    CHECK(!wide);
                    CHECK(all == n + L" " + f || (rows.size() == 1 && !apart && all == n + dot + f)); // (every word is there, in order)
                    CHECK(rows.size() > 1 || n.size() + 3 + f.size() <= static_cast<size_t>(room));
                }
    CHECK(Rows(L"King", true, [](const std::wstring&) { return true; }).size() == 1);
    CHECK(Rows(L"Donaudampfschiff", false, [](const std::wstring& s) { return s.size() < 5; }).size() == 1); // (one word: whole)

    // the tab holds its names and the picture whatever its body's rows are: seen in game at 1280x1024, names 279 + picture 64 + sides 46 over a line of 296
    for (float rows = 100; rows < 700; rows += 7)
        for (float need = 160; need < 430; need += 9)
        {
            const namelines::Widths w = Panel(rows, need, 430, 700, 10.4f);
            CHECK(w.tab >= need - 0.01f && w.body >= w.tab - 0.01f && w.tab <= 430.01f && w.body >= rows - 0.01f);
        }
    const namelines::Widths seen = Panel(296 + 46, 279 + 64 + 46, 430, 1200, 10.4f);
    CHECK(seen.tab >= 389 && seen.body >= 389);
}
