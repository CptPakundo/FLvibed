// What HUD 2's docked pages show (plan_050 unit 13), read from the game: the rows, the prices and the refusals from
// core\game\dealers.h, the compare from compare_screen.h, the names and words the game's own. Reads only, each part when what
// it says may have changed (h2_dockdealer.cpp Refresh): the lists, the row in hand's card, the tabs.
#pragma once
#include "common.h"
#include "h2_dockfill.h"

#include <string>

namespace h2dock
{
const Words& PageWords();
// The facts' words only (no game read: a page that met a fault says it in them)
void ReadWords(Facts& f);
// The page's facts but the hand's and the card: `page`'s lists (the dealer's class `filter`), the place, the credits, the hold
void ReadLists(Facts& f, int page, int filter);
// Every page's own: its words, the base and the room's names (the place card)
void ReadPlace(Facts& f, int page);
// The bar's people (h2_dockfacts.h Person), left to right on the screen of `sw` x `sh` px: the game's own name card's words of each,
// its pick box; `hovered`: exe::HoveredHotspot's owner (null none). One that is off the screen or whose card does not read is left out
void ReadPeople(Facts& f, const void* hovered, int sw, int sh);
// What a talk brings, in the game's own word for it (the offer dialog's title, the install's language), by the cursor name the
// game's hover-enter set (talk_mission, talk_bribe, talk_rumor, talk_info); "" for a cursor whose talk has no titled dialog
// (story, blowoff, a dealer's, a mod's)
std::wstring OfferWord(const char* cursor);
// The base's rooms and the Neural Net's windows (nnstrip.h Words); true: others than `f` had
bool ReadRooms(Facts& f);
// The ship's hardpoints by where they stand on its model (h2_dockplace.h PlaceNames), read once a ship off the game's thread; true:
// others than `f` had. Until then, or where the model does not read: none, and a hardpoint says its number
bool ReadNames(Facts& f);
// A card of the game's (its infocard `ids`) as a page's words, whole, in the looks its text has (h2_dockfill_info.h Whole); less its first line
// where that is `name` again: the card's head says it
std::vector<h2::WinPara> CardText(u32 ids, const std::wstring& name = std::wstring());
// The row in hand's card as the game says it: its kind, price, compare or trade numbers, text. What the basket makes of it (how
// many may go, ADD TO CART / SELL / REMOVE, why not): h2_dockfill_dealer.h BasketCard, after this
void ReadCard(Facts& f);
// INVENTORY: what the player has of the class `filter` (GoodClass, the commodities too), the own ship's name, class and figures; then the
// row in hand's card and what may be done with it (`tag`: the id of the mounted thing COMPARE was pressed on, 0 none)
void ReadHold(Facts& f, int filter);
void ReadHoldCard(Facts& f, int tag);
// The repair page's card, by the same readers: an item's as at the dealer's, its health first; the hull's (or with no row, nothing damaged)
// the ship's own: its armour when whole, its words; a hull part's, its armour
void ReadMendCard(Facts& f, const MendRow* in);
// One thing by itself, whoever has it (the trade between two players): its kind as a row's second line says it, and its card by the same
// readers as a held one's
std::wstring ThingKind(u32 arch);
h2::WinCard ThingCard(u32 arch, const std::wstring& name, float health);
// What the basket may hold, as the game says it now (h2_dockbasket.h Item, Ship): the dealer's rows of every class (the
// stock and the ship's own limits, the refusals that stand whatever the basket: dealers.h LimitOf; the hardpoint type of what
// the game mounts) and all the player has that this dealer takes (a sale's credit as dealers.h Credit reckons it); each with
// its row's words in `named`
void ReadBasket(Facts& f, int page);
// why the dealer refuses, in its own words (dealers.h May::reason or a text of the game's; `arch` for a level or a standing)
std::wstring WhyNot(int reason, int ids, u32 arch);
} // namespace h2dock
