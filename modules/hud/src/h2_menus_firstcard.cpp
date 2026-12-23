// BEFORE YOU FLY: the first start's card over the main menu (docs\design\settings.md 5a), a small page (h2_menus_small.h) on the options' own
// rows (core\ui\options_kit.h kCard): four settings that can stop someone reading or looking at the screen, the flash warning always said, and
// a sample of a spoken line under it all. Every row applies at once; closing it is the skip and keeps them.
#include "h2_menus_small.h"
#include "log.h"
#include "ui/options_kit.h"

namespace h2menus
{
namespace
{
namespace kit = options_page::kit;

void Items(std::vector<optfill::Item>& items, std::wstring& said)
{
    for (const kit::Line& l : kit::Lines())
    {
        optfill::Item i = Setting(l.id.c_str(), Upper(l.name).c_str(), l.value, l.help, l.look == kit::Look::Toggle ? (l.on ? h2::kSetOn : h2::kSetOff) : h2::kSetWords);
        i.sub = !l.state.empty() ? l.state : l.restart ? L"*" : L"", i.off = l.off, i.changed = l.changed;
        for (const std::wstring& v : l.values)
            AlsoHas(i, v);
        items.push_back(i);
    }
    said = kit::Said();
}
void Change(const std::string& id, int dir)
{
    const std::vector<kit::Line>& lines = kit::Lines();
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].id == id)
            return void(kit::Act(static_cast<int>(i), dir));
}
// (stamped as seen now, not as it opened: one that never came to the screen comes again, or the old page has it, and the warning is not lost)
void Seen()
{
    kit::CardTaken();
    Log("hud2 menus: the first start's card stands");
}
void Gone() { kit::Close(true); }
} // namespace

bool OpenFirstCard()
{
    if (!kit::CardDue() || !kit::Open(kit::kCard))
        return false;
    if (kit::Lines().empty()) // (no settings bus: the old page's own way out, options_page.cpp)
        return kit::Close(true), false;
    Small s;
    s.title = kit::CardTitle(), s.note = kit::CardLead(), s.warning = kit::CardWarning(), s.backWord = L"CLOSE";
    s.Items = Items, s.Change = Change, s.Defaults = kit::Defaults, s.Each = kit::Step, s.Seen = Seen, s.Gone = Gone, s.sample = true;
    OpenSmall(s);
    return true;
}
} // namespace h2menus
