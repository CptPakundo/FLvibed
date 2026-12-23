// modules\hud\src\skin_rules.h (pure): the skin's sizes, grammar, cursor set, loading and CONTINUE rules (UI_HUD2_SKIN.md 4, 6.2-6.7, 8).
#include "../../modules/hud/src/skin_rules.h"

#include "test.h"

void Test_skin_rules()
{
    using namespace skinrules;
    // sizes
    CHECK(FlashOk(2.9f) && !FlashOk(3.0f) && !FlashOk(0));
    // pips: anything above zero shows, nothing below it, never past n
    CHECK(PipsLit(0, 10) == 0 && PipsLit(-1, 10) == 0 && PipsLit(0.001f, 10) == 1 && PipsLit(0.5f, 10) == 5 && PipsLit(2, 10) == 10 && PipsLit(1, 0) == 0);
    // the accent edge faces the eye; a dialog keeps its top
    CHECK(AccentEdge(100, 500, false) == Edge::Right && AccentEdge(900, 500, false) == Edge::Left && AccentEdge(100, 500, true) == Edge::Top);
    CHECK(HoldShare(0.5f, 1, true) == 0.5f && HoldShare(2, 1, true) == 1 && HoldShare(0.5f, 1, false) == 0 && HoldShare(1, 0, true) == 0);
    // R9: only what +0x348 reaches, and the skin's own chips
    CHECK(WordTakesInk(WordClass::TextControl) && WordTakesInk(WordClass::SkinChip) && !WordTakesInk(WordClass::BoxButton) && !WordTakesInk(WordClass::RichText));
    char w[40];
    CHECK(FocusWord("PauseButtonBox3", w, sizeof(w)) && !strcmp(w, "PauseButtonText3"));
    CHECK(FocusWord("ItemView02", w, sizeof(w)) && !strcmp(w, "ItemName02"));
    CHECK(FocusWord("ItemButton2", w, sizeof(w)) && !strcmp(w, "ItemName02"));
    CHECK(FocusWord("MissionVendorSummaryBox4", w, sizeof(w)) && !strcmp(w, "MissionVendorSummaryTitle4"));
    CHECK(!FocusWord("Confirm_delBtnYes", w, sizeof(w)) && !FocusWord("ItemView", w, sizeof(w)));
    // motion: FULL and FADES ease, NONE cuts, a bad value is FULL
    CHECK(ClampMotion(7) == MotionFull && ClampMotion(2) == MotionNone);
    CHECK(fabsf(EaseStep(0, true, 0.075f, MotionFull) - 0.5f) < 0.001f && EaseStep(0, true, 0.5f, MotionFades) == 1 && EaseStep(1, false, 0.5f, MotionFull) == 0);
    CHECK(EaseStep(0, true, 0, MotionNone) == 1 && EaseStep(1, false, 0, MotionNone) == 0);
    // the full-screen map: its ground rises while the game's window slides, the map stays under it until its page stands, and both go
    {
        constexpr float kIn = 0.3f, kOut = 0.15f, kTick = 1 / 60.0f;
        MapCome m;
        for (int i = 0; i < 60; ++i)
        {
            const float was = m.ground;
            m.Step(true, false, kTick, MotionFull, kIn, kOut);
            CHECK(m.ground >= was && m.ground - was < 0.06f && m.veil == 1); // (never in one step, and no map through it)
        }
        CHECK(m.ground == 1);
        m.Step(false, true, kTick, MotionFull, kIn, kOut);
        CHECK(m.ground == 1 && m.veil < 1 && m.veil > 0.9f);
        for (int i = 0; i < 20; ++i)
            m.Step(false, true, kTick, MotionFull, kIn, kOut);
        CHECK(m.ground == 1 && m.veil == 0);
        m.Step(false, false, kTick, MotionFull, kIn, kOut);
        CHECK(m.ground > 0.8f && m.ground < 1 && m.veil == 1); // (it goes, not at once; the next opening's map waits again)
        m.Step(false, false, 1, MotionFull, kIn, kOut);
        CHECK(m.ground == 0);
        m.Step(true, false, 0, MotionNone, kIn, kOut);
        CHECK(m.ground == 1 && m.veil == 1);
        m.Step(false, true, 0, MotionNone, kIn, kOut);
        CHECK(m.ground == 1 && m.veil == 0);
        // what the game drew under a page: the close waits for one frame drawn, goes on once, and its picture goes from the frame the window is gone
        LastPicture p;
        CHECK(!p.Step(true, kTick, kOut) && p.Holds(MotionFull) && p.Holds(MotionFull) && !p.Step(true, kTick, kOut) && !p.Shows());
        p.Drawn(true);
        CHECK(!p.Shows() && p.Step(true, kTick, kOut) && !p.Holds(MotionFull) && p.Shows() && !p.Step(true, kTick, kOut) && p.Shows() && p.light == 1);
        CHECK(!p.Step(false, kTick, kOut) && p.Shows() && p.light < 1 && p.light > 0.8f);
        for (int i = 0; i < 10; ++i)
            CHECK(!p.Step(false, kTick, kOut));
        CHECK(p.stage == LastPicture::None && !p.Shows());
        // (no frame drawn, or none pictured: the close goes on all the same, with nothing in its place; a window that stays: the next close waits anew)
        int went = 0;
        CHECK(p.Holds(MotionFull));
        for (int i = 0; i < 80; ++i)
            went += p.Step(true, kTick, kOut);
        CHECK(went == 1 && p.stage == LastPicture::None && p.Holds(MotionFull));
        p.Drawn(false);
        CHECK(p.Step(true, kTick, kOut) && !p.Shows() && !p.Step(false, kTick, kOut) && p.stage == LastPicture::None);
        CHECK(p.Holds(MotionFull) && !p.Step(false, kTick, kOut) && p.stage == LastPicture::None && !p.Holds(MotionNone)); // (gone before it was drawn; motion off)
        CHECK(p.Holds(MotionFull));
        p.Drawn(true);
        CHECK(p.Step(true, kTick, kOut) && p.Shows());
        p.Refused();
        CHECK(!p.Shows() && p.Holds(MotionFull)); // (the press not taken: no picture, and the next press waits anew)
        // (the waits are time, the same at every frame rate; one long frame ends none, so a slow PC has its picture too)
        for (const float fps : {30.0f, 60.0f, 240.0f})
        {
            LastPicture q;
            q.Holds(MotionFull);
            float waited = 0, stood = 0;
            while (!q.Step(true, 1 / fps, kOut) && waited < 9)
                waited += 1 / fps;
            CHECK(fabsf(waited - LastPicture::kDrawnByS) <= 1.01f / fps);
            while (q.stage == LastPicture::Taken && stood < 9)
                q.Step(true, 1 / fps, kOut), stood += 1 / fps;
            CHECK(fabsf(stood - LastPicture::kGoneByS) <= 1.01f / fps);
        }
        LastPicture slow;
        CHECK(slow.Holds(MotionFull) && !slow.Step(true, 0.5f, kOut));
        slow.Drawn(true);
        CHECK(slow.Step(true, 0.5f, kOut) && slow.Shows());
        // the frames of a flight that the pass over the menus has: a menu's or a question's, and those the flight HUD does not draw as the last goes
        CHECK(OverFlight({true, true, false, true}) && OverFlight({true, false, true, true}) && !OverFlight({true, false, false, true}));
        CHECK(OverFlight({false, false, false, false, true}) && !OverFlight({false, false, false, true, true}) && !OverFlight({false, true, true, false, false}));
    }
    // loading
    CHECK(!LoadBarShows(1.49f) && LoadBarShows(1.5f));
    CHECK(LoadShare(0.2f, 0.5f) == 0.5f && LoadShare(0.9f, 0.1f) == 0.9f && LoadShare(0.4f, 7) == 0.4f); // a wrap holds, a bad read holds
    // the cursor set: the game's 19 names, a mod's stays the game's
    CHECK(CursorFor("ARROW") && CursorFor("arrow")->shape == CursorShape::Arrow && !CursorFor("my_mod_cursor") && !CursorFor(nullptr));
    CHECK(CursorFor("hostile")->form == FormCorners && CursorFor("fire")->form == FormSpokes && CursorFor("no_fire")->form == FormBar);
    CHECK(!wcscmp(CursorFor("talk_mission")->word, L"JOB") && !wcscmp(CursorFor("talk_equip_dealer")->word, L"GEAR"));
    for (int i = 0; i < kCursorCount; ++i)
    {
        CHECK(CursorRows()[i].shape != CursorShape::Bubble || CursorRows()[i].word);
        for (int j = i + 1; j < kCursorCount; ++j)
            CHECK(strcmp(CursorRows()[i].name, CursorRows()[j].name) != 0);
    }
    CHECK(fabsf(CursorSize(1920) / 1080 - 0.052f) < 0.0001f);
    // the hover help's place: where the game put it when nothing stands there; else the nearest free place, inside the area
    {
        const TipRect area = {64, 40, 1216, 760}, want = {110, 0, 400, 110}; // the room bar's long hint at 1280x800, under the strip's card
        TipRect out;
        CHECK(TipPlace(want, area, nullptr, 0, 8, out) && out.x0 == 110 && out.y0 == 40 && out.y1 == 150);
        const TipRect card = {0, 0, 350, 160};
        CHECK(TipPlace(want, area, &card, 1, 8, out) && out.y0 == 168 && out.x0 == 110); // under the card: nearer than right of it
        const TipRect two[2] = {{0, 0, 350, 160}, {80, 160, 500, 400}}; // pushed under the card onto a second block: past both
        CHECK(TipPlace(want, area, two, 2, 8, out) && !TipOverlaps(out, two[0]) && !TipOverlaps(out, two[1]) && out.x0 >= area.x0 && out.x1 <= area.x1);
        const TipRect all = {0, 0, 1280, 800}; // nowhere free: the wanted place inside the area
        CHECK(!TipPlace(want, area, &all, 1, 8, out) && out.x0 == 110 && out.y0 == 40);
        const TipRect lane = {0, 720, 1280, 800}, low = {600, 700, 700, 740};
        CHECK(TipPlace(low, area, &lane, 1, 8, out) && out.y1 <= 712 && out.x0 == 600); // above the prompt lane
    }
    // a HUD 2 word's help (issue 71): the short tip only where it says more than the word
    {
        CHECK(SameWords(L"BAR", L"Bar") && SameWords(L"SHIP DEALER", L"Ship Dealer") && SameWords(L"SHIP DEALER", L"ShipDealer"));
        CHECK(!SameWords(L"TRADER", L"Commodity Trader") && !SameWords(L"LOG", L"Neural Net Log (F5)") && !SameWords(L"BAR", L"") && SameWords(L"", L" "));
        CHECK(WordHelpText(L"BAR", L"Bar", L"The Bar is the place ...") == L"The Bar is the place ...");
        CHECK(WordHelpText(L"LOG", L"Neural Net Log (F5)", L"Mission objectives.") == L"Neural Net Log (F5)\nMission objectives.");
        CHECK(WordHelpText(L"TRADER", L"Commodity Trader", L"") == L"Commodity Trader");
        CHECK(WordHelpText(L"SHIP DEALER", L"Ship Dealer", L"").empty() && WordHelpText(L"NEWS", L"", L"").empty());
    }
    // CONTINUE
    CHECK(LatestSave(nullptr, 0) == -1);
    SaveStamp s[3] = {{"a.fl", 10, false}, {"b.fl", 30, true}, {"c.fl", 20, false}};
    CHECK(LatestSave(s, 3) == 2);
    s[2].hidden = s[0].hidden = true;
    CHECK(LatestSave(s, 3) == -1);
    CHECK(MenuSlotY(100, 600, 0) == 100 && MenuSlotY(100, 600, 5) == 600 && MenuSlotY(100, 600, 1) == 200);
    // base text: one rung at 800, none at the ship dealer's pitch
    CHECK(NameRungs(800, 0.068f) == 1 && NameRungs(2160, 0.068f) == 0 && NameRungs(800, 0.065f) == 0);
    // the save lists: whole lines in the box, the game's count at most, one at least
    CHECK(RowsThatFit(400.0f, 20, 20) == 20 && RowsThatFit(399.5f, 20, 20) == 20); // the game's own font: its 20 (rounding)
    CHECK(RowsThatFit(400.0f, 26, 20) == 15 && RowsThatFit(400.0f, 26, 16) == 15);
    CHECK(RowsThatFit(400.0f, 10, 20) == 20 && RowsThatFit(10.0f, 26, 20) == 1);
    CHECK(RowsThatFit(400.0f, 0, 20) == 20 && RowsThatFit(0.0f, 26, 20) == 20 && RowsThatFit(400.0f, 26, 0) == 0);
    CHECK(LastFirstRow(30, 15) == 15 && LastFirstRow(10, 15) == 0);
    // the dates' column: the game's place when the dates fit; else it grows left from its right edge, the names end a gap before it
    {
        const DateColumns fits = FitDates(0, 456, 456, 120, 110, 6);
        CHECK(fits.datesX == 456 && fits.datesW == 120 && fits.namesW == 456);
        const DateColumns grown = FitDates(0, 456, 456, 120, 150, 6);
        CHECK(grown.datesX == 426 && grown.datesW == 150 && grown.namesW == 420);
        const DateColumns wide = FitDates(0, 456, 456, 120, 900, 6); // never before the names' start
        CHECK(wide.datesX == 0 && wide.datesW == 576 && wide.namesW == 0);
        const DateColumns gapped = FitDates(0, 400, 456, 120, 150, 6); // names that already end before: kept
        CHECK(gapped.namesW == 400 && gapped.datesX == 426);
        const DateColumns bad = FitDates(0, 456, 456, 0, 150, 6); // nothing read: the game's
        CHECK(bad.datesX == 456 && bad.datesW == 0 && bad.namesW == 456);
    }
    // the names' column: a cut name ends with "..." a space before the dates; a name that fits, or one not measured, stays the game's
    {
        auto w10 = [](const std::wstring& s) { return static_cast<int>(s.size()) * 10; }; // 10 px a character, "..." 30
        CHECK(CutName(L"Short", 100, 94, w10).empty());                             // 50 px in a 100 px box
        CHECK(CutName(L"0123456789", 100, 94, w10).empty());                        // exactly the box: whole
        CHECK(CutName(L"0123456789A", 100, 94, w10) == L"012345...");             // 6 + 3 characters = 90 <= 94
        CHECK(CutName(L"Free roam - space", 100, 94, w10) == L"Free r...");
        CHECK(CutName(L"Free  roam space", 100, 94, w10) == L"Free...");           // the trailing spaces before the "..." dropped
        CHECK(CutName(L"0123456789A", 100, 40, w10) == L"0...");                 // one character and the dots
        CHECK(CutName(L"0123456789A", 100, 35, w10).empty());                       // not one character fits: the game's cut
        CHECK(CutName(L"0123456789A", 100, 120, w10).empty() && CutName(L"0123456789A", 100, 0, w10).empty()); // bad room
        auto fails = [](const std::wstring&) { return -1; };
        CHECK(CutName(L"0123456789A", 100, 94, fails).empty());
        int calls = 0;
        auto later = [&calls](const std::wstring& s) { return ++calls > 1 ? -1 : static_cast<int>(s.size()) * 10; };
        CHECK(CutName(L"0123456789A", 100, 94, later).empty()); // a measure that fails partway: the game's
    }
    // a page's card on the screen (audit 283_, the boxes measured 21 Nov 2026): STATUS's at 1024x768 (left 811, 297 px of 0.384 units)
    // narrows to end 0.03 H short of the edge; at 1280x800 (952 + 309 = 1261) and INVENTORY's there (910 + 290) it keeps the game's width
    {
        const float k768 = 297.0f / 0.384f, k800 = 309.0f / 0.384f;
        const float card = CardWidth(811.0f, 0.384f, k768, 1024.0f, 0.03f * 768);
        CHECK(card < 0.384f && fabsf(811.0f + card * k768 - (1024.0f - 0.03f * 768)) < 0.5f);
        CHECK(CardWidth(952.0f, 0.384f, k800, 1280.0f, 24.0f) == 0.384f && CardWidth(910.0f, 0.36f, 290.0f / 0.36f, 1280.0f, 24.0f) == 0.36f);
        CHECK(CardWidth(1381.0f, 0.384f, 417.0f / 0.384f, 1920.0f, 32.4f) == 0.384f); // 1920x1080
        CHECK(CardWidth(1010.0f, 0.384f, k768, 1024.0f, 23.0f) == 0.384f && CardWidth(811.0f, 0.384f, 0, 1024.0f, 23.0f) == 0.384f); // no room, no scale
        CHECK(CardWidth(811.0f, 0, k768, 1024.0f, 23.0f) == 0);
        // LOG's journal at 1280x1024 (506 + 793 = 1299 on 1280, 0.77 units) narrows to end 0.03 H short of the edge
        const float log = CardWidth(506.0f, 0.77f, 793.0f / 0.77f, 1280.0f, 0.03f * 1024);
        CHECK(log < 0.77f && fabsf(506.0f + log * (793.0f / 0.77f) - (1280.0f - 0.03f * 1024)) < 0.5f);
        // the game's pixels of a width where the box stands (traced 21 Nov 2026 at 1024x768: the UI camera's scale 995.56 at depth 1.288):
        // INVENTORY's 0.36 drawn 278 px at x 772.509 (left 772), 279 px at x 770.940 (left 770, where it stays); STATUS's 0.384 at 811.557 297 px
        const float s768 = 995.56f / 1.288f;
        CHECK(GamePixels(772.509f, 0.36f, s768) == 278 && GamePixels(770.940f, 0.36f, s768) == 279 && GamePixels(811.557f, 0.384f, s768) == 297);
        CHECK(GamePixels(770.94f, 0, s768) == 0 && GamePixels(770.94f, 0.36f, 0) == 0 && GamePixels(-1.0f, 0.36f, s768) == 0);
        // so the narrowed card's height is the one the game's width settles at (0.62 H at 279 px: 475 px drawn), not one from the narrowed
        // box's own whole pixels (231 px at 0.297733: 474 px drawn, a bar for a text of 475)
        const float settled = 0.62f * 768 / (279.0f / 0.36f), fromGame = 0.62f * 768 / (static_cast<float>(GamePixels(770.940f, 0.36f, s768)) / 0.36f);
        CHECK(fromGame == settled && fabsf(0.62f * 768 / (231.0f / 0.297733f) - settled) * (279.0f / 0.36f) > 0.4f);
    }
    // a card that runs off keeps its text hidden only while its narrowing can still come (audit 302_): until its window is placed and
    // while the reads have failed fewer than `tries` passes running; then it shows at the game's width, as before the narrowing
    {
        CHECK(CardHold(true, false, false, 0, 3) && CardHold(true, false, true, 0, 3) && CardHold(true, false, true, 2, 3)); // waiting
        CHECK(!CardHold(true, false, true, 3, 3) && !CardHold(true, false, true, 9, 3)); // the reads keep failing: shown at the game's width
        CHECK(!CardHold(true, true, true, 0, 3) && !CardHold(false, false, false, 0, 3) && !CardHold(false, false, true, 3, 3)); // narrowed, or fits
        CHECK(CardHold(true, false, false, 9, 3)); // (not placed yet: the window still moves, a failed read there is no verdict)
    }
}
