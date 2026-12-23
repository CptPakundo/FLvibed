// The game's chat log into the side chat (h2_chatfeed.h). No line's words are ever written to a log file of ours.
#include "h2_chatfeed.h"

#include "h2_playerink.h"
#include "h2_reads.h"

#include "clock.h"
#include "game/mpgroup.h"
#include "game/screens/mpchat_screen.h"
#include "game/space.h"
#include "ui/talk.h"

#include <utility>
#include <vector>

namespace h2chatfeed
{
namespace
{
struct Waiting
{
    talk::Line line;
    double at = 0; // when it came, on the box's clock (talk::Box::Now), so it stands among what was said in the order both came
};
std::vector<Waiting> g_waits;

// who says it by the one rule of a player's colour (h2_playerink.h: himself, his group, his standing where his ship is near), else white, as the
// server sends every name; the words in the colour they came in, which is their channel's
talk::Line LineOf(const mpchat::LogLine& l, const mpgroup::Model& players)
{
    std::vector<std::wstring> names;
    for (const mpgroup::Player& p : players.players)
        names.push_back(p.name);
    const mpchatrules::Said s = mpchatrules::SaidOf(l.text, l.pieces, mpchatrules::NameLength(l.text, names.data(), static_cast<int>(names.size())));
    talk::Line t;
    t.name = s.name, t.text = s.words, t.cls = talk::kTyped, t.rel = talk::kPlayer, t.own = true, t.ink = s.coloured ? s.rgb : 0;
    t.live = talk::TypedSec(s.words);
    for (const mpgroup::Player& p : players.players)
        if (!s.name.empty() && p.name == s.name)
        {
            mpgroup::Player q = mpgroup::Known(p.id, 0); // (his standing, where his ship is near)
            q.own = p.own, q.mate = q.mate || p.mate;
            if (const int rgb = h2::PlayerRgb(hud2::g_coreModel.travel.colours, q))
                t.rgb = h2::NameFloor(static_cast<uint32_t>(rgb)); // (as light as every name of the chat)
            t.rel = p.own ? talk::kYou : talk::kPlayer;
            break;
        }
    return t;
}
} // namespace

void Step(bool shows)
{
    static std::vector<mpchat::LogLine> news;
    static bool online = space::Multiplayer();
    bool emptied = false;
    const bool some = mpchat::News(news, emptied);
    // (from single player onto a server the log says nothing: it was empty)
    if (const bool on = space::Multiplayer(); on != online || emptied)
        online = on, g_waits.clear(), talk::Clear(talk::box);
    if (some)
    {
        const u32 now = flclock::CrtStampMs();
        mpgroup::Model players;
        mpgroup::Read(players); // (not read: no names known, the lines whole)
        for (const mpchat::LogLine& l : news)
            if (talk::Line t = LineOf(l, players); !t.text.empty())
                g_waits.push_back({std::move(t), talk::box.Now() - mpchatrules::AgoSec(now, l.stamp)});
        if (g_waits.size() > talk::kKept)
            g_waits.erase(g_waits.begin(), g_waits.end() - static_cast<std::ptrdiff_t>(talk::kKept));
    }
    if (!shows || g_waits.empty())
        return;
    for (const Waiting& w : g_waits)
        talk::Arrive(talk::box, w.line, talk::box.Now() - w.at);
    g_waits.clear();
}
} // namespace h2chatfeed
