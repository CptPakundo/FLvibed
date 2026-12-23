// modules\hud\src\pages\menus\caught_fill.h (pure): any window's own controls sorted into title, tabs, rows, card, words and acts. Moving in one presses
// nothing; one that nothing leads out of, or with a press we cannot give, is refused (it stays as its maker drew it); one that shows a part we cannot
// say, or none at all, still stands with its way out. And core\ui\wayout.h: which button that is.
#include "test.h"

#include "../../core/ui/wayout.h"
#include "../../modules/hud/src/pages/menus/caught_fill.h"

using namespace caughtfill;

static Control Make(int cls, unsigned ctl, const char* name, float x, float y, float hw, float hh, const wchar_t* word = L"", bool lit = false)
{
    Control c;
    c.cls = cls, c.ctl = ctl, c.name = name, c.x0 = x - hw, c.x1 = x + hw, c.y0 = y - hh, c.y1 = y + hh, c.word = word, c.lit = lit;
    c.out = wayout::Rank(name), c.called = std::wstring(c.name.begin(), c.name.end());
    return c;
}

void Test_caught_fill()
{
    // the way out: the name's last word, whatever says that it is a button apart; a real Close before a Cancel
    for (const char* close : {"Inventory_Close", "NewsCloseButton", "OfferDialogClose2Button", "BtnCCClose", "BtnClose", "TestModClose", "close", "CLOSE_BTN", "WindowClose1"})
        CHECK(wayout::Rank(close) == 2);
    for (const char* cancel : {"RepairCancelButton", "Cancel", "ShipTraderCancelButton", "cancel_btn"})
        CHECK(wayout::Rank(cancel) == 1);
    for (const char* other : {"CancelOrder", "CancelOrderButton", "NavMapCloseInfocardButton", "CloseHandleText", "Disclose", "BuyButton1", "Button", "", "Closest"})
        CHECK(wayout::Rank(other) == 0);

    // the cargo scan with one thing in the hold (the tree read from the game, 21 Dec 2026): a window of the game's list class
    std::vector<Control> scan = {
        Make(kIconButton, 1, "Inventory_Close", 900, 100, 10, 10),
        Make(kWords, 2, "PlayerTitle", 100, 90, 0, 0, L"SCAN CARGO"),
        Make(kTextButton, 3, "ItemButton1", 150, 200, 35, 33, L"", true),
        Make(kTextButton, 4, "ItemView01", 330, 200, 140, 34),
        Make(kImage, 5, "ItemMesh1", 150, 200, 36, 41),
        Make(kWords, 6, "ItemName01", 340, 188, 0, 0, L"Light Arms"),
        Make(kWords, 7, "ItemQuantity01", 250, 216, 0, 0, L"5"),
        Make(kWords, 8, "CargoMissionText1", 300, 216, 0, 0), // (no word: nothing to say)
        Make(kRich, 9, "InfoCard_Info", 700, 300, 150, 150),
        Make(kWords, 10, "Infocard_Title", 560, 140, 0, 0, L"LIGHT ARMS"),
        Make(kIconButton, 11, "Filter_Weapons", 300, 500, 17, 17, L"WEAPONS"),
        Make(kIconButton, 12, "Filter_Commodity", 340, 500, 17, 17, L"COMMODITIES", true),
    };
    scan[4].picture = "DATA\\a.3db", scan[10].picture = scan[11].picture = "DATA\\b.3db";
    Read r;
    std::string why;
    CHECK(Sort(scan, L"SCANNER", true, r, why));
    CHECK(r.close == 1 && r.rich == 9 && r.scroll == 0 && r.left.empty() && r.acts.empty() && r.lines.empty());
    CHECK(r.title == L"SCAN CARGO" && r.cardName == L"LIGHT ARMS" && r.foot.empty());
    CHECK(r.tabs.size() == 2 && r.tabs[1].on && !r.tabs[0].on);
    CHECK(r.rows.size() == 1 && r.rows[0].ctl == 4 && r.rows[0].on && r.rows[0].name == L"Light Arms");
    CHECK(r.rows[0].cells.size() == 1 && r.rows[0].cells[0] == L"5" && r.rows[0].picture == "DATA\\a.3db" && r.rows[0].share < 0);

    // its description: a list with its tabs, CLOSE, a card once there are words for one
    Page p;
    p.read = r, p.focus = 0, p.below = 4;
    h2::Window w = Describe(p, Keys());
    CHECK(w.lists.size() == 1 && w.lists[0].tabs.size() == 2 && w.lists[0].rows.size() == 1 && w.cards.empty());
    CHECK(w.acts.size() == 1 && w.acts[0].id == "close" && w.acts[0].word == L"CLOSE" && w.lists[0].note.s == L"1-1 OF 5  COMMODITIES" && !w.top);
    p.paras.push_back({{L"Rifles."}});
    CHECK(Describe(p, Keys()).cards.size() == 1);
    p.room = true;
    CHECK(Describe(p, Keys()).top); // (docked: a pop-up over the room's page)

    // over a flight it stands under the target's card in one column, as high as the fullest of its tabs; a tab with nothing behind it is quiet; the open one,
    // or the one under the pointer, is named at the head
    p.room = false, p.under = 200, p.over = 900, p.most = 3, p.read.tabs[0].count = 0, p.read.tabs[1].count = 3;
    w = Describe(p, Keys());
    CHECK(w.ax == 1 && w.ay == 0 && w.below == 200 && w.above == 900 && w.panes[0].lines == 3 && std::all_of(w.panes.begin(), w.panes.end(), [](const h2::WinPane& q) { return q.col == 0; }));
    CHECK(w.lists[0].tabs[0].empty && !w.lists[0].tabs[1].empty && w.lists[0].tabs[1].word.empty() && w.lists[0].note.s == L"1-1 OF 5  COMMODITIES");
    p.pointed = 0;
    CHECK(Describe(p, Keys()).lists[0].note.s == L"1-1 OF 5  WEAPONS");

    // a thing that is damaged says how much of it is left; a press that stands on a row is the row's own
    std::vector<Control> hurt = scan;
    hurt.push_back(Make(kBar, 20, "ItemDamage1", 150, 230, 30, 3)), hurt.back().share = 0.4f;
    hurt.push_back(Make(kIconButton, 21, "EquipToggle1", 130, 180, 12, 12, L"MOUNT"));
    CHECK(Sort(hurt, L"", true, r, why) && r.rows.size() == 1 && r.rows[0].share == 0.4f && r.rows[0].cells.size() == 1 && r.acts.empty());
    CHECK(r.rows[0].acts.size() == 1 && r.rows[0].acts[0].ctl == 21 && r.rows[0].acts[0].word == L"MOUNT");
    p = Page(), p.read = r;
    CHECK(ActsOf(p).empty() && Describe(p, Keys()).lists[0].rows[0].cells.size() == 2);
    p.focus = 0;
    CHECK(ActsOf(p).size() == 1 && Given(p, 0) == 0 && Given(p, 1) == -1 && Describe(p, Keys()).acts.size() == 2);

    // the walk of a list: its rows and tabs are the list's, down from its last row to its acts where there are more than buttons, each of them
    // under A there, up back to the rows
    p.read.acts = {{31, L"ONE"}, {32, L"TWO"}, {33, L"THREE"}}, p.below = 1;
    CHECK(Given(p, 0) == 0 && Given(p, 1) == 1 && Step(p, {1, 0}).down == 1 && !p.acts); // (rows under the last one shown yet)
    p.below = 0;
    CHECK(Step(p, {0, 1}).right == 1 && Step(p, {-1, 0}).down == -1 && Step(p, {1, 0}).down == 0 && p.acts && Given(p, 0) == 0 && Given(p, 1) == -1);
    for (int i = 1; i < 4; ++i)
        CHECK(Step(p, {0, 1}).right == 0 && Given(p, 0) == i); // (three of the window's own, the row's last)
    CHECK(Step(p, {0, 1}).right == 0 && Given(p, 0) == 3 && Step(p, {-1, 0}).down == 0 && !p.acts && Given(p, 0) == 0);

    // what it cannot say is left out and named, and the window stands all the same: a part of an unknown kind, a row and a button without a word
    std::vector<Control> odd = scan;
    odd.push_back(Make(kPassive, 22, "Dial", 700, 500, 30, 30)), odd[5].word.clear(), odd[6].word.clear(), odd[10].word.clear();
    CHECK(Sort(odd, L"", true, r, why) && r.left.size() == 2 && r.rows.size() == 1 && r.rows[0].name == L"UNKNOWN" && r.rows[0].ctl == 4 && r.tabs[0].word == L"Filter_Weapons");
    // an empty hold is a list still, its scroll bar no slider
    odd = {scan[0], scan[1], scan[10], scan[11], Make(kScroll, 13, "Inventory_Scroll", 400, 300, 5, 100)};
    CHECK(Sort(odd, L"", true, r, why) && r.rows.empty() && r.Lists() && r.scroll == 13);
    // a press we cannot give (a field, a view to turn): not ours
    odd = scan, odd.push_back(Make(kPress, 23, "Edit", 700, 500, 30, 30));
    CHECK(!Sort(odd, L"", true, r, why) && why.find("Edit") != std::string::npos);

    // a scan none of whose controls can be read: it says so, with its way out
    p = Page(), p.blind = true, p.read.title = L"SCANNER", p.read.close = 1;
    w = Describe(p, Keys());
    CHECK(w.title.s == L"SCANNER" && w.lists.empty() && w.paras.size() == 1 && w.paras[0].text.s == kBlindWords && w.acts.size() == 1 && w.acts[0].id == "close");

    // a window another mod made: a title, a line, two buttons under their words (which start left of them) and one with none. Nothing of it leads out:
    // it is no window of ours, whatever it says; nor is a mod's bare button on the flight HUD
    std::vector<Control> mod = {
        Make(kWords, 1, "Title", 500, 100, 90, 10, L"TRADE COMPUTER"), Make(kWords, 2, "Line", 500, 130, 90, 10, L"Sell 20 units?"),
        Make(kIconButton, 3, "Yes", 460, 160, 20, 10),                 Make(kIconButton, 4, "CancelOrder", 540, 160, 20, 10),
        Make(kWords, 5, "YesText", 460, 160, 60, 10, L"SELL"),         Make(kWords, 6, "NoText", 540, 160, 60, 10, L"STOP THE ORDER"),
    };
    CHECK(!Sort(mod, L"TEST", false, r, why) && !Sort({mod[2]}, L"TEST", false, r, why));
    mod.push_back(Make(kIconButton, 7, "OrderCancel", 460, 190, 20, 10)), mod.push_back(Make(kIconButton, 8, "ModClose", 540, 190, 20, 10));
    mod.push_back(Make(kWords, 9, "CloseText", 540, 190, 20, 10, L"DONE"));
    CHECK(Sort(mod, L"TEST", false, r, why) && r.close == 8 && r.closeWord == L"DONE" && !r.Lists() && r.title == L"TRADE COMPUTER" && r.lines.size() == 1); // (its Close, not the Cancel before it)
    CHECK(r.acts.size() == 3 && r.acts[0].word == L"SELL" && r.acts[1].ctl == 4 && r.acts[1].word == L"STOP THE ORDER" && r.acts[2].ctl == 7);
    Keys k;
    k.pad = true, k.close.glyph.Set(1), k.give[0].glyph.Set(0), k.give[1].glyph.Set(3);
    // more acts than buttons: A gives the one in hand, which the D-pad moves; every one is reached
    p = Page(), p.read = r;
    CHECK(Given(p, 0) == 0 && Given(p, 1) == -1 && Step(p, {0, 1}).right == 0 && Given(p, 0) == 1 && Step(p, {1, 0}).down == 0 && Given(p, 0) == 2 && Step(p, {1, 0}).down == 0 && Given(p, 0) == 2);
    w = Describe(p, k);
    CHECK(w.frame == h2::kFrameWindow && w.acts.size() == 4 && w.acts[2].key.glyph.v == 0 && !w.acts[0].key.glyph.Has() && w.acts[3].id == "close" && w.acts[3].key.glyph.v == 1 && w.pointed);
    // two: A and Y, and no hand
    p.read.acts.pop_back(), p.act = 0, w = Describe(p, k);
    CHECK(w.acts.size() == 3 && w.acts[0].key.glyph.v == 0 && w.acts[1].key.glyph.v == 3 && !w.pointed);

    // MOVING NEVER PRESSES: a shop's numbered buttons and its wordless pictures side by side are presses like any other, never rows or tabs that a
    // step chooses; more than a few stand as a list under the hand
    std::vector<Control> shop = {Make(kIconButton, 1, "ShopCloseButton", 900, 100, 10, 10), Make(kWords, 2, "Title", 100, 90, 40, 10, L"SHOP")};
    for (unsigned i = 0; i < 8; ++i)
        shop.push_back(Make(i < 4 ? kTextButton : kIconButton, 10 + i, ("BuyButton" + std::to_string(i + 1)).c_str(), 100 + 60.0f * static_cast<float>(i), 300, 20, 10)), shop.back().picture = "DATA\\c.3db";
    CHECK(Sort(shop, L"", false, r, why) && r.rows.empty() && r.tabs.empty() && !r.Lists() && r.acts.size() == 8 && r.acts[0].ctl == 10);
    p = Page(), p.read = r;
    for (const Way way : {Way{1, 0}, Way{0, 1}, Way{-1, 0}})
    {
        const Way left = Step(p, way);
        CHECK(left.down == 0 && left.right == 0); // (nothing is left for a list to choose)
    }
    w = Describe(p, k);
    CHECK(w.lists.size() == 1 && w.lists[0].rows.size() == 8 && w.lists[0].focus == p.act && w.lists[0].cartAct.key.glyph.v == 0 && w.acts.size() == 1 && w.acts[0].id == "close");
    // a slider beside no list: how many, how loud - a press we cannot give
    shop.push_back(Make(kScroll, 30, "AmountSlider", 400, 400, 100, 5));
    CHECK(!Sort(shop, L"", false, r, why) && why.find("AmountSlider") != std::string::npos);
    // (its words' own scroll bar is none)
    shop.back().inRich = true;
    CHECK(Sort(shop, L"", false, r, why));
}
