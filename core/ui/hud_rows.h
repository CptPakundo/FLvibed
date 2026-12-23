// FLvibed - the HUD's settings rows and their values. Core holds them because two tables list them: the controller's registry at the places they always had
// in `[Controller]` (so FLController.ini, `config` and docs\SETTINGS.md keep their order), and the HUD's own when the controller is off
// (core\logic\alone.cpp). One definition each. HUD 2 reads the values through uiopt, the cues and the text through `g`.
#pragma once
#include "common.h"
#include "hudparts.h"
#include "settings.h"

namespace hudrows
{
struct ShieldCue
{
    bool on = true;
    float intensity = 1.0f; // 0..2: alpha and size scale
    bool hull = true;       // hull hits in the ship's hull hit look + the damage state
    int pattern = 2;        // hull damage edge pattern: 0 none, 1 armour plates, 2 hull seams
    // HIT EFFECTS AS THE HUD'S SHARE of every flash (ui_meta.h kPreset_hit_effects_*: Full on at 1, Soft at 0.5, Off off; hull
    // rides on it; OW 1814 "Yes, calm the HUD too"): 1 Full, 0 none, never more than Full's. The old passes and the new flight
    // HUD both take it here
    float Flashes() const { return !on || !(intensity > 0) ? 0.0f : intensity < 1 ? intensity : 1.0f; }
};
struct ReticleCue
{
    bool on = true;
};
struct Values
{
    ShieldCue shield;
    ReticleCue reticle;
    int gameTextSize = 0;   // the game's own text with HUD 2, percent (100..150; gametext.h), 0 automatic: it follows hud_size (classic: always the game's own)
    bool windowText = true; // the game's windows' text by role, HUD 2 only (windowtext.h)
    // HUD 2 (modules\hud\docs\UI_HUD2.md 7; the codings: the rows' help)
    int nnPause = 1, hudStyle = 2, hudFade = 1, hudOpacity = 100, hudNumbers = 0, hudContext = 0, hudPrompts = 1;
    bool hudThreats = true; // (no row of the game's since hud_parts: the old flight HUD's list in the bench's replays)
    bool hudAlerts = true; // (likewise, OW 2427: the part `alerts`)
    bool hudInfo = true, hudWireframes = true, groupCue = true;
    bool energyBand = false, commHologram = false; // (two choices beside the HUD's own look: OW 1245, 1276)
    int hudTransition = 120;
    int hudPreset = 0;  // no row of the game's: which of the old flight HUD's layouts the bench's replays draw
    int hudScale = 100; // likewise: the old flight HUD's size in percent in a record (the setting hud_scale, gone 19 Dec 2026, OW 2326)
    // RETIRED 13 Nov 2026 (the maintainer's answer to card Q2 of audit 102_, "Retire now"): ui_style 0 (HUD 2 with the game's own menus), base_pages 0 (the
    // game's dealer windows under HUD 2's skin) and skin_native (windows kept the game's inside HUD 2); their rows went then, their fields with
    // their last reads (audit 113_ B6). Older comments that say "ui_style 0" mean the skin off, which now is the classic HUD; "ui_style 1" (or
    // "HUD 2") the skin on, which now is HUD 2.
    int skinMotion = 0; // skin_motion: the skin's own motion, 0 full, 1 fades, 2 none
    int hudGlow = 1;    // hud_glow: 0 none, 1 some (one balance everywhere), 2 more (OW 2366; a 3 of an earlier test build is read as 2)
    // ... as the one number every glow of HUD 2's takes its strength times (h2\h2_paint.h Look::glowK)
    float Glow() const { return hudGlow <= 0 ? 0.0f : hudGlow == 1 ? 1.0f : 2.0f; }
};
inline Values g;
// dark_mode: 0 off, 1 on; color_blind: 0 off, 1 red-green, 2 blue-yellow (h2\h2_sight.h). Outside Values, as below: the new
// core's own, never the old library's recorded state
inline int darkMode = 0, colorBlind = 0;
// pattern_flow: the meters' patterns always move, not only for a while after a change (OW 550 "Alive always as a setting")
inline bool patternFlow = false;
// target_rings: the held target's shield and hull as two rings round it instead of the two bars over its bracket (OW 2509
// "The rings are a setting alternative to the current default bars"; h2\h2_travel.cpp). Outside Values, as above
inline bool targetRings = false;
// classic_cues: the shield, hull and reticle cues on the classic HUD too (each by its own switch); off by default, so the classic HUD stays the game's
// own (the maintainer's answer of 13 Nov 2026 to card Q4 of audit 102_: "Keep, off by default"). Outside Values: HUD 2 never reads it, so HUD 2's state
// as text (hud2_state_io.h) does not carry it.
inline bool classicCues = false;
// the shield, hull and reticle cues run: always with HUD 2 (each by its own switch), on the game's own HUD only with classic_cues
// (the maintainer's answer to card Q4 of audit 102_: "Keep, off by default")
inline bool CuesOn(bool classicHud) { return !classicHud || classicCues; }
// idle_cursor: the game's mouse cursor hides after 3 s without the mouse in calm flight (modules\hud\src\extras\extras.cpp Cursor). Its own row in
// CUES AND TEXT, reachable on the classic HUD (the maintainer, 14 Nov 2026, card "idle-cursor hide": before, only hud_fade - a HUD 2 row, greyed with HUD 2
// disabled - turned it off). With HUD 2 it hides only while hud_fade lets the flight HUD rest, as before. Outside Values, as classic_cues.
inline bool idleCursorHide = true;
// hud_hidden: the whole HUD hidden in flight, on both HUDs (the maintainer, OW 501, card 25: "maybe add an option about this in FLvibed's options
// menu which allows the player to hide everything"; OW 2243 "All but subtitles"). The game's own way, HD Edition's HUDless's: its options 9, 10,
// 14 and 22 held at 0 in flight (core\game\hudhold.h, the rule hudhide.h): the classic HUD's panels and the crosshair gone, HUD 2 following
// option 10 (hud2_frame.h GameHudOff); the cues, the game's chat and comm windows and the pad's layer go with them. The subtitles stay with
// their speaker's picture, HUD 2's in its own lines (OW 2266); with Subtitles off nothing is left but the box the player types into (OW 2257-2258). Off by default; the
// pause menu, Options and the NeuroNet windows open over the HUD shown. Outside Values, as classic_cues.
inline bool hudHidden = false;
// hud_parts: the parts of the flight HUD the player turned off or closed to their title bar (hudparts.h); "" all on
inline std::string hudParts = "";
inline const hudparts::Mask& Parts()
{
    static std::string of;
    static hudparts::Mask m;
    if (of != hudParts)
        of = hudParts, m = hudparts::Read(of.c_str());
    return m;
}
// THE OFFS THAT WENT INTO hud_parts (OW 2427: that list alone turns a part on and off): the old offs (hud_threats 0, hud_alerts 0,
// hud_numbers 2, hud_context 1 / prompt_bar 2) were carried into it for files of 0.4.x (CarryOffs) until 0.5.0's settings reset
// (core\settings_reset.h, OW 2464) left no such file to read: it went with that reset (OW 2139: fewest edge cases).

// hud_style has two states (the maintainer's decision 77, 13 Nov 2026: the classic HUD and HUD 2 are not mixed): 0 the classic HUD, 2 HUD 2.
// The row keeps its range 0..2 so that every file of an older release loads: 1 (HUD 2 on the pad with keyboard and mouse on the game's HUD,
// retired) reads as 2, as does anything else above 0; 0 and below stay the classic HUD.
inline int StyleOf(int stored) { return stored <= 0 ? 0 : 2; }
// After every load and every set of the rows: the stored value becomes one of the two at once, so the options row, `config` and every save show
// it and no file is ever written with 1. Called by the rows' owners, never by the shared settings code: the loaders (the controller's LoadConfig,
// core\logic\alone.cpp Init), the controller's `set` (SetOption) and the owners' `applied` hooks on the settings bus (the options page's and the
// bus's sets).
inline void Settle() { g.hudStyle = StyleOf(g.hudStyle); }
} // namespace hudrows

#define FLV_HUD_ROWS_CUES \
    {"shield_cue", settings::Bool, &hudrows::g.shield.on, 0, 1, \
     "screen-edge cue made of your shield's own hit effect when it is hit (tinted by the weapon), a flash when it " \
     "fails; HUD 2's shield meter flashes red when low, and its danger alerts glow and pulse"}, \
    {"shield_cue_intensity", settings::Float, &hudrows::g.shield.intensity, 0, 2, \
     "shield_cue strength (alpha and size)"}, \
    {"hull_cue", settings::Bool, &hudrows::g.shield.hull, 0, 1, \
     "with shield_cue: hull hits show your ship's own hull hit effect at the screen edge, and while the hull is " \
     "damaged the edges carry your ship's damage effects (sparks, fire, smoke) as the game lights them; HUD 2's hull " \
     "meter flashes bright red when low"}, \
    {"hull_cue_pattern", settings::Int, &hudrows::g.shield.pattern, 0, 2, \
     "pattern of the hull damage edge, so it never reads as a shield hit: 0 none, 1 armour plates, 2 hexagons " \
     "(default)"}, \
    {"reticle_cue", settings::Bool, &hudrows::g.reticle.on, 0, 1, \
     "the classic HUD, with classic_cues: a ring pulse at the crosshair: autopilot on (cyan, outward), handed back (amber, inward), nanobots (green) / " \
     "batteries (blue) used (double ring)"}, \
    {"classic_cues", settings::Bool, &hudrows::classicCues, 0, 1, \
     "the classic HUD: the shield, hull and reticle cues on the game's HUD too, each by its own switch (default off: the " \
     "classic HUD stays the game's own); HUD 2 shows them by their own switches"}, \
    {"idle_cursor", settings::Bool, &hudrows::idleCursorHide, 0, 1, \
     "the mouse cursor hides after 3 s without the mouse in calm flight (default on), on both HUDs; with HUD 2 only while " \
     "hud_fade 1 lets the HUD rest"}, \
    {"hud_hidden", settings::Bool, &hudrows::hudHidden, 0, 1, \
     "all but the subtitles and their speaker's picture hidden in flight, on both HUDs: the HUD, the crosshair and cursor, the " \
     "cues, the chat and comm windows, the pad's prompts (default off); with subtitles off nothing is left but the box you type into; shown again while the game is paused, Options or a NeuroNet window is open"},

#define FLV_HUD_ROWS_TEXT \
    {"game_text_size", settings::Int, &hudrows::g.gameTextSize, 0, 150, \
     "size of the game's own text in every window with HUD 2 (the classic HUD always shows the game's own size): 0 automatic " \
     "(follows hud_size), else 100 to 150 percent; takes effect at the main menu and when HUD 2 is turned on or off"}, \
    {"window_text", settings::Bool, &hudrows::g.windowText, 0, 1, \
     "HUD 2: the text in the game's windows takes the room it has, the prices most, labels less, headings and buttons not at all"},

// HUD 2's layout presets (modules\hud\docs\UI_HUD2_PRESETS.md 6 step 4, the plumbing): not in UI_SPEC.json's rows yet, so the
// options page lists it only with show_advanced (raw, CONTROLLER tab) until the presets are released (the maintainer's
// frames per preset first: 6 step 8). 0.2.0 caps it at 1: Speedrun (2) and Guided (3) are not built and drew as
// Standard; raise the cap as each preset's layout lands (hud2_preset.h keeps their ids)
#define FLV_HUD_ROWS_HUD \
    {"hud_style", settings::Int, &hudrows::g.hudStyle, 0, 2, \
     "the HUD: 0 classic (the game's HUD and screens; on the pad with the glyph badges and the legend), 2 HUD 2 (default; " \
     "on the pad and on keyboard and mouse); HUD 2 includes its look over the menus and rooms; an older " \
     "release's 1 (HUD 2 on the pad only) reads as 2"}, \
    {"nn_pause", settings::Int, &hudrows::g.nnPause, 0, 1, \
     "the NeuroNet windows in single player, in space: 1 the world stops while one is open (default; the autopilot flying keeps it going), 0 the game goes on behind them"}, \
    {"hud_fade", settings::Int, &hudrows::g.hudFade, 0, 1, \
     "HUD 2 in flight: 0 full (always shown), 1 contextual (fades out in calm flying; each part comes back for 4 s when " \
     "it matters: steering, boost, a target, firing, a maneuver, a new objective; alerts, low shield / hull, missiles " \
     "and fights always show)"}, \
    {"hud_opacity", settings::Int, &hudrows::g.hudOpacity, 40, 100, "HUD 2's overall opacity in percent"}, \
    {"hud_numbers", settings::Int, &hudrows::g.hudNumbers, 0, 2, \
     "the numbers at the ring's shield and hull arcs: 0 when low or for 3 s after a hit, 1 always; off: hud_parts nums (an older " \
     "file's 2, never, becomes that); SHIELDS DOWN shows with each"}, \
    {"hud_parts", settings::String, &hudrows::hudParts, 0, 0, \
     "the parts of HUD 2's flight HUD that are off, with commas between: nn card list guns arch pad man chat comm goal aim marks nav orb near scan ship note " \
     "nums alerts keys; keys, the button hints in flight (not the prompt bar docked, in windows and menus), on the classic HUD too; " \
     "nn, card, list and guns with :title are closed to their title bar (empty: all on); a part that is off keeps its place"}, \
    {"hud_context", settings::Int, &hudrows::g.hudContext, 0, 1, \
     "the buttons for what you can do now, in flight: 0 as the moment asks, 1 none of them (only here in the file: the page turns " \
     "the flight's button hints off in HUD parts)"}, \
    {"hud_prompts", settings::Int, &hudrows::g.hudPrompts, 0, 1, \
     "when the context prompts show in flight: 0 always, 1 when they change or right after you act (dock, cruise, " \
     "a target, a maneuver), then they fade out after 4 seconds"}, \
    {"group_cue", settings::Bool, &hudrows::g.groupCue, 0, 1, \
     "your weapon group's number beside the crosshair: filled while its guns reach your target, an outline while it is too far; 0: always filled"}, \
    {"energy_band", settings::Bool, &hudrows::g.energyBand, 0, 1, \
     "your weapon energy as a third curved bar over your ship, outside the shield's; it stands at the crosshair either way"}, \
    {"comm_hologram", settings::Bool, &hudrows::g.commHologram, 0, 1, \
     "who speaks to you over the comm, beside the line: 1 a free hologram of light, 0 the game's picture with its background"}, \
    {"hud_info", settings::Bool, &hudrows::g.hudInfo, 0, 1, \
     "extra information when it matters: docking queue, jump countdown, mission timers, formation, tractor"}, \
    {"hud_wireframes", settings::Bool, &hudrows::g.hudWireframes, 0, 1, \
     "the game's wireframe views in the target card and the ship panel where they can be kept (else flat icons)"}, \
    {"hud_transition", settings::Int, &hudrows::g.hudTransition, 0, 400, \
     "advanced: how long HUD 2 takes to fade in when flight starts, and out and in as a NeuroNet window in space opens " \
     "and closes, in milliseconds"},

// HUD 2 over the menus (formerly Extended HUD 2, docs\design\hud2_skin.md; folded into HUD 2 in 0.2.0): its motion. (ui_style and
// skin_native stood here until their retirement, 13 Nov 2026: HUD 2 always has its look over the menus.)
#define FLV_HUD_ROWS_STYLE \
    {"skin_motion", settings::Int, &hudrows::g.skinMotion, 0, 2, \
     "HUD 2's motion, in flight and in the menus and dialogs: 0 full, 1 fades (no breathing or travel, a change fades in place), 2 none (a change cuts)"}, \
    {"hud_glow", settings::Int, &hudrows::g.hudGlow, 0, 2, \
     "how much HUD 2 glows, in flight, docked and in the menus: 0 none, 1 some, 2 more"}, \
    {"dark_mode", settings::Int, &hudrows::darkMode, 0, 1, \
     "HUD 2 on black, in flight, docked and in the menus: black panels, barely visible outlines, the content at its full light: 0 off, 1 on"}, \
    {"pattern_flow", settings::Bool, &hudrows::patternFlow, 0, 1, \
     "the patterns in HUD 2's meters always move (default off: for a while after the meter changes, then still); skin_motion 1 and 2 hold them still"}, \
    {"target_rings", settings::Bool, &hudrows::targetRings, 0, 1, \
     "HUD 2: the held target's shield and hull as two rings round it, hull inside, shield outside, each emptying from the top " \
     "down both sides (default off: two bars over its bracket)"}, \
    {"color_blind", settings::Int, &hudrows::colorBlind, 0, 2, \
     "HUD 2's hostile, friendly, waypoint and danger colours for the colour-blind: 0 off, 1 red-green, 2 blue-yellow"},

namespace hudrows
{
inline const settings::Def kRows[] = {FLV_HUD_ROWS_CUES FLV_HUD_ROWS_TEXT FLV_HUD_ROWS_HUD FLV_HUD_ROWS_STYLE};
inline constexpr size_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);
} // namespace hudrows
