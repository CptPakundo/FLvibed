// The multiplayer account screen (h2_menukinds.h): the account's ID in a field, under it what it is for. The ID stands plain, as the
// game shows it, since this is where a player writes it down (OW 2148: no function lost). Its letters go from the game's field to the drawing
// and nowhere else (mpsession_screen.h AccountLetters, h2\h2_window.h WinCell::secret). The field is the game's: it has the keys, its
// own letters alone (0-9, A-F, -) and its own most.
#include "flexe.h"
#include "game/screens/mpsession_screen.h"
#include "game/screens/text_screen.h"
#include "h2_menukinds.h"
#include "ui/views.h"

namespace h2menus
{
using h2menufill::Menu;
using h2menufill::Row;

namespace
{
constexpr const char* kTypes = "type";
Later g_later;

Got Read(u32 root, const Hand& hand, Menu& m)
{
    mpsession::AccountModel a;
    textscreen::Model edit;
    if (!mpsession::ReadAccount(a, root) || !textscreen::ReadEdit(a.edit, edit))
        return Got::No;
    if (a.state.leaving || g_later.action == mpsessionrules::kAccountBack) // (out of sight at once)
        return Got::Nothing;
    m.list = m.form = true, m.title = L"MULTIPLAYER ACCOUNT", m.note = L"FREELANCER", m.head = L"ACCOUNT";
    Row r;
    r.id = "id", r.word = L"ACCOUNT ID", r.field = r.secret = true, r.most = edit.state.maxChars, r.caret = edit.state.caret;
    if (!mpsession::AccountLetters(root, r.typed))
        return Got::No;
    r.typed = Upper(r.typed); // (as the game's field shows them)
    m.rows.push_back(r);
    // (the game's long text in short: its own names a button it does not have)
    m.card.paras = {{{L"This ID is the key to your characters on every server. Write it down: you need it again after a new install.", h2::kToneWord}, false},
                    {{L"You have an ID already? Type it here in place of this one.", h2::kToneWord}, false}};
    m.carded = true, m.cardLines = 4;
    m.acts.push_back({"accept", L"SELECT SERVER", h2menufill::kA});
    if (hand.pad && views::device.OpenKeyboard)
        m.acts.push_back({kTypes, L"TYPE", h2menufill::kY});
    m.acts.push_back({"back", L"BACK", h2menufill::kB});
    return Got::Yes;
}
bool Do(u32, const char* act, const Row*)
{
    const std::string a = act;
    if (a == kTypes)
        return views::device.OpenKeyboard && (views::device.OpenKeyboard(), true);
    return g_later.Tell(a == "back" ? mpsessionrules::kAccountBack : mpsessionrules::kAccept);
}
void Step(u32, float)
{
    if (g_later.Step("account", mpsessionrules::ActionName, [](const char** why) { return mpsession::PressAccount(g_later.action, why); }) == mpsessionrules::kAccountBack)
        HandBack();
}
void Gone() { g_later = Later(); }
} // namespace

const Kind kAccount = {"account", &exe::VtAccountScreen, Read, Do, Step, Gone};
} // namespace h2menus
