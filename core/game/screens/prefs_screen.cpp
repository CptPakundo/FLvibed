// The game's Options screen's reads and actions: prefs_screen.h. The fields (read 17 Nov 2026 in Ghidra, HDE 0.7.1, audit 176_ U4:
// PrefsMessage 0x4AC0A0, the page show 0x4AE4B0, the leave question 0x4B2540, the question box 0x4ABFB0, the capture 0x4AFB80, the
// binder 0x4AD600, the frame 0x4AB6E0; docs\game\menus.md "Options screen `NN_Preferences`"): +0x32D in game, +0x32E the
// hidden first-start window, +0x344 the title, the page buttons +0x34C + 4 page, the close X +0x348, MainMenuButton +0x360; the
// current page +0x7F4, the page asked for +0x7F8, the page turn +0x8A0; DEFAULT +0x7B0, CANCEL +0x7A8; the questions +0x84A (leave
// a page with changes), +0x84D (keep the resolution; seconds left +0x8C0, a double), +0x84C (key capture); their box +0x4E4, texts
// +0x4E8 / +0x4EC / +0x4F0, YES +0x4F4, NO +0x4F8; CONTROLS: the groups +0x4C4 + 4 i, the key buttons +0x450 / +0x484 + 4 row, the
// page changed +0x848 (any page), the capture's record copy +0x850 (its command +0x870, secondary +0x87C, a conflict +0x87E).
#include "prefs_screen.h"

#include "flexe.h"
#include "game/render.h"
#include "game/room.h"
#include "game/space.h"
#include "hook.h"
#include "log.h"
#include "maker.h"
#include "nnhelp_screen.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace prefsscreen
{
using namespace winplates;

constexpr u32 kInGame = 0x32D, kHiddenDefaults = 0x32E, kTitle = 0x344, kCloseX = 0x348, kTabs = 0x34C, kMainMenu = 0x360,
              kPage = 0x7F4, kTarget = 0x7F8, kTurning = 0x8A0, kDefaults = 0x7B0, kCancel = 0x7A8, kLeaveAsk = 0x84A,
              kKeepAsk = 0x84D, kCaptureAsk = 0x84C, kSecondsLeft = 0x8C0, kQuestionTexts = 0x4E8, kYes = 0x4F4, kNo = 0x4F8,
              kSubTabs = 0x4C4, kPrimaryKeys = 0x450, kSecondaryKeys = 0x484, kKeysChanged = 0x848, kCaptureCommand = 0x870,
              kCaptureSecondary = 0x87C, kConflict = 0x87E;
const hk::Sym* const kClass = &exe::VtPrefs;

static bool IsPrefs(u32 root)
{
    u32 vt = 0;
    u8 hidden = 1;
    return root && R32(root, vt) && exe::VtPrefs.is(vt) && R8(root + kHiddenDefaults, hidden) && !hidden;
}

static bool Field(u32 root, u32 at, u32& ctl) { return R32(root + at, ctl); }

// ---- the page's content, from the controls the game shows (docs\game\menus.md "The menus parked": rows from the controls).
// Each control's class by its mouse handler (vt[0x4C]): a mod's own control in a member's place makes the page unreadable, never misread.
constexpr u32 kHeads = 0x574, kCaptions = 0x5AC, kToggles = 0x5E4, kToggleWords = 0x61C, kBars = 0x654, kNumbers = 0x6FC, kSmallButtons = 0x734,
              kSmallWords = 0x76C, kPicker = 0x564, kPickerWords = 0x570, kCommands = 0x37C, kKeyWords = 0x3B0, kSecondWords = 0x3E4, kKeyBar = 0x4B8,
              kGroupWords = 0x4D4, kGroup = 0x838, kTabWords = 0x364, kAnswerWords = 0x4FC, kMembers = 0x340, kMembersEnd = 0x7F0,
              kCredits = 0x7F0, kToggleState = 0x3A0, kBarLo = 0x3C0, kBarHi = 0x3C4, kBarAt = 0x3C8;

static bool Handles(u32 ctl, hk::Sym& handler)
{
    u32 vt = 0, fn = 0;
    return ctl && R32(ctl, vt) && R32(vt + 0x4C, fn) && handler.is(fn);
}
// A member's control when the game shows it (bit 0; bit 1 may be ours or the skin's); 0 not shown. `good` false: shown, but not of its class.
static u32 ShownMember(u32 root, u32 at, hk::Sym* handler, bool& good)
{
    u32 c = 0, vt = 0;
    if (!Field(root, at, c) || !c || !Shown(c))
        return 0;
    good &= handler ? Handles(c, *handler) : R32(c, vt) && exe::VtTitleText.is(vt);
    return c;
}
static bool WordsOf(u32 root, u32 at, std::wstring& out, bool& good) // a shown text (an empty one is shown too)
{
    const u32 c = ShownMember(root, at, nullptr, good);
    if (c)
        TextOf(c, out);
    return c != 0;
}
static bool GreyedText(u32 root, u32 at) // the colour the game greys a line with (0x4B0920 from [0x679B94], else [0x679BB0])
{
    u32 c = 0, colour = 0;
    return exe::UiColourSelected.ok() && Field(root, at, c) && c && R32(c + kColour, colour) && colour == Mem<u32>(exe::UiColourSelected);
}
static bool BarOf(u32 bar, float& at, float& lo, float& hi)
{
    return RBytes(bar + kBarAt, &at, 4) && RBytes(bar + kBarLo, &lo, 4) && RBytes(bar + kBarHi, &hi, 4);
}

static bool ReadRows(Model& m)
{
    const u32 root = m.root;
    bool good = true;
    // the picker stands on one line and is moved up to it: the caption nearest its height is its line
    const u32 picker = ShownMember(root, kPicker, &exe::CycleClick, good);
    int pickerRow = -1;
    ui::Item p, c;
    float best = 0;
    for (int i = 0; picker && i < prefsrules::kRows; ++i)
    {
        const u32 cap = ShownMember(root, kCaptions + 4 * i, nullptr, good);
        if (cap && ui::ControlRect(picker, p) && ui::ControlRect(cap, c) && (pickerRow < 0 || std::fabs(p.y - c.y) < best))
            pickerRow = i, best = std::fabs(p.y - c.y);
    }
    if (picker && pickerRow < 0)
        return false;
    for (int i = 0; i < prefsrules::kRows; ++i)
    {
        Row r;
        std::wstring head;
        const bool isHead = WordsOf(root, kHeads + 4 * i, head, good);
        const bool isLine = WordsOf(root, kCaptions + 4 * i, r.caption, good);
        const u32 toggle = ShownMember(root, kToggles + 4 * i, &exe::ToggleButtonClick, good);
        const u32 bar = ShownMember(root, kBars + 4 * i, &exe::ScrollBarClick, good);
        const u32 button = ShownMember(root, kSmallButtons + 4 * i, &exe::TextButtonClick, good);
        r.kind = prefsrules::RowKindOf(isHead, isLine, toggle != 0, bar != 0, pickerRow == i, button != 0);
        switch (r.kind)
        {
        case prefsrules::RowKind::Head: r.caption = head; break;
        case prefsrules::RowKind::Toggle:
        {
            u32 state = 1; // (0 = ENABLED)
            good &= R32(toggle + kToggleState, state);
            r.on = state == 0, r.control = toggle;
            WordsOf(root, kToggleWords + 4 * i, r.value, good);
            break;
        }
        case prefsrules::RowKind::Slider:
            r.control = bar;
            good &= BarOf(bar, r.at, r.lo, r.hi);
            WordsOf(root, kNumbers + 4 * i, r.value, good);
            break;
        case prefsrules::RowKind::Picker:
            r.control = picker;
            good &= BarOf(picker, r.at, r.lo, r.hi);
            WordsOf(root, kPickerWords, r.value, good);
            break;
        case prefsrules::RowKind::Button:
            r.control = button;
            WordsOf(root, kSmallWords + 4 * i, r.value, good);
            break;
        default: break;
        }
        r.greyed = r.kind != prefsrules::RowKind::Blank && r.kind != prefsrules::RowKind::Head && GreyedText(root, kCaptions + 4 * i);
        m.rows.push_back(r);
    }
    return good;
}

static bool ReadKeys(Model& m)
{
    bool good = true;
    u32 group = 0;
    if (!R32(m.root + kGroup, group) || group >= static_cast<u32>(prefsrules::kSubTabs))
        return false;
    m.group = static_cast<int>(group);
    for (int i = 0; i < prefsrules::kSubTabs; ++i)
        WordsOf(m.root, kGroupWords + 4 * i, m.groupWord[i], good);
    for (int i = 0; i < prefsrules::kKeyRows; ++i)
    {
        KeyRow r;
        WordsOf(m.root, kCommands + 4 * i, r.command, good);
        WordsOf(m.root, kKeyWords + 4 * i, r.key, good);
        WordsOf(m.root, kSecondWords + 4 * i, r.second, good);
        r.fixed = GreyedText(m.root, kKeyWords + 4 * i);
        m.keyRows.push_back(r);
    }
    float lo = 0;
    if (const u32 bar = ShownMember(m.root, kKeyBar, &exe::ScrollBarClick, good))
        good &= BarOf(bar, m.keyFirst, lo, m.keyLast);
    return good;
}

// The window's shown buttons that are none of its members, each with the text standing on it (a text control is made beside its button).
static void ReadAdded(Model& m)
{
    std::vector<u32> members((kMembersEnd - kMembers) / 4), texts;
    if (!RBytes(m.root + kMembers, members.data(), members.size() * 4))
        return;
    const auto member = [&](u32 c) { return std::find(members.begin(), members.end(), c) != members.end(); };
    u32 c = 0;
    if (!R32(m.root + kChild, c))
        return;
    for (int n = 0; c && n < 512; ++n)
    {
        u32 vt = 0;
        if (Shown(c) && !member(c) && R32(c, vt))
        {
            char name[33] = {};
            RBytes(c + kName, name, 32);
            if (exe::VtTitleText.is(vt))
                texts.push_back(c);
            else if (Handles(c, exe::IconButtonClick) || Handles(c, exe::TextButtonClick) || Handles(c, exe::ToggleButtonClick))
                m.added.push_back({c, std::wstring(name, name + strlen(name)), L"", maker::Of(c)});
        }
        if (!R32(c + kSibling, c))
            break;
    }
    for (Added& a : m.added)
        for (u32 t : texts)
        {
            ui::Item b, w;
            if (a.words.empty() && ui::ControlRect(a.ctl, b) && ui::ControlRect(t, w) && std::fabs(b.x - w.x) <= b.hw && std::fabs(b.y - w.y) <= b.hh)
                TextOf(t, a.words);
        }
    for (Added& a : m.added) // (our own button has no text control: its caption is drawn, options_page.cpp DrawCaption)
        if (a.words.empty() && a.name == L"FLvibedOptionsButton")
            a.words = L"FLVIBED", a.maker = L"FLvibed";
}

static void ReadContent(Model& m)
{
    const int page = m.state.page;
    if (page == prefsrules::kControls)
        m.readable = ReadKeys(m) && std::any_of(m.keyRows.begin(), m.keyRows.end(), [](const KeyRow& r) { return !r.command.empty(); });
    else if (page == prefsrules::kCredits)
    {
        u32 c = 0;
        m.readable = Field(m.root, kCredits, c) && c && Shown(c) && infobody::ReadText(c, m.credits) && !m.credits.empty();
    }
    else if (page > prefsrules::kControls && page < prefsrules::kCredits)
        m.readable = ReadRows(m) && std::any_of(m.rows.begin(), m.rows.end(), [](const Row& r) { return r.kind != prefsrules::RowKind::Blank; });
    bool words = true;
    WordsOf(m.root, kDefaults + 4, m.defaultsWord, words);
    WordsOf(m.root, kCancel + 4, m.cancelWord, words);
    for (int i = 0; i < prefsrules::kPages; ++i)
        WordsOf(m.root, kTabWords + 4 * i, m.tabWord[i], words);
    WordsOf(m.root, kTabWords + 4 * prefsrules::kPages, m.closeWord, words);
    if (!words)
        m.readable = false;
    ReadAdded(m);
}

static prefsrules::SizeTry g_size; // (kept between reads: a try is told by the reads before it)
static u8 g_steady[0x28];          // exe::DisplaySettings as they were with no try standing: what the size before is handed back with
static bool g_steadyHas = false;
static u32 g_sizeRoot = 0; // the window g_size was read of last

bool Read(Model& m, u32 root)
{
    m = Model();
    if (!IsPrefs(root))
        return false;
    m.root = root;
    prefsrules::State& s = m.state;
    u32 page = 0, target = 0;
    u8 inGame = 0, turning = 0, leave = 0, keep = 0, capture = 0, changed = 0;
    if (!R32(root + kPage, page) || !R32(root + kTarget, target) || !R8(root + kInGame, inGame) || !R8(root + kTurning, turning) ||
        !R8(root + kLeaveAsk, leave) || !R8(root + kKeepAsk, keep) || !R8(root + kCaptureAsk, capture) || !R8(root + kKeysChanged, changed))
        return false;
    s.page = static_cast<int>(page), s.target = static_cast<int>(target);
    s.inGame = inGame != 0, s.turning = turning != 0;
    s.question = prefsrules::QuestionOf(leave != 0, keep != 0, capture != 0);
    m.keysChanged = changed != 0;
    for (int i = 0; i < prefsrules::kPages; ++i)
    {
        if (!Field(root, kTabs + 4 * i, m.tab[i]))
            return false;
        s.tab[i] = m.tab[i] && Shown(m.tab[i]);
    }
    if (!Field(root, kCloseX, m.closeX) || !Field(root, kMainMenu, m.mainMenu) || !Field(root, kDefaults, m.defaults) ||
        !Field(root, kCancel, m.cancel) || !Field(root, kYes, m.yes) || !Field(root, kNo, m.no))
        return false;
    s.close = (m.closeX && Shown(m.closeX)) || (m.mainMenu && Shown(m.mainMenu));
    s.defaults = m.defaults && Shown(m.defaults), s.cancel = m.cancel && Shown(m.cancel);
    s.yes = m.yes && Shown(m.yes), s.no = m.no && Shown(m.no);
    for (int i = 0; i < prefsrules::kSubTabs; ++i)
    {
        if (!Field(root, kSubTabs + 4 * i, m.subTab[i]))
            return false;
        s.subTab[i] = m.subTab[i] && Shown(m.subTab[i]);
    }
    for (int r = 0; r < prefsrules::kKeyRows; ++r)
    {
        if (!Field(root, kPrimaryKeys + 4 * r, m.rowKey[2 * r]) || !Field(root, kSecondaryKeys + 4 * r, m.rowKey[2 * r + 1]))
            return false;
        s.rowKey[2 * r] = m.rowKey[2 * r] && Shown(m.rowKey[2 * r]);
        s.rowKey[2 * r + 1] = m.rowKey[2 * r + 1] && Shown(m.rowKey[2 * r + 1]);
    }
    u32 title = 0;
    if (Field(root, kTitle, title) && title)
        TextOf(title, m.title); // (a title not read stays empty: the window is still the game's)
    for (int i = 0; i < 3; ++i)
    {
        u32 t = 0;
        if (Field(root, kQuestionTexts + 4 * i, t) && t && Shown(t) && TextOf(t, m.ask[i]))
            m.question += (m.question.empty() ? L"" : L" | ") + m.ask[i];
    }
    for (int i = 0; i < 2; ++i)
    {
        u32 t = 0;
        if (Field(root, kAnswerWords + 4 * i, t) && t && Shown(t))
            TextOf(t, i ? m.noWord : m.yesWord);
    }
    int w = 0, h = 0;
    if (s.question == prefsrules::Question::KeepResolution)
        RBytes(root + kSecondsLeft, &m.secondsLeft, sizeof(m.secondsLeft));
    double countdown = g_size.left; // (not read: as it was, no end of it)
    RBytes(root + kSecondsLeft, &countdown, sizeof(countdown));
    g_sizeRoot = root;
    if (render::ScreenSize(w, h))
        g_size.Step(s.question, w, h, countdown);
    if (!g_size.standing && !g_size.Owed() && exe::DisplaySettings.ok())
        g_steadyHas = RBytes(static_cast<u32>(exe::DisplaySettings.get()), g_steady, sizeof g_steady);
    m.size = g_size;
    ReadContent(m);
    if (s.question == prefsrules::Question::KeyCapture)
    {
        u32 cmd = 0;
        u8 secondary = 0, conflict = 0;
        if (R32(root + kCaptureCommand, cmd) && R8(root + kCaptureSecondary, secondary) && R8(root + kConflict, conflict))
            m.captureCommand = static_cast<int>(cmd), m.captureSecondary = secondary != 0, m.conflict = conflict != 0;
    }
    return true;
}

u32 Open()
{
    // the page buttons are built with the window as their parent (PrefsInitElements 0x4A9790 -> the icon button factory): the
    // owner of a shown one, checked by its class (a few steps up, should a mod nest them)
    for (const char* name : {"keymapButton", "VideoButton"})
    {
        u32 c = uiclick::FindVisible(name);
        for (int i = 0; c && i < 4; ++i)
        {
            if (!R32(c + kParent, c))
                break;
            if (IsPrefs(c))
                return c;
        }
    }
    return 0;
}

// ---- the actions: the window's own button (the game's click, as a mouse release on it)
static u32 ControlOf(const Model& m, int action, int arg)
{
    switch (action)
    {
    case prefsrules::kTab: return arg >= 0 && arg < prefsrules::kPages ? m.tab[arg] : 0;
    case prefsrules::kClose: return m.closeX && Shown(m.closeX) ? m.closeX : m.mainMenu; // (the pad's order before the page: the X first)
    case prefsrules::kDefaults: return m.defaults;
    case prefsrules::kCancel: return m.cancel;
    case prefsrules::kYes: return m.yes;
    case prefsrules::kNo: return m.no;
    case prefsrules::kSubTab: return arg >= 0 && arg < prefsrules::kSubTabs ? m.subTab[arg] : 0;
    case prefsrules::kRowKey: return arg >= 0 && arg < prefsrules::kKeyRows * 2 ? m.rowKey[arg] : 0;
    }
    return 0;
}

template <int kAction>
static int MayAction(const void* model, int arg)
{
    return prefsrules::ActionMay(static_cast<const Model*>(model)->state, kAction, arg);
}
template <int kAction>
static bool Control(u32 root, int arg)
{
    Model m;
    if (!Read(m, root))
        return false;
    const u32 c = ControlOf(m, kAction, arg);
    return c && uiclick::Click(c);
}

#define PREFS_ACTION(id, name)                                                                                                       \
    {id, name, nullptr, nullptr, MayAction<id>, nullptr, Control<id>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kActions[] = {
    PREFS_ACTION(prefsrules::kTab, "tab"),       PREFS_ACTION(prefsrules::kClose, "close"), PREFS_ACTION(prefsrules::kDefaults, "defaults"),
    PREFS_ACTION(prefsrules::kCancel, "cancel"), PREFS_ACTION(prefsrules::kYes, "yes"),     PREFS_ACTION(prefsrules::kNo, "no"),
    PREFS_ACTION(prefsrules::kSubTab, "group"),  PREFS_ACTION(prefsrules::kRowKey, "key"),
};
#undef PREFS_ACTION
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

bool Press(int action, int arg, const char** why, int* effect)
{
    *why = "options screen not open";
    const u32 root = Open();
    Model m;
    if (!root || !Read(m, root))
        return false;
    const screens::ActionDesc* a = nullptr;
    for (const screens::ActionDesc& d : kActions)
        if (d.id == action)
            a = &d;
    *why = "no such action";
    if (!a)
        return false;
    if (effect)
        *effect = action == prefsrules::kTab ? prefsrules::TabEffect(m.state, arg) : prefsrules::EffectOf(m.state, action);
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = space::Multiplayer(), env.root = root; // (the same window in multiplayer: every route is Borrowed in both)
    const screens::Outcome o = runner.Run(*a, &m, arg, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        if (m.state.question == prefsrules::Question::KeepResolution && (action == prefsrules::kYes || action == prefsrules::kNo))
            g_size.Answered(action == prefsrules::kYes);
        return true;
    }
    *why = o.result == screens::Result::Refused ? prefsrules::RefusalName(o.reason) : "button not clickable";
    return false;
}

void GiveSizeBack()
{
    if (int w = 0, h = 0; g_size.standing && !IsPrefs(g_sizeRoot) && render::ScreenSize(w, h))
        g_size.Gone(w, h);
    if (!g_size.Owed() || !g_steadyHas || !exe::SetupScreen.ok() || !exe::MainHwnd.ok())
        return;
    const prefsrules::SizeTry was = g_size;
    g_size = prefsrules::SizeTry(); // (asked once, whatever comes of it)
    u8 want[sizeof g_steady];
    memcpy(want, g_steady, sizeof want);
    const bool ok = hk::Call<bool(__cdecl*)(HWND, const u8*, u8*)>(exe::SetupScreen, Mem<HWND>(exe::MainHwnd), want, &Mem<u8>(exe::DisplaySettings));
    Log("options: %dx%d not kept, %dx%d %s", was.triedW, was.triedH, was.beforeW, was.beforeH, ok ? "again" : "REFUSED by the game");
}

// ---- the rows, for a page that draws them
// The resolution's own click (0x597760, HDE 0.7.1): its value by its step, which way and its repeat's wait noted, held in its range - one
// less at the top where +0x3B4 says the top is one past the last -, then what the bar does (uiclick::Scroll)
static bool MovePicker(u32 ctl, float way)
{
    using Msg = int(__thiscall*)(u32, u32, u32, u32);
    __try
    {
        const bool past = Mem<u8>(ctl + 0x3B4) != 0;
        Mem<float>(ctl + kBarAt) += way * Mem<float>(ctl + 0x3D0);
        Mem<u32>(ctl + 0x3B8) = way > 0 ? 1u : 0u, Mem<u32>(ctl + 0x3BC) = 0x3E99999A;
        Mem<float>(ctl + kBarHi) -= past ? 1.0f : 0.0f;
        hk::Call<void(__thiscall*)(u32)>(exe::ScrollBarClamp, ctl);
        Mem<float>(ctl + kBarHi) += past ? 1.0f : 0.0f;
        hk::Call<void(__thiscall*)(u32)>(exe::ScrollBarLayout, ctl);
        const u32 parent = Mem<u32>(ctl + 4);
        if (!parent)
            return false;
        reinterpret_cast<Msg>((*reinterpret_cast<void***>(parent))[0x5C / 4])(parent, 0xF005, ctl, 0);
        const u32 win = reinterpret_cast<u32(__thiscall*)(u32)>((*reinterpret_cast<void***>(parent))[8 / 4])(parent);
        if (win)
            reinterpret_cast<Msg>((*reinterpret_cast<void***>(win))[0xA8 / 4])(win, 0x3E, ctl, static_cast<u32>(static_cast<int>(Mem<float>(ctl + kBarAt))));
        return win != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool Move(u32 root, const Row& row, float by)
{
    if (!IsPrefs(root) || !row.control || row.greyed || !Shown(row.control))
        return false;
    switch (row.kind)
    {
    case prefsrules::RowKind::Toggle:
    case prefsrules::RowKind::Button: return uiclick::Click(row.control);
    case prefsrules::RowKind::Slider: return uiclick::Scroll(row.control, by, false, nullptr, nullptr) >= 0;
    case prefsrules::RowKind::Picker: return exe::ScrollBarClamp.ok() && exe::ScrollBarLayout.ok() && Handles(row.control, exe::CycleClick) && MovePicker(row.control, by < 0 ? -1.0f : 1.0f);
    default: return false;
    }
}

// The option records of a page (docs\game\menus.md "The menus parked"): a vector of 0x18 bytes each, its string for help at +4
constexpr u32 kRecords[prefsrules::kPages] = {0, 0x508, 0x548, 0x528, 0}, kRecord = 0x18; // (CONTROLS, GENERAL, PERFORMANCE, AUDIO, CREDITS)
constexpr u32 kKeyRecords[prefsrules::kSubTabs] = {0x800, 0x810, 0x820}, kKeyRecord = 0x2C;
static int RecordsAt(u32 root, u32 at, u32 size, u32& begin)
{
    u32 end = 0;
    if (!R32(root + at, begin) || !R32(root + at + 4, end) || !begin || end < begin || (end - begin) % size || (end - begin) / size > 256)
        return 0;
    return static_cast<int>((end - begin) / size);
}
u32 HelpOf(u32 root, int page, int i)
{
    u32 begin = 0, ids = 0;
    if (!IsPrefs(root) || page < 0 || page >= prefsrules::kPages || !kRecords[page] || i < 0 || i >= RecordsAt(root, kRecords[page], kRecord, begin))
        return 0;
    return R32(begin + static_cast<u32>(i) * kRecord + 4, ids) ? ids : 0;
}

struct Bound // a command's keys in the game's key map
{
    int command, keys, vk[2];
    u32 mods[2];
};
static int ReadKeyMap(Bound* out, int most) // (guarded: no C++ object in this frame)
{
    int n = 0;
    __try
    {
        const u32 last = Mem<u32>(exe::KeyCommands);
        u32 node = last ? Mem<u32>(last) : 0;
        for (int guard = 0; node && node != last && guard < 1000 && n < most; ++guard, node = Mem<u32>(node))
        {
            const u32 entry = node + 8, begin = Mem<u32>(entry + 0x14), end = Mem<u32>(entry + 0x18);
            if (end < begin || end - begin > 64 * 8)
                continue;
            Bound& b = out[n++] = {Mem<int>(entry), 0, {}, {}};
            for (u32 at = begin; begin && at < end && b.keys < 2; at += 8, ++b.keys)
                b.vk[b.keys] = Mem<int>(at), b.mods[b.keys] = Mem<u32>(at + 4);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}
bool Commands(u32 root, std::vector<Command>& out)
{
    out.clear();
    if (!IsPrefs(root) || !exe::KeyCommands.ok())
        return false;
    std::vector<Bound> map(512);
    map.resize(static_cast<size_t>(ReadKeyMap(map.data(), static_cast<int>(map.size()))));
    for (int g = 0; g < prefsrules::kSubTabs; ++g)
    {
        u32 begin = 0;
        const int n = RecordsAt(root, kKeyRecords[g], kKeyRecord, begin);
        for (int i = 0; i < n; ++i)
        {
            const u32 at = begin + static_cast<u32>(i) * kKeyRecord;
            Command c;
            u32 command = 0, kind = 0;
            u8 editable = 0;
            if (!R32(at + 0x18, c.name) || !R32(at + 0x1C, c.help) || !R32(at + 0x20, command) || !R32(at + 0x24, kind) || !R8(at + 0x28, editable))
                return false;
            c.group = g, c.at = i, c.command = static_cast<int>(command), c.kind = static_cast<int>(kind), c.editable = editable != 0;
            for (const Bound& b : map)
                if (b.command == c.command)
                    c.keys = b.keys, std::copy(b.vk, b.vk + 2, c.vk), std::copy(b.mods, b.mods + 2, c.mods);
            out.push_back(c);
        }
    }
    return !out.empty();
}
bool Bind(u32 root, const Command& c, bool second)
{
    Model m;
    const char* why = "";
    if (!c.editable || !Read(m, root) || m.state.page != prefsrules::kControls || m.state.question != prefsrules::Question::None)
        return false;
    if (m.group != c.group && (!Press(prefsrules::kSubTab, c.group, &why) || !Read(m, root) || m.group != c.group))
        return false;
    const auto top = [&] { return static_cast<int>(m.keyFirst); };
    if (u32 bar = 0; (c.at < top() || c.at >= top() + prefsrules::kKeyRows) && Field(root, kKeyBar, bar) && bar)
    {
        const int to = c.at < top() ? c.at : c.at - prefsrules::kKeyRows + 1;
        if (uiclick::Scroll(bar, static_cast<float>(to) - m.keyFirst, false, nullptr, nullptr) < 0 || !Read(m, root))
            return false;
    }
    const int row = c.at - top();
    return row >= 0 && row < prefsrules::kKeyRows && Press(prefsrules::kRowKey, row * 2 + (second ? 1 : 0), &why);
}
} // namespace prefsscreen
