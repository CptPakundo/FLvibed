// FLvibed - the game's Options screen's page description (audit 176_ U4): claimed by NN_Preferences' class, out of sight while HUD 2 stands
// for it (h2_menus_options.cpp draws it and answers for it), its actions the window's own buttons (core\game\screens\prefs_screen.cpp, borrowed
// in single player and multiplayer). Claimed by nobody - HUD 2 cannot draw it - the window is seen again under the skin's plate, with
// FLvibed's button and its page in it (core\host\uibtn.cpp), and the pad has its own screen (padmenus.cpp Options).
#include "prefs_page.h"

#include "../../h2_menus.h"
#include "../pagelist.h"
#include "game/screens/prefs_screen.h"

#include <new>
#include <sstream>

namespace prefspage
{
using prefsscreen::Model;

static void Init(void* m) { new (m) Model(); }
static void Done(void* m) { static_cast<Model*>(m)->~Model(); }
static bool Read(void* model, u32 root) { return prefsscreen::Read(*static_cast<Model*>(model), root); }

// Every field Visit names but the sizes is read from the window itself (7 + 5 tabs twice + 12 + 3 groups twice + the keys shown +
// 6 + a line per row or key row): the model holds nothing of its own.
constexpr uint32_t kWindowFields = 7 + 2 * prefsrules::kPages + 12 + 2 * prefsrules::kSubTabs + 1 + 6 + prefsrules::kRows + prefsrules::kKeyRows;

static void Visit(const void* m, page::FieldVisitor& v)
{
    const Model& o = *static_cast<const Model*>(m);
    const prefsrules::State& s = o.state;
    v.Field("page", s.page);
    v.Field("target", s.target);
    v.Field("inGame", s.inGame);
    v.Field("turning", s.turning);
    v.Field("question", static_cast<int>(s.question));
    v.Text("title", o.title.c_str());
    v.Field("readable", o.readable);
    char name[16];
    for (int i = 0; i < prefsrules::kPages; ++i)
    {
        snprintf(name, sizeof(name), "tab%d", i);
        v.Field(name, s.tab[i]);
        snprintf(name, sizeof(name), "tabWord%d", i);
        v.Text(name, o.tabWord[i].c_str());
    }
    v.Text("closeWord", o.closeWord.c_str());
    v.Text("defaultsWord", o.defaultsWord.c_str());
    v.Text("cancelWord", o.cancelWord.c_str());
    v.Field("close", s.close);
    v.Field("defaults", s.defaults);
    v.Field("cancel", s.cancel);
    v.Field("yes", s.yes);
    v.Field("no", s.no);
    for (int i = 0; i < 3; ++i)
    {
        snprintf(name, sizeof(name), "ask%d", i);
        v.Text(name, o.ask[i].c_str());
    }
    v.Text("yesWord", o.yesWord.c_str());
    v.Text("noWord", o.noWord.c_str());
    for (int i = 0; i < prefsrules::kSubTabs; ++i)
    {
        snprintf(name, sizeof(name), "group%d", i);
        v.Field(name, s.subTab[i]);
        snprintf(name, sizeof(name), "groupWord%d", i);
        v.Text(name, o.groupWord[i].c_str());
    }
    int keys = 0;
    for (bool shown : s.rowKey)
        keys += shown;
    v.Field("keysShown", keys);
    v.Field("keysChanged", o.keysChanged);
    v.Field("captureCommand", o.captureCommand);
    v.Field("captureSecondary", o.captureSecondary);
    v.Field("conflict", o.conflict);
    // The screen's size round a try of another resolution, a line per row of the page, and the buttons another product made
    const prefsrules::SizeTry& z = o.size;
    wchar_t t[400];
    swprintf_s(t, L"%dx%d -> %dx%d%s now %dx%d%s", z.beforeW, z.beforeH, z.triedW, z.triedH, z.standing ? L" standing" : z.over ? L" over" : L"",
               z.steadyW, z.steadyH, z.Moved() ? L" MOVED" : L"");
    v.Text("size", t);
    for (size_t i = 0; i < o.rows.size(); ++i)
    {
        const prefsscreen::Row& r = o.rows[i];
        if (r.kind == prefsrules::RowKind::Blank)
            continue;
        std::wostringstream l;
        l << prefsrules::RowKindName(r.kind) << L" | " << r.caption << L" | " << r.value;
        if (r.kind == prefsrules::RowKind::Toggle)
            l << L" | on=" << r.on;
        if (r.kind == prefsrules::RowKind::Slider || r.kind == prefsrules::RowKind::Picker)
            l << L" | " << r.at << L" of " << r.lo << L".." << r.hi;
        if (r.greyed)
            l << L" | greyed";
        snprintf(name, sizeof(name), "\nrow%d", static_cast<int>(i));
        v.Text(name, l.str().c_str());
    }
    if (!o.keyRows.empty())
    {
        v.Field("\ngroup", o.group);
        v.Field("first", o.keyFirst);
        v.Field("last", o.keyLast);
    }
    for (size_t i = 0; i < o.keyRows.size(); ++i)
    {
        const prefsscreen::KeyRow& r = o.keyRows[i];
        snprintf(name, sizeof(name), "\nrow%d", static_cast<int>(i));
        v.Text(name, (r.command + L" | " + r.key + L" | " + r.second + (r.fixed ? L" | fixed" : L"")).c_str());
    }
    for (const inforules::Para& p : o.credits)
        v.Text("\npara", p.Text().c_str());
    for (const prefsscreen::Added& a : o.added)
        v.Text("\nadded", (a.name + L" | " + a.words + L" | by " + (a.maker.empty() ? L"?" : a.maker)).c_str());
}

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

const page::DialogDesc kPrefs = {
    {kId, "menus", page::Kind::Dialog, {prefsscreen::kClass, "NN_Preferences", h2menus::Takes, nullptr}, page::Park::Sight, page::Pause::None,
     nullptr, 0, nullptr, 0, prefsscreen::kActions, prefsscreen::kActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(Model), Init, Read, nullptr, Visit, nullptr, kWindowFields, Done},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kPrefs);
} // namespace prefspage
