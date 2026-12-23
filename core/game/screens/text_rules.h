// FLvibed - text entry's rules (the game's text edit as a page, audit 176_ U7), pure: which control takes typed text, and what
// the game's own handlers do with a character or a key there. The game's edit keeps the text, the caret and every keystroke:
// FLvibed only sends what a keyboard sends, through the game's own key path (exe::WinKey 0x577850: WM_CHAR, WM_KEYDOWN / UP),
// so every plugin hooked into that path keeps working (HD Edition's console.dll line editing and chat history, FLSharp's copy
// and paste: docs\PLUGIN_SCREENS.tsv). cyrillic_chat hooks only the window procedure's call of exe::WinKey (0x5B0BCE), turning
// a keyboard's code-page WM_CHAR into Unicode: FLvibed calls exe::WinKey after it with characters already Unicode, and no
// handler slot changes. Nothing here decides for the game: the model and the verbs say what the handler will do; the handler does it.
// Read in Freelancer.exe (HDE 0.7.1, Ghidra, 17 Nov 2026; docs\game "Save screen, chat field, load lists on the pad"):
// a text edit ("UITextEdit", factory 0x5A1900; the save description LoadSave_Edit2 vt 0x5E5BD4, the chat's CTID vt 0x5CFEC4,
// the base class vt 0x5E4844) takes the keyboard focus with its key-handler object at +0x498 (0x57C750 -> 0x577B40), so the
// focus [0x67C3AC] minus 0x498 is the edit. Every one of the three classes keeps the base's character handler vt[0xC8] =
// 0x57CEB0 (the chat overrides only the key handler vt[0xC4], 0x45F700 for 0x57C9B0): that slot tells a text edit from any
// other focus holder (a window's key handler, NN_Pause's +0x32C). 0x57CEB0: the control's state +0x6C bit 0 clear = not taken
// (returns 0); a control character (iswcntrl) = taken, nothing typed; case mode +0x50C (1 upper, 2 lower); the character set
// (+0x52A, +0x518, the stand-in +0x528); with no selection (+0x4A0 == +0x4A4) and the maximum +0x510 reached (0 = none) =
// refused; else inserted at the caret +0x49C. tests\unit\text_rules_test.cpp holds them.
#pragma once

namespace textrules
{
// A field whose letters are nobody's but the player's: a server's password (NN_Prompt's field) and the multiplayer account's ID, which is its
// key. Only how many there are is read, so no page, verb, log line or snapshot made from a model can hold them.
inline bool Secret(const char* control)
{
    const auto is = [&](const char* name) {
        const char* c = control;
        while (*name && *c == *name)
            ++c, ++name;
        return *c == *name;
    };
    return control && (is("PromptEdit") || is("AccountID"));
}

// What text entry reads of the game: the key focus and, when it is a text edit, the edit's own fields.
struct State
{
    bool focus = false;     // a control holds the keyboard focus ([0x67C3AC] != 0)
    bool textEdit = false;  // ... and it is a text edit (its vt[0xC8] is the game's character handler 0x57CEB0)
    bool shown = false;     // the edit's state +0x6C bit 0 (the character handler takes nothing without it)
    int chars = 0;          // the text's length (entries of 12 bytes, +0x4C8 .. +0x4CC)
    int caret = 0;          // +0x49C
    int maxChars = 0;       // +0x510 (0: no limit)
    int caseMode = 0;       // +0x50C: 1 upper, 2 lower, else as typed
    bool selection = false; // +0x4A0 != +0x4A4 (a typed character replaces it: the limit is not asked)
};

// The page's actions: what a keyboard sends to the focused edit.
enum Action : int
{
    kChar = 1,      // WM_CHAR with the character (arg): the edit's character handler vt[0xC8]
    kBackspace = 2, // WM_KEYDOWN / UP VK_BACK: the edit's key handler (erases before the caret; console.dll's word erase on Ctrl)
    kEnter = 3,     // WM_KEYDOWN / UP VK_RETURN: the edit's key handler (the owner's 0xF003; the chat's own send)
};
constexpr int kActions = 3;
inline const char* ActionName(int a)
{
    return a == kChar ? "char" : a == kBackspace ? "backspace" : a == kEnter ? "enter" : "?";
}

// A press's refusal (0 = it goes to the game's key path).
enum Refusal : int
{
    kMay = 0,
    kNoFocus = 1, // no control holds the keyboard focus: a key would reach the game's bound commands instead
    kNotText = 2, // the focus holder is not a text edit (a window's own key handler)
    kNoAction = 3,
};
inline const char* RefusalName(int r)
{
    return r == kMay ? "may" : r == kNoFocus ? "no control has the keyboard focus" : r == kNotText ? "the focus is not a text edit"
                                                                                        : r == kNoAction ? "no such action" : "?";
}

// The press rule: every action needs a text edit holding the focus; what the edit then does is its own handler's (CharEffect).
inline int ActionMay(const State& s, int action)
{
    if (action < kChar || action > kEnter)
        return kNoAction;
    if (!s.focus)
        return kNoFocus;
    if (!s.textEdit)
        return kNotText;
    return kMay;
}

// What the character handler 0x57CEB0 does with one character, in its order (for the model and the verbs; the game decides).
enum class CharEffect : int
{
    NotTaken, // the edit's +0x6C bit 0 is clear: the handler returns 0
    Control,  // a control character: taken, nothing typed
    Full,     // the maximum reached and no selection to replace: refused
    Inserted, // typed at the caret (its case per the mode; a character outside the edit's set becomes its stand-in)
};
inline CharEffect CharEffectOf(const State& s, bool control)
{
    if (!s.shown)
        return CharEffect::NotTaken;
    if (control)
        return CharEffect::Control;
    if (!s.selection && s.maxChars > 0 && s.chars >= s.maxChars)
        return CharEffect::Full;
    return CharEffect::Inserted;
}
inline const char* CharEffectName(CharEffect e)
{
    return e == CharEffect::NotTaken ? "not taken" : e == CharEffect::Control ? "control" : e == CharEffect::Full ? "full" : "inserted";
}
} // namespace textrules
