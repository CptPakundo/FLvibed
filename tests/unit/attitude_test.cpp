// The game's band of hostile, neutral and friendly (core\game\attitude.h; docs\game\combat.md "one band"): both edges are inside their
// class, everything between is neutral. Checked as it is compiled too: the questions are constexpr.
#include "game/attitude.h"

#include "test.h"

#include <limits>

void Test_attitude()
{
    using attitude::Of;
    using attitude::Stand;
    static constexpr struct
    {
        float att;
        Stand stand;
    } kCases[] = {{-1.0f, Stand::Hostile},   {-0.6f, Stand::Hostile},   {-0.5999f, Stand::Neutral}, {0.0f, Stand::Neutral},
                  {0.2f, Stand::Neutral},    {0.5999f, Stand::Neutral}, {0.6f, Stand::Friendly},    {1.0f, Stand::Friendly}};
    constexpr auto right = []
    {
        for (const auto& c : kCases)
            if (Of(c.att) != c.stand || attitude::Hostile(c.att) != (c.stand == Stand::Hostile) ||
                attitude::Friendly(c.att) != (c.stand == Stand::Friendly))
                return false;
        return true;
    };
    static_assert(right());
    CHECK(right());
    CHECK(Of(std::numeric_limits<float>::quiet_NaN()) == Stand::Neutral); // no number: neutral, as the game's
}
