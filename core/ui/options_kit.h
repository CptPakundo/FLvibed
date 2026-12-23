// FLvibed's options without a look: the tabs of core\ui\options_page.cpp (their rows, what a press on one does, what is kept, taken back or
// put to its default) and the choices of the game's install (core\game\choices\), as plain lines for the one options screen HUD 2 draws
// (modules\hud\src\h2_menus_options.cpp). Implemented in options_page.cpp, whose own page is the same rows with its old drawing: there is one
// model. The choices stand by their subject: on FLvibed's tabs under their rows, on the game's own pages after the game's.
#pragma once
#include "common.h"
#include "ui/subsbox.h"

#include <string>
#include <vector>

namespace options_page::kit
{
// a page: FLvibed's tabs from 0 on (Tabs()), then the game's that have choices of ours
constexpr int kNone = -1, kGamePages = 100;                // a game's page `p` (prefsrules::Page) is kGamePages + p
constexpr int kCard = 50;                                  // ... and the first start's card: its four rows, no tab
int Tabs();
std::wstring Word(int tab);
// The first start's card (settings_reset.h CardShowsFor) waits for HUD 2's main menu to show it (modules\hud\src\h2_menus_firstcard.cpp), which
// says when it does: stamped at the first frame it stands on the screen, so a crash or a quit after that never shows it twice, and one never
// drawn is not lost. Not taken in ten seconds of the menu, the old page has it
bool CardDue();
void CardTaken();
// What this start has to say over the main menu, once: a settings reset's word, the layout to fly has a file that does not read whole
// (options_page.cpp Update). Null: nothing now - it was said, or the first start's card stands and it waits. StartSaid: the player has read it
const char* StartSays();
void StartSaid();
std::wstring CardTitle();
std::wstring CardLead();
std::wstring CardWarning(); // (always shown while it stands: OW 1074)
// The sample of a page that sets the subtitles (the card, the SUBTITLES tab: the maintainer's decision 7 of 25 Oct, always there): a spoken
// line as the settings stand now, in the middle of a box of the screen (px); `box`: with the subtitles' panel behind it; `largest`: at the
// largest text size, for the room to keep. False: the subtitles are off, none
struct SampleBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
bool SetsSubtitles(int page);
bool Sample(const SampleBox& in, subsbox::Line& line, bool& box, bool largest = false);

enum class Look
{
    Head,   // the word over the rows after it
    Value,  // one of some words (Line::values)
    Toggle, // on or off
    Slider,
    Key,    // a key of the keyboard
    Button
};
struct Line
{
    std::string id;
    std::wstring name, value, help;
    Look look = Look::Value;
    bool on = false;      // a toggle's
    bool off = false;     // nothing to set here now: `help` says why
    bool changed = false; // not its default
    bool restart = false; // it takes a restart
    bool waits = false;   // a key's: it listens
    float share = 0;      // a slider's
    std::wstring state;   // a word after its name ("AFTER LOADING")
    std::vector<std::wstring> values;
    int at = -1;          // ... which of them it stands on
    std::wstring usual;   // its default's word, where another stands; "" not said
    bool indent = false;
    std::wstring mod;     // a choice's and its head's: the mod whose setting it is ("HD EDITION")
};

// Opened on a page, its values held from here on (Revert goes back to them). False: the old page stands (options_page.h IsOpen)
bool Open(int page);
bool Opened();
int Page();
void Enter(int page);  // on to another page: nothing is asked, kept or taken back here
void Close(bool keep);

const std::vector<Line>& Lines(); // as they stand now: made again when something changed
bool Changed();                   // a change of the player's on the open page
void Keep();                      // ... written, and held from here on
void Revert();
void Defaults();
bool MayReset(int line);        // a line away from its default, that can be put back to it ...
bool ResetLine(int line);           // ... put back, it alone
enum class Asks
{
    No,
    ResetAll,          // every setting of FLvibed's to its default
    DisableController, // the pad off
};
// A press on a line: `dir` -1 / +1 its value back or on, 0 A's. The question it leads to, asked by the caller: `Yes` is its answer
Asks Act(int line, int dir);
void Yes(Asks asked);
void SetShare(int line, float share); // a slider's handle put there
bool Listens();                       // a key's line waits for a key ...
void Heard(int vk);                   // ... this one; 0: none after all
int Goes();                           // the line the hand goes to after a press ("set this over there"); kNone: it stays
std::wstring Said();                  // what there is to say for a while, or of a file that takes no change; "" nothing
void Step(float dt);
} // namespace options_page::kit
