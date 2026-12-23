// FLvibed - the game's Options screen's model (NN_Preferences as a page of the HUD 2 page framework, audit 176_ U4): what the window
// holds and what the game's rules say about it now, as a plain value. The window stays where it is and does the work: its look is
// the skin's plate over it as today (core\ui\winplates.cpp family "options"), FLvibed's own page keeps its place inside it
// (core\ui\options_page.cpp, core\host\uibtn.cpp), and every choice is the window's own button (core\game\screens\prefs_screen.cpp),
// so its handler PrefsMessage 0x4AC0A0 runs every check it makes. Filled by prefs_screen.cpp; nothing here calls the game.
#pragma once
#include "common.h"
#include "keymap_rules.h"
#include "nnhelp_rules.h"
#include "prefs_rules.h"

#include <string>
#include <vector>

namespace prefsscreen
{
// One line of GENERAL, PERFORMANCE or AUDIO as the window shows it (its controls' words and values, not its option records).
struct Row
{
    prefsrules::RowKind kind = prefsrules::RowKind::Blank;
    std::wstring caption; // the heading, or the line's name
    std::wstring value;   // the words beside its control: ENABLED / DISABLED, 0.30, Average, 1280 x 800 x 32, the button's
    bool on = false;      // Toggle
    float at = 0, lo = 0, hi = 0; // Slider / Picker: where it stands and its range (`hi` as the control holds it)
    bool greyed = false;  // the game greys it (in game: what can be set at the main menu only)
    u32 control = 0;      // the toggle, bar, picker or button
};
// One line of CONTROLS.
struct KeyRow
{
    std::wstring command, key, second;
    bool fixed = false; // greyed: the game lets no key be set there
};
// A shown button in the window that is not one of its own members: another mod's (or FLvibed's).
struct Added
{
    u32 ctl = 0;
    std::wstring name;  // the control's name
    std::wstring words; // the text standing on it, "" none of the game's text controls does
    std::wstring maker; // maker.h Of: the product that made it, "" not known
};

struct Model
{
    u32 root = 0;
    prefsrules::State state;
    // The window's own controls (0 = not built): the page buttons +0x34C.. in page order, the close X +0x348, MainMenuButton +0x360,
    // DEFAULT +0x7B0, CANCEL +0x7A8, the question's YES +0x4F4 / NO +0x4F8
    u32 tab[prefsrules::kPages] = {};
    u32 closeX = 0, mainMenu = 0, defaults = 0, cancel = 0, yes = 0, no = 0;
    std::wstring title;    // the page title ("Screen Title" +0x344)
    std::wstring question; // the question box's shown texts (joined by " | "), empty with none shown
    // ... and each on its own: the question +0x4E8, its second line +0x4EC ("REVERTING IN:", the command being bound), its third
    // +0x4F0 (the seconds; empty in the countdown's first frame); "" not shown. Its two buttons' words +0x4FC, +0x500.
    std::wstring ask[3], yesWord, noWord;
    double secondsLeft = 0; // KeepResolution: the countdown +0x8C0
    prefsrules::SizeTry size; // the screen's size before, during and after a try of another resolution
    // The page's content as shown. `readable` false: a shown control is not of the class it should be, or nothing of the page is
    // shown (it turns): a page of ours must not draw it from here, it hosts the game's controls (modules\hud\src\pages\sight.h).
    bool readable = false;
    std::vector<inforules::Para> credits; // CREDITS: the rolling text, whole, as the game laid it in its control
    std::vector<Row> rows;        // GENERAL, PERFORMANCE, AUDIO: kRows lines, blank ones included
    std::vector<KeyRow> keyRows;  // CONTROLS: kKeyRows lines
    float keyFirst = 0, keyLast = 0; // CONTROLS: the first line shown and the last it can be (the bar +0x4B8)
    int group = 0;                // CONTROLS: the group +0x838
    std::wstring defaultsWord, cancelWord; // DEFAULT (on CREDITS the game names that button REPLAY), CANCEL
    std::wstring tabWord[prefsrules::kPages], closeWord, groupWord[prefsrules::kSubTabs];
    std::vector<Added> added;
    // The CONTROLS page (page 0; keymap_rules.h)
    bool keysChanged = false; // +0x848: the current page changed since it opened (CONTROLS: a key bound or DEFAULT; the other
                              // pages: a value or the resolution, 0x4B1F30) - CANCEL lit, leaving asks
    u32 subTab[prefsrules::kSubTabs] = {};
    u32 rowKey[prefsrules::kKeyRows * 2] = {}; // +0x450 + 4 i primary, +0x484 + 4 i secondary
    int captureCommand = -1;  // KeyCapture: the command being bound (+0x870 = its record's +0x20, as 0x578220 takes it), -1 none
    bool captureSecondary = false; // +0x87C
    bool conflict = false;    // +0x87E: the key pressed is another command's (the conflict question)
};
} // namespace prefsscreen
