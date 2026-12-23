// FLvibed - the LOG page's and the death page's reads and actions (the game's NeuroNetStoryStar window; the HUD 2 page
// framework, audit 70b F4a; moved from modules\hud\src\nnpage.cpp unchanged). The window stays on the screen, its journal's
// text through the page's hole (the HUD module's windowtext places it); the page reads round it.
#pragma once
#include "mlog_model.h"
#include "action.h"

namespace mlogscreen
{
// The pages' reads (the runtime calls them: modules\hud\src\pages\pagerun.cpp). The stamp changes each frame: Read takes the
// objective each frame and the places every 2 s (at once on the open), true when the places were read. Prepare takes, right
// before the view, what the page read while it drew (the tab, the timer, where the player is, the ship, the journal's bar).
uint64_t Stamp();
bool Read(Model& m, u32 root);
void Prepare(Model& m, u32 root);
// The death page's: its three buttons and the mouse, right before the view.
void PrepareDeath(DeathModel& m, u32 root);

// The log after a death or a failed mission, in single player (docs\game\menus.md "The death / mission-failed dialog"):
// the window shows its load buttons under the journal.
bool DeathShown();

// ---- the journal with no window (HUD 2's docked LOG page; neuronet_probe's `compare log` uses the same)
// The window's rule (RebuildHistoryText 0x4BC2A0, a copy: no window-free call exists): the log's entries for `tab`, each its head
// word, its text (LogFormat 0x4BA860 with %M), and the highlight: on MISSION the first entry whose text without %M equals that of a
// copy of ClientObjective(i), its ids resolved (LogResolveIds 0x4BA5A0), i below RouteObjectiveCount 0x4C4FB0; and every death entry
// (ids 0x723). False: a symbol is missing or a read faulted (logged once): nothing shown from it
bool JournalNow(int tab, Journal& out);
// The mission's stops as the nav map lists them (RefreshObjectives 0x49F7A0: every one but the kind 9), each with its place in the route's
// list, which hostcalls' ObjectiveSteps numbers too. Empty: no mission, or not read
struct Stop
{
    int index;
    std::wstring text;
    int number; // the one the map's mark of it shows (RefreshWaypointItems 0x497143: the stops of kind 0xA counted); 0: a stop with no number (LAUNCH)
};
std::vector<Stop> MissionStops();
// The tab the window opens on (0x4BBF15): LOG while the route is empty, not after a death and in single player, else MISSION
int OpeningTab();
// The window's force mode (GetForceMissionLog 0x45DCD0: the Neural Net manager's byte +0x52F): opened by a death or a failed mission
bool ForcedLog();
// The force mode's own window opened again as the game opens it (StoryStarOnMissionMessage 0x4B9C60): a death leaves exe::UiBusy set, and
// while it is set the Neural Net's key handler (0x45CAE0) refuses the log's command, so the game clears it for that one command. False: no
// force mode, a symbol is missing, or the window did not open
bool OpenForced();
// The force mode's buttons with no window: what the window's own button runs (SetProperty 0x4BC110), in its order - the Neural
// Net's panel closed (exe::NNPanelClose) and the nav bar's service (exe::NavBarCloseService(1)), then LOAD AUTOSAVE
// exe::DeathLoadAutosave, LOAD GAME exe::OpenNnLoadSave(3), MAIN MENU the quit byte (exe::QuitRequested = 1, all 0x5B2C50 does),
// RESPAWN exe::RespawnKeepPending = 1 + exe::IntroModeRequest(4), NEW PLAYER (2), NEW SERVER exe::ServerShutdown + (3), each of
// the three then RunCommand(0xC5, 0). False: a symbol is missing or a call faulted (logged)
bool DeathPress(DeathKey b);
bool DeathReady();
// What the window rebuilds on (its +0x338 against the log's count) and the newest entry: a change of either, the journal read again
uint64_t JournalStamp();
// Whether every function the journal needs resolved
bool JournalReady();

// The window both pages stand over: NeuroNetStoryStar's class (exe::VtStoryStar).
extern const hk::Sym* const kWindowClass;
constexpr const char* kWindowName = "NeuroNetStoryStar";
constexpr const char* kTextName = "StoryStarHistoryText"; // the journal's text, which shows through the page

// LOG's actions (their ids: mlog_model.h Action): the runtime's only way to act for it.
extern const screens::ActionDesc kActions[];
extern const int kActionCount;
} // namespace mlogscreen
