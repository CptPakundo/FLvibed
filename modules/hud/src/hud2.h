// HUD 2 (modules\hud\docs\UI_HUD2.md, the maintainer's go of 25 Oct 2026): FLvibed's own flight HUD replacing the game's panels - the
// reticle ring (shield left, hull right, power / cruise charge below, the speed inside), the nav corner (the objective as
// the headline, the maneuver and AUTOPILOT chips with progress and ETA, NeuroNet), the target card with the threat list,
// the ship panel, the loadout (the D-pad cross, the weapon groups, the launcher), the context line under the ship and a
// transient alert card - drawn in one pass over the game's (hidden) HUD, the game's comm window, objective banner,
// target indicators and damage arcs kept native. Visual reference: tools\uimock\hud2*.py (iteration 3). Files:
// hud2.cpp (the game's side: its reads, the settings, the HUD bus), hud2_data.cpp (the model at its rate), hud2_frame.*
// (the frame: the state machine, the transition, the layout, the pass), hud2_parts.cpp (the components),
// hud2_kit.* (the drawing kit), hudvis.* (the native HUD switch), core\game\flicons.* (the game's flat icons).
#pragma once
#include "common.h"
#include "ui/hud_context.h"
#include "ui/presets.h"
#include "game/hudwake.h" // NoteAction's wake bits (pure, no system headers)

#include <istream>
#include <string>

namespace hud2
{
using Context = views::HudContext;

// Once per frame from OnFrame (inside the space memo): the state machine, the data at its own rate, the transition.
void Update(float dt, const Context& c);
// From OnRenderUnderHud: the native HUD switch (hudvis) for this frame, with the dark backing under the game's 3D views
// (hud_wireframes) drawn first so their thin lines read over any scenery.
void RenderUnderHud(void* device);
void WorldDone(void* device); // the chase camera's world pass's return (hud_door.h WorldDone): the in-world list
// From OnRenderOverlay: the HUD itself (one pass).
void Render(void* device);
// HUD 2's docked page (h2_dock.h). DockStands: one is to stand this frame: the old
// docked overlay's plates under the game's UI stand down. DockPass, inside the overlay: true: it was drawn, and the old
// overlay's strip, words and tabs stand down
bool DockStands();
// One HUD frame is drawn at a time, so a page in flight and the flight HUD follow each other: HudGoes, the flight HUD fades out before the
// page's first frame (hud_transition; the page takes keys from its opening on); PageLeaves, the page fades out before the flight HUD
// comes. DockDraws: the frame is the page's (it stands, its head stands for a slide, or it leaves)
bool HudGoes();
bool PageLeaves();
bool DockDraws();
bool DockPass(void* device);
// The subtitles in HUD 2's look outside flight (bases, cutscenes), inside the overlay after DockPass: with the new flight HUD
// on, a frame of the subtitles alone (core\ui\subsbox.h's board, the element `subs`) where no other pass of HUD 2 drew them
// this frame - nothing else of the HUD. In flight CorePass draws them with the rest
void SubsPass(void* device);
// HUD 2 replaces the game's HUD this frame (its panels hidden): the pad HUD layer's badges / legend / status line /
// world prompts stand down.
bool Active();
// Extended HUD 2's modal menus over the flight (ui_style 1, in space: uiskin::ModalOpen; set per frame from
// OnRenderUnderHud before RenderUnderHud): HUD 2 is not drawn (nor its hotspots, nor its views' backing) and the native
// switch hides the game's whole flight HUD (hudvis::SetMenuOver) - everything back the frame it clears. False = today.
// `gameHudOff`: the game's own HUD option is off (hud2_frame.h GameHudOff: HD Edition's HUDless): HUD 2 is not drawn as under a
// menu but for the few rows that stand then (hud2.cpp RowsOnly), the game's roots stay under their usual rules.
void SetMenuOver(bool on, bool gameHudOff);
bool MenuOver();
// The target card's bottom edge and right edge in pixels while HUD 2 shows (the speedrun timer goes under it); false
// when HUD 2 is not shown.
bool TargetCardAnchor(float& right, float& bottom);
// The reticle ring's radius in pixels (centred on the screen): the last layout's, else 0.10 H (its size at scale 100); with the new
// flight HUD, which lays no ring out, the same size by its rule.
// TARGET AHEAD's cone ("the cone can be the actual center circle of HUD 2's").
float RingRadius();
// The action wheel's CONTACT FILTER while HUD 2 shows (the game's filter buttons are hidden): HUD 2's own contact list
// on, then its next filter (IMPORTANT, SHIPS, SOLARS, LOOT, ALL), then off; `now` = the filter's word or OFF. False when
// HUD 2 is not active (the wheel clicks the game's filters then).
bool CycleListFilter(std::wstring& now);
// THE contact list's filter set (h2::ListFilter: 0 .. 4 a filter, h2::kFilterNone none picked), whoever asks: the one setter
// h2::ActionKind::Filter's performers reach (CycleListFilter's step, the new HUD's tabs: h2_game.cpp Perform). False when HUD 2
// is not active.
bool SetListFilter(int filter);
// The top of HUD 2's bottom panels in pixels while it shows (the new flight HUD's weapons and pad boxes; the old one's ship panel
// and loadout): the goal panel's lower limit. False: none of them.
bool BottomPanelsTop(float& y);
// ImplApi OnUiButton for the host's HUD 2 hotspots (api.h kUiBtnHud2 + slot): the keyboard form's click on that slot
// (hud2_click.cpp; run in the next Update).
void OnHotspot(int slot);
// A player action this frame (goto, dock, formation, free flight, cruise, a target switch / clear, a wheel action): the
// context prompts show again for a while under hud_prompts 1 (core\game\promptshow.h; 0.2.1).
// `wake` = core\game\hudwake.h Trig bits: what the action wakes under hud_fade 1 CONTEXTUAL (0.2.1).
// `action` / `cmd` = what it was, the pad's action (presets::Action) or a key's command (fl::Cmd), the other -1: with `wake` 0 the
// prompts show again only when one of them names it (hud2_simfill.h LaneNames).
void NoteAction(unsigned wake, int action, int cmd);
// The idle mouse cursor (hud_fade 1, core\game\hudwake.h CursorStep): HUD 2 ran its CONTEXTUAL wake this frame (active,
// in flight, no menu over it) - the caller adds the rest of the context; `NoteCursorHidden` = the caller's decision, shown
// by `hud2 state` (cursor=shown|hidden).
bool CursorIdleEligible();
void NoteCursorHidden(bool hidden);
// The mission locked the maneuvers (Act_LockManeuvers) and the player asked for one, or gave the autopilot an order while the mission holds the
// ship: HUD 2's alert card says LOCKED BY THE MISSION for 2.5 s (shown whatever hud_alerts says: it answers the player's press). False when HUD 2 is not shown.
bool LockNotice();
// The flight HUD stands, under the bars or hidden too, and can draw a window of its own (h2\h2_window.h) over the flight
bool WindowsStand();
// A modal menu is up (SetMenuOver): over a flight, that flight is paused and its HUD out
bool ModalUp();
// The new flight HUD drew the box the player types into this frame (h2_edges_talk.cpp): the chat line's own view stands down
// for it. Taken by the asking (chatline.cpp Draw, after Render in the frame), so a later frame Render has no part in says no.
bool TakeTyped();
// The chat line's plate outside the prompt lane on a W x H screen (pixels): on the pad the top of the
// typing block at the bottom right (core\ui\typeblock.h); on the keyboard the comm feed's band's last row (its x, its foot, the line's two
// rows: 0.1075 H). Left as given where the band was never laid out.
void ChatLinePlace(float W, float H, bool pad, float& x0, float& y0, float& x1, float& y1);
// hud_size (core\game\hudsize.h Preset) on a screen W x H: the preset the HoloHUD lays `preset` out as there (h2::SizesFor's `same`:
// Normal's), 0 its own. Pure (the door's Hud2Entry::SizeSameAs, guarded).
int SizeSameAs(int preset, float W, float H);
// Debug: hud2 on|off|auto|state|sim <state>|perf|hot|click <slot>|list [on|off|0..4]|lint [off]
std::string Command(std::istream& in);
// HUD 2 leaving (hud2_entry.cpp GiveBack: the door's Leave, the module's stop, a fault's second phase): the game's panels, chat and target bracket
// back, the click box empty, one layout with no HUD 2 on the HUD bus and the comm window the game's, its own state as at a fresh start.
void GiveBack();
} // namespace hud2
