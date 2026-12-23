// The STATUS page: the server's stats answer, the factions' list and the one in hand's card (h2_dockstate.h; what is drawn:
// h2_dockfill_nn.h DescribeStatus; the window's own rules: core\game\screens\status_screen.h).
#include "h2_dockstate.h"

#include "game/screens/status_screen.h"

namespace h2dock
{
const char* StatusMissing() { return statusscreen::PilotReady() ? nullptr : "the stats answer's hook or a symbol of the STATUS rule is missing"; }
void OpenStatus() // (the server's stats answer in the window's own words, statusscreen::PilotNow)
{
    g.look = MendHand(), g.cardOf.clear(), g.lookText = 0, g.lookRead = {};
    g.look.was = ~0u; // (a shoulder still held from the page before steps no second window)
    Untried(g.pilotUntried, "the STATUS page (it asks as the game's window does)");
    statusscreen::MakeKnown(); // (the window's factory's own step at every open: its group made known)
    // (only an answer after this open is the page's: the one standing now may be an earlier visit's, or none since a load)
    g.pilot = statusscreen::Pilot(), g.pilotFrom = statusscreen::PilotSeq();
    statusscreen::AskPilot(true);
    Log("hud2 dock: the STATUS page is open");
}
// The STATUS page's frame: the window's request each second (as its draw sends it), the answer by its rule (statusscreen::PilotNow)
MendAsk StatusStepOf(const Ins& in, float dt) // (the walk; the faction card's words scrolled as every card's, TextStep)
{
    const int row = g.look.row;
    const MendAsk a = FactionStep(g.look, g.factions, g.facts, g.windows, in, dt);
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(g.windows.size()) ? &g.windows[static_cast<size_t>(in.at.window)] : nullptr;
    g.lookText = g.look.row != row ? 0 : TextStep(TextKept(g.lookText), g.lookRead, in, on, "status", 0, in.pressed, dt);
    return a;
}
bool StatusRead(const MendAsk&)
{
    statusscreen::AskPilot();
    if (statusscreen::PilotFault() && !ReadFaulted("the stats")) // (a fault in the request or the window's function: no WAITING forever)
        return false;
    Facts& f = g.facts;
    f.server = space::Multiplayer();
    if (statusscreen::PilotNow(g.pilot) && g.pilot.seq && g.pilot.seq != g.pilotFrom) // (an answer after the open: WAITING till then, the world not held)
    {
        f.answered = true, f.standings.clear(), f.filters.clear(), f.pilot.clear(), f.pilotGap.clear();
        // (the list's filter and order: the STATUS page's own rule, status_model.h ShowRepsOf)
        statusscreen::Model all;
        statusscreen::Focus view;
        for (const statusscreen::Rep& r : g.pilot.reps)
            if (!r.name.empty()) // (a faction the game has no name for is no row: status_model.h Model::reps)
                all.reps.push_back(r);
        Listed(f, all.reps.size());
        f.band = attitude::kBand;
        view.filter = static_cast<statusrules::Filter>(g.factions.filter), view.byName = f.byName = g.factions.byName;
        statusscreen::ShowRepsOf(all, view);
        for (int i = 0; i < statusrules::kFilters; ++i)
        {
            h2::WinTab t;
            t.id = std::to_string(i), t.word = statusrules::FilterWord(static_cast<statusrules::Filter>(i)), t.on = i == g.factions.filter;
            f.filters.push_back(t);
        }
        for (const statusscreen::Rep& r : all.shown)
        {
            const statusrules::Band b = statusrules::BandOf(r.v);
            f.standings.push_back({std::to_string(r.id), r.name, r.v, b <= statusrules::Unfriendly ? -1 : b >= statusrules::Warm ? 1 : 0, statusrules::BandWord(b), b == statusrules::Unfriendly});
        }
        if (g.byName != g.factions.byName) // (another order: the faction in hand stays in hand)
            for (size_t i = 0; i < f.standings.size(); ++i)
                if (f.standings[i].id == g.cardOf)
                    g.look.row = static_cast<int>(i);
        g.byName = g.factions.byName;
        for (int i = 0; i < statusscreen::kStats; ++i)
            if (!(f.server && i == statusscreen::kPilotNext)) // (the window hides the next level's row on a server)
                f.pilot.push_back({g.pilot.head[i], {g.pilot.stat[i], h2::kToneWord}, {}}), f.pilotGap.push_back(statusscreen::kPilotGap[i]);
        // (how far the worth is on its way to the next level, under that line: only where the game asks for a sum, not a mission)
        if (const long long next = screens::Number(g.pilot.stat[statusscreen::kPilotNext]); !f.server && next > 0)
            f.pilot[statusscreen::kPilotNext].share = statusrules::Share(screens::Number(g.pilot.stat[statusscreen::kPilotNext - 1]), next);
    }
    ReadPlace(f, kStatus);
    const int n = static_cast<int>(f.standings.size());
    f.row = g.look.row = n ? RowIn(g.look.row, n) : 0;
    if (!n) // (a filter that passes no one: no faction in hand, so no card)
        f.row = -1, g.cardOf.clear(), f.card = h2::WinCard();
    else
    {
        const Standing& s = f.standings[static_cast<size_t>(f.row)];
        h2::WinCard& c = f.card;
        if (s.id != g.cardOf) // (the card follows the row in hand; its words are read once a faction)
        {
            g.cardOf = s.id, c = h2::WinCard();
            c.name = {s.name, h2::kToneWord};
            c.paras = CardText(statusscreen::FactionCard(static_cast<u32>(std::stoul(s.id))));
        }
        // (its standing as the server's last answer has it, in the word and the number; and how far that is from the one at which it attacks)
        const bool hostile = attitude::Hostile(s.feeling);
        c.kind = {hostile ? s.word + L": " + (*f.words)[kWAttacks] : s.word, StandingTone(s.attitude, s.mild)};
        auto two = [](const wchar_t* as, float v) { wchar_t t[16]; swprintf_s(t, as, v); return std::wstring(t); };
        const float far = hostile ? -attitude::kBand - s.feeling : s.feeling + attitude::kBand;
        c.fields = {{(*f.words)[kWStanding], {two(L"%+.2f", s.feeling), c.kind.tone}, {}},
                    {(*f.words)[hostile ? kWHostileTo : kWHostileAt] + L" " + two(L"%.2f", -attitude::kBand), {two(L"%.2f ", far) + (*f.words)[hostile ? kWToGo : kWAway], h2::kToneWord}, {}}};
    }
    f.card.first = g.lookText;
    f.listRows = 0; // (the rows the list shows, as last drawn)
    for (h2game::Box b; f.listRows < n && h2game::WindowBox(h2::kPartRow, 0, g.firstRow + f.listRows, b);)
        ++f.listRows;
    if (h2game::Box b; h2game::WindowBox(h2::kPartList, 0, -1, b))
        g.firstRow = static_cast<int>(h2::WinHitOf(b.subject).index);
    return true;
}
namespace
{
std::string ActsSaid() // (the prompts' words, for the checks)
{
    std::string s;
    for (const h2::Window& w : g.windows)
        for (const auto& a : w.acts)
            s += w.id == "prompts" ? "[" + text::Utf8(a.word) + "]" : "";
    return s;
}
} // namespace
void StatusSaid(std::string& s)
{
    const Facts& f = g.facts;
    s += TitleSaid(kStatus) + " answer=" + std::to_string(g.pilot.seq) + " lookRow=" + std::to_string(f.row) + " stats=";
    for (const h2::WinStat& st : f.pilot)
        s += "[" + text::Utf8(st.label) + "=" + text::Utf8(st.value.s) + "]";
    s += " factions=" + std::to_string(f.standings.size());
    for (const Standing& st : f.standings)
        s += " [" + st.id + " " + text::Utf8(st.name) + " " + std::to_string(lroundf(st.feeling * 1000.0f)) + "/1000]";
    s += " card=[" + text::Utf8(f.card.name.s) + " " + std::to_string(f.card.paras.empty() ? 0 : f.card.paras[0].text.s.size()) + " chars]";
    s += " groups=" + std::to_string(g.factions.filter) + " byName=" + std::to_string(f.byName ? 1 : 0) + " listRows=" + std::to_string(f.listRows) + " firstRow=" + std::to_string(g.firstRow) + " acts=" + ActsSaid();
}
bool StatusWaits() { return !g.facts.answered; }
} // namespace h2dock
