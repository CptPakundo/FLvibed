// The multiplayer character select (h2_menukinds.h): the game's five columns over the characters this account has on the server
// (core\game\screens\mpchars_screen.h), under them the server's news and what it says of itself, in its own words. The one in hand is the game's own
// selection, so LOAD and DELETE are the window's buttons; DELETE's question is the game's (h2_ask.h).
#include "flexe.h"
#include "game/screens/mpchars_screen.h"
#include "game/screens/mpsession_screen.h"
#include "h2_menukinds.h"
#include "hud2_notice.h"
#include "text.h"

#include <algorithm>

namespace h2menus
{
using h2menufill::Menu;
using h2menufill::Row;

namespace
{
constexpr u32 kHeads[mpchars::kColumns] = {0xAF1, 0x6002F, 0xAF2, 0x6004A, 0x60049}; // (the game's words for its columns)
constexpr float kChars[mpchars::kColumns] = {30, 7, 14, 28, 24};
constexpr size_t kMost = 5; // an account's on a server: the game's own rule (docs\game\multiplayer.md)

struct State
{
    std::string in; // the one in hand
    Later later;
} s;

Got Read(u32 root, const Hand& hand, Menu& m)
{
    mpsession::CharModel w;
    mpchars::List l;
    if (!mpsession::ReadChar(w, root) || !mpchars::Read(l, root))
        return Got::No;
    if (w.state.leaving || s.later.action == mpsessionrules::kCharBack || s.later.action == mpsessionrules::kCharMenu) // (out of sight at once)
        return Got::Nothing;
    m.list = true, m.title = L"SELECT A CHARACTER", m.note = L"MULTIPLAYER";
    m.empty = L"NO CHARACTERS ON THIS SERVER YET", m.lines = static_cast<int>(kMost), m.cardLines = 12;
    m.saidNote = {std::to_wstring(l.all.size()) + L" OF " + std::to_wstring(kMost) + L" CHARACTERS", l.all.size() < kMost ? h2::kToneQuiet : h2::kToneFair};
    for (int c = 0; c < mpchars::kColumns; ++c)
        m.cols.push_back({std::to_string(c), Upper(text::InfoCard(kHeads[c])), kChars[c], c != l.column ? 0 : l.up ? 1 : -1}); // (three of the words are cards)
    const mpchars::Character* at = l.all.empty() ? nullptr : &l.all.front();
    for (const mpchars::Character& c : l.all)
    {
        Row r;
        r.id = c.id, r.word = c.name;
        r.cells = {{std::to_wstring(c.rank), h2::kToneWord}, {hud2notice::Money(c.money), h2::kToneMoney}, {c.ship, h2::kToneWord}, {c.system, h2::kToneWord}};
        m.rows.push_back(r);
        if (c.id == hand.id || (hand.id.empty() && c.id == l.pick))
            at = &c;
    }
    s.in = at ? at->id : std::string();
    if (hand.id.empty() && at)
        HandTo(at->id);
    m.card.paras = ParasOf(w.motd), m.carded = true;
    for (h2::WinPara& p : ParasOf(w.details))
        m.card.paras.push_back(std::move(p));
    if (hand.head >= 0)
        m.acts.push_back({h2menufill::kActSort, L"SORT", h2menufill::kA});
    else if (at)
        m.acts.push_back({"load", L"LOAD", h2menufill::kA});
    if (l.all.size() < kMost)
        m.acts.push_back({"new", L"NEW CHARACTER", h2menufill::kY});
    if (at && hand.head < 0)
        m.acts.push_back({"delete", L"DELETE", h2menufill::kX});
    m.acts.push_back({"back", L"BACK", h2menufill::kB}); // (to the server list: BACK, the menus' one word for B, OW 2439)
    m.acts.push_back(h2menufill::MainMenuAct("menu"));
    return Got::Yes;
}
bool Do(u32 root, const char* act, const Row* row)
{
    const std::string a = act;
    if (a == h2menufill::kActSort)
        return row && mpchars::Sort(root, row->code);
    if (a == "load" || a == "delete") // (that row's, wherever the hand goes next)
        return row && !row->id.empty() && s.later.Tell(a == "load" ? mpsessionrules::kLoad : mpsessionrules::kDelete, row->id);
    return s.later.Tell(a == "new" ? mpsessionrules::kNewCharacter : a == "menu" ? mpsessionrules::kCharMenu : mpsessionrules::kCharBack);
}
void Step(u32 root, float)
{
    mpsession::CharModel w;
    if (!mpsession::ReadChar(w, root) || w.state.asking || w.state.leaving) // (its question's answer takes the one selected as it is given)
        return;
    const bool needs = s.later.action == mpsessionrules::kLoad || s.later.action == mpsessionrules::kDelete;
    if (needs)
    {
        mpchars::List l;
        if (!mpchars::Read(l, root) || std::none_of(l.all.begin(), l.all.end(), [](const mpchars::Character& c) { return c.id == s.later.on; }))
            return s.later.Drop("characters", mpsessionrules::ActionName, "it is not on the list any more");
    }
    const std::string& want = needs ? s.later.on : s.in;
    const bool on = !want.empty() && mpchars::Pick(root, want);
    const int took = s.later.Step("characters", mpsessionrules::ActionName, [&](const char** why) {
        *why = "that character is not selected";
        return (!needs || on) && mpsession::PressChar(s.later.action, 0, why);
    });
    if (took == mpsessionrules::kCharMenu)
        HandBack();
}
void Gone() { s = State(); }
} // namespace

const Kind kCharacters = {"characters", &exe::VtMpCharSelect, Read, Do, Step, Gone};
} // namespace h2menus
