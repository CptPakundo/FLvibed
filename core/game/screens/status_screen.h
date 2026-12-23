// FLvibed - the STATUS page's reads (the game's NN_PlayerInfo window; the HUD 2 page framework, audit 70b F4b; moved from
// modules\hud\src\nnpage.cpp unchanged). The window stays on the screen, the focused faction's card (its own) through the
// page's hole; the page reads its numbers and its list of factions, and asks it for the card of the faction in focus.
#pragma once
#include "status_model.h"

namespace hk
{
struct Sym; // core\hook.h: a signed game symbol
}

namespace statusscreen
{
// A new model (the runtime's open): the one Focus's list starts empty (count 0, the focus kept).
void Open(Model& m);
// The one Focus (the verb `nnpage` reads its focus on every page); Edit for the page's input, which moves it.
const Focus& Kept();
Focus& Edit();
// Right before the view (pagerun.h PageInput::Prepare): the Focus copied into the model, which the view draws from (a model
// is plain values: audit 296_ RF1); right after it (Drawn): the list's room the view laid out taken back.
void Prepare(Model& m);
void Drawn(const Model& m);

// The reads (the runtime calls them: modules\hud\src\pages\pagerun.cpp). The stamp changes each frame; Read takes the
// window's numbers and factions every 0.5 s (at once on the open), true when it read.
uint64_t Stamp();
bool Read(Model& m, u32 root);
// The factions the filter passes, in the sort's order; the focus fitted to them.
void ShowReps(Model& m);
// The focus stepped (a walk's card waits for it to rest: Follow).
void Stepped(Model& m);
// The card follows the focus: the window's own card of the focused faction (exe::StatusFactionCard), a walk's when it rests
// (0.1 s) or every 0.25 s; its close button made inert (the card stands as long as the page). Once a frame, after the wheel.
void Follow(Model& m);

// ---- window-free (HUD 2's docked STATUS page in the window's place)
// The window's request (IServer RequestPlayerStats(own client, a zero dword, 4)), as its draw sends it, at most once a second;
// false when it could not be sent (no server interface, or the host has no answer hook: events.h PlayerStats)
bool AskPilot(bool fresh = false); // (fresh: the page's open, sent at once whatever the second's rule)
// The host's answer count now (0 none yet, 0xFFFFFFFF no hook): the page counts only an answer after the one standing at its open
u32 PilotSeq();
// True once after the request or the window's function faulted (said once in the log): the page ends its wait (fails closed)
bool PilotFault();
// The window's factory's own step at each open (0x4A9169..0x4A91D2): its group (the exe's literal, "li_p_grp") made known with its
// flags, told to the server; the page does it at its open so the factions it keeps are the window's (a visit entry with bit 0)
void MakeKnown();
// The host's last answer in the window's own words: its OnPlayerStats 0x4A8820 run on a stand-in (a plugin's patch of it kept);
// false none yet, or no hook
bool PilotNow(Pilot& out);
// A faction's card as the window shows it: its infocard's id (Reputation::get_info_card); 0 none
u32 FactionCard(u32 group);
// TEST (the bench's OLD side): the game's own STATUS window, when it stands, in the words HUD 2's page says (hud2 core dock status):
// its stats as its controls show them, its factions (ids, standing) in its list's order; "status window: not open" else
std::string WindowWords();
// Whether the page can stand: every function above resolved (the hook, the request, Common.dll's exports)
bool PilotReady();

// The window the page stands over, and its card (whose box the page's hole is cut round: nnpage.cpp).
extern const hk::Sym* const kWindowClass;
constexpr const char* kWindowName = "NN_PlayerInfo";
constexpr const char* kCardName = "FactionInfoCard";
} // namespace statusscreen
