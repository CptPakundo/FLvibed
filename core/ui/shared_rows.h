// FLvibed - the rows of `[Controller]` that act with the Controller module off. Two tables list them: the controller's registry at the places they always had, so
// FLController.ini, `config` and docs\SETTINGS.md keep their order, and core's when the controller is off (core\logic\alone.cpp), each row with the module that uses
// it. One definition each: a macro with the value's place. `Values` is what the two tables keep apart; the rows of core's own values name them directly.
#pragma once
#include "common.h"
#include "game/coreframe.h"
#include "game/fontsource.h"
#include "game/modslots.h"
#include "settings.h"

#include <string>

namespace sharedrows
{
struct Values
{
    bool maneuverWatchdog = true; // a formation / goto / dock stalled far from its goal is issued again (core\game\maneuver_watch.h)
    // Full deflection = this offset in Freelancer's mouse-flight units (1 = cursor at the screen
    // edge). Measured: turn rate = offset * 1.3 * max rate (steering_torque / angular_drag), so
    // the ship reaches its max turn rate at ~0.77 and any further cursor offset is wasted.
    float steerScale = 0.77f;
    bool invertY = false;          // stick up = nose down
    float aimCone = 90.0f;         // gimbal mode: auto-aim cone half-angle (degrees); 90 = whole screen
    float autopilotCancel = 0.35f; // stick deflection that hands the ship back (0 = never)
    bool apHints = true;           // the autopilot's prompts / status shown before it was ever used (on since 0.2.0)
    bool showAdvanced = false;     // the options page lists every registry row, raw
    bool speedrunTimer = true;     // speedrun mode: the timer / split on the HUD
    int livesplit = 1;             // 0 off, 1 LiveSplit Server (TCP)
    int livesplitPort = 16834;
    bool livesplitGametime = true; // pause LiveSplit's game time during loads
    std::string autopilotKey = "K"; // the keyboard key that toggles the autopilot (autopilot.md "The autopilot button on the maneuver bar": K is unbound)
    bool maneuverButton = true;    // the fifth maneuver-bar button
};

// FLController.ini's [Controller] revision (settings_rev) and the defaults it carries over (core\settings.h Carry: every save
// writes every key, so a default never chosen reads as chosen): a changed default adds a row and raises kRev to the row's
// revision. Read by every load of the section's rows: the controller's (controller_settings.cpp), core's with the controller
// off (core\logic\alone.cpp) and the font source's (core\game\fontsource.cpp ReadLevel); written by both saves.
constexpr int kRev = 2;
inline const settings::Carry kCarry[] = {
    // 18 Dec 2026, the maintainer: the dealers' camera on by default; the font source's whole order
    {1, "dock_camera", "0", "1"},
    {1, "hud_font_source", "0", "3"},
    // 19 Dec 2026, the maintainer: the chase camera on, and full
    {2, "camera_fit", "0", "1"},
    {2, "camera_motion", "0", "2"},
};
constexpr size_t kCarryCount = sizeof(kCarry) / sizeof(kCarry[0]);
} // namespace sharedrows

#define FLV_ROW_STEER_SCALE(v) \
    {"steer_scale", settings::Float, &(v).steerScale, 0.1f, 1, \
     "full stick = this mouse-flight offset; 0.77 = the ship's maximum turn rate"},

#define FLV_ROW_AIM_CONE(v) \
    {"aim_cone", settings::Float, &(v).aimCone, 0, 90, \
     "gimbal: lock-on cone half-angle in degrees (90 = whole screen)"},

#define FLV_ROW_INVERT_Y(v) \
    {"invert_y", settings::Bool, &(v).invertY, 0, 1, "1 = stick up turns the nose down"},

#define FLV_ROW_MANEUVER_WATCHDOG(v) \
    {"maneuver_watchdog", settings::Bool, &(v).maneuverWatchdog, 0, 1, \
     "1 = if your ship stalls during a formation, goto or dock (nearly stopped for 3 s, its goal more than 150 m away " \
     "and not getting closer, you not steering), FLvibed leaves it and issues it again (up to 3 times, 10 s apart) and " \
     "logs what happened"},

#define FLV_ROW_AUTOPILOT_CANCEL(v) \
    {"autopilot_cancel", settings::Float, &(v).autopilotCancel, 0, 1, \
     "Advanced Autopilot (the pad hold, the key or the bar button starts it): stick deflection that hands the ship " \
     "back to you (0 = never). Its own settings (pilot, engage rules, weapons, personality fields p.<name>) are in " \
     "the [Autopilot] section"},

#define FLV_ROW_AP_HINTS(v) \
    {"ap_hints", settings::Bool, &(v).apHints, 0, 1, \
     "show the autopilot's prompts and status before it was ever used; 0 = nothing about it shows until you switch " \
     "it on once"},

#define FLV_ROW_AUTOPILOT_KEY(v) \
    {"autopilot_key", settings::String, &(v).autopilotKey, 0, 0, \
     "the keyboard key that toggles the autopilot (a key name: K, F10, Insert); a key the game binds is refused"},

#define FLV_ROW_MANEUVER_BUTTON(v) \
    {"maneuver_button", settings::Bool, &(v).maneuverButton, 0, 1, \
     "the fifth button on the maneuver bar (keyboard and mouse HUD) toggles the autopilot"},

#define FLV_ROW_SHOW_ADVANCED(v) \
    {"show_advanced", settings::Bool, &(v).showAdvanced, 0, 1, \
     "the options page adds its less used rows to every tab; a setting with no row is set in its ini file only"},

#define FLV_ROW_SPEEDRUN_TIMER(v) \
    {"speedrun_timer", settings::Bool, &(v).speedrunTimer, 0, 1, \
     "speedrun mode: the run time, the current split and the delta against your best on the HUD"},

#define FLV_ROW_LIVESPLIT(v) \
    {"livesplit", settings::Int, &(v).livesplit, 0, 1, \
     "send the timer and splits to LiveSplit on this computer: 0 off, 1 LiveSplit Server (TCP; Control > Start TCP " \
     "Server in LiveSplit 1.8.29 or newer)"},

#define FLV_ROW_LIVESPLIT_PORT(v) \
    {"livesplit_port", settings::Int, &(v).livesplitPort, 1024, 65535, "LiveSplit Server's port (default 16834)"},

#define FLV_ROW_LIVESPLIT_GAMETIME(v) \
    {"livesplit_gametime", settings::Bool, &(v).livesplitGametime, 0, 1, \
     "pause LiveSplit's game time during loads (a loadless comparison); real time keeps running"},

#define FLV_ROW_MOUSE_RAW \
    {"mouse_raw", settings::Bool, &coreframe::opts.mouseRaw, 0, 1, \
     "1 = the mouse moves the game's cursor by its own raw counts, the same distance at any speed (Windows' pointer " \
     "acceleration does not reach the game; the game's mouse sensitivity stays the scale); 0 = the game's own " \
     "DirectInput mouse. A tablet, remote desktop or a VM's absolute mouse keeps the game's own either way"},

// (core\game\fov_rules.h; its value reaches the host over the settings bus)
#define FLV_ROW_FOV \
    {"fov", settings::Float, &coreframe::opts.fov, 60, 120, \
     "field of view while you fly, in degrees across a 4:3 picture as cameras.ini counts them (a wider screen shows more: " \
     "70 is 86 across at 16:9); 70 = the game's own, nothing is written. The cockpit, chase, turret and rear views only; " \
     "a screen takes it up to 120 degrees across, or its own angle where that is wider"},

// On (the maintainer, 19 Dec 2026, on the clips: full, and on at a player's first start); core\game\chase_rules.h, modules\display\src\chasecam.cpp
// reads them on the bus.
#define FLV_ROW_CHASE_CAMERA \
    {"camera_fit", settings::Bool, &coreframe::opts.cameraFit, 0, 1, \
     "1 = the view from behind keeps your ship clear of the HUD arch and the crosshair, whatever ship you fly. " \
     "0 = the game's own place for it"}, \
    {"camera_motion", settings::Int, &coreframe::opts.cameraMotion, 0, 2, \
     "the view from behind answers what happens to your ship: turns, slides, boosts, brakes, cruise, trade lanes, jumps, collisions and hits; " \
     "the crosshair and your aim stay steady. A turn leaves the ship to one side: the turret or cockpit view and back puts it in the middle. " \
     "2 = full, 1 = calm: leans, hits and shakes half as strong, the rest the same, " \
     "0 = off: the game's own movement, which shakes the aim when you are hit (camera_fit still places the camera)"},

// Hidden (no options-page row); default ON (the maintainer, 18 Dec 2026: "The dealer camera still clipping through geometry is
// no excuse to not turn it on during development"; the hardpoint camera approved 17 Dec 17:54; modules\hud\src\h2_dockcam.h).
// The dealer page feeds it (h2_dockdealer.cpp FeedCamera).
#define FLV_ROW_DOCK_CAMERA \
    {"dock_camera", settings::Bool, &coreframe::opts.dockCamera, 0, 1, \
     "HUD 2's dealer page says which hardpoint is in hand: the room's camera flies to it, round your " \
     "ship: the item there glows in its wire, a considered one stands there see-through; the right stick or the right mouse button turns " \
     "the view, the wheel, and the triggers while the stick turns, zoom; needs hud_style 2. 1 (default) on; 0 the game's own view"},

// The options page's row "Faction look" (its values: options_page.cpp LookEntry); the maintainer's
// answer of 5 Dec 2026 17:32 "Automatic + a setting (Recommended)" (modules\hud\src\h2\h2_shiphouse.h, h2_game.cpp).
#define FLV_ROW_HUD_HOUSE \
    {"hud_house", settings::String, &coreframe::opts.hudHouse, 0, 0, \
     "the faction look HUD 2's HoloHUD wears: auto (default: the flown ship's maker - Liberty, Bretonia, Kusari, Rheinland, " \
     "the Order, a family - from FLvibed's ship table and the rows a mod adds in EXE\\FLvibed\\ship_houses.tsv; a ship no row " \
     "names wears the base; on a docked page the faction that owns the base, by the same table), base, or a house's id (LI, BR, KU, RH, CV, BW, PI, OR, BH, CO, BD, NO, or a look's of a mod in EXE\\FLvibed\\houses); any other value draws the base"},

// Hidden (no options-page row); plan_050 unit 3, the maintainer's order of 4 Dec 2026 (core\game\fontsource.h); default 3, the
// whole order (the maintainer's card answer, 18 Dec 2026: "Your whole order"); a file's 0 saved before reads as 3 (kCarry).
#define FLV_ROW_HUD_FONT_SOURCE \
    {"hud_font_source", settings::Int, &fontsrc::g_hudFontSource, 0, 3, \
     "where FLvibed's typefaces (HUD 2's, and so the subtitles', the pad HUD's and the options page's, label and body " \
     "face alike) may come from when the game's own font files lack one: 0 Windows' installed fonts only (as " \
     "always), 1 first other Freelancer installs on the PC, then Windows' fonts and the PC's own font files (loaded for the " \
     "game only, never copied), 2 " \
     "also HD Edition's GitHub copy, 3 (default) also font.download's copy (each fetched file checked by its SHA-256, kept in " \
     "EXE\\FLvibed\\fonts and used from the next start); read at start"},

#define FLV_ROW_NPC_STALL_LOG \
    {"npc_stall_log", settings::Bool, &modslots::g_npcLog, 0, 1, \
     "writes EXE\\FLvibed_npc_stalls.log when a hostile ship near you stops moving: what the game says about it, for bug " \
     "reports; read only, it changes nothing in the game"},

#define FLV_ROW_FLUF_WINDOWS \
    {"fluf_windows", settings::Int, &coreframe::opts.flufWindows, 0, 2, \
     "with FLUF installed: 0 ignore its windows (co-residency only; FLvibed's keys still pass to FLUF while its " \
     "palette is open or its text box has the keys), 1 " \
     "its player windows (palette, options, map, toasts) are keep-outs: FLvibed's HUD parts and strip fade under " \
     "them, prompts and subtitles step away, the pad drives them, 2 (default) also its developer windows (the Debug " \
     "Window); FLUF's windows stay on top; no effect without FLUF"},

#define FLV_ROW_TEXT_SIZE \
    {"text_size", settings::Int, &coreframe::opts.textSize, 80, 150, \
     "size of FLvibed's own UI text (prompts, panels, the status line) in percent; the subtitles have their own"},

#define FLV_ROW_HUD_SIZE \
    {"hud_size", settings::Int, &coreframe::opts.hudSize, 0, 3, \
     "the size of the HUD's text and of the prompts and rows that go with it: 0 automatic (large on a handheld, normal " \
     "elsewhere), 1 small, 2 normal, 3 large (no safe margins at the screen's edge)"},

// The subtitles' registry holds these; with the subtitles off the Movies module does (modules\movies\src\impl\movies.cpp).
#define FLV_ROW_MOVIE_FIT(value) \
    {"movie_fit", settings::Bool, value, 0, 0, \
     "movies keep their aspect ratio and the encoded black bars are zoomed out of view"},
