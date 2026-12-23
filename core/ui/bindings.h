// FLvibed - the player's own pad layouts (docs\design\controller.md U33; OW 2106, 2136, 2139): a layout whole - the flight
// table, the LB layer's and the autopilot's, each action's first button, the toggles and the times - the rules every bind
// meets, and the slot files EXE\FLBindings1.ini .. 3.ini. The tables are presets::Table, the buttons and the names the
// spec's (presets.h); the two presets stay built in and are copied from, never changed. The screen and the loader ask the
// same rules here. The pad flies what Flying below gives it (controller.cpp PadLayout), a slot or a preset alike.
#pragma once
#include "common.h"
#include "game/ini.h"
#include "ui/presets.h"

#include <string>
#include <vector>

namespace bindings
{
using presets::Action;
using presets::Table;

// ---------------------------------------------------------------- a bind
enum class Press : int // (presets::Find's slots)
{
    Tap,
    Hold,
    Double,
};
constexpr int kPresses = 3;
struct Place
{
    glyphs::Id btn = glyphs::COUNT;
    Press press = Press::Tap;
};
inline bool operator==(const Place& a, const Place& b) { return a.btn == b.btn && a.press == b.press; }

inline Action At(const Table& t, Place p)
{
    const presets::Binding& b = t.b[p.btn];
    return p.press == Press::Tap ? b.tap : p.press == Press::Hold ? b.hold : b.dbl;
}

// A table in which every bound action has exactly one first place (Table::first; MarkFirst, Put, Swap and MakeFirst keep it so): the one the
// prompts show - they ask presets::Find, which answers it - and a file's line starts with.
struct Binds
{
    Table table;
};
// every place of an action, its first one ahead, then in the buttons' order (presets::Find's)
std::vector<Place> Places(const Binds& b, Action a);
// presets::Find, as a place
bool FirstPlace(const Binds& b, Action a, Place& out);
Binds MarkFirst(const Table& t);       // a built-in table: each action's first place is the one presets::Find gives
void Put(Binds& b, Place p, Action a); // the place's old action loses it; None clears the place
void Swap(Binds& b, Place p, Place q); // the two places exchange their actions
void MakeFirst(Binds& b, Place p);     // the action there shows this place first

// ---------------------------------------------------------------- the install's own key commands
// A button may also run a command of the install's key map (keymap.ini's `nickname`, whatever a mod adds): an action past
// the spec's, numbered as it is first named, written `key.<nickname>`, sent as a key's press and release (controller_flight.cpp
// Apply). None when it is no nickname (or past 65,000 of them).
Action KeyCommand(const std::string& nickname);
inline bool IsKeyCommand(Action a) { return a >= Action::COUNT; }
// The names a file and the log use: the spec's, or key.<nickname>. FromName: None for "none" and for a name nobody knows.
std::string Name(Action a);
Action FromName(const std::string& name);

// ---------------------------------------------------------------- a layout
enum Section : int
{
    Flight,
    Layer,    // while the layer's button is down
    FlightAp, // while the autopilot flies
    kSections,
};
constexpr float kCaptureSec = 10; // the capture's countdown
// the times' ranges, a slot file's and the screen's alike (seconds)
constexpr float kCaptureMin = 5, kCaptureMax = 30, kHoldMin = 0.2f, kHoldMax = 0.8f, kDoubleMin = 0.2f, kDoubleMax = 0.5f;
struct Layout : presets::Feel
{
    Binds binds[kSections];
    float captureTime = kCaptureSec;
    int copiedFrom = presets::FREELANCER; // the preset a line missing from the file is taken from; no other use
};
using presets::CanToggle;
using presets::IsAxis;
using presets::Lever;

// ---------------------------------------------------------------- the rules
// Only what cannot be otherwise is refused (OW 2136: nothing arbitrarily limited)
enum class Refused : int
{
    No,
    StickMoves,  // a stick's movement is no press: it takes an axis, or the autopilot's hand-back
    NotAnAxis,   // an axis needs a stick, the throttle a stick or RT (the two triggers as one lever)
    LayerButton, // the layer's own button is already down while the layer is
    AxisInLayer, // the sticks fly the ship under the layer too: the axes are the live table's
};
// The layer's button: every one with the action wheel on its tap or hold
inline bool IsModifier(const Table& t, glyphs::Id b) { return t.b[b].tap == Action::ActionWheel || t.b[b].hold == Action::ActionWheel; }
Refused CanBind(const Layout& l, Section s, Place p, Action a);

// Can a hand reach what stands at this place of the table, as the pad's code runs it NOW? Every bind of a button; a stick's
// axis or hand-back; the throttle on RT (Lever)
bool Runs(const Table& t, Place p);
// The weapon_groups question answered by a flight table: 2 a button for either group, 1 one for the next group, else 0
int WeaponGroups(const Table& flight);
// The one answer to "has this action a button": in the live table, or in the layer where that runs (`layerRuns`: the flight
// HUD carries its hints, lbpad.cpp Allowed) and a hand can reach the layer's button.
bool Reachable(Action a, const Table& live, const Table& layer, bool layerRuns);

// ---------------------------------------------------------------- the file
constexpr int kFileVersion = 1; // moves only with the grammar, never with a new action
struct Note // something in the file that was not taken as written
{
    enum Kind : int
    {
        UnknownLine, // an action or option this build does not know: kept, written back
        BadBind,     // not BUTTON.press
        Taken,       // the place is another line's, or this line's already
        NotAllowed,  // `why`
        Repeated,    // a second line for the same action or option: the first stands
        BadValue,    // an option out of its range, or no value for it: its default stands
        NotInFile,   // the file has no line for this action: taken from the layout it was copied from, where the place is free
        SetAside,    // the file could not be read and a layout was saved over it: it is kept beside, under the name `text`
        kKinds,
    };
    Kind kind;
    int section = -1; // Section; -1 an option
    Action action = Action::None;
    Refused why = Refused::No;
    std::string text; // the words of the file it is about
};
struct File
{
    enum Status : int
    {
        Ok,
        Missing,
        Unreadable,
        NoVersion,    // not such a file, or cut short before its first lines
        OtherVersion, // another FLvibed's grammar
    };
    Status status = Missing;
    std::string detail; // the version found, the system's error
    Layout layout;      // meaningful only with Ok
    std::vector<Note> notes;
    std::vector<ini::Section> kept; // the lines this build does not know, for the next save
};
File Parse(const std::vector<char>& bytes);
std::string Write(const Layout& l, const std::vector<ini::Section>& kept);
File Load(const std::wstring& path); // never writes
// Whole or not at all (core\wholefile.h). A file there that does not read (another FLvibed's, a hand's slip) is first put aside
// as <name>.kept1.ini, kept2 ..., never over an older one: `aside` is its new name. False and `why`: the old one is as it was.
bool Save(const std::wstring& path, const Layout& l, const std::vector<ini::Section>& kept, std::string& why, std::string& aside);

// ---------------------------------------------------------------- the slots
constexpr int kSlots = 3;
// pad_preset's numbers: CUSTOM 1 is 3, then 4 and 5 (2 is never given again: presets.h Preset). -1: no slot
inline int SlotOf(int preset) { return preset >= presets::CUSTOM && preset < presets::CUSTOM + kSlots ? preset - presets::CUSTOM : -1; }
std::string FileName(int slot);             // "FLBindings1.ini"
void LoadSlots(const std::wstring& exeDir); // with its trailing backslash
const File& InSlot(int slot);
// What the player is told of a slot's file: that it cannot be read (who picked that slot flies FREELANCER), or that lines of it were left out; "": nothing
std::string SlotTrouble(int slot);
void SetSlot(int slot, const Layout& l); // the page's edit, in memory: the lines kept for the next save stay
bool SaveSlot(const std::wstring& exeDir, int slot, std::string& why); // (a file put aside is a SetAside note of the slot's)
// What `preset` flies: a slot that read well, as it is (the page's options are already in it); else the preset's tables with
// the options applied, FREELANCER's for a slot that has none (InSlot says why). The copy COPY TO A SLOT makes is this too.
Layout Flown(int preset, int weaponGroups, bool swapY, bool holdsAsToggles);
// The same, made again only when one of the four, or a slot, changed: what the pad asks every frame
const Layout& Flying(int preset, int weaponGroups, bool swapY, bool holdsAsToggles);
} // namespace bindings
