// FLvibed - the reads and actions of the job board's and the news's page (the game's NN_MissionVendor and NN_News windows; the
// HUD 2 page framework, audit 70b F3d / F3e; moved from modules\hud\src\basepage.cpp unchanged). The game's window stays where
// it stands and does the work: its rows (a row's click is the game's choice), its text (its own scroll bar scrolls it), ACCEPT
// and CLOSE. Its text and controls are placed round the page by the shell each frame before the page's reads (basepage.cpp
// BoardPlace: the game's text sits where the HUD module puts the page's panel).
#pragma once
#include "board_model.h"
#include "action.h"

#include <string>
#include <vector>

namespace boardscreen
{
// The page's reads (the runtime calls them: modules\hud\src\pages\pagerun.cpp). Read: out of the window manager's slide, the
// first row picked once per opening when the game has none chosen (not whenever it has none: after a refused job the game
// clears its choice on purpose and shows the reason in the text, audit 81a_ section 4). The stamp changes each frame.
uint64_t Stamp();
bool Read(Model& m, u32 root);
// What the view shows of the game, read right before it draws (the old page read it as it drew): the rows, the chosen one's
// head or the game's caption of a refused job, the offers' difficulties, the ticker, the text's bar.
void ReadFrame(Model& m);
// The news's ticker runs on by `px` (each frame either board stands, as before: its offset is one across openings).
void Advance(float px);
// Right after the view (pagerun.h PageInput::Drawn): the ticker's offset as the view kept it, the screen's again.
void Drawn(const Model& m);

// Asked as the page's prompts and pad decide, at that moment (the old page asked the game the same way), and by the shell.
int Sel(int mode);            // the game's chosen row, -1 none
u32 EntryCtl(int mode);       // the row the focus opens on (its control), 0 an empty board
u32 TextBar(int mode);        // the text's own scroll bar (it stands while the text overflows), 0 none
const char* TextName(int mode); // the window's text control (the shell places it: basepage.cpp BoardPlace)
bool AcceptStands();          // the job board's ACCEPT stands

// ==== THE STORE, window-free: what HUD 2's own JOB BOARD and NEWS pages read and do with no game window open (docs\design\base_rooms.md;
// docs\game\ui.md "The job board's store", "The news' store", "The reveal", "The ACCEPT button"). Game thread.
uintptr_t Record();                 // the docked base's record (RoomInfoOwner's map), 0: not docked, none
std::vector<uintptr_t> Offers();    // the offers (MissionVendorProperties*) in the window's order
bool OffersComplete();              // the record says its offers are all there (+0x14)
std::vector<uintptr_t> News();      // the stories (NewsBroadcastProperties*) in the window's four-pass order (0x4A4FD0)
bool NewsComplete();                // (+0x2C)
std::wstring Format(uintptr_t fmtStr); // exe::FmtStrFormat (values are hashes), guarded; "" it failed
std::wstring Reward(int reward);    // the reward cell as the board composes it: 1857 for 0, else 1842 with thousands commas
// An offer's FmtStrs: destination +0x14, title +0x2C, full text +0x44; reward +0x5C, type +0x10. A story's: headline +0x28,
// body +0x40, category +0xC
constexpr uintptr_t kOfferSerial = 8, kOfferDest = 0x14,kOfferTitle = 0x2C, kOfferText = 0x44, kOfferReward = 0x5C, kOfferType = 0x10;
constexpr uintptr_t kStoryHead = 0x28, kStoryBody = 0x40, kStoryCategory = 0xC;
// The row icon's model path the window draws for a type / category (the exe's own table, read from Create's seven stores;
// a kind of 7 or more: [0], as RefreshRows); null: the table does not read (logged once)
constexpr int kIconPaths = 7;
const char* IconPath(int mode, u32 kind);
// The texture library the large picture comes from (the exe's path, under DATA); null unresolved
const char* TextureLibrary(int mode);
// The large picture's texture name: Common.dll's MissionVendorProperties::get_icon_texture / NewsBroadcastProperties::
// get_logo_texture (guarded). False: none (a null name: the game's window would fault, UpdateVideo's unchecked strlen)
bool PictureName(int mode, uintptr_t props, std::string& name);
bool PictureCallFound(int mode); // Common's get_icon_texture / get_logo_texture export
int OpensHere();                // the game's gate before it opens the board / news: 1, 0 (opens nothing), -1 unread
void TestOpensHere(int v);      // TEST ONLY: 0 / 1 written in its place, -1 the game's again
u32 IconWord(int mode, u32 kind); // the row icon's word id (the window's tooltip on it), 0 none
// RevealText 0x459950 on the row's texts in the window's order (with its guards: KnowledgeMap set, every B / S value known);
// the windows make it at their opening and at each selection. The count revealed; -1: the call did not run (no knowledge map,
// a symbol, or a fault: said once)
int Reveal(int mode, uintptr_t props);
// Would RevealText survive this FmtStr (its B / S values known to Universe, nested ! FmtStrs too)? `why`: what would not
bool RevealSafe(uintptr_t fs, int depth, std::string* why);
// The FmtStr formatted by the game (FmtStrFormat, guarded: a fault said once); false: it did not format (`out` empty)
bool Formatted(uintptr_t fs, std::wstring& out);
// An offer's terms inside its text (kOfferText): the mad-lib piece IDS 0x50002 "Difficulty : %d0\nReward : %d1" with the offer's
// difficulty and reward (Content.dll's, docs\game\missions.md "Job board offers"), itself a FmtStr the game formats; 0 none
constexpr u32 kOfferTermsIds = 0x50002;
uintptr_t OfferTerms(uintptr_t fs);
// The answer's receive entry chained (MissionAcceptRecv's, found once in the exe's tables); the page installs it at its open
bool InstallRecv(std::string& why);
// One listener of every acceptance answer, the page's or not (the probe's record); null: none
using AnswerFn = void (*)(int accepted, const std::wstring& text);
void Listen(AnswerFn fn);
// ACCEPT: IServer MissionResponse(+8, +0xC, true, OwnClientId). 0 sent; else refused, `why`. The answer comes on a later
// frame (MissionAcceptRecv's receive entry, chained at the first send; Stop gives it back)
int Accept(uintptr_t props, std::string& why);
struct Answer
{
    u32 seq = 0;        // one more each answer
    int accepted = -1;  // MissionVendorAcceptance +8; below 0: did not decode
    std::wstring text;  // its +0xC formatted: the refusal's reason
};
const Answer& LastAnswer();
constexpr unsigned long long kAnswerWaitMs = 10000; // (not the game's rule: a bound of ours, so a lost answer never holds ACCEPT)
bool Waiting();         // sent, not answered (false again after kAnswerWaitMs)
void Stop();            // the logic goes: the receive entry back to the game's
// The news's ticker text as the window builds it (a COPY of BuildTicker 0x4A5890: board_screen.cpp; held to it by `hud2 core dock window news`)
std::wstring Ticker();
// Bench row N1's look (`hud2 core dock window news`, test words): the open NN_News window's own ticker (+0x344) against Ticker()
std::string TickerCheck();
// The empty board's words (ids): 0x3B0 with no ship, else by MissionWhyEmpty (the board's Create's jump table)
u32 EmptyIds();
void TestEmpty(int why);  // TEST ONLY: the board read as empty with this reason (-1: the store's own again; the game is not written)
bool TestEmptying();

// The windows the pages claim: NN_MissionVendor's class (exe::VtMissionVendor), NN_News's (exe::VtNews).
extern const hk::Sym* const kJobsClass;
extern const hk::Sym* const kNewsClass;
constexpr const char* kJobsName = "NN_MissionVendor";
constexpr const char* kNewsName = "NN_News";
constexpr const char* kJobsClose = "MissionVendorCloseButton";
constexpr const char* kNewsClose = "NewsCloseButton";

// The pages' actions (their ids: board_model.h Action), one table per window: the runtime's only way to act for them, each the
// window's own control (borrowed).
extern const screens::ActionDesc kJobsActions[];
extern const int kJobsActionCount;
extern const screens::ActionDesc kNewsActions[];
extern const int kNewsActionCount;
} // namespace boardscreen
