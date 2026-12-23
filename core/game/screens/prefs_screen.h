// FLvibed - the game's Options screen's reads and actions (NN_Preferences as a page, audit 176_ U4). The window stays on the screen
// under the skin's plate, FLvibed's own page stays hosted inside it, and every choice is the window's own button (borrowed: the
// click runs the handler PrefsMessage 0x4AC0A0 with every check it makes; its questions - leaving changed keys, the resolution's
// keep / revert countdown, the key capture - stay the game's windows and look). The rules: prefs_rules.h, keymap_rules.h.
#pragma once
#include "prefs_model.h"
#include "action.h"

namespace prefsscreen
{
// The window's class (NN_Preferences' vtable, exe::VtPrefs): the page's claim.
extern const hk::Sym* const kClass;
// The window's fields into `m`. False: not an NN_Preferences, the hidden one the game builds for its first-start defaults
// (+0x32E), or a field cannot be read.
bool Read(Model& m, u32 root);
// The open window's root (the owner of a shown keymapButton or VideoButton, by its class); 0 none.
u32 Open();

// The page's actions: ids = prefsrules::Action (kTab, kSubTab, kRowKey take their arg), each the window's own button (borrowed).
extern const screens::ActionDesc kActions[];
extern const int kActionCount;
// One action on the open window through the runner's rules (its May, then the button): the pad's and the verbs' way in.
// `why`: the refusal or failure, "" when it ran; `effect` (may be null): prefsrules::Effect, what the handler does with the click.
bool Press(int action, int arg, const char** why, int* effect = nullptr);

// The size before a tried resolution, where the player refused it or let the countdown run out and the game did not find it again
// (prefsrules::SizeTry Owed). Between frames, after a Read; nothing owed: nothing done.
void GiveSizeBack();

// ---- for a page that draws the rows itself
// A row of GENERAL, PERFORMANCE or AUDIO moved as a click on its own control moves it: a toggle turned, a bar or the resolution by `by`
// of its own units. Nothing is written to a row that is not moved. False: nothing to move there, or the game greys it
bool Move(u32 root, const Row& row, float by);
// The game's own help for row `i` of a page (its option record's string); 0 none
u32 HelpOf(u32 root, int page, int i);
// Every command of CONTROLS, of its three groups in the window's order, whatever rows its list shows
struct Command
{
    int group = 0, at = 0; // ... the record's number in it: the list's row it stands on
    u32 name = 0, help = 0; // strings
    int command = 0, kind = 0;
    bool editable = false;
    int keys = 0; // what it is bound to now in the game's key map: each key's code (the mouse's below 0) and its modifiers
    int vk[2] = {};
    u32 mods[2] = {};
};
bool Commands(u32 root, std::vector<Command>& out);
// Its key asked for (kRowKey), its group and its row brought up first
bool Bind(u32 root, const Command& c, bool second);
} // namespace prefsscreen
