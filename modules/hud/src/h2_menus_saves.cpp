// The menus that are a list of saves (h2_menukinds.h): the game's own load and save window, in a game and after a death, and the front end's load
// screen. The rows are the game's list in its order (h2_savetext.h); what is told to the game is told by its window's own controls, on the
// row whose FILE is the one in hand: the window is told to select it, and nothing more is pressed until it says that file is selected.
// No save is written, deleted or renamed here.
#include "flexe.h"
#include "game/gamekeys.h"
#include "game/baseinfo.h"
#include "game/events.h"
#include "game/screens/front_screen.h"
#include "game/screens/pause_screen.h"
#include "game/screens/saves_screen.h"
#include "game/screens/text_screen.h"
#include "game/session.h"
#include "game/shipname.h"
#include "h2_ask.h"
#include "h2_game.h"
#include "h2_menukinds.h"
#include "h2_pics.h"
#include "h2_savetext.h"
#include "hud2.h"
#include "hud2_notice.h"
#include "log.h"
#include "skinmenu.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <algorithm>
#include <vector>

namespace h2menus
{
using namespace winplates;
using h2menufill::Menu;
using h2menufill::Row;

bool BackToPause(bool closed)
{
    HandBack();
    const bool ok = closed && pausescreen::OpenNow();
    if (!ok)
        Log("hud2 menus: no pause menu to go back to (%s): the game goes on", closed ? pauserules::OpenRefusalName(pausescreen::OpenRefused()) : "the page did not close");
    return ok;
}

namespace
{
constexpr const char* kNewRow = "new"; // (a save's id is its file's name, with its .fl)
constexpr int kWaitFrames = 30;        // the window's answer to a select stands at once; so long and no more
constexpr ULONGLONG kRestMs = 200;     // a row rested on: its ship is drawn (not those walked past)
constexpr float kPictureWide = 442;    // u
constexpr ULONGLONG kLeavesMs = 4000;  // the front screen's slide, in or out, and some

bool Front(u32 root)
{
    u32 vt = 0;
    return R32(root, vt) && exe::VtLoadScreen.is(vt);
}
// What the window has selected, and whether it may be told something now
struct Told
{
    bool ok = false;
    std::string file;
    bool overwrites = false; // its SAVE would ask to write over that one
    std::wstring text;       // the name's field
};
Told ToldOf(u32 root)
{
    Told t;
    if (Front(root))
    {
        frontscreen::LoadModel m;
        t.ok = frontscreen::ReadLoad(m, root) && !m.state.asking && m.state.shown[frontrules::kBackButton], t.file = m.selectedFile;
        return t; // (its slide in ends with its buttons: a press meanwhile waits)
    }
    savesscreen::Model m;
    t.ok = savesscreen::Read(m, root) && m.state.confirm == savesrules::kNoConfirm, t.file = m.selectedFile;
    t.overwrites = m.saveConfirm == savesrules::kOverwriteConfirm, t.text = m.editText;
    return t;
}
enum Tell : int // (the two windows' own names for one thing)
{
    kTellSelect,
    kTellLoad,
    kTellDelete,
};
bool Press(u32 root, int what, int row = 0)
{
    const char* why = "";
    const bool front = Front(root);
    const bool ok = front ? frontscreen::PressLoad(what == kTellSelect ? frontrules::kSelect : what == kTellLoad ? frontrules::kLoad : frontrules::kDelete, row, &why)
                          : savesscreen::Press(what == kTellSelect ? savesrules::kSelect : what == kTellLoad ? savesrules::kLoad : savesrules::kDelete, row, &why);
    if (!ok)
        Log("hud2 menus: the game's load window did not take it (%s)", why);
    return ok;
}
bool PressWindow(int action)
{
    const char* why = "";
    const bool ok = savesscreen::Press(action, 0, &why);
    if (!ok)
        Log("hud2 menus: the game's load window did not take it (%s)", why);
    return ok;
}

// ---- an act on a save under way: first the window's selection, then the press
struct Wanted
{
    std::string act, file;
    int frames = 0;
    ULONGLONG since = flclock::WallMs64();
    bool selected = false;
};
struct State
{
    Wanted want;
    std::wstring typed;     // the name's field as read last
    std::wstring own, put;  // the new save's name as it stood; the name the game put over it as it was told to select a save
    int giveBack = 0;       // the frames since a question that needed that select: answered, the field gets `own` again (0: none)
    bool asked = false;     // ... and it was seen
    bool proposed = false;  // the place's name was put into it, or it had one
    int unfocused = 0;      // frames it stood without the key focus
    bool saved = false;     // a SAVE was pressed: the file written gets the hand as the list changes -
    std::vector<std::string> before; // ... the one not in these,
    std::string over;                // ... or the one written over
    unsigned long long stamp = 0;
    std::string rested;     // the row in hand, since when
    ULONGLONG restedAt = 0, leaves = 0;
    bool back = false;      // the front screen's BACK was pressed as it still slid in: told to it as it stands
    int asking = 0;         // frames the front screen's question stood with nothing of ours drawing it
} g;
void Gone() { g = State(); }

void Finish(u32 root, const Told& t)
{
    const Wanted w = g.want;
    g.want = Wanted();
    g.put = t.text, g.giveBack = w.act == "delete" || (w.act == "overwrite" && t.overwrites) ? 1 : 0, g.asked = false;
    bool ok = true;
    if (w.act == "load")
        session::NoteLoading(w.file), ok = Press(root, kTellLoad), g.leaves = ok ? flclock::WallMs64() : 0;
    else if (w.act == "delete")
        ok = Press(root, kTellDelete);
    else if (w.act == "overwrite" && t.overwrites)
        ok = PressWindow(savesrules::kSave);
    else // its name is in the field now. (An old name too long for the field is cut by the game there: saving it makes a new save, never this one over)
    {
        HandTo(kNewRow);
        if (w.act == "edit" && views::DevicePad() && views::device.OpenKeyboard)
            views::device.OpenKeyboard();
    }
    const bool named = w.act == "overwrite" && !t.overwrites; // (nothing written)
    events::Push("menus %s %s %s", w.act.c_str(), w.file.c_str(), named ? "named" : ok ? "ok" : "failed");
    Log("hud2 menus: %s %s %s", w.act.c_str(), w.file.c_str(), named ? "not written: the game takes its name for a new save's, it stands in the field" : ok ? "told to the game" : "not taken");
}
bool GoOn(u32 root)
{
    if (g.want.file.empty())
        return false;
    const Told t = ToldOf(root);
    // (selected already, another name typed over its own since: selected once more, its own name comes back into the field)
    const bool renamed = t.ok && g.want.act == "overwrite" && !t.overwrites && !g.want.selected;
    if (t.ok && savelist::SameFile(t.file, g.want.file) && !renamed)
        return Finish(root, t), true;
    const std::vector<savelist::Row>& rows = savetext::Rows();
    const savelist::Row* const r = savelist::Find(rows, g.want.file);
    if (!r || (Front(root) ? flclock::WallMs64() - g.want.since > kLeavesMs : ++g.want.frames > kWaitFrames))
    {
        Log("hud2 menus: %s %s dropped: the game's window has \"%s\" selected", g.want.act.c_str(), g.want.file.c_str(), t.file.c_str());
        return g.want = Wanted(), false;
    }
    if (t.ok && !g.want.selected)
    {
        g.want.selected = Press(root, kTellSelect, static_cast<int>(r - rows.data()));
        if (const Told now = ToldOf(root); now.ok && savelist::SameFile(now.file, g.want.file))
            return Finish(root, now), true;
    }
    return true;
}
bool Want(u32 root, const char* act, const std::string& file)
{
    g.want = Wanted(), g.want.act = act, g.want.file = file;
    if (const Told t = ToldOf(root); t.ok && t.text != g.put)
        g.own = t.text;
    return GoOn(root);
}

// ---- the name's field: the place's name in it as the page opens, for a new save alone
void Propose(int most)
{
    std::wstring name = baseinfo::BaseName();
    if (name.empty())
        name = baseinfo::SystemName();
    if (most > 0 && static_cast<int>(name.size()) > most)
        name.resize(static_cast<size_t>(most));
    const int typed = textscreen::Type(name);
    if (textscreen::Model edit; textscreen::Read(edit))
        g.typed = edit.text; // (ours, not the player's: the hand stays)
    Log("hud2 menus: the new save's name proposed: %d of %d letters", typed, static_cast<int>(name.size()));
}

// The question is answered: the new save's own name in the field again, in place of the asked one's
void GiveBack(const savesscreen::Model& s)
{
    if (!g.giveBack)
        return;
    if (s.state.confirm != savesrules::kNoConfirm)
        return void(g.asked = true);
    if (!g.asked && ++g.giveBack <= kWaitFrames)
        return;
    g.giveBack = 0;
    textscreen::Model edit;
    if ((s.editText != g.put && !s.editText.empty()) || !textscreen::Read(edit) || !edit.state.textEdit || edit.name != "LoadSave_Edit2")
        return;
    const char* why = "";
    for (size_t i = 0; i < edit.text.size(); ++i)
        (void)textscreen::Press(textrules::kBackspace, 0, &why);
    (void)textscreen::Type(g.own);
    if (textscreen::Read(edit))
        g.typed = edit.text;
    g.put.clear();
}

// ---- the rows and the card
h2::WinStat Fact(const wchar_t* label, const std::wstring& value)
{
    h2::WinStat s;
    s.label = label, s.value.s = value.empty() ? L"?" : value;
    return s;
}
// The picture's side as it is drawn, px (by the page's last frame; none yet: later)
int PictureSide() { return static_cast<int>(lroundf(kPictureWide * h2game::WindowUnit())); }
h2::WinCard CardOf(const savelist::Row& s, const std::wstring& name, const std::wstring& mode, bool rested)
{
    h2::WinCard c;
    c.pic = h2pics::SavedShip(s.ship, PictureSide(), rested);
    c.name.s = name, c.kind = {s.time, h2::kToneQuiet};
    c.stats = {Fact(L"LOCATION", savetext::PlaceOf(s.base, s.system)), Fact(L"SHIP", savetext::Loads(s) ? shipname::Name(s.ship) : L"NOT INSTALLED"),Fact(L"LEVEL", std::to_wstring(s.rank)),
               Fact(L"CREDITS", hud2notice::Money(s.credits))};
    if (!mode.empty())
        c.stats.push_back(Fact(L"MODE", mode));
    return c;
}
// The game as it is now: the new save's card
h2::WinCard CardNow(const std::wstring& name, bool rested)
{
    savelist::Row s;
    s.ship = baseinfo::ShipArch();
    h2::WinCard c = CardOf(s, name, L"", rested);
    c.kind.s = L" "; // (no date yet: its line stays, so the facts stand where every save's do)
    const std::wstring base = baseinfo::BaseName(), system = baseinfo::SystemName();
    const int level = baseinfo::PlayerLevel();
    const long long credits = baseinfo::Credits();
    c.stats[0] = Fact(L"LOCATION", base.empty() || system.empty() ? base + system : base + L", " + system);
    c.stats[2] = Fact(L"LEVEL", level < 0 ? L"" : std::to_wstring(level)), c.stats[3] = Fact(L"CREDITS", credits < 0 ? L"" : hud2notice::Money(credits));
    return c;
}
std::wstring NameOf(const savelist::Row& s) { return s.desc.empty() ? std::wstring(s.file.begin(), s.file.end()) : s.desc; } // (a save with no name of its own: its file's, in ASCII)

// What every one of them has: the saves, the hand's card. `first`: the rows before them (the new save's)
void List(Menu& m, const std::string& hand, bool isNew, const std::wstring& newName)
{
    const std::vector<savelist::Row>& saves = savetext::Rows();
    m.list = true, m.head = L"SAVES", m.count = std::to_wstring(saves.size()), m.empty = L"NO SAVED GAMES", m.pic = kPictureWide, m.facts = 4;
    const ULONGLONG now = flclock::WallMs64();
    const savelist::Row* at = isNew ? nullptr : savelist::Find(saves, hand);
    if (!at && !isNew && !saves.empty())
        at = &saves.front();
    const std::string id = at ? at->file : isNew ? kNewRow : "";
    if (id != g.rested)
        g.restedAt = g.rested.empty() ? 0 : now, g.rested = id;
    const bool rested = now - g.restedAt >= kRestMs;
    for (const savelist::Row& s : saves)
    {
        const std::wstring mode = savetext::ModeOf(s.file);
        Row r;
        r.id = s.file, r.word = NameOf(s), r.sub = savetext::Join(Upper(savelist::SystemName(s.system)), mode), r.date = s.time, r.code = s.autosave ? 1 : 0;
        m.rows.push_back(r);
        m.facts = std::max(m.facts, mode.empty() ? 4 : 5);
        if (&s == at)
            m.card = CardOf(s, r.word, mode, rested), m.carded = true;
    }
    if (isNew)
        m.card = CardNow(newName, rested), m.carded = true;
}

Got SavesRead(u32 root, const Hand& hand, Menu& m)
{
    savesscreen::Model s;
    if (!savesscreen::Read(s, root) || !s.state.singlePlayer)
        return Got::No;
    const bool save = s.state.mode == savesrules::kSaveMode;
    const bool isNew = save && (hand.id == kNewRow || hand.id.empty());
    if (save)
    {
        if (!s.hasEdit)
            return Got::No;
        textscreen::Model edit;
        Row r;
        r.id = kNewRow, r.field = true, r.typed = s.editText;
        r.word = s.saveConfirm == savesrules::kOverwriteConfirm ? L"OVERWRITE" : L"NEW SAVE"; // (the game's own rule: the picked save's name unchanged is that save)
        if (textscreen::Read(edit) && edit.state.textEdit && edit.name == "LoadSave_Edit2")
            r.most = edit.state.maxChars, r.caret = isNew ? edit.state.caret : -1;
        m.rows.push_back(r);
        if (s.editText != g.typed && s.editText != g.put && !s.editText.empty() && g.want.file.empty() && g.proposed && !isNew) // (typed on an old save's row: the letters are the field's)
            HandTo(kNewRow);
        g.typed = s.editText;
    }
    List(m, hand.id, isNew, isNew && !s.editText.empty() ? s.editText : L"NEW SAVE");
    m.title = save ? L"SAVE GAME" : L"LOAD GAME", m.note = Upper(baseinfo::Docked() ? baseinfo::BaseName() : baseinfo::SystemName());
    const savelist::Row* const in = isNew ? nullptr : savelist::Find(savetext::Rows(), hand.id.empty() && !m.rows.empty() ? m.rows.front().id : hand.id);
    const bool mine = in && !in->autosave;
    if (save && isNew)
        m.acts.push_back({"save", s.saveConfirm == savesrules::kOverwriteConfirm ? L"OVERWRITE" : L"SAVE", h2menufill::kA});
    else if (save && mine)
        m.acts.push_back({"overwrite", L"OVERWRITE", h2menufill::kA});
    else if (!save && in && savetext::Loads(*in))
        m.acts.push_back({"load", L"LOAD", h2menufill::kA});
    if (save && (mine || (isNew && hand.pad && views::device.OpenKeyboard)))
        m.acts.push_back({"edit", L"EDIT NAME", h2menufill::kY});
    if (mine && s.button[savesrules::kDeleteButton] && s.state.shown[savesrules::kDeleteButton])
        m.acts.push_back({"delete", L"DELETE", h2menufill::kX});
    // (after a death the game's window has neither RESUME nor its X: no way back, the main menu is the other way on)
    // (RESUME by the key that opens the game's menu, as the pad's Menu button does both: it types nothing, so it stands beside a name too)
    if (const int vk = gamekeys::Vk(fl::USER_PAUSE, VK_F1); s.state.shown[savesrules::kResumeButton])
    {
        const bool taken = h2menufill::ListHas(vk, gamekeys::Vk(fl::USER_ENTER, VK_RETURN), gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE));
        m.acts.push_back(h2menufill::ResumeAct(vk, gamekeys::Word(fl::USER_PAUSE, VK_F1), taken, isNew, Types(vk)));
        m.acts.push_back({"back", L"BACK", h2menufill::kB});
    }
    else if (s.state.shown[savesrules::kMainButton])
        m.acts.push_back(h2menufill::MainMenuAct("mainmenu"));
    return Got::Yes;
}
void NoteSave(const std::string& over)
{
    g.before.clear(), g.over = over;
    for (const savelist::Row& r : savetext::Rows())
        g.before.push_back(r.file);
}
bool SavesDo(u32 root, const char* act, const Row* row)
{
    const std::string a = act, file = row && !row->field ? row->id : "";
    if (a == "back")
        return BackToPause(PressWindow(savesrules::kResume));
    if (a == "resume")
        return PressWindow(savesrules::kResume);
    if (a == "mainmenu")
        return PressWindow(savesrules::kMainMenu); // (the game asks)
    if (a == "save")
        return NoteSave(""), g.saved = PressWindow(savesrules::kSave);
    if (a == "edit" && row && row->field)
        return views::device.OpenKeyboard && (views::device.OpenKeyboard(), true);
    if (file.empty())
        return false;
    savesscreen::Model s;
    if (a == "load" && savesscreen::Read(s, root) && s.state.mode == savesrules::kLoadMode) // (a game that runs is lost by it: after a death there is none)
        return AskFirst(L"LOAD SAVE?", L"Unsaved progress will be lost.", L"LOAD", [root, file] { (void)Want(root, "load", file); });
    if ((g.saved = a == "overwrite"))
        NoteSave(file);
    return Want(root, act, file);
}
void SavesStep(u32 root, float)
{
    (void)GoOn(root);
    savesscreen::Model s;
    if (!savesscreen::Read(s, root) || s.state.mode != savesrules::kSaveMode || !s.hasEdit)
        return;
    GiveBack(s);
    const unsigned long long stamp = savelist::Stamp();
    if (stamp != g.stamp)
    {
        if (g.saved && g.stamp) // (written: the new one in hand, and a name for the next)
        {
            const std::vector<savelist::Row>& rows = savetext::Rows();
            const auto r = std::find_if(rows.begin(), rows.end(), [](const savelist::Row& q) { return std::find(g.before.begin(), g.before.end(), q.file) == g.before.end(); });
            if (r != rows.end() || savelist::Find(rows, g.over)) // (the one written over leaves the list for a moment: not yet)
                HandTo(r != rows.end() ? r->file : g.over), g.saved = false;
        }
        g.stamp = stamp, g.proposed = false;
    }
    if (g.proposed || s.state.confirm != savesrules::kNoConfirm || s.state.selected >= 0)
        return;
    if (!s.editText.empty())
        return void(g.proposed = true);
    textscreen::Model edit;
    if (textscreen::Read(edit) && edit.state.textEdit && edit.name == "LoadSave_Edit2")
        Propose(edit.state.maxChars), g.proposed = true;
    else if (++g.unfocused > 60)
        Log("hud2 menus: the name's field has no key focus: no name proposed"), g.proposed = true;
}

Got FrontRead(u32 root, const Hand& hand, Menu& m)
{
    frontscreen::LoadModel f;
    if (!frontscreen::ReadLoad(f, root))
        return Got::No;
    if (skinmenu::Waiting() || (g.leaves && flclock::WallMs64() - g.leaves < kLeavesMs)) // (CONTINUE only passes through it; or it slides away)
        return Got::Nothing;
    g.leaves = 0;
    g.asking = f.state.asking && !h2ask::Due() ? g.asking + 1 : 0;
    if (g.asking > 60) // (its delete question hides its list: one nobody draws would stand unseen)
        return Got::No;
    List(m, hand.id, false, L"");
    m.title = L"LOAD GAME";
    const savelist::Row* const in = savelist::Find(savetext::Rows(), hand.id.empty() && !m.rows.empty() ? m.rows.front().id : hand.id);
    if (in && savetext::Loads(*in))
        m.acts.push_back({"load", L"LOAD", h2menufill::kA});
    if (in && !in->autosave)
        m.acts.push_back({"delete", L"DELETE", h2menufill::kX});
    m.acts.push_back({"back", L"BACK", h2menufill::kB});
    return Got::Yes;
}
bool FrontDo(u32 root, const char* act, const Row* row)
{
    if (std::string(act) != "back")
        return g.back = false, row && Want(root, act, row->id);
    g.want = Wanted(), g.leaves = flclock::WallMs64(); // (out of sight at once)
    return g.back = true;
}
void FrontStep(u32 root, float)
{
    (void)GoOn(root);
    if (!g.back || !ToldOf(root).ok)
        return;
    const char* why = "";
    const bool ok = frontscreen::PressLoad(frontrules::kBack, 0, &why);
    g.back = false;
    if (ok)
        g.leaves = flclock::WallMs64(), HandBack();
    Log("hud2 menus: back to the main menu %s%s", ok ? "taken" : "not taken: ", why);
}
} // namespace

const Kind kSaves = {"saves", &exe::VtGameLoadScreen, SavesRead, SavesDo, SavesStep, Gone};
const Kind kFrontLoad = {"load", &exe::VtLoadScreen, FrontRead, FrontDo, FrontStep, Gone};
} // namespace h2menus
