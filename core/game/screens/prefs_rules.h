// FLvibed - the game's Options screen (NN_Preferences) as a page (audit 176_ U4), pure: its pages, the questions it asks over
// them, which of the window's own buttons a press may click, and what the window's handler then does with the click. Every rule is
// the game's, read in Freelancer.exe (HDE 0.7.1) and cited where it stands: the handler PrefsMessage 0x4AC0A0 (vt[0xA8]), the page
// switch 0x4AEE30, the leave question 0x4B2540, the key capture 0x4AFB80 / 0x4AD600 (docs\game\menus.md "Options screen
// `NN_Preferences`", audit 82c 1d). Not FLvibed's own options page (core\ui\options_page.cpp, optrules): that one is hosted inside
// this window. No game include: core\game\screens\prefs_screen.cpp reads the window's values into them; tests\unit\prefs_rules_test.cpp
// holds them.
#pragma once

namespace prefsrules
{
// The current page, +0x7F4 (the page being switched to: +0x7F8). 5 / 6 = leaving (0x4AEE30: 5 = the close X or MAIN MENU /
// RETURN TO GAME, the window then frees itself in game and slides out in the front end).
enum Page : int
{
    kControls = 0,    // keymapButton +0x34C (CONTROLS: the key table, core\game\screens\keymap_rules.h)
    kGeneral = 1,     // interfaceButton +0x350
    kPerformance = 2, // VideoButton +0x354
    kAudio = 3,       // AudioButton +0x358
    kCredits = 4,     // CreditsButton +0x35C (built in the front end only)
    kLeaving = 5,
    kLeavingFront = 6,
};
constexpr int kPages = 5;

// The questions the window asks over its page, each answered by the same two buttons +0x4F4 (YES / OK / CLEAR) and +0x4F8 (NO /
// CANCEL), in the order the handler tests them. While one stands the handler acts on those two only and ignores every other
// click (PrefsMessage returns 0).
enum class Question : int
{
    None = 0,
    Leave,          // +0x84A: leaving any page (CONTROLS, GENERAL, PERFORMANCE, AUDIO: each hide 0x4AEAB0 / 0x4AEBB0 / 0x4AECA0 /
                    // 0x4AED70) with changes (+0x848) (0x4B2540, text 0x778, buttons 0x4DC / 0x4DD): YES keeps them (CONTROLS:
                    // 0x5772D0 writes the key map; the others: a new resolution kept, the snapshot 0x4B0530) and goes on to the
                    // page asked for; NO is CANCEL's revert 0x4B2700 (audit 176_ VERIFY U4)
    KeepResolution, // +0x84D: the 10 s keep / revert countdown after a resolution change (texts 0x778 / 0x779; +0x8C0 the
                    // seconds left; at 0 the handler's frame runs the revert 0x4B2700): YES keeps, NO restores the old size
    KeyCapture,     // +0x84C: "press a key" for one command (0x4AFB80, text 0x5E6) and, after a key that another command holds
                    // (+0x87E), the conflict question (0x4AD600, text 0x5EB): YES = CLEAR the binding / overwrite, NO = cancel
};
// The resolution's question stands with +0x84A set too (it is asked by the same leave): told by its own flag first.
inline Question QuestionOf(bool leave84A, bool keep84D, bool capture84C)
{
    return keep84D ? Question::KeepResolution : leave84A ? Question::Leave : capture84C ? Question::KeyCapture : Question::None;
}
inline const char* QuestionName(Question q)
{
    switch (q)
    {
    case Question::None: return "none";
    case Question::Leave: return "leave";
    case Question::KeepResolution: return "keep resolution";
    case Question::KeyCapture: return "key capture";
    }
    return "?";
}

// What one line of a page is, told by which of its controls the game shows (14 lines of controls, filled by 0x4B0920; the game's
// order when two kinds stand: the picker belongs to one line, RESOLUTION).
enum class RowKind : int
{
    Blank = 0, // nothing shown on that line
    Head,      // a group's heading
    Toggle,
    Slider,
    Picker,
    Button,    // a line with its own small button (the original game's APPLY)
    Words,     // a caption with nothing to set
};
inline RowKind RowKindOf(bool head, bool caption, bool toggle, bool slider, bool picker, bool button)
{
    return head ? RowKind::Head : !caption ? RowKind::Blank : toggle ? RowKind::Toggle : slider ? RowKind::Slider
         : picker ? RowKind::Picker : button ? RowKind::Button : RowKind::Words;
}
inline const char* RowKindName(RowKind k)
{
    static const char* const kNames[] = {"blank", "head", "toggle", "slider", "picker", "button", "words"};
    return kNames[static_cast<int>(k)];
}

// The screen's size round a try of another resolution. The game applies the picked size as it asks (0x4B2540), and its way back
// (0x4B1C00) goes through its own list of sizes: an old size that is not in it is not found, and the tried one stays after NO or
// the countdown (1280x800 on HD Edition; 1024x768, in the list, came back). Whoever answers for the player hands the size before
// back then (exe::SetupScreen). Told by the sizes seen, not by what the game means to do. Step with every read of the window.
struct SizeTry
{
    int steadyW = 0, steadyH = 0; // the size in the last read with no try standing
    int beforeW = 0, beforeH = 0, triedW = 0, triedH = 0;
    bool standing = false; // the keep / revert question stands
    bool over = false;     // it was answered (or ran out): the size now is steadyW x steadyH
    double left = 0;       // the seconds its countdown had in the last read of it
    bool ranOut = false;   // it came to its end: the game leaves it at 0 or under, or sets it again as it goes back by its own list (0x4B1C00)
    int answer = 0;        // ours: +1 kept (YES), -1 refused (NO); 0 none of ours
    void Answered(bool keep) { answer = standing ? keep ? 1 : -1 : answer; }
    // The window went with its question: nobody kept the size
    void Gone(int w, int h)
    {
        if (standing && w > 0 && h > 0)
            standing = false, over = ranOut = true, steadyW = w, steadyH = h;
    }
    void Step(Question q, int w, int h, double seconds) // (`seconds`: the window's countdown, read after the question too)
    {
        if (w <= 0 || h <= 0)
            return;
        if (q == Question::KeepResolution)
        {
            if (!standing)
                beforeW = steadyW, beforeH = steadyH, over = false, answer = 0;
            standing = true, triedW = w, triedH = h, left = seconds;
            return;
        }
        if (standing)
            standing = false, over = true, ranOut = seconds <= 0 || seconds > left;
        steadyW = w, steadyH = h;
    }
    // After a try: the screen is not what it was before (meant after YES; after NO or the countdown the game did not find the old size).
    bool Moved() const { return over && beforeW && !(steadyW == beforeW && steadyH == beforeH); }
    // ... and the player did not want it: our NO, or a countdown run out with no answer of ours, however long the frame was. Any other
    // end (the game's own button under a real click) is not known to be a NO, so its size stays.
    bool Owed() const { return Moved() && (answer < 0 || (!answer && ranOut)); }
};

// The page's actions (ids), each the window's own button clicked (the handler runs every check it makes).
enum Action : int
{
    kTab = 1,      // arg: the page (kControls .. kCredits): its page button
    kClose = 2,    // the close X +0x348 when it is shown (in game), else MainMenuButton +0x360 (MAIN MENU / RETURN TO GAME)
    kDefaults = 3, // opt_set_defaults_btn +0x7B0: the page's optlist defaults (CONTROLS: the default key map, 0x576F40)
    kCancel = 4,   // opt_cancel_btn +0x7A8: the page back to its state at entry (the snapshot +0x7B8, 0x4B06A0; CONTROLS:
                   // the key map at entry, 0x576F40)
    kYes = 5,      // the standing question's +0x4F4
    kNo = 6,       // the standing question's +0x4F8
    kSubTab = 7,   // arg 0..2: the CONTROLS page's group buttons +0x4C4 + 4 i (0x4AE260)
    kRowKey = 8,   // arg row * 2 + (1 = secondary): the CONTROLS page's key button +0x450 / +0x484 + 4 row: opens the key capture
};
constexpr int kFirstAction = kTab, kLastAction = kRowKey;
constexpr int kSubTabs = 3, kKeyRows = 13; // (0x4AE4B0 / 0x4AEAB0 walk 3 group buttons and 13 rows)
constexpr int kRows = 14;                  // (0x4B0920 lays out 14 lines; a page's records past them never show)

struct State
{
    int page = -1;
    int target = -1; // told, never asked: the game leaves it unset (any number) until a page button is pressed
    bool inGame = false;     // +0x32D
    bool turning = false;    // +0x8A0: the page turn of the front end's screen (0x4AB6E0): the handler ignores every message
    Question question = Question::None;
    bool tab[kPages] = {};   // the page button built and shown (+0x6C bit 0)
    bool close = false;      // the close X or MainMenuButton shown
    bool defaults = false, cancel = false; // DEFAULT / CANCEL shown
    bool yes = false, no = false;          // the question's two buttons shown
    bool subTab[kSubTabs] = {};
    bool rowKey[kKeyRows * 2] = {};        // the CONTROLS page's key buttons shown, primary / secondary per row
};

// Why a press is refused (0: it may run): the click needs the window's own button, built and shown (the game's buttons are
// clicked only while visible; a hidden one is the game's "not offered here").
enum Refusal : int
{
    kMay = 0,
    kNoButton = 1, // the button is not built or not shown now
    kBadArg = 2,   // a page, group or row out of range
    kNoAction = 3,
};
inline int ActionMay(const State& s, int action, int arg)
{
    switch (action)
    {
    case kTab: return arg < 0 || arg >= kPages ? kBadArg : s.tab[arg] ? kMay : kNoButton;
    case kClose: return s.close ? kMay : kNoButton;
    case kDefaults: return s.defaults ? kMay : kNoButton;
    case kCancel: return s.cancel ? kMay : kNoButton;
    case kYes: return s.yes ? kMay : kNoButton;
    case kNo: return s.no ? kMay : kNoButton;
    case kSubTab: return arg < 0 || arg >= kSubTabs ? kBadArg : s.subTab[arg] ? kMay : kNoButton;
    case kRowKey: return arg < 0 || arg >= kKeyRows * 2 ? kBadArg : s.rowKey[arg] ? kMay : kNoButton;
    }
    return kNoAction;
}

// What the window's handler does with a click that landed (PrefsMessage 0x4AC0A0, in its order): nothing while the page turns or
// a question stands (only the question's two buttons act then), nothing on the current page's own button or on a page button while
// leaving, CONTROLS' groups and keys only on CONTROLS; else it acts. The pad and the verbs press through ActionMay alone, so the
// click and its sound stay the game's whatever this says; this tells what will come of it (the verbs print it).
enum Effect : int
{
    kActs = 0,
    kIgnoredTurning = 1,    // +0x8A0
    kIgnoredQuestion = 2,   // a question stands and the button is not one of its two
    kIgnoredNoQuestion = 3, // YES / NO with no question standing (the buttons are the question's; hidden then)
    kIgnoredCurrent = 4,    // the current page's own button (and every page button while leaving)
    kIgnoredOtherPage = 5,  // a CONTROLS group / key button off the CONTROLS page
    kIgnoredLeaving = 6,    // the close while the window already leaves
};
inline int EffectOf(const State& s, int action)
{
    if (s.turning)
        return kIgnoredTurning;
    const bool answer = action == kYes || action == kNo;
    if (s.question != Question::None)
        return answer ? kActs : kIgnoredQuestion;
    if (answer)
        return kIgnoredNoQuestion;
    if (action == kSubTab || action == kRowKey)
        return s.page == kControls ? kActs : kIgnoredOtherPage;
    if (action == kClose)
        return s.page == kLeaving || s.page == kLeavingFront ? kIgnoredLeaving : kActs;
    return kActs;
}
// The page button's own effect (the arg decides): the current page's button, or any while leaving, does nothing.
inline int TabEffect(const State& s, int page)
{
    const int e = EffectOf(s, kTab);
    if (e != kActs)
        return e;
    return page == s.page || s.page == kLeaving || s.page == kLeavingFront ? kIgnoredCurrent : kActs;
}

// When the page switch writes PerfOptions.ini (0x5B3EC0): the handler's leave-question path and 0x4AEE30's leaving cases write
// after every page change and on leaving, never per value (82c 1d): a value changed on a page reaches the file when the player
// turns the page or leaves. CANCEL itself writes nothing (the next page change does).
inline bool WritesPerfOptions(int fromPage, int toPage) { return fromPage != toPage; }

inline const char* ActionName(int action)
{
    switch (action)
    {
    case kTab: return "tab";
    case kClose: return "close";
    case kDefaults: return "defaults";
    case kCancel: return "cancel";
    case kYes: return "yes";
    case kNo: return "no";
    case kSubTab: return "group";
    case kRowKey: return "key";
    }
    return "?";
}
inline const char* RefusalName(int r)
{
    switch (r)
    {
    case kMay: return "may";
    case kNoButton: return "no such button shown";
    case kBadArg: return "out of range";
    case kNoAction: return "no such action";
    }
    return "?";
}
inline const char* EffectName(int e)
{
    switch (e)
    {
    case kActs: return "acts";
    case kIgnoredTurning: return "ignored: the page is turning";
    case kIgnoredQuestion: return "ignored: a question stands";
    case kIgnoredNoQuestion: return "ignored: no question stands";
    case kIgnoredCurrent: return "ignored: the current page";
    case kIgnoredOtherPage: return "ignored: not the CONTROLS page";
    case kIgnoredLeaving: return "ignored: already leaving";
    }
    return "?";
}
inline const char* PageName(int page)
{
    static const char* const kNames[] = {"controls", "general", "performance", "audio", "credits", "leaving", "leaving"};
    return page >= 0 && page <= kLeavingFront ? kNames[page] : "?";
}
} // namespace prefsrules
