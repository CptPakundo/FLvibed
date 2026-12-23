// What HUD 2's docked pages are told, as plain facts (Facts), and each page's row of data (PageSpec: its panes, its inputs, the
// door it stands at). The facts come from the pages' files in the game (h2_dockstate.h) or a test; what is drawn of them: h2_dockfill.h.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2/h2_model.h"
#include "h2_dockbasket.h"
#include "h2_dockplace.h"
#include "h2_dockwords.h"
#include "game/screens/final_rules.h"
#include "game/screens/prices_rules.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2dock
{
enum Page : int
{
    kNoPage = 0,
    kMarket,    // the commodity trader
    kEquipment, // the equipment dealer
    kBar,       // the bar's people: a list, and the name card over the one the game's own hover is on
    kRepair,    // the repair window's: what is damaged, each ticked or left, the total; REPAIR asked once
    kStatus,    // the Neural Net's STATUS window's: the factions and the player's standing, a faction's card, the stats
    kLog,       // the Neural Net's LOG window's: its two tabs' entries, the current objective said, an entry's words
    kJobBoard,  // the job board's: the offers, each its icon, title, destination, reward; the offer's
                // picture and words; ACCEPT and the server's answer
    kNewsPage,  // the news's (v5 3.1 "News"): the stories in the window's order, each its category's icon; the story's picture and words
    kShips,     // the ship dealer's, over the game's own window, which stands out of sight and does the work: the ships on sale, the deal,
                // the game's 3D ship in a free pane, the chosen one's words and its numbers against the player's
    kInfo,      // the Neural Net's INFO window's: its lists side by side - who flies here, the places, the ships near; docked who
                // keeps an office, what is sold here -, the base's card or the zone's and the target's words
    kInventory, // the Neural Net's INVENTORY window's: what the player has by class, the own ship in view over its figures, the card
                // of the one in hand; MOUNT docked, JETTISON in space, COMPARE, BEST PRICES in the place of the figures
    kMap,       // the nav map's, over the game's own map grown to the screen (navskin.h), which does the work: the places near and the bases
                // known, the route, the map's layers, what is selected on it
    // ---- CHAT and GROUP
    kGroup, // the Neural Net's GROUP window's, on a server: the player's group, what waits for his answer, everyone else there; INVITE, ACCEPT,
            // DECLINE, LEAVE GROUP, ASK TO TRADE
    kChat,  // the Neural Net's CHAT window's, on a server: the log, the line typed in, the channels and the players, whom the line goes to
            // chosen among them, INVITE, ASK TO TRADE
    // ---- (CHAT and GROUP end)
    kPages   // (the count: a new page is a row before it)
};
// a ship on sale (core\game\screens\shiptrade_model.h Offer, in words)
struct ShipOffer
{
    std::wstring name, kind;
    long long price = -1;
    int pic = 0;
    std::wstring no; // why the game would not sell it to the player, "" it would
};
// the ship dealer's page: what is on sale, the one the game's window has chosen (Facts::row), what it would cost
struct ShipSale
{
    std::vector<ShipOffer> offers;
    bool read = false;                // the window's ships were read (none yet is not "none on sale")
    std::wstring own;                 // the player's ship's name
    long long credits = -1, budget = 0, hull = -1; // the player's cash; the game's test of what he could ever pay; what his hull alone brings (final_rules.h QuoteOf)
    bool may = false;                 // BUY may go
    std::wstring need;                // the chosen one's refusal against the player's own value, "" none
    std::vector<h2::WinPara> words;   // the chosen one's description
    std::vector<h2::WinStat> against; // its numbers, each with what changes from the player's ship
    bool zooms = false;               // the game's view answers a zoom (HD Edition's plugin)
};
// a row of the JOB BOARD's or the NEWS's (an offer, a story), as the window shows it: its icon (the exe's table by its type /
// category), its words formatted by the game, its picture (the library's texture the window swaps in; `missing`: the name is not
// in the library, its area drawn in the material's white as the game's)
struct Notice
{
    std::string id;
    int icon = 0, pic = 0;
    std::wstring title, dest, reward, text, word; // word: the row icon's (its tooltip in the window: "Kill Ships"), "" none
    // an offer's terms as the game words them in its text ("Difficulty : 1" / "Reward : 2,050": each line's label and value), taken out
    // of `text` to stand as fields of their own (the maintainer, 18 Dec 2026); none: the text is whole, as the window's
    std::vector<std::pair<std::wstring, std::wstring>> terms;
    std::string picLib;  // its library (the exe's path under DATA)
    int picFrames = 0;   // an animated library entry's frames (Frame count; 0 / 1: one picture)
    float picFps = 24.f; // and its rate (FPS; the library's default 24: Shading TextureLibrary.cpp:964)
    std::string picName; // the texture's name, "" none (the game's window would fault on a null: the text stands alone)
};
// an entry of the LOG page's, in the window's order (mlogscreen::Entry): the game's head word ("OBJECTIVE:"), its text, whether
// the window highlights it (the current objective, a death's entry)
struct LogLine
{
    std::wstring head, text;
    bool current = false, death = false;
    std::vector<std::pair<std::wstring, std::wstring>> terms; // an accepted offer's, out of `text` (as Notice::terms)
};
// a place the player has found in this system (the LOG page's; core\game\screens\places_model.h Place): its name, what it is and
// offers, how far it is
struct NearPlace
{
    std::wstring name, what, range;
};
// a faction of the STATUS page's, in the game's window's order (statusscreen::Pilot)
struct Standing
{
    std::string id;
    std::wstring name;
    float feeling = 0;   // -1 .. 1, the server's
    int attitude = -2;   // -1 on the hostile side, 0 neutral, 1 on the friendly side (as the bar's)
    std::wstring word;   // its band's word (core\game\screens\status_rules.h BandWord: UNFRIENDLY is not yet HOSTILE); "" the attitude's
    bool mild = false;   // ... and that it is UNFRIENDLY (h2_dockfill_shared.h StandingTone)
};
// the INFO page's: the lists as they stand in space or docked (h2_dockfill_info.h kInfoLists, in its order), which of them is in hand, the
// card's words. Which lists and whether the words stand, and how many rows each is sized by, are settled once at the open
enum InfoAt : int
{
    kInfoFactions = 0,
    kInfoPlaces, // (in space; docked the ships on sale)
    kInfoNear,   // (in space; docked the market)
    kInfoGear,   // (docked: the equipment)
    kInfoLists
};
struct InfoList
{
    bool stands = false;
    int most = 1;
    int top = 0; // the row at its top as last drawn: it stays while another list is in hand
    std::vector<h2::WinRow> rows;
};
struct InfoPage
{
    bool docked = false, words = false;
    InfoList lists[kInfoLists];
    int hand = kInfoFactions;
    std::vector<int> order; // the lists that stand, left to right as drawn, top to bottom in a column: how the sides go from one to the next
    h2::WinCard card;       // docked the base, its services, its words; in space the zone's words or the target's
};
// the MAP's: what its panels over the game's map say. Where the hand is: on the map itself (the pad's cursor, the mouse), in the left list, in
// the layers; the left list's tabs; the order the known bases stand in (the maintainer's three)
enum MapSide : int
{
    kMapCanvas = 0,
    kMapList,
    kMapLayers
};
enum MapTabAt : int
{
    kMapPlaces = 0, // (in space: what the player has found in this system, nearest first)
    kMapBases,      // every base he knows, in every system
    kMapRoute,      // the mission's stops, then the player's own waypoints
    kMapTabs
};
// The tab the map opens on: in space, and at the briefing as the ship launches, the objectives (the maintainer, 21 Dec 2026), the places near where
// there is neither a mission nor a route; in a room what can be flown to from there: the known bases
inline int MapOpensOn(bool docked, bool briefing, bool listed)
{
    return briefing || (!docked && listed) ? kMapRoute : docked ? kMapBases : kMapPlaces;
}
enum MapSort : int
{
    kMapByName = 0,
    kMapByFaction,
    kMapBySystem,
    kMapSorts
};
struct MapPage
{
    bool docked = false, universe = false;
    bool stands[kMapTabs] = {};
    int most[kMapTabs] = {};          // each tab's rows as first read: its panel stands by so many
    int tab = kMapBases, side = kMapCanvas, sort = kMapByName;
    bool read = true;                 // (the known bases were read: not read is not "none")
    std::vector<h2::WinRow> rows;     // the tab's, `row` in hand; `top`: the row at its top where the wheel moved it, under 0 it follows the hand
    float top = -1;
    std::vector<h2::WinRow> layers;   // the map's own buttons by what they do, each its word and whether it stands; those the view cannot use now are left out
    int layer = -1, layersMost = 1;   // ... their panel stands by so many rows, all of them (it never moves: OW 1984)
    std::wstring refused;             // the server's "no best path", "" none
    std::wstring system;              // what the map shows: a system's name, or the universe's
    bool legend = false, rules = false; // the legend stands (h2_dockhand.h LegendStands; `rules`: with the political layer's three lines on its colours), by the box `legendAt`
    h2::WinPoint legendAt;
    std::wstring objective;          // the live step's words, "" none
    bool briefing = false;            // ... the route's tab lists the mission's stops (the player's own waypoints after them)
    std::vector<h2::WinAct> mission;  // the game's CONTINUE and ABORT MISSION
    std::string onward;               // ... CONTINUE's id among them while it stands: closing the map is that, "" none
    std::wstring title;               // the mission briefing's own title (navskin::BriefingTitle), the place card's word for the page; "" none
    bool picked = false;              // something is selected on the map: where it stands, what it is, what may be done with it
    h2::WinPoint at;
    std::wstring name;
    h2::WinText line;
    std::vector<h2::WinAct> acts;
    bool info = false;                // its words are open: `card`
    h2::WinCard card;
    std::vector<h2::WinAct> pad;      // what the pad's buttons do on the map now, as the controller says (views.h mapActs)
    int go = 0;                       // what A does to the row in hand (a Word), 0 nothing
    int mark = 0;                     // what X does to it: a waypoint set there or taken away (a Word), 0 nothing
    int right = 0;                    // what the mouse's right button does on the map (a Word), 0 nothing
};
// What may be done with a waypoint at one place, as the game allows it now (space.h MaySetWaypoint, MayRemoveWaypoint): the one rule of the popup's buttons,
// the list's keys and the right button's prompt. `stands`: a waypoint is there already
inline int MarkWord(bool stands, bool maySet, bool mayRemove) { return stands ? (mayRemove ? kWRemoveWaypoint : 0) : maySet ? kWSetWaypoint : 0; }
// What Enter does to a row: a place's plots a route where one may be plotted; everything else is shown on the map, a stop with no place on it is not
inline int MapGoWord(int tab, bool hasPlace, bool maySet) { return !hasPlace ? 0 : tab == kMapPlaces && maySet ? kWSetRoute : kWShowOnMap; }
// ---- CHAT and GROUP: pages of several lists as INFO is (Facts::info, its lists and its card); which list of GROUP's is which
enum GroupAt : int
{
    kGroupMembers = 0,
    kGroupRequests,
    kGroupPlayers
};
enum ChatAt : int // (CHAT's)
{
    kChatPlayers = 0, // the channels, then the players
    kChatLine         // the line typed in: one row, never in hand
};
// what a press may do to the row in hand, as the page offers it now: the page says it on the card and in the prompts, the hand takes it
enum MpDo : int
{
    kMpNothing = 0,
    kMpInvite,
    kMpAccept,
    kMpDecline,
    kMpLeave,
    kMpTrade,
    kMpType, // the chat's line opened
    kMpSend, // ... sent
    kMpDrop, // ... closed unsent
    kMpNext, // ... to the next one
    kMpPick  // ... to the one in hand
};
constexpr int kMpColumns = 4; // PLAYER, GROUP, RANK, SYSTEM (core\game\mpgroup.h Column)
// ---- (CHAT and GROUP end)
// the INVENTORY page's beside its rows (`goods[kYours]`, the class `filters` shows): the own ship's name, its class in its dealer's word and
// its figures, what may be done with the row in hand
struct HoldPage
{
    bool docked = false;
    std::wstring ship, kind;
    std::vector<h2::WinStat> figures;
    int id = 0;                       // the thing A or Y would act on (its id in the player's list), 0 none
    bool mounts = false, off = false; // A mounts it (an empty hardpoint: the first thing in the hold it takes); `off`: takes it off
    bool throws = false;              // X lets go of it in space
    bool tags = false, tagged = false; // COMPARE: what is in the hold is set against it; it is the one now
};
// a repair row (dealers::Mend, named): what, how sound it is, its price, whether the hand ticked it
struct MendRow
{
    std::string id;
    std::wstring name;
    float health = 1;
    long long cost = 0;
    bool ticked = true;
    // what its card is read by (h2_dockread.h ReadMendCard): an item's archetype, its picture, whether it is mounted; the hull's and a
    // hull part's hit points when whole (the hull and its parts have no picture of the game's)
    uint32_t arch = 0;
    int pic = 0;
    bool mounted = false, hull = false;
    float whole = 0;
};
// a person in a room (the bar's): the game's own name card's words, its pick box, whether the game's one hover is on it
struct Person
{
    std::string id;          // the room character (its object, as the host's list has it)
    std::wstring name, faction, role;
    int attitude = -2;       // the player's standing with its faction: -1 hostile, 0 neutral, 1 friendly, -2 not known
    h2::WinPoint box;        // its pick box on the screen, px (the game keeps it: baseinfo::CharacterScreenRect)
    bool hovered = false;    // exe::HoveredHotspot's owner
    bool player = false;     // the player's own character (baseinfo::CharacterIsPlayer; a story person may have no faction either)
    std::wstring offer;      // what a talk brings, as the game's cursor for the person names it (its hover-enter sets it: docs\game\bases.md 61-66), "" no word of the game's
    int icon = 0;            // that cursor's own picture (h2_pics.h Cursor), 0 none: nothing to offer
    std::string house;       // the look of its faction (the player's: of the ship he flies), by the HUD's one rule (h2_game.h HouseOf); "" the base
};
enum Side : int
{
    kTheirs = 0, // what the dealer sells
    kYours,      // what the player has: the ship's hardpoints and the hold
};
// what a page's buttons do (h2_dockinput.cpp kInputRows: each one's pad button and key; h2_dockhand.h: what a press does)
enum Input : int
{
    kInYours = 0, // to your side
    kInTheirs,    // to the dealer's
    kInFilter,
    kInTrade, // A asks where a thing goes: ADD TO CART at the dealer, MOVE on your side (the maintainer, 17 Dec 2026, OW 2025)
    kInClose,
    kInTake,  // X takes a thing away: SELL your own, REMOVE what is in the cart; the pop-up's LEAVE WITHOUT
    kInMore,  // (held: on to as many as may go)
    kInLess,
    kInFilterBack,
    kInUp, // a row
    kInDown,
    kInTextUp, // the card's text
    kInTextDown,
    kInGo, // the basket's one press: the pop-up that confirms it
    kInWhole, // the folded card whole, and folded again; a story's picture; the trader's BEST PRICES
    kInMainMenu, // a death's MAIN MENU: the pad's R3 as kInWhole, its key a letter of its own (read there alone: h2_dockinput.cpp Listens)
    kInputs
};
// ---- CHAT and GROUP
struct MpAct
{
    const char* id;
    Input in;
    int what;         // MpDo
    Word word;
    bool verb = false; // the card's large word too
};
struct MpPage
{
    std::vector<MpAct> acts;
    int by = 1;      // the players' column they stand by (mpgroup.h Column), and whether its least is first
    bool up = false;
    int players = 0;      // (CHAT's: how many its table has beside the channels)
    bool typing = false;  // ... the line is open: its keys are the game's, the page has none
    h2::Binding toKey;    // ... the key that steps whom it goes to (chatline.cpp: the game's Up and Down are a plugin's on HD Edition)
    bool board = false;   // ... and the pad's on-screen keyboard with it, which says its own prompts
};
// ---- (CHAT and GROUP end)
// what a page takes of the kit, in data (one table: a new page is a row here, never a test of its own at each site, OW 2139):
// whether its tabs carry the room's actions (nnstrip::Words group 2: a dealer's page is itself one of its room's actions, so its
// tabs stay the rooms' and the Neural Net's, as approved), the inputs it takes (0: all of them; the rest stays the game's, B
// and the Neural Net's keys too) and the pad's buttons it takes (0: all but View and Start); the game's window it stands in for,
// at that window's door (core\host\uihooks.cpp kDoorRows, the host's one table: `door` its row, hostcalls::kDoor*, -1 none: a
// page the room opens, the bar's), the opener's kind it takes (the door's own number: a dealer's kind, a NavBar button's type, a
// Neural Net window's command, 0x63-0x6A), and whether the door asked again while the page
// stands closes it (the NavBar's button pressed again closes its window; a dealer's opener returns at once while one stands), and
// its title: the game's window's own string (a Word read from the install; kWords: the room's name, the dealers' and the bar's)
enum : int
{
    kAtNoDoor = -1,
    kAtDealer = 0,     // hostcalls::kDoorDealer (exe::OpenDealer: 1 trader, 3 equipment)
    kAtNavService = 1, // hostcalls::kDoorNavService (exe::NavBarOpenService: the button's type)
    kAtNNPanel = 2,    // hostcalls::kDoorNNPanel (exe::NNOpenPanel: the window's command, 0x65 STATUS, 0x67 LOG)
};
// A page's panes and their places, each sized by what it holds (OW 2153; h2_window.h WinPaneBy, the sizing rule): {kind, which list or
// card, column, by, characters, lines, its fewest, feet, verb, a second arrangement, characters where the width is free, facts, amount,
// picture}. A list's lines are the page's own count (Facts::listed, PanesOf). What stands behind the numbers: the install's own words and
// the trader's and dealers' goods, counted 19 Dec 2026 (the longest name of a thing on sale, and of a faction: 28 letters)
using h2::kPaneActs;
using h2::kPaneCard;
using h2::kPaneList;
constexpr int kListFewest = 5; // (a list's rows where the screen is short)
constexpr float kNameChars = 36; // (a row of things or of factions: its longest name, and the price, the count or the meter beside it)
constexpr float kReadChars = 60; // (a card's words: a line the eye comes back from)
// (the thing in hand between the two sides: a gun's eight numbers, seven lines of its words - its name, a gap, the median's 281 letters;
// they go on by a scroll -, the purse's line, its verb, how many. Wider where the width is free: the ship behind is seen between the lists)
constexpr int kThingFacts = 8, kThingLines = 7;
// (a narrow screen: the card gives width before the lists do, as far as ADD TO CART stands beside a price)
constexpr float kThingLeast = 55;
// (BEST PRICES and a gun's places stand in either list's place: the pictures, the foot and the cart line counted in both)
inline constexpr h2::WinPane kDealerPanes[] = {{kPaneList, 0, 0, h2::kByRows, kNameChars, 1, kListFewest, 2, false, {}, 0, 0, false, 1, 0, 0, false, false, 0, -1, false, kNameChars},
                                               {kPaneCard, 0, 1, h2::kByText, kReadChars, kThingLines, 1, 1, true, {}, 75, kThingFacts, true, 0, 0, 0, false, false, 0, -1, false, kThingLeast},
                                               {kPaneList, 1, 2, h2::kByRows, kNameChars, 1, kListFewest, 2, false, {}, 0, 0, false, 1, 0, 0, false, false, 0, -1, false, kNameChars}};
// (the people as small cards side by side along the foot, the one in hand grown to a full card: the maintainer, 19 Dec 2026, "Form 1")
inline constexpr h2::WinPane kBarPanes[] = {{h2::kPaneRow, 0}};
// (what is damaged; the card of the one in hand, as the dealer's without a verb: the list's cart line has it)
inline constexpr h2::WinPane kRepairPanes[] = {{kPaneList, 0, 0, h2::kByRows, kNameChars, 1, kListFewest},
                                               {kPaneCard, 0, 1, h2::kByText, kReadChars, kThingLines, 1, 0, false, {}, 0, kThingFacts}};
// (reputation, the faction's card, the stats: 45 of 48 cards stand in 12 lines, the stats are 12 lines and two gaps)
constexpr int kStatLines = 14;
inline constexpr h2::WinPane kStatusPanes[] = {{kPaneList, 0, 0, h2::kByRows, kNameChars, 1, kListFewest},
                                               {kPaneCard, 0, 1, h2::kByText, kReadChars, 12, 5, 1},
                                               {kPaneCard, 1, 2, h2::kByFacts, 50, kStatLines}};
// (the entries, as many rows as the larger tab has; the entry's words at a reading measure, five lines clear of the place and the press
// its card may have at its foot, seven without - of the game's 198 steps all but the 14 long briefings stand whole; under it where the
// player is, its last places first to go on a low screen, one at least; in the force mode its buttons as plates in that one's place.
// Where the screen holds three columns: the place card beside the entry, which then has fourteen lines clear of its foot, eight at least,
// and 58 characters of a line, 66 where the width is free. 36 characters hold most places' names beside how far they are - the longest of
// the game's 303 has 30 letters -, 50 where the width is free; their kinds where all that stand have room for them)
constexpr int kObjectiveLines = 3; // (the longest step of the game's missions, 62 letters, stands whole on them in the narrow card)
constexpr int kWhereFewest = 6;    // (NEAR YOU, a place whose name takes two lines, and one for the card's own name's second; the lines after them
                                      // go from the end - the ship, then the objective, left out whole - before a place does, OW 2592)
constexpr int kNearMost = 8;       // (the places it is handed and may ask lines for: four stand at 1920x1080 and 1280x1024, Small and Normal)
inline constexpr h2::WinPane kLogPanes[] = {{kPaneList, 0, 0, h2::kByRows, 52, 1, kListFewest},
                                            {kPaneCard, 0, 1, h2::kByText, 66, 5, 2, 1, true, {1, 58, 66, 14, 8}},
                                            {kPaneCard, 1, 1, h2::kByFacts, 50, 2, kWhereFewest, kObjectiveLines - 1, false, {2, 36, 50, 0, kWhereFewest}},
                                            {kPaneActs, 0, 1}};
// (the JOB BOARD's and the NEWS's, one for both: the one is the other's tab, and no tab moves a panel. An offer's giver and place beside
// its reward - of the install's 174 the longest is "Orbital Spa and Cruise Lines, Edinburgh System", 47 small letters -, a story's headline
// whole: the median is 29 letters, the longest 40; the row's card at a reading measure: a picture across its top
// as the game's are, 4:3, then five lines of an offer, 236 to 400 letters; a story's 500 have the room its picture's strip and ACCEPT leave)
inline constexpr h2::WinPane kNoticePanes[] = {{kPaneList, 0, 0, h2::kByRows, 46, 1, kListFewest},
                                               {kPaneCard, 0, 1, h2::kByText, 66, 5, 2, 1, true, {}, 0, 0, false, 480}};
// (the ship dealer's: the window's three places for a ship on sale - it never has more - and under them the purchase, its five lines and its
// verb; in the middle the ship's own room, a panel with its name and class in the head, 0.44 of the screen's width and 0.50 of its height, and
// its words under it, four lines at least, the rest by a scroll; its nine numbers, the same nine for every ship, none of which gives way. On a
// narrow or low screen each column is narrower, the ship's room most - the ship itself stands in its middle, about as wide as high -, and its
// height goes last, to 0.40. A screen that does not hold the three columns even so has two: the words under the purchase, the numbers under the ship)
constexpr float kShipListChars = kNameChars, kShipListLeast = 26, kShipNumbersLeast = 28, kShipRoomLeast = 0.22f;
constexpr int kShipNumberChars = 40, kShipOffers = 3, kShipDealLines = 5, kShipNumbers = 9, kShipWordLines = 6;
inline constexpr h2::WinPane kShipPanes[] = {{kPaneList, 0, 0, h2::kByRows, kShipListChars, kShipOffers, kShipOffers, 0, false, {}, 0, 0, false, 1, 0, 0, false, false, 0, -1, false, kShipListLeast},
                                             {kPaneCard, 1, 0, h2::kByFacts, kShipListChars, kShipDealLines, kShipDealLines, 0, true, {}, 0, 0, false, 0, 0, 0, false, false, 0, -1, false, kShipListLeast, 0, false, true},
                                             {h2::kPaneFree, 0, 1, h2::kByRows, 0, 0, 0, 0, false, {-1, 0, 0, 0, 0, 0.44f, 0.50f}, 0, 0, false, 0, 0.58f, 0.40f, true, false, 0.40f, -1, false, 0, kShipRoomLeast, true},
                                             {kPaneCard, 0, 0, h2::kByText, kShipListChars, kShipWordLines, 4, 0, false, {1}},
                                             {kPaneCard, 2, 1, h2::kByFacts, kShipNumberChars, kShipNumbers, kShipNumbers, 0, false, {2}, 0, 0, false, 0, 0, 0, false, false, 0, -1, false, kShipNumbersLeast}};
// (INFO in space: who flies here, the places found with the zone's or the target's words under them, the ships near; each as wide as its
// longest row's words. Docked: the base's card over the ships on sale, who keeps an office here, the market over the equipment; the market
// and the equipment a column each where the screen holds four)
constexpr float kInfoChars = 50, kMarketChars = 42;
inline constexpr h2::WinPane kInfoPanes[] = {{kPaneList, kInfoFactions, 0, h2::kByRows, kInfoChars, 1, kListFewest},
                                             {kPaneList, kInfoPlaces, 1, h2::kByRows, kInfoChars, 1, kListFewest},
                                             {kPaneCard, 0, 1, h2::kByText, kInfoChars, 5, 2, 1},
                                             {kPaneList, kInfoNear, 2, h2::kByRows, 58, 1, kListFewest}};
inline constexpr h2::WinPane kInfoDockPanes[] = {{kPaneCard, 0, 0, h2::kByText, 40, 5, 2, 1, false, {}, 0, 2},
                                                 {kPaneList, kInfoFactions, 1, h2::kByRows, kInfoChars, 1, kListFewest},
                                                 {kPaneList, kInfoPlaces, 0, h2::kByRows, 34, 1, 3, 0, false, {2, kMarketChars}},
                                                 {kPaneList, kInfoNear, 2, h2::kByRows, kMarketChars, 1, kListFewest},
                                                 {kPaneList, kInfoGear, 2, h2::kByRows, 30, 1, kListFewest, 0, false, {3}}};
// (INVENTORY: what is held, as high as the screen lets it stand, so neither the class nor a thing let go moves it; the card of the one in
// hand; the own ship's room, whose picture gives way first but never under kHoldShipLeast of the screen's height; its twelve figures under it.
// A screen that holds three columns: the ship and its figures in the middle, the card at the right)
constexpr int kHoldLines = 96, kHoldFigures = 12, kHoldFiguresFewest = 4;
constexpr float kHoldChars = 51,kHoldShipLeast = 0.06f; // (a gun's three figures beside MOUNTED)
inline constexpr h2::WinPane kHoldPanes[] = {{kPaneList, 0, 0, h2::kByRows, kHoldChars, kHoldLines, kListFewest, 0, false, {}, 0, 0, false, 1},
                                             {kPaneCard, 0, 1, h2::kByText, 46, 5, 2, 1, true, {2, 46, 60, 18, 6}},
                                             {h2::kPaneFree, 1, 1, h2::kByRows, 0, 0, 0, 0, false, {1, 0, 0, 0, 0, 0.25f, 0.13f}, 0, 0, false, 0, 0.40f, 0.18f, true, true, kHoldShipLeast},
                                             {kPaneCard, 1, 1, h2::kByFacts, 40, kHoldFigures, kHoldFiguresFewest, 0, false, {1, 40, 0, kHoldFigures, kHoldFigures}}};
// (the MAP at its left edge: what the mission asks, then the places, the bases or the route - that list as wide as its table, which the known
// bases' needs -; at its right edge the layers, whose rows are the game's buttons. The map between them is the game's)
constexpr float kMapChars = 44;
constexpr float kMapObjective = 36; // (characters of a mission's step that stand on one line whatever the face)
inline constexpr h2::WinPane kMapPanes[] = {{kPaneCard, 0, 0, h2::kByText, kMapChars, 2, 2},
                                            {kPaneList, 0, 0, h2::kByRows, kMapChars, 1, kListFewest},
                                            {kPaneActs, 0, 0}};
inline constexpr h2::WinPane kMapLayerPanes[] = {{kPaneList, 0, 0, h2::kByRows, 22, 1, kListFewest}};
inline constexpr h2::WinPane kMapInfoPanes[] = {{kPaneCard, 0, 0, h2::kByText, kReadChars, 12, 4}};
// ---- CHAT and GROUP
// (GROUP: the player's group over what waits for his answer; the one in hand, what is known of him; everyone on the server. A name has 23
// letters at the most, a system's of the install's 16)
inline constexpr h2::WinPane kGroupPanes[] = {{kPaneList, kGroupMembers, 0, h2::kByRows, 46, 1, 3},
                                              {kPaneList, kGroupRequests, 0, h2::kByRows, 46, 1, 1},
                                              {kPaneCard, 0, 1, h2::kByFacts, 38, 6, 3, 1, true},
                                              {kPaneList, kGroupPlayers, 2, h2::kByRows, 56, 1, kListFewest}};
// (CHAT: the log at a reading measure, as high as the screen lets it stand, over the line typed in; beside them who it goes to)
constexpr int kChatLines = 40;
inline constexpr h2::WinPane kChatPanes[] = {{kPaneCard, 0, 0, h2::kByText, 76, kChatLines, 5}, {kPaneList, kChatLine, 0, h2::kByRows, 76, 1, 1}, {kPaneList, kChatPlayers, 1, h2::kByRows, 60, 1, kListFewest}};
// ---- (CHAT and GROUP end)
// (a notice in the middle, not a page; its CLOSE a plate under it)
inline constexpr h2::WinPane kFaultPanes[] = {{kPaneCard, 0, 0, h2::kByText, kReadChars, 4, 2}, {kPaneActs, 0, 0}};
struct PageSpec
{
    bool roomActs = false;
    uint32_t inputs = 0;
    unsigned pad = 0;
    int door = kAtNoDoor;
    int kind = -1;
    bool againCloses = false;
    int title = kWords;
    const h2::WinPane* panes = nullptr; // (its panes' places: one of the tables above)
    size_t paneCount = 0;
    int over = 0; // the Neural Net window of the game's it stands over, its command: it comes and goes with that window (0: none, its door's)
};
// `w`'s panes from a table: those naming a list, card or acts it has (a pane of what it lacks is left out: the log's buttons out of the
// force mode)
inline void PanesFrom(const h2::WinPane* panes, size_t n, h2::Window& w)
{
    w.panes.clear();
    for (size_t i = 0; i < n; ++i)
    {
        const h2::WinPane& q = panes[i];
        const size_t has = q.kind == kPaneList || q.kind == h2::kPaneRow ? w.lists.size() : q.kind == kPaneCard || (q.kind == h2::kPaneFree && q.ground) ? w.cards.size() : q.kind != h2::kPaneFree && w.acts.empty() ? 0 : 1;
        if (q.at >= 0 && static_cast<size_t>(q.at) < has)
            w.panes.push_back(q);
    }
}
inline const PageSpec& Spec(int page)
{
    constexpr auto bit = [](int i) { return 1u << static_cast<unsigned>(i); };
    constexpr auto n = [](const auto& t) { return sizeof t / sizeof t[0]; };
    // (CHAT's and GROUP's: every input but R3 / I, which stays the game's own key to invite the target)
    static constexpr uint32_t kMpInputs = (1u << kInputs) - 1 - (1u << kInWhole);
    // (one row a page, in Page's order. The bar's: its walk, A, the rooms' shoulders and its actions' own (RoomActs); XINPUT's D-pad's four sides, A, LB, RB, Y, X, R3 bits)
    static const PageSpec specs[] = {
        {},                                     // kNoPage
        {false, 0, 0, kAtDealer, 1, false, kWords, kDealerPanes, n(kDealerPanes)}, // kMarket: the commodity trader's window
        {false, 0, 0, kAtDealer, 3, false, kWords, kDealerPanes, n(kDealerPanes)}, // kEquipment: the equipment dealer's
        {true, bit(kInUp) | bit(kInDown) | bit(kInYours) | bit(kInTheirs) | bit(kInTrade) | bit(kInFilter) | bit(kInFilterBack) | bit(kInGo) | bit(kInTake) | bit(kInWhole),
         0x0001u | 0x0002u | 0x0004u | 0x0008u | 0x1000u | 0x0100u | 0x0200u | 0x8000u | 0x4000u | 0x0080u, kAtNoDoor, -1, false, kWords,
         kBarPanes, n(kBarPanes)},                                                                    // kBar
        {false, 0, 0, kAtNavService, 0xC, true, kWTitleRepair, kRepairPanes, n(kRepairPanes)}, // kRepair: the NavBar's repair service (its button's type 0xC)
        {false, 0, 0, kAtNNPanel, 0x65, true, kWTitleStatus, kStatusPanes, n(kStatusPanes)},   // kStatus: the Neural Net's STATUS button (its command 0x65)
        {false, 0, 0, kAtNNPanel, 0x67, true, kWTitleLog, kLogPanes, n(kLogPanes)},            // kLog: the Neural Net's LOG button (its command 0x67; on a server its title kWTitleLogMp)
        {false, 0, 0, kAtNavService, 3, true, kWTitleJobs, kNoticePanes, n(kNoticePanes)},     // kJobBoard: the NavBar's job board service (its button's type 3)
        {false, 0, 0, kAtNavService, 2, true, kWTitleNews, kNoticePanes, n(kNoticePanes)},     // kNewsPage: the NavBar's news service (type 2)
        {false, 0, 0, kAtNoDoor, -1, false, kWords, kShipPanes, n(kShipPanes)},                // kShips: with the game's window, not in its place (h2_dockships.cpp)
        {false, 0, 0, kAtNNPanel, 0x6A, true, kWTitleInfo, kInfoPanes, n(kInfoPanes)},         // kInfo: the Neural Net's INFO button (its command 0x6A; docked kInfoDockPanes)
        {false, 0, 0, kAtNNPanel, 0x66, true, kWTitleInventory, kHoldPanes, n(kHoldPanes)},    // kInventory: the Neural Net's INVENTORY button (its command 0x66)
        // kMap: with the game's nav map (its command 0x63), not in its place; its close key stays the game's (a briefing's CONTINUE, h2_dockmap.cpp)
        {false, ~bit(kInClose), 0, kAtNoDoor, -1, false, kWTitleMap, kMapPanes, n(kMapPanes), 0x63},
        // ---- CHAT and GROUP
        {false, kMpInputs, 0, kAtNNPanel, 0x69, true, kWTitleGroup, kGroupPanes, n(kGroupPanes)}, // kGroup: the Neural Net's GROUP button (its command 0x69)
        {false, kMpInputs, 0, kAtNNPanel, 0x68, true, kWTitleChat, kChatPanes, n(kChatPanes)},    // kChat: the Neural Net's CHAT button (its command 0x68)
        // ---- (CHAT and GROUP end)
    };
    static_assert(sizeof specs / sizeof specs[0] == kPages, "h2dock::Spec: one row a page");
    return page > kNoPage && page < kPages ? specs[page] : specs[kNoPage];
}
// the page is a window of the Neural Net (its row's door says so, or the window it stands over), so LB / RB step to the next window from
// it, not to the next room; WindowOf: that window's command, 0 none
inline int WindowOf(int page) { return Spec(page).door == kAtNNPanel ? Spec(page).kind : Spec(page).over; }
inline bool StepsWindows(int page) { return WindowOf(page) != 0; }
// the strip's group the shoulders step on the page (WinTab::group): 1 the Neural Net's windows, 0 the rooms on a room's own page, -1 none (a
// room's submenu: B closes it first; the maintainer, OW 2251). The shoulders' step (h2_dockhand.h BarStepTo) and their signs round it read it
inline int StepGroup(int page) { return StepsWindows(page) ? 1 : Spec(page).roomActs ? 0 : -1; }
// a page of several lists, one of them in hand (Facts::info)
inline bool OfLists(int page) { return page == kInfo || page == kGroup || page == kChat; }
// a page's title: the game's window's own words, else the room's name
inline std::wstring TitleOf(const Words& w, int page, const std::wstring& room)
{
    const int t = Spec(page).title;
    return t >= 0 && t < kWords ? w[static_cast<Word>(t)] : room;
}
// the page standing in for the game's window at a door, of an opener's kind (kNoPage: none, the game's own window)
inline int PageAtDoor(int door, int kind)
{
    for (int p = kNoPage + 1; p < kPages; ++p)
        if (Spec(p).door == door && door != kAtNoDoor && Spec(p).kind == kind)
            return p;
    return kNoPage;
}
// the pop-up up (h2_dockhand.h Hand::pop)
enum Pop : int
{
    kPopNone = 0,
    kPopAsk,   // the basket's: CONFIRM, CANCEL
    kPopLeave  // leaving with picks (his "Ask once", 11 Dec 02:43): CONFIRM, LEAVE WITHOUT, CANCEL
};
// what the card's large word does (a click on it; BasketCard says which)
enum Verb : int
{
    kVerbNone = 0,
    kVerbAdd,    // A
    kVerbSell,   // X
    kVerbRemove, // X
    kVerbConfirm // A, choosing a place
};
// a thing on sale, held, mounted, or a hardpoint with nothing on it
struct Good
{
    std::string id;
    int pic = 0;             // its picture (h2_pics.h Item); 0 none
    std::wstring name;       // "" : an empty hardpoint
    std::wstring cls;        // its class in a row's words ("CLASS 1"); an empty hardpoint's ("GUN/MISSILE CLASS 3")
    long long price = -1;    // one, here: what it costs, or (yours) brings; -1 not known, or not traded here
    int count = 1;           // how many the row stands for (yours)
    bool mounted = false;
    h2::WinText verdict;     // the price's: to buy (theirs), to sell (yours)
    std::wstring figures;    // (INVENTORY's) what a gun does, in its row: its damage a second and its range
    std::wstring why;        // it may not be had: the reason's words
    std::string hp;          // the hardpoint it stands on (yours, mounted), or an empty one's
    int filter = -1;         // the dealer's class it stands under (the equipment dealer's filter), -1 none
    float health = 1;        // how sound it is (the player's own), 0 to 1
    // a row of YOUR SHIP as the cart leaves it (CartRows)
    std::string key;         // a purchase's row: the dealer's good it is (KeyOf); "" the player's own
    int pick = -1;           // the cart's pick whose place was chosen: the purchase, or the player's thing it moves
    bool down = false;       // the player's, coming down for another thing that takes its hardpoint
};
// the pad's cursor on the page that stands (views.h pageCursor; the setting pad_cursor's say is the controller's): none to be had (keys and
// mouse, switched off, a place being chosen), hidden until the stick moves, or shown - then A is its click
enum CursorAt : int
{
    kCursorNone = 0,
    kCursorHidden,
    kCursorShown
};
struct Facts
{
    int page = kNoPage;
    std::shared_ptr<const Words> words;      // the page's own (h2_dockwords.h)
    h2::Binding keys[kInputs];               // what each input stands on now, as the player has it
    bool textMore = false;                   // the page's card's words run past it (the last frame drew its bar: ScrollAct)
    std::wstring place, room;                // "Planet Manhattan", "EQUIPMENT DEALER"
    // the most rows its lists may show, whatever the filter, the tab or the side: what they are sized by (the sizing rule's 3), counted once
    // when the page's rows are first known (Listed), so nothing done on the page moves a panel
    int listed = 0;
    int used = -1, cap = -1;                // the hold
    std::vector<h2::WinTab> rooms;           // the base's rooms and the Neural Net's windows
    std::vector<uint32_t> does;              // ... what each one's press does, of the room's actions (room::Hotspot::type); 0 the others
    int act = -1;                            // the room's action in the pad's hand, its index in `rooms`; -1: the hand is on the people
    std::vector<h2::WinTab> filters;         // the equipment dealer's classes; the JOB BOARD and the NEWS where the room has both
    std::vector<Good> goods[2];              // by Side. The market's: what it sells; what is held (a good of both is in both)
    int side = kTheirs, row = 0, rest = 0;   // the row in hand; the one the other side keeps
    float scroll[2] = {-1, -1};              // by Side: the row at the top of a list moved by the wheel, under 0: it follows the hand
    // the trader's BEST PRICES (the hand's press, h2_dockhand.h Hand::prices): what the good in hand brings and costs at every base the player
    // knows, the highest first, in the place of the list the hand is not on; whether it can be asked here at all (`priced`)
    // (a good in hand, and the rule's parts found); whether the bases were read (not read is not "none known")
    bool priced = false, prices = false, quotesRead = true;
    std::vector<screens::Quote> quotes;
    float quoteVolume = -1; // ... the room one takes in the hold, -1 not read
    float quotesMs = 0; // ... what the last read cost, and how many there were this visit (the status: once a good is picked, never a frame)
    int quoteReads = 0;
    std::pair<std::wstring, std::wstring> quoteHere; // ... the docked base's and its system's names, as its row says them
    float priceTop = 0;                      // ... the row at its top; `priceRows` as many as the last frame showed
    int priceRows = 0;
    std::vector<h2::WinStat> fire;           // the mounted guns together: their damage to hull and shield and what they draw, a second; none without one
    h2::WinCard card;                        // the row in hand's: filled by the reader (the compare, the words)
    std::vector<std::string> against;        // the player's rows its changes are against (Good::id): each mounted one of that kind
    int most = 0;                            // how many of it the basket may hold, the rest as it is (0: none, the card says why); a
                                             // thing that goes on a hardpoint: whether one more may (1 / 0)
    int verb = kVerbNone;                    // what its card's large word does
    long long pending = 0;                   // what the basket does to the credits (0 nothing)
    // the basket (h2_dockbasket.h): what may be picked, every class on both sides as the game says it (h2_dockread.cpp
    // ReadBasket), and each one's row as a list says it (`named`, in the same order: the pop-up lists a pick a filter hides)
    std::vector<Item> items;
    std::vector<Good> named;
    Ship ship;
    Basket basket;                           // the hand's (h2_dockhand.h Hand::basket)
    Plan plan;                               // Weigh(items, ship, basket): the one rule, and what the checkout says of it (Judged)
    Refusal cartNo;                          // ... which is this (fit_direct.h Weigh, with `charged`)
    long long charged = -1;                  // the credits after the basket as its checkout would leave them (fit_direct.h Weigh: a
                                             // launcher's rounds as the game delivers them across the whole cart); under 0 not known
    int pop = kPopNone;                      // the pop-up up (Pop)
    float popScroll = 0;                     // its lists' rows off their top
    std::vector<std::string> fresh;          // the player's rows the last confirm brought (Good::id): NEW until the page closes
    std::vector<Good> own;                   // your side as the game has it now (goods[kYours]: as the cart leaves it, CartRows)
    bool whole = false;                      // the card opened whole (the hand's: h2_dockhand.h Hand::whole)
    bool direct = true;                      // the checkout with named hardpoints can run here (fit_direct.h Ready); false: no mode
    Choosing choose;                         // a place is being chosen (the hand's: h2_dockhand.h Hand::place)
    std::vector<Spot> spots;                 // ... the places (BasketCard)
    std::vector<std::pair<std::string, std::wstring>> names; // the ship's hardpoints by where they stand (h2_dockplace.h PlaceNames)
    std::vector<Person> people;              // the bar's, left to right on the screen as the room's camera shows them
    std::vector<MendRow> mends;              // the repair page's, in the game's window's order (hull, groups, items)
    // the STATUS page's: the factions in the window's order, the stats (each its heading and the number in the window's words, a gap
    // before a group), whether the server's answer came (false: the list says it waits); the faction in hand's card is `card`
    std::vector<Standing> standings;
    std::vector<h2::WinStat> pilot;
    std::vector<bool> pilotGap;
    bool answered = false;
    float band = 0;    // the standing at which a faction turns, either way (attitude.h kBand): the meters' ticks
    // ... its list's order and filter (`filters`, the one that stands lit; h2_dockhand.h FactionStep) and the rows its list shows at once,
    // as last drawn (the D-pad's sides go on by so many)
    bool byName = false;
    int listRows = 0;
    // the LOG page's: the tab (mlogscreen kTabLog 0, kTabMission 1), its entries, the window's word with none at all, a server's
    int logTab = 1;
    std::vector<LogLine> log;
    std::wstring logEmpty;
    bool server = false;
    // ... where the player is, as the game's page said it on both tabs: the live step's words (the game's own when there is none), the base
    // or the zone and its system, the ship, the places near in space, nearest first, kNearMost of them at most (`nearCount`: all there are);
    // and what that card is sized by, counted once at the open (`places`: those in hand then, under 0 not yet)
    std::wstring objective, herePlace, hereSystem, shipName;
    bool hereDocked = false;
    std::vector<NearPlace> nearby;
    int nearCount = 0;
    int places = -1;
    int textFirst = 0; // the entry's words' first line (its card scrolled)
    // ... the live objective's facts, said on the card of the entry it is (OW 2249): where it is ("" the game gives no place), the time left
    // ("" none counts), whether the map may be asked for it now
    std::wstring goalPlace, goalTime;
    bool goalMap = false;
    bool paused = false; // a Neural Net page in flight stops the world (PAUSED on its place card)
    bool live = false;   // ... the world runs on under it: a server's, the autopilot's, nn_pause off (LIVE there, OW 2247)
    bool logDeath = false; // the log in its force mode (a death, a failed mission): the window's load buttons, no CLOSE
    int fault = 0;         // not 0: the page met a fault (its word: kWFaultOpen, kWFaultPress, kWFaultRead) and shows only that line
    // the JOB BOARD's and the NEWS's: the rows (the row in hand `row`, its words scrolled `textFirst`), the empty list's words (the
    // board's reason, the game's), the server's answer to ACCEPT (a refusal's head and reason; `sending` while awaited)
    std::vector<Notice> notices;
    std::wstring noticeEmpty;
    std::wstring refusal;
    bool refused = false, sending = false;
    std::wstring ticker; // the NEWS's ticker as the window builds it (boardscreen::Ticker), "" none
    std::wstring lacks;   // the JOB BOARD's / NEWS's parts the game's data did not give ("" none): they stand empty, named on the page
    bool notSent = false; // the refusal card is the page's own: its ACCEPT was not sent (`refusal`: why)
    int tickerFirst = -1; // its first letter shown while it crawls (one line, wrapping round as the window's); -1: no ticker
    // the NEWS card's picture stands as a strip that opens to the whole picture (h2_window.h WinCard::picStrip; the maintainer's form 1, 19 Dec
    // 2026, OW 2268): one stood in the last frame, so there is something to open. `textFirst` -1: open by a press
    bool picOpens = false;
    bool picPointed = false; // the pointer is on it, which holds it open: no press to say meanwhile
    ShipSale sale;            // the ship dealer's (its ship in hand: `row`, its words' first line: `textFirst`)
    InfoPage info;            // the INFO page's (the row in hand of its list in hand: `row`; its card's words' first line: `textFirst`)
    HoldPage hold;            // the INVENTORY page's
    MapPage map;              // the MAP's (the row in hand of its left list: `row`)
    MpPage mp;                // CHAT's and GROUP's beside their lists (`info`)
    int cursor = kCursorNone; // the pad's cursor here (CursorAt)
    h2::Binding cursorKey;    // ... the stick that moves it
    h2::Binding viewKey;      // the pad's View, which opens the map from a room's page (padbases.cpp DockedView); none: keys and mouse
    bool clickDoes = false;   // ... a click where it points does something (ClickDoes, or a person of the bar's under it)
};
// The room's actions, each a tab (group 2: nnstrip::Words, every hotspot the game shows in the room that leads to no other room). The launch is on Y and
// the repair on X in every room, by what the game's own button does (room::Hotspot::type; the maintainer, 21 Dec 2026: "Carry it over"), and nothing else
// ever is: a button that launches here never does something else there. The others take the buttons left, in the game's order; past those
// the pad's hand goes up to them (BarStep)
struct RoomAct
{
    int tab = -1; // its index in Facts::rooms
    Input in = kInputs; // ... kInputs: none left
};
constexpr uint32_t kDoesLaunch = 4, kDoesRepair = 12; // (core\game\room.h kLaunch, kRepair)
inline constexpr Input kRoomKeys[] = {kInWhole};
inline std::vector<RoomAct> RoomActs(const Facts& f)
{
    std::vector<RoomAct> out;
    size_t next = 0;
    for (size_t i = 0; i < f.rooms.size(); ++i)
        if (const uint32_t does = i < f.does.size() ? f.does[i] : 0; f.rooms[i].group == 2)
            out.push_back({static_cast<int>(i), does == kDoesLaunch ? kInGo : does == kDoesRepair ? kInTake : next < std::size(kRoomKeys) ? kRoomKeys[next++] : kInputs});
    return out;
}
// ... those with no button of their own, which the hand walks
inline std::vector<int> RoomMore(const Facts& f)
{
    std::vector<int> out;
    for (const RoomAct& a : RoomActs(f))
        if (a.in == kInputs)
            out.push_back(a.tab);
    return out;
}
// (the page's rows are known: the first answer stands - Facts::listed)
inline void Listed(Facts& f, size_t rows) { f.listed = f.listed ? f.listed : std::max(1, static_cast<int>(rows)); }
// (the page's own row's panes: every page's Describe names its lists, cards and acts, and takes their places from here)
inline void PanesOf(const Facts& f, int page, h2::Window& w)
{
    PanesFrom(Spec(page).panes, Spec(page).paneCount, w);
    for (h2::WinPane& q : w.panes)
        q.lines = q.kind == kPaneList ? std::max(1, f.listed) : q.lines;
}
// The log's force mode: its buttons as the window builds them (NeuroNetStoryStar::Create 0x4BB810; single player, as it shows them
// left to right: LOAD AUTOSAVE, MAIN MENU, LOAD GAME - bench world SaveC702 after a self-destruct; a server's RESPAWN, NEW PLAYER,
// NEW SERVER, MAIN MENU, untried), each with the key that presses it on the page and the window's button it runs (mlogscreen::DeathKey)
struct DeathAct
{
    const char* id;
    Input in;
    Word word;
    int button;
    bool server;
};
constexpr DeathAct kDeathActs[] = {
    // (MAIN MENU never on Y / Space: Space is a flight key a dying player may still be pressing - the gate review of 18 Dec 2026)
    {"autosave", kInTrade, kWDeathAutosave, 0, false},  {"mainmenu", kInMainMenu, kWDeathMainMenu, 2, false}, {"loadgame", kInTake, kWDeathLoadGame, 1, false},
    {"respawn", kInTrade, kWDeathRespawn, 3, true},     {"newplayer", kInTake, kWDeathNewPlayer, 4, true},  {"newserver", kInGo, kWDeathNewServer, 5, true},
    {"mainmenu", kInMainMenu, kWDeathMainMenu, 2, true},
};
// the ticked rows' total
inline long long MendTotal(const Facts& f)
{
    long long t = 0;
    for (const MendRow& m : f.mends)
        t += m.ticked ? m.cost : 0;
    return t;
}
// whether REPAIR may be asked now: something ticked, the credits for it, and no REPAIR still waiting for the server's answer
inline bool MayRepair(const Facts& f)
{
    const long long t = MendTotal(f);
    return t > 0 && t <= f.ship.credits && !f.sending;
}
} // namespace h2dock
