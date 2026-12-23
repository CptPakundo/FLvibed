// The native HUD switch (modules\hud\docs\UI_HUD2.md 3.2): while HUD 2 shows, the game's own flight HUD panels are hidden by
// their root controls' state byte (FlControl +0x6C bits 0|1 = visible; docs\game "UI"), and put back
// exactly when it goes. The roots (verified 25 Oct 2026, HDE 0.7.1, instance 6, SaveC705: every one a top-level control,
// parent 0): HUD_Maneuvers (the maneuver bar with the cruise box and FLvibed's autopilot button), NN_MainButton (the
// NeuroNet box), HUD_Target (the target panel), HUD_ContactList (the contact list and its filters), HUD_Status (the
// status / weapon panel), HUD_Core (the gauges). Found ONCE through a named child (ManeuverButton0, NNNavmapButtonRoot,
// TargetCloseButton, AllFilterButton, HudRepairButton, HUD_Core) and its +4 parent chain, cached; revalidated by the
// cached vtable every frame (one guarded 4-byte read) and the name every 2 s, rediscovered when the HUD is rebuilt
// (Invalidate: a load, a launch, entering space). Per frame only a compare and a byte write per root. The game re-shows
// HUD_Maneuvers and HUD_ContactList itself each frame (measured): their bytes are cleared again each frame. Kept native:
// the comm window, the objective banner (but on SetWord's word), the target indicators (brackets, arrows, lead, the target's bars), the cursor /
// reticle (the damage arcs, the chat window and the missile warning go too since the fix round of 25 Oct 2026: below).
// The game's own text lines that HUD 2 shows itself (polish): the cruise engine's line under the reticle
// ("CRUISE ENGINE CHARGING - WEAPONS OFFLINE - n%") = the top-level control HUD_CruiseProgress, a seventh root found by
// its own name - kept native while the cruise engine is disrupted ("Cruise Disrupted - n", the seconds until it can
// charge, which HUD 2's 3 s alert does not show); the system arrival line (NN_ArrivalText, one control per showing,
// exe::ArrivalText) only on SetHideArrival(true). Not native (FLvibed's own): the red "SHIELD FAILED" / "HULL BREACH"
// boxes are the subtitles module's Neural Net column.
#pragma once
#include "common.h"

#include <string>

namespace hudvis
{
// Once per frame from OnRenderUnderHud (before the UI pass draws the controls): hide the panels (true) or restore what
// was hidden (false; a no-op when nothing is hidden).
void Apply(bool hide);
// A fault's give-back: every hidden panel, the arrival line and the banner shown again, by the saved bits alone (no read of HUD 2's state).
void GiveBack();
// An in-flight cutscene with HUD 2 as the HUD: the game's chat window alone stays hidden through Apply(false), HUD 2's comm
// feed takes its lines; off again = the next Apply gives it back.
void HoldChat(bool on);
// A page of HUD 2's whose windows stand over the objective banner's place (its words showed through the glass): one standing is hidden,
// flight or not, its objective kept queued for after the page; the next one waits (hostcalls::kDoorBanner). `arrival`: the
// system's arrival line too, flight or not (after a death; not docked, where the line kept hidden would come late, in the next room without a page).
void HoldLines(bool banner, bool arrival);
// In a base's rooms HUD 2 says what the banner says (h2_gamefin.h Objective): it runs its time unseen, as in flight on the word Hide
void CarryBanner(bool on);
// Whether the switch also hides the game's system arrival line ("New York System, Liberty Space.", typed top left)
// while it hides the panels. Default false: HUD 2's place line shows the system and zone after a jump only, not the
// house ("Liberty Space") and not at a launch / load; HUD 2 sets it once it shows the same line. One guarded read a
// frame (the line's control pointer, 0 almost always).
void SetHideArrival(bool hide);
// The word of the HUD that stands over the roots, asked for each root and the objective banner ("banner": hidden on Hide alone,
// as the game has it otherwise) each frame by its label (g_roots): its own rule (as
// with none set), shown (nothing of that HUD carries the piece now: the game's back, its art too) or hidden whatever its
// keep rule (that HUD carries it whole). Under a modal menu every root is hidden all the same. One table gives it: hud2.cpp
// RootWord.
enum class Word
{
    Rule,
    Show,
    Hide
};
void SetWord(Word (*word)(const char* label));
// The fix round (the round 3 critique): also hidden while HUD 2 shows - the chat window MsgWin (the
// subtitles draw the chatter in HUD 2's band; kept while the chat input CTID is open) and the damage arcs
// HUD_DamageIndicator (HUD 2's own hit flash). The game's hover help (the ToolTip box, the Rollover label) is the
// extras' rule on both interfaces (modules\hud\src\extras\extras.h HoverHelp), not a root here.
// Extended HUD 2's modal menus in space (ui_style 1: pause, save / load, Options, the confirm dialog - docs\design\hud2_skin.md
// 7, the MODAL track of 25 Oct 2026): while set, Apply hides every flight root whatever its keep rule and whatever
// HUD 2 wants (the classic HUD too), the arrival line with them - only the menus' own Rollover /
// ToolTip stay as the game wants them (the pause menu's button help is the ToolTip). Cleared: the next Apply restores
// what HUD 2 does not hide itself. Set by HUD 2's gate (hud2::SetMenuOver) before Apply, per frame (a flag write).
void SetMenuOver(bool on);
// The game's three alerts with a home in HUD 2 (UI_HUD2_SKIN.md 6.8). AlertSeen: the game showed that alert within the last kAlertHoldMs, its blink's
// longest dark time: the switch hides them each frame and reads what the game wanted first. False while no hide runs.
enum AlertId : int
{
    kRadiation,
    kTail,
    kLag
};
constexpr unsigned long kAlertHoldMs = 2200;
bool AlertSeen(int which);
// Through which filter the game goes on building its own contact list under HUD 2 (h2::ListFilter's first five are the game's): the rows
// are core\game\contactlist.h's
void SetListFilter(int filter);
// HUD 2's targeting display wanted this frame (a request holds until changed). TargetFormOn: the game's corners, diamond, label and bars are off, so the form may
// draw; false leaves the native bracket and no form (a refused symbol, the module off, no indicators).
void SetTargetForm(bool want);
bool TargetFormOn();
// A scene of the flight runs (its camera): the marks asked off (SetTargetForm, SetPartsOff) are off through it, though nothing else is hidden then. The
// flight's first frame draws them with the art of the frame before (filmed 22 Dec 2026: nulled in that frame's own pass, one frame of them showed).
void HoldMarks(bool on);
// The hide switches, off by default: asked by hud2.cpp while HUD 2's own marks draw, and by the TEST ONLY verb `hudoff`.
// SetPartsOff: the game's bracket hats and / or off-screen arrows (with their bars) nulled while the switch hides the panels (groups of hudparts_off.h:
// partsoff::kHats, kArrows; 0 = all the game's, the default); put back on Apply(false), GiveBack and a rebuilt HUD's new object.
void SetPartsOff(u32 groups);
u32 PartsOff();
// SetLeadCrossesOff: the game's lead crosses not drawn while HUD 2 draws its own marks (aimlead.h): their draw (exe::LeadCrossDraw) hooked at the
// first ask and skipped while on; its list and aim snap stay the game's, nothing of it is read. Refused (logged once): its crosses stay.
// Independent of Apply.
// SetMarksOff: likewise the game's small boxes on the ships and loot in view (exe::ContactBoxDraw) while HUD 2 marks them (h2\h2_marks.h); the
// draw around them goes on (it fills the lead list, feeds the mouse's pick and the aim snap). Its players' names: the target label's mute.
// StopHooks: both hooks retired before the logic unloads.
void SetLeadCrossesOff(bool off);
bool LeadCrossesOff(); // skipped now
void SetMarksOff(bool off);
bool MarksOff();
void StopHooks();
// SetChatHideTyping: the chat window MsgWin stays hidden while the player types too (hudroots::ChatKept; default false).
void SetChatHideTyping(bool on);
bool ChatHideTyping();
// The game's own 3D view of the player's ship without its panel (the NeuroNet inventory page), drawn at once over what is there; the
// rectangle in screen pixels (centre, half extents). False: no panel to draw from, or a routine unsigned (fails closed).
// `part`: an equipment id (EquipDesc +2) the view pulses, the game's own subsystem highlight; 0 none.
bool DrawShipAt(float cx, float cy, float halfW, float halfH, u16 part = 0);
// The HUD was (or may have been) rebuilt: the cached roots are dropped (restored first when still valid).
void Invalidate();
// Roots currently hidden by the switch.
int Hidden();
std::string Status();
// Debug: the control tree under a cached root (by its label: maneuvers, neuronet, target, contactlist, status, gauges).
std::string Tree(const std::string& label);
} // namespace hudvis
