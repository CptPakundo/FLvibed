// FLvibed - read-only views across the module boundary: what core's UI asks of a module that may be off. A module fills its view
// at its Init and clears it at its Shutdown; a null entry means no publisher, and the caller behaves as without that module: no
// pad reader (the keyboard and mouse drive the page), no prompt bar, the classic look. One logic, one instance: no bus needed. A module publishes its entries
// through modslots::Guard, so a fault in one stops that module and the view goes empty with it.
#pragma once
#include "ui_buttons.h"
#include "common.h"
#include "game/apmode.h"
#include "game/fl.h"
#include "game/flightio.h"
#include "game/gamemode.h"
#include "game/hostcalls.h"
#include "game/input_rules.h"
#include "game/render.h"
#include "game/space.h"
#include "settings.h"
#include "ui/bindings.h"
#include "ui/hud_context.h"
#include "ui/presets.h"
#include "ui/uikit.h"

namespace views
{
// The pad, for the row kit and the prompt bar (the Controller module: device_view.cpp). A reader is the module's: each one keeps
// its own edges, and it is read when the kit polls, in the same place of the frame as ever.
struct DeviceView
{
    void* (*NewPad)();
    void (*Poll)(void* pad, float dt, uikit::PadRead& out);
    void (*Extra)(const void* pad, uikit::Input::PadExtra& out);
    bool (*Connected)(const void* pad);
    void (*NoteFrame)(bool ours); // the game's arrow on this pad screen
    void (*SetPrompts)(const char* screen, const prompts::Prompt* items, int count, bool pending, int priority);
    float (*PromptTop)(float H, const render::Font& label);
    bool (*PadActive)(); // the player is on the pad
    bool (*LaneWanted)(); // the prompt lane is in use this frame
    bool (*OskOpen)();    // the on-screen keyboard
    bool (*RearView)();   // the wheel's rear view is on (none since GitHub issue 65: the controller publishes nullptr)
    bool (*PromptVisible)();
    const wchar_t* (*HoveredOffer)(); // the pad's offer word for the hovered room character
    bool (*HoveredIsStory)();
    int (*PromptPlates)(float* xyxy, int max); // the prompt lane's pills as the last overlay pass drew them: x0 y0 x1 y1 each, pixels; how many
    void (*OpenKeyboard)(); // the on-screen keyboard, on the save's name
    void (*DrawOver)(); // the keyboard and the choice of a new game, over HUD 2's menu that opened them (HudMenuHeld: the module's own pass comes first)
};
inline DeviceView device = {};

// The skin over the game's windows (HUD: Extended HUD 2).
struct SkinView
{
    bool (*On)();
};
inline SkinView skin = {};

// The choice a new game starts with: the list the pad gets is the Controller module's, the mouse and keyboard's the Speedrun module's. HUD 2's main
// menu opens the one for the device in use as NEW GAME is taken; while one is open it has every press.
struct StartView
{
    bool (*Open)(); // false: not offered now (the game's own start then)
    bool (*IsOpen)();
    void (*Draw)(); // over HUD 2's menu (the pad's: DeviceView::DrawOver)
};
inline StartView padStart = {}, mouseStart = {};
inline bool StartOpen() { return (padStart.IsOpen && padStart.IsOpen()) || (mouseStart.IsOpen && mouseStart.IsOpen()); }
inline bool OpenStart(bool pad)
{
    const StartView& s = pad ? padStart : mouseStart;
    return s.Open && s.Open();
}

// The autopilot, read only (the Autopilot module: autopilot_view.cpp).
struct AutopilotView
{
    const wchar_t* (*WaitReason)(); // what the objective run waits for, in the HUD's words; null when it does not
    bool (*ObjectiveOn)();
    u32 (*Target)();
    bool (*Active)();
    inputrules::Duties (*Duties)(); // what is its and what the player's, on or off
    int (*MissionObjects)(u32* out, int max, const std::vector<space::Contact>& all); // what the mission points at
    apmode::Mode (*Mode)();
    bool (*OwnDock)();
    // what it acts on
    bool (*Fly)(float dt);                // the frame's slot: true while it flies the ship
    void (*Guns)(float dt);               // its frame while the player flies (nothing while it flies or is off)
    void (*DockSkip)(float dt, bool cutscene);
    void (*Stop)(const char* why);
    void (*StartSmart)();
    void (*TracePlayer)(float dt);
    void (*NoteMenu)();
    void (*ForgetGame)();
    std::string (*Command)(std::istream& in, const std::string& iniPath);
    // its settings: the [Autopilot] section of FLController.ini
    const settings::Def* (*Defs)(size_t& count);
    void (*SettingApplied)(const settings::Def* def);
    void (*Load)(const std::string& iniPath);
    void (*WriteCommented)(FILE* f);  // the file's first time
    void (*Put)(iniwrite::Edit& edit); // and into one that is there
    std::string (*SettingsReference)();
    // the goal panel
    void (*PanelClose)();
    bool (*PanelOpen)();
    void (*PanelToggle)();
    void (*PanelUpdate)(float dt, const bool* down);
    void (*PanelTick)(float dt);
    void (*PanelRender)(void* device);
    bool (*PanelKey)(int vk, bool down, bool textField);
    bool (*PanelOwnsHotspots)();
    void (*PanelHotspot)(int slot);
    // the maneuver bar's button
    void (*BarUpdate)();
    void (*BarOver)(const ::BarOver& o); // what stands over the bar this frame
    void (*BarDraw)();
    void (*BarClick)();
    bool (*BarState)(bool& lit, bool& enabled); // whether its setting puts it on the bar; it flies, it could start
    bool (*BarKey)(int vk, bool down, bool textField);
    void (*BarShutdown)();
    bool (*KeyWorks)();       // that key reaches the autopilot: its name is one and the game has given it to no command
    const char* (*KeyName)(); // the autopilot key as armed: the row may not be on the bus with the controller off
    // the focus order (modules\autopilot\src\focus.h): the one ORDER / CLEAR verb of every device - `id` 0 = the game's
    // selection; the ordered object (or nothing) = CLEAR, else ORDER: what fits it (refusals go to the event log); what it
    // would do now
    bool (*OrderToggle)(u32 id, const char* device);
    apmode::OrderHint (*OrderHint)(u32 id);
    // a device tool changed the game's selection: false = not the player's pick (the picker's preview, its restore),
    // true = the player's pick (its confirm); the autopilot tells the player's picks from its own writes by it
    void (*NoteSelect)(bool pick);
    // what its fight is after (the HUD's mark on it): the object, 0 none; `by` 1 the player's order, 2 its own choice
    u32 (*Focus)(int* by);
};
inline AutopilotView autopilot = {};

// The pad as the autopilot's flight meets it (the Controller module). Without it nothing merges: no sticks to hand back, no held actions.
struct PadFlightView
{
    void (*Sticks)(inputrules::Sticks& out);
    bool (*Held)(inputrules::Channel c);
    void (*TorpedoSlot)();
    void (*FireGroups)();
    void (*Reticle)(float rx, float ry, bool aims); // the pad's reticle while the autopilot flies (`aims`: the right stick aims it); turret view's look
    void (*MarkApUsed)();
    void (*Raw)(float out[6], u32* buttons); // lx ly rx ry lt rt, unfiltered, for the watchdog's snapshot
    u32 (*LastPadTick)();
    u32 (*LastKbmTick)();
};
inline PadFlightView padflight = {};

// What HUD 2 is told each frame (HudContext) is in ui\hud_context.h, a header with no game include.
// What uistrip drew this frame (pixels): the prompt lane's keep-outs.
struct HudRect
{
    float x0, y0, x1, y1;
    int part = 0; // 0 the strip, 1 the character card, 2 the decision words (each dims under FLUF's windows on its own)
};

// One chip on the nav map (pixels; the HUD's navskin): `stepper`: the D-pad's left and right step it where they would walk off it.
struct MapChip
{
    float x0, y0, x1, y1;
    int id;
    bool enabled, stepper;
};

// What the pad's buttons do on the nav map now, where HUD 2's page over it draws the prompts (modules\hud\src\h2_dockmap.cpp): filled by the
// controller (padmap.cpp) each frame the map is open on a pad, only what a press would do; `progress` a hold's fill
struct MapAct
{
    int glyph = -1;
    std::wstring word;
    bool hold = false, spare = false;
    float progress = 0;
};
inline std::vector<MapAct> mapActs;
// ... and what its list last brought to the middle of the map, metres: B out of the list puts the pad's cursor on it (the controller clears it)
struct MapSpot
{
    bool on = false;
    float x = 0, z = 0;
};
inline MapSpot mapSpot;

// One prompt of a NeuroNet page (modules\hud\src\nnpage.*): glyphs::Id, a second one or -1, the word, a hold.
struct PagePrompt
{
    int id, id2;
    const wchar_t* word;
    bool hold;
    float progress; // a hold's fill 0..1
};
// The pad's right stick and triggers in a page's `held` (over XInput's own bits).
constexpr unsigned kPagePadRsUp = 0x10000, kPagePadRsDown = 0x20000, kPagePadLt = 0x40000, kPagePadRt = 0x80000;
// The pad's cursor on a page (the maintainer, 19 Dec 2026, OW 2268: "an on-screen, controller-led cursor"). In `held`: it is shown now (the
// stick moved it last). In the answer: Cursor, the page has things for it to point at (else it is hidden while the page stands); Stick, the
// left stick is the page's own now (a hardpoint being chosen, OW 2014: it walks, no cursor); Room, the room shows round the page, so
// pad_cursor 1, "rooms and maps", has the cursor there too.
constexpr unsigned kPagePadCursor = 0x100000, kPagePadStick = 0x200000, kPagePadRoom = 0x400000;
constexpr unsigned kPagePadPanel = 0x800000; // ... over the nav map: the cursor stands on a panel of the page's, so A there is its click and the map's no more
// What of the page that stands the cursor slows over and is pulled to (cursor_magnet): its boxes as last drawn, filled while it is shown
inline std::vector<HudRect> pageSpots;
// The cursor is at home on the page that stands: its answer and the setting say so (the controller's, each pad frame): the page prompts it
inline bool pageCursor = false;
// Whose the pad is while a question box stands (HudView::Question): its A and B alone (over a flight, whose rest goes on), or all of it
enum QuestionPad : int
{
    kQuestionNone = 0,
    kQuestionPresses,
    kQuestionAll
};

// The HUD (modules\hud): its reads, and its places in core's frame and passes (core\game\coreframe.cpp). Null with the module off: the classic HUD.
struct HudView
{
    bool (*TargetCardAnchor)(float& right, float& bottom);
    bool (*BottomPanelsTop)(float& y);
    float (*StripRight)();  // uistrip's strip this frame: its right edge (pixels), 0 = none
    float (*StripBottom)(); // its bottom edge (fractions of H)
    bool (*Active)();       // HUD 2 replaces the game's HUD this frame: the pad HUD layer's badges and lines stand down
    float (*RingRadius)();
    bool (*CycleListFilter)(std::wstring& now);
    bool (*LockNotice)();
    // the player did something: what it wakes (hudwake::Trig bits; 0 nothing of its own), and what it was, the pad's action (presets::Action) or a
    // key's command (fl::Cmd), the other -1: a context prompt that names it wakes the prompts
    void (*NoteAction)(unsigned wake, int action, int cmd);
    void (*Hotspot)(int slot);
    bool (*StripOn)();
    const std::vector<HudRect>* (*StripDrawn)();
    bool (*DrawOver)(void* device); // the skin's marks over the game's UI, from the prompt bar's pass; true: no pad lane now (HudDrawOver)
    // the frame
    void (*Flight)(float dt, const HudContext& c);
    void (*Skin)(float dt, bool padOwns, bool enabled, bool docked);
    // the passes
    bool (*UnderBegin)(void* device, bool flying); // true: a modal menu holds the flight HUD under its scrim
    void (*UnderEnd)(void* device);
    void (*Overlay)(void* device);
    void (*Strip)(void* device);
    void (*Top)(void* device); // last of the overlay: over the options page and the prompts (the cursor, a tooltip)
    // the strip of words on the NeuroNet windows: its rectangle this frame, pixels x0 y0 x1 y1; false while it does not stand
    bool (*NNStrip)(float* rect);
    // the nav map's chips, for the pad's panel zone: what stands this frame, a press by the chip's own action, a stepper's step, the focus the HUD draws (-1 none)
    int (*MapChips)(MapChip* out, int max);
    void (*MapChipPress)(int id);
    void (*MapChipStep)(int id, int dir);
    void (*MapChipFocus)(int id);
    void (*MapList)(bool open); // the pad's destination list stands
    // a NeuroNet page stands (LOG, INVENTORY, STATUS, INFO as full screens): the pad's lane and presses are the page's; Pad gets XINPUT masks and answers the buttons it took
    bool (*PageOn)();
    int (*PagePrompts)(PagePrompt* out, int max); // (under 0: the page draws its own lane)
    unsigned (*PagePad)(unsigned pressed, unsigned held, float dt);
    // a question box HUD 2 stands for, the game's or one of FLvibed's own: the pad's A, B and, of three answers, X pressed this frame are its
    // answers, or nothing (h2_ask.h Pad). A QuestionPad
    int (*Question)(bool accept, bool back, bool third);
    void (*WorldDone)(void* device); // the chase / turret / rear cameras' world pass's return: HUD 2's in-world list
    // the bindings screen (modules\hud\src\binds_screen.h), opened by the options page, which stands still under it. Open: false while HUD 2 cannot
    // draw it; `kept` gets the layout the player kept to fly
    bool (*BindsOpen)(int preset, int weaponGroups, bool swapY, bool holdsAsToggles, void (*kept)(int preset));
    bool (*BindsStand)();
    void (*BindsClose)(); // nothing kept
    // a menu of the game's that HUD 2 draws and answers for itself has the pad (h2_menus.h): the pad's own menu screens stand down whole
    bool (*MenuHeld)();
};
inline HudView hud = {};

// The HUD module's extras (modules\hud\src\extras\): the shield and hull cue, the reticle cue, game_text_size, the idle cursor's hide and the hover
// help's rule, kept on both interfaces. Their places in core's frame and passes, called through core's door (core\ui\hud_door.h). Null with the HUD
// module off.
struct ExtrasView
{
    void (*Cues)(float dt, bool flying, bool autopilot);
    void (*GameText)(bool menu);
    void (*Cursor)(float dt, bool padOwns, bool flyingFree, bool (*onlyHudOpen)());
    void (*HoverHelp)(bool space, bool menuOver); // at the UI pass's entry on the classic HUD (HUD 2's own pass calls the same rule)
    void (*Under)(void* device, bool shieldCue);               // under the game's UI pass, after HUD 2's glass
    void (*Over)(void* device, bool menuOver, bool noUnderPass); // over the flight, before HUD 2's panels
};
inline ExtrasView extras = {};

// The pad's places in core's frame and passes (the Controller module: controller.cpp). All null with the module off.
struct PadFrameView
{
    void (*Read)(float dt);
    void (*Feel)();
    void (*Options)();
    void (*Device)(float dt, bool space);
    void (*Watch)(u32 now);
    bool (*Owns)(); // the pad is the device
    void (*Died)();
    void (*ModeChange)(gamemode::Mode from, gamemode::Mode to);
    void (*FillHud)(HudContext& c);
    bool (*MenuButtonDown)();
    void (*Prompts)(float dt, bool padOwns);
    bool (*BotOn)();
    void (*Fly)(float dt);
    void (*DeviceRow)();
    void (*Rest)(float dt);
    bool (*Command)(const std::string& op, std::istream& in, std::string& reply); // its debug verbs
    void (*DrawFlight)(void* device, bool menuOver);
    void (*DrawGroups)(void* device);
    void (*DrawBases)(void* device);
    void (*DrawMenus)();
    void (*DrawPrompts)();
    void (*Fault)(int phase); // modslots::Module::Fault's place: the motors off
    bool (*NoHoverHelp)();    // a pad window with the arrow hidden: no cursor for the game's hover help to follow
    const bindings::Layout* (*Layout)(); // the layout the pad flies: a preset's, or the player's own
};
inline PadFrameView padframe = {};

inline const wchar_t* ApWaitReason() { return autopilot.WaitReason ? autopilot.WaitReason() : nullptr; }
inline bool ApActive() { return autopilot.Active && autopilot.Active(); }
// What it owns (input_rules.h): by the settings alone, and now, while it is on. On and flying are two questions: ask ApSteers about the ship.
inline inputrules::Duties ApDuties() { return autopilot.Duties ? autopilot.Duties() : inputrules::Duties{}; }
inline inputrules::Duties ApOwns() { return ApActive() ? ApDuties() : inputrules::Duties{}; }
inline bool ApSteers() { return ApOwns().steers; }
inline bool DevicePad() { return device.PadActive && device.PadActive(); }
inline bool HudTargetCardAnchor(float& right, float& bottom) { return hud.TargetCardAnchor && hud.TargetCardAnchor(right, bottom); }
inline bool HudBottomPanelsTop(float& y) { return hud.BottomPanelsTop && hud.BottomPanelsTop(y); }
inline bool HudActive() { return hud.Active && hud.Active(); }
// The reticle ring's radius in pixels: without the HUD, its size at scale 100.
inline float HudRingRadius() { return hud.RingRadius ? hud.RingRadius() : fl::ScreenHeight() * 0.10f; }
inline bool HudCycleListFilter(std::wstring& now) { return hud.CycleListFilter && hud.CycleListFilter(now); }
inline bool HudLockNotice() { return hud.LockNotice && hud.LockNotice(); }
inline void HudNoteAction(unsigned wake, int action = -1)
{
    if (hud.NoteAction)
        hud.NoteAction(wake, action, -1);
}
inline void HudHotspot(int slot)
{
    if (hud.Hotspot)
        hud.Hotspot(slot);
}
inline bool HudStripOn() { return hud.StripOn && hud.StripOn(); }
inline const std::vector<HudRect>& HudStripDrawn()
{
    static const std::vector<HudRect> none;
    const std::vector<HudRect>* drawn = hud.StripDrawn ? hud.StripDrawn() : nullptr; // (null: a fault in it)
    return drawn ? *drawn : none;
}
// true: HUD 2 brings the prompts of this moment itself (a Neural Net window slides to its page, h2_dock.h Slides): no lane of the pad's
inline bool HudDrawOver(void* device) { return hud.DrawOver && hud.DrawOver(device); }
inline bool DeviceRearView() { return device.RearView && device.RearView(); }
inline bool DevicePromptVisible() { return device.PromptVisible && device.PromptVisible(); }
// The prompt lane's pills from the last overlay pass (4 floats each); 0 without the controller or with the lane hidden.
inline int DevicePromptPlates(float* xyxy, int max) { return device.PromptPlates ? device.PromptPlates(xyxy, max) : 0; }
inline const wchar_t* DeviceHoveredOffer() { return device.HoveredOffer ? device.HoveredOffer() : nullptr; }
inline bool DeviceHoveredIsStory() { return device.HoveredIsStory && device.HoveredIsStory(); }
// The strip of words stands this frame: the bumpers step the tabs. False with the HUD off or on the classic look: the pad keeps its older bumpers.
inline bool HudNNStrip()
{
    float r[4];
    return hud.NNStrip && hud.NNStrip(r);
}
// The map's chips: none with the HUD off or the old map: the pad's map has one zone, as it always had.
inline int HudMapChips(MapChip* out, int max) { return hud.MapChips ? hud.MapChips(out, max) : 0; }
inline void HudMapChipPress(int id)
{
    if (hud.MapChipPress)
        hud.MapChipPress(id);
}
inline void HudMapChipStep(int id, int dir)
{
    if (hud.MapChipStep)
        hud.MapChipStep(id, dir);
}
inline bool HudPageOn() { return hud.PageOn && hud.PageOn(); }
inline int HudPagePrompts(PagePrompt* out, int max) { return hud.PagePrompts ? hud.PagePrompts(out, max) : 0; }
inline unsigned HudPagePad(unsigned pressed, unsigned held, float dt) { return hud.PagePad ? hud.PagePad(pressed, held, dt) : 0; }
inline int HudQuestion(bool accept, bool back, bool third) { return hud.Question ? hud.Question(accept, back, third) : kQuestionNone; }
inline const bindings::Layout* PadLayout() { return padframe.Layout ? padframe.Layout() : nullptr; }
inline bool HudMenuHeld() { return hud.MenuHeld && hud.MenuHeld(); }
inline void HudMapList(bool open)
{
    if (hud.MapList)
        hud.MapList(open);
}
inline void HudMapChipFocus(int id)
{
    if (hud.MapChipFocus)
        hud.MapChipFocus(id);
}
inline float HudStripRight() { return hud.StripRight ? hud.StripRight() : 0; }
inline float HudStripBottom() { return hud.StripBottom ? hud.StripBottom() : 0; }
inline bool LaneWanted() { return device.LaneWanted && device.LaneWanted(); }
inline bool OskOpen() { return device.OskOpen && device.OskOpen(); }
inline bool ApPresent() { return autopilot.Fly != nullptr; }
inline apmode::Mode ApMode() { return autopilot.Mode ? autopilot.Mode() : apmode::Mode::Off; }
inline bool ApOwnDock() { return autopilot.OwnDock && autopilot.OwnDock(); }
inline bool ApFly(float dt) { return autopilot.Fly && autopilot.Fly(dt); }
inline void ApGuns(float dt)
{
    if (autopilot.Guns)
        autopilot.Guns(dt);
}
inline void ApDockSkip(float dt, bool cutscene)
{
    if (autopilot.DockSkip)
        autopilot.DockSkip(dt, cutscene);
}
inline void ApStop(const char* why)
{
    if (autopilot.Stop)
        autopilot.Stop(why);
}
inline void ApStartSmart()
{
    if (autopilot.StartSmart)
        autopilot.StartSmart();
}
inline bool ApOrderToggle(u32 id, const char* device) { return autopilot.OrderToggle && autopilot.OrderToggle(id, device); }
inline apmode::OrderHint ApOrderHint(u32 id) { return autopilot.OrderHint ? autopilot.OrderHint(id) : apmode::OrderHint{}; }
inline u32 ApFocus(int& by) { return autopilot.Focus ? autopilot.Focus(&by) : (by = 0, 0u); }
inline void ApNoteSelect(bool pick)
{
    if (autopilot.NoteSelect)
        autopilot.NoteSelect(pick);
}
inline void ApTracePlayer(float dt)
{
    if (autopilot.TracePlayer)
        autopilot.TracePlayer(dt);
}
inline void ApNoteMenu()
{
    if (autopilot.NoteMenu)
        autopilot.NoteMenu();
}
inline void ApForgetGame()
{
    if (autopilot.ForgetGame)
        autopilot.ForgetGame();
}
inline std::string ApCommand(std::istream& in, const std::string& iniPath)
{
    return autopilot.Command ? autopilot.Command(in, iniPath) : std::string("the autopilot module is off");
}
inline bool ApKeyWorks() { return autopilot.KeyWorks && autopilot.KeyWorks(); }
inline const char* ApKeyName() { return autopilot.KeyName ? autopilot.KeyName() : ""; }
inline void PanelClose()
{
    if (autopilot.PanelClose)
        autopilot.PanelClose();
}
inline bool PanelOpen() { return autopilot.PanelOpen && autopilot.PanelOpen(); }
inline void PanelToggle()
{
    if (autopilot.PanelToggle)
        autopilot.PanelToggle();
}
inline void PanelUpdate(float dt, const bool* down)
{
    if (autopilot.PanelUpdate)
        autopilot.PanelUpdate(dt, down);
}
inline void PanelTick(float dt)
{
    if (autopilot.PanelTick)
        autopilot.PanelTick(dt);
}
inline void PanelRender(void* device)
{
    if (autopilot.PanelRender)
        autopilot.PanelRender(device);
}
inline bool PanelKey(int vk, bool down, bool textField) { return autopilot.PanelKey && autopilot.PanelKey(vk, down, textField); }
inline bool PanelOwnsHotspots() { return autopilot.PanelOwnsHotspots && autopilot.PanelOwnsHotspots(); }
inline void PanelHotspot(int slot)
{
    if (autopilot.PanelHotspot)
        autopilot.PanelHotspot(slot);
}
inline void BarUpdate()
{
    if (autopilot.BarUpdate)
        autopilot.BarUpdate();
}
inline void BarSays(const ::BarOver& o)
{
    if (autopilot.BarOver)
        autopilot.BarOver(o);
}
inline void BarDraw()
{
    if (autopilot.BarDraw)
        autopilot.BarDraw();
}
inline void BarClick()
{
    if (autopilot.BarClick)
        autopilot.BarClick();
}
inline bool BarState(bool& lit, bool& enabled) { return autopilot.BarState && autopilot.BarState(lit, enabled); }
inline bool BarKey(int vk, bool down, bool textField) { return autopilot.BarKey && autopilot.BarKey(vk, down, textField); }
inline void BarShutdown()
{
    if (autopilot.BarShutdown)
        autopilot.BarShutdown();
}
inline void PadSticks(inputrules::Sticks& s)
{
    s = {};
    if (padflight.Sticks && !flightio::UnderWindow()) // (a window's pad is the window's)
        padflight.Sticks(s);
}
inline bool PadHeld(inputrules::Channel c) { return padflight.Held && !flightio::UnderWindow() && padflight.Held(c); }
inline void PadTorpedoSlot()
{
    if (padflight.TorpedoSlot && !flightio::UnderWindow())
        padflight.TorpedoSlot();
}
inline void PadFireGroups()
{
    if (padflight.FireGroups && !flightio::UnderWindow())
        padflight.FireGroups();
}
// (under a window the look is the window's stick and the cursor the window's: the camera rests)
inline void PadReticle(float rx, float ry, bool aims)
{
    if (padflight.Reticle && !flightio::UnderWindow())
        padflight.Reticle(rx, ry, aims);
}
inline void PadMarkApUsed()
{
    if (padflight.MarkApUsed)
        padflight.MarkApUsed();
}
inline bool ApObjectiveOn() { return autopilot.ObjectiveOn && autopilot.ObjectiveOn(); }
inline u32 ApTarget() { return autopilot.Target ? autopilot.Target() : 0; }
// With the Autopilot off the marks and the objective's objects are still the game's: the picker and HUD 2 keep them (the script's marks need the autopilot's read)
inline int ApMissionObjects(u32* out, int max, const std::vector<space::Contact>& all)
{
    if (autopilot.MissionObjects)
        return autopilot.MissionObjects(out, max, all);
    int n = hostcalls::g.MissionMarks ? hostcalls::g.MissionMarks(out, max) : 0;
    if (n < 0)
        return 0;
    u32 refs[16];
    const int r = hostcalls::g.ObjectiveRefs ? hostcalls::g.ObjectiveRefs(refs, 16) : 0;
    for (int i = 0; i < r && n < max; ++i)
        if (const u32 id = space::ObjectiveObject(refs[i], all))
            if (std::find(out, out + n, id) == out + n)
                out[n++] = id;
    return n;
}

inline bool SkinOn() { return skin.On && skin.On(); }
inline void NoteFrame(bool ours)
{
    if (device.NoteFrame)
        device.NoteFrame(ours);
}
inline void SetPrompts(const char* screen, const prompts::Prompt* items, int count, bool pending = false, int priority = 0)
{
    if (device.SetPrompts)
        device.SetPrompts(screen, items, count, pending, priority);
}
// The bottom lane's top edge: 0.910 H without the bar too, so a panel above it keeps the same place.
inline float PromptTop(float H, const render::Font& label) { return device.PromptTop ? device.PromptTop(H, label) : H * 0.910f; }
} // namespace views
