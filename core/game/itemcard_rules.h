// The dealer's item card after a purchase that sold the good out, pure (core\host\itemcardhook.cpp).
#pragma once
#include <cstdint>

namespace itemcard
{
// The longest the game's answer to a purchase is waited for: one that never comes must not keep a card away
constexpr uint64_t kAnswerMs = 5000;

// What the dealer's window reads as it is about to show its selected row's card
struct Row
{
    uint32_t good = 0;   // the good the row shows now
    int index = -1;      // the row
    uint32_t bought = 0; // the good last bought
    bool waits = false;  // its purchase has no answer yet: until then the game keeps the old selection
    bool soldOut = false;
};

// Bought to the last one, the good leaves the list and the next one slides into the row still selected: the player never chose that
// one, so its card is not shown until the answer, when the game drops or keeps the selection itself. Another row is the player's choice.
class Slid
{
public:
    bool Hides(const Row& r, uint64_t nowMs)
    {
        if (!r.waits || !r.soldOut || !r.bought || r.good == r.bought)
        {
            m_good = 0;
            return false;
        }
        if (m_good != r.bought)
            m_good = r.bought, m_index = r.index, m_since = nowMs, m_left = false;
        m_left |= r.index != m_index;
        return !m_left && nowMs - m_since < kAnswerMs;
    }

private:
    uint32_t m_good = 0;
    int m_index = -1;
    uint64_t m_since = 0;
    bool m_left = false; // another row was chosen since: whatever is selected now is the player's choice
};
} // namespace itemcard
