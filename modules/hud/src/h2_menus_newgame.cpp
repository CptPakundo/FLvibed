// NEW GAME: one small page over the main menu (h2_menus_small.h) before the game loads - how it is played, where the story starts (the
// install's choice), how hard it is -, then START. The levels are the game's own option with its own words (core\game\difficulty.h), the modes
// the session's (core\game\session.h), which START hands both.
#include "game/choices/choices.h"
#include "game/difficulty.h"
#include "game/events.h"
#include "game/session.h"
#include "h2_menus_small.h"
#include "log.h"
#include "str.h"

#include <algorithm>

namespace h2menus
{
namespace
{
constexpr u32 kLevelWords = 1794; // (the game's four strings, difficulty.h Level's order)
constexpr const char *kStory = "story", *kStart = "start";
struct State
{
    bool stays = false; // the campaign picked is not possible, and the page has said so
    int mode = session::NORMAL, level = -1, was = -1;
} n;

int Story()
{
    const choices::Live* const c = choices::Instance();
    for (int i = 0; c && i < c->Count(); ++i)
        if (!strcmp(c->Id(i), kStory) && c->Offered(i, -1))
            return i;
    return -1;
}
int StoryAt(int c) { return choices::Instance()->Picked(c) >= 0 ? choices::Instance()->Picked(c) : choices::Instance()->Installed(c); }
std::wstring LevelWord(int level) { return level < 0 ? L"CUSTOM" : Upper(str::Widen(events::IdsText(kLevelWords + static_cast<u32>(level)))); }

void Items(std::vector<optfill::Item>& items, std::wstring& said)
{
    if (session::Offered(session::ASSISTED) || session::Offered(session::SPEEDRUN)) // (one way to play is no choice)
    {
        optfill::Item i = Setting("mode", L"MODE", Upper(session::ChoiceOf(n.mode).name), session::DescOf(n.mode));
        for (int m = session::NORMAL; m <= session::SPEEDRUN; ++m)
            if (session::Offered(m))
                AlsoHas(i, Upper(session::ChoiceOf(m).name));
        items.push_back(i);
    }
    if (const int c = Story(); c >= 0)
    {
        const choices::Live& live = *choices::Instance();
        optfill::Item i = Setting(kStory, L"CAMPAIGN", Upper(str::Widen(live.ValueName(c, std::max(0, StoryAt(c))))), str::Widen(live.Help(c)));
        for (int v = 0; v < live.Values(c); ++v)
            if (live.Offered(c, v))
                AlsoHas(i, Upper(str::Widen(live.ValueName(c, v))));
        i.mod = Upper(str::Widen(live.Mod(c)));
        if (live.When(c) == 's')
            i.sub = L"*", said = L"* Needs a restart.";
        items.push_back(i);
    }
    optfill::Item i = Setting("level", L"DIFFICULTY", LevelWord(n.level), L"How much damage your ship takes.");
    for (int l = 0; l < difficulty::kLevels; ++l)
        AlsoHas(i, LevelWord(l));
    items.push_back(i);
    items.push_back(Setting(kStart, L"START", L"", L"Starts a new game.", h2::kSetGoes));
    if (n.stays)
        said = L"The campaign could not be changed. A new game starts as before.";
}
void Start()
{
    if (const choices::Live* const c = choices::Instance(); c && !c->NewGame() && !n.stays)
        return void(n.stays = true); // (said once; the next START starts what it can)
    const char* why = "";
    if (n.level >= 0 && n.level != n.was && !difficulty::Choose(n.level, &why))
        Log("new game: the difficulty is not set: %s", why);
    std::string what;
    CloseSmall();
    const bool ok = session::Begin(static_cast<session::Mode>(n.mode), &what);
    events::Push("menus new-game %s", ok ? "ok" : "failed");
    Log("new game: mode %d, level %d: %s", n.mode, n.level, what.c_str());
}
void Change(const std::string& id, int dir)
{
    const int by = dir < 0 ? -1 : 1;
    if (id == kStart)
        return Start();
    if (id == "level")
        n.level = n.level < 0 ? static_cast<int>(difficulty::Average) : (n.level + by + difficulty::kLevels) % difficulty::kLevels;
    else if (id == "mode")
        do
            n.mode = (n.mode + by + 3) % 3;
        while (!session::Offered(n.mode));
    else if (const int c = Story(); c >= 0)
    {
        const choices::Live& live = *choices::Instance();
        int v = std::max(0, StoryAt(c));
        for (int tries = 0; tries < live.Values(c); ++tries)
            if (v = (v + by + live.Values(c)) % live.Values(c); live.Offered(c, v))
                break;
        n.stays = !live.Set(c, v == live.Installed(c) ? -1 : v);
    }
}
} // namespace

void OpenNewGame()
{
    n = State(), n.level = n.was = difficulty::LevelOf(difficulty::Chosen());
    OpenSmall({L"NEW GAME", L"FREELANCER", Items, Change, kStart}); // (on START: one more press and it goes)
}
} // namespace h2menus
