// The door between core and HUD 2 (docs\ARCHITECTURE.md "The two interfaces"): the one file of core that calls into the HUD module's views
// (views::hud, views::skin in core\ui\views.h). Core's frame (core\game\coreframe.cpp), the options page and the window plates reach HUD 2 only
// through it. It decides which interface is selected, once a frame: HUD 2 runs only between its Enter (the first frame it is selected) and its
// Leave (the first classic frame after), which gives back everything it changed in the game; while the classic HUD is selected no HUD 2 code runs,
// its views stay empty and every entry answers as with the HUD module off. It counts the calls into the HUD module made while the classic HUD is
// selected (`huddoor`, a debug verb), which must stay 0. The other modules still reach HUD 2 through views.h themselves, counted by
// tools\test\module_lint.py: while the classic HUD is selected those views are empty, so they get the classic answers.
#pragma once
#include "common.h"
#include "ui/views.h"

namespace huddoor
{
struct Look // a faction look the HUD can wear: the setting's word for it (hud_house), its name
{
    std::string id;
    std::wstring name;
};
// What the HUD module hands the door at its Attach (modules\hud\src\hud2_entry.cpp); empty at its Detach and at a fault's (its own Fault gives back).
struct Hud2Entry
{
    void (*Enter)(); // the first frame HUD 2 is selected: it publishes its views, the loading screen's draw and the idle cursor's feed
    // Each frame from the first classic one until it answers true: its views withdrawn, everything it changed in the game given back. More than one frame
    // only while a base page's window still closes (the game destroys its controls at the close, so the window's text goes back first).
    bool (*Leave)();
    // A frame of a load (the host's load-frame hook, through the door while HUD 2 is selected): true, HUD 2's loading screen; false, the game's own,
    // with what HUD 2's screen changed (its word) put back.
    void (*LoadDraw)(bool hud2);
    // hud_size on a screen W x H: the preset the HoloHUD lays `preset` out as there (another preset's size steps, h2_elements.h SizesFor:
    // Normal's), or 0 when it is its own. Pure: no game state, no frame needed (the options page asks it at the main menu too).
    int (*SizeSameAs)(int preset, float W, float H);
    // A load frame's start, before the game draws its own word, while HUD 2's loading screen is the one to be drawn over it: that word is taken off.
    void (*LoadBefore)();
    // Asked as the game is about to draw its fade: HUD 2's loading screen stands over this frame, so no fade goes over it.
    bool (*LoadOver)();
    // The looks this install has, a mod's with them, by name; none while their files are still to be read (the options page's row).
    void (*Looks)(std::vector<Look>& out);
};
void Register(const Hud2Entry& entry);

// The HUD module is loaded and running (not stopped by a fault): HUD 2 can be selected. Read from the module's slot, never from its views, which stay
// empty while the classic HUD is selected (core\logic\alone.cpp decides from it whether core's frame runs with the controller off).
bool Present();
// The classic HUD is selected: hud_style 0, or no HUD module, as the door decided at this frame's start. The same on both devices: the two are not
// mixed (decision 77).
bool Classic();
// hud_style as the player set it, one of its two states (0 CLASSIC, 2 HUD 2: core\ui\hud_rows.h StyleOf), for the UI options' copy (core\ui\uiopt.h).
int Style();

// First in core's frame: the decision (Enter, Leave) and the counter's frame step.
void Frame();
// HUD 2's flight HUD is on: HUD 2 selected. The one rule: HUD 2's frame (hud2.cpp FlightHud), its docked pages and the subtitles (the
// maneuver bar's place, display.cpp PlaceManeuverBar) ask it.
bool FlightHud();

// The extras that run under both interfaces (the shield and reticle cues, game_text_size, the idle cursor's hide, the hover help's rule: the maintainer keeps
// them on the classic HUD). Their calls are not counted as HUD 2's.
void Cues(float dt, bool flying, bool autopilot);
void GameText(bool menu);
void Cursor(float dt, bool padOwns, bool flyingFree, bool (*onlyHudOpen)());

// HUD 2's places in core's frame and passes; on the classic HUD the classic pass where one is due.
void Flight(float dt, const views::HudContext& c);
void Skin(float dt, bool padOwns, bool enabled, bool docked);
// The UI pass's entry. `flying`: in space (a NeuroNet window too); `space`: free flight (the hover help's rule); `padOwns`: the pad is the device
// (on the classic HUD the rule is the pad's only). True: a modal menu holds the flight HUD under its scrim (HUD 2's skin only).
bool UnderBegin(void* device, bool flying, bool space, bool padOwns);
// The under pass's end: HUD 2's glass, or the classic pass (core\ui\winplates.h ClassicPass); then the extras' shield cue over it.
void UnderEnd(void* device, bool shieldCue, bool enabled, bool padOwns);
void Overlay(void* device, bool menuOver, bool noUnderPass);
void WorldDone(void* device); // the world pass's return in the chase / turret / rear cameras (coreframe.cpp OnWorldDone)
void Strip(void* device);
void Top(void* device);
void Hotspot(int slot);       // a click on one of HUD 2's keyboard-and-mouse hotspots
bool LockNotice();            // the card LOCKED BY THE MISSION; false: HUD 2 did not show it
void NoteAction(unsigned wake, int cmd); // the player's key sent this command (fl::Cmd): views.h HudView::NoteAction

// HUD 2's state, for core's own screens.
bool PageOn();         // a NeuroNet page stands (the wheel and the log's keep-outs are the page's)
bool SkinOn();         // Extended HUD 2 dresses the game's windows (the options page's look)
void Looks(std::vector<Look>& out); // (Hud2Entry::Looks; none on the classic HUD or with the HUD module off)
bool NNStrip();        // the strip of words on the NeuroNet windows stands (its bumpers)
// The bindings screen (modules\hud\src\binds_screen.h), opened by the options page. Open: false where HUD 2 does not draw (the page's own card then);
// `kept` gets the layout to fly when the player keeps his changes. Stand: it is open (the page stands still under it). Close: nothing kept.
bool BindsOpen(int preset, int weaponGroups, bool swapY, bool holdsAsToggles, void (*kept)(int preset));
bool BindsStand();
void BindsClose();
float StripRight();    // the docked strip's right edge, pixels; 0 none
float StripBottom();   // its bottom edge, fractions of H
// hud_size: the preset `preset` is laid out as on a screen W x H while HUD 2 is selected (Hud2Entry::SizeSameAs; the options page greys it,
// core's frame draws with that one: core\game\hudsize.h OnScreen); 0 its own, and always 0 on the classic HUD or with the HUD module off
// (today's sizes there).
int SizeSameAs(int preset, float W, float H);

// Debug verb `huddoor [reset | loadstyle <0..2>]`: the selected interface, the calls into the HUD module while the classic HUD was selected, the load
// frames drawn by HUD 2 and by the game. TEST ONLY loadstyle: hud_style is written at the next load's 3rd frame (no command reaches a load).
std::string Command(std::istream& in);
} // namespace huddoor
