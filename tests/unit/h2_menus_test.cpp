// The game's menus as the window kit's description (modules\hud\src\h2_menufill.h): a column's rows as they stand on the screen whatever order
// the window keeps them in, its way back kept with its row, the focus round the ends and stopped there by a held press, and what the windows
// say - a column with each row's place, a list of saves with the card of the one in hand, the name's field, the prompts for the device in use.
#include "../../modules/hud/src/h2_menufill.h"
#include "../../modules/hud/src/h2_subsfill.h"
#include "../../modules/hud/src/pages/menus/options_fill.h"
#include "ui/subsbox.h"

#include "test.h"

using namespace h2menufill;

static Row At(const char* id, const wchar_t* word, float y)
{
    Row r;
    r.id = id, r.word = word, r.place = {715, y, 1205, y + 78};
    return r;
}
static Marks MarksFor(bool pad)
{
    Marks k;
    k.pad = pad;
    for (int i = 0; i < kButtons; ++i)
        k.glyph[i] = 11 + i;
    k.key[kA] = L"ENTER", k.key[kB] = L"ESC", k.key[kX] = L"DEL", k.key[kY] = L"TAB";
    return k;
}

void Test_h2_menus()
{
    Menu m;
    m.title = L"GAME MENU", m.back = 1, m.backWord = L"RESUME";
    m.rows = {At("code5", L"QUIT", 648), At("code1", L"RESUME", 264), At("added5", L"FLVIBED", 744), At("code3", L"LOAD", 360)};
    Order(m);
    CHECK(m.rows[0].id == "code1" && m.rows[1].id == "code3" && m.rows[2].id == "code5" && m.rows[3].id == "added5" && m.back == 0);
    // the focus
    CHECK(Step(0, 4, 1) == 1 && Step(3, 4, 1) == 0 && Step(0, 4, -1) == 3 && Step(-1, 4, 1) == 0 && Step(7, 4, -1) == 0 && Step(0, 0, 1) == -1 && Step(0, 1, 1) == 0);
    CHECK(Step(3, 4, 1, false) == 3 && Step(0, 4, -1, false) == 0 && Step(1, 200, 10, false) == 11 && Step(195, 200, 10, false) == 199);
    // a column as windows
    ColumnActs(m);
    CHECK(m.acts.size() == 2 && ActOn(m, kA)->id == kActTake && ActOn(m, kB)->id == kActBack && !ActOn(m, kX));
    Drawn d = Describe(m, 2, -1, -1, MarksFor(true), 0);
    CHECK(d.windows.size() == 2 && d.page == 0 && d.lane == 1);
    const h2::Window &w = d.windows[0], &lane = d.windows[1];
    CHECK(w.id == kId && w.dim && w.frame == h2::kFrameWindow && w.title.s == L"GAME MENU" && w.pointed == 0);
    CHECK(w.panes.size() == 1 && w.panes[0].kind == h2::kPaneColumn && w.lists.size() == 1);
    const h2::WinList& l = w.lists[0];
    CHECK(l.rows.size() == 4 && l.places.size() == 4 && l.focus == 2 && l.rows[2].name.s == L"QUIT" && l.places[2].y0 == 648);
    CHECK(lane.id == kLaneId && lane.frame == h2::kFrameNone && lane.acts.size() == 2 && lane.acts[0].word == L"SELECT" && lane.acts[0].key.glyph.v == 11);
    CHECK(lane.acts[1].word == L"RESUME" && lane.acts[1].key.glyph.v == 12);
    // held down, with the keys; a menu with no panel and no way back (the main menu), a choice the game does not take now, its versions
    m.panel = false, m.back = -1, m.foot = L"FLVIBED", m.rows[2].off = true;
    ColumnActs(m);
    d = Describe(m, 1, 1, -1, MarksFor(false), 3);
    CHECK(d.windows.size() == 3 && d.windows[0].id == kFootId && d.windows[0].note.s == L"FLVIBED" && d.page == 1);
    CHECK(d.windows[1].frame == h2::kFrameNone && !d.windows[1].dim && d.windows[1].pressing && d.windows[1].pointed == h2::WinSubject({4, h2::kPartRow, 0, 1}));
    CHECK(d.windows[1].lists[0].rows[2].marks == h2::kMarkLocked && d.windows[2].acts.size() == 1 && d.windows[2].acts[0].key.key.v == L"ENTER");

    // a list of saves: the new one's field, an old one, the card, a button no key gives
    Menu s;
    s.list = true, s.title = L"SAVE GAME", s.note = L"PLANET MANHATTAN", s.head = L"SAVES", s.count = L"1", s.carded = true, s.facts = 4, s.pic = 442;
    s.rows.resize(2);
    s.rows[0].id = "new", s.rows[0].word = L"NEW SAVE", s.rows[0].field = true, s.rows[0].typed = L"Manhattan", s.rows[0].most = 30, s.rows[0].caret = 9;
    s.rows[1].id = "a.fl", s.rows[1].word = L"An old one", s.rows[1].sub = L"NEW YORK", s.rows[1].date = L"1/2/2026";
    s.acts = {{"save", L"SAVE", kA}, {"resume", L"RESUME", kStart}, {"back", L"BACK", kB}};
    d = Describe(s, 0, -1, -1, MarksFor(false), 0);
    CHECK(d.windows.size() == 3 && d.windows[0].id == kPlaceId && d.windows[0].title.s == L"SAVE GAME" && d.page == 1 && d.lane == 2);
    const h2::Window& p = d.windows[1];
    CHECK(p.frame == h2::kFramePanes && p.dim && p.under == kPlaceId && p.panes.size() == 2 && p.panes[0].kind == h2::kPaneList && p.panes[1].kind == h2::kPaneCard && p.panes[1].pic == 442);
    CHECK(p.lists[0].rows[0].cells.size() == 1 && p.lists[0].rows[0].cells[0].kind == h2::kCellField && p.lists[0].rows[0].cells[0].caret == 9);
    CHECK(p.lists[0].rows[1].sub.s == L"NEW YORK" && p.lists[0].scroll < 0);
    CHECK(d.windows[2].acts[1].key.key.v.empty() && d.windows[2].acts[2].key.key.v == L"ESC");
    // none saved: no card
    s.rows.clear(), s.carded = false, s.empty = L"NO SAVED GAMES";
    d = Describe(s, -1, -1, -1, MarksFor(true), 0);
    CHECK(d.windows[1].panes.size() == 1 && d.windows[1].lists[0].empty == L"NO SAVED GAMES" && d.windows[1].cards.empty());

    // a small page with a warning of its own (the first start's card): said under the words of whichever setting is in hand, with room for it
    optfill::Screen c;
    c.title = L"BEFORE YOU FLY", c.brief = true, c.always = L"The HUD flashes in fights.", c.items.resize(2);
    c.items[0].name = L"HUD SIZE", c.items[0].help = L"How large.", c.items[1].name = L"HIT EFFECTS", c.items[1].help = L"Flashes.";
    for (c.focus = 0; c.focus < 2; ++c.focus)
    {
        const optfill::Drawn o = optfill::Describe(c, MarksFor(true), {}, 0);
        const h2::Window& page = o.windows[static_cast<size_t>(o.page)];
        CHECK(page.cards.size() == 1 && page.cards[0].paras.size() == 2 && page.cards[0].paras[0].text.s == c.items[static_cast<size_t>(c.focus)].help && page.cards[0].paras[1].text.s == L"\n" + c.always);
        CHECK(page.panes.size() == 2 && page.panes[1].lines == 2 * optfill::kHelpLines + 1 && page.panes[1].fewest == page.panes[1].lines);
    }
    // ... stamped as seen once, at the first frame it stands on the screen: not as it opens, nor while its first frame is in the making
    SeenOnce seen;
    CHECK(!seen.Now(false, false) && !seen.Now(false, true) && !seen.Now(true, false) && !seen.seen);
    CHECK(seen.Now(true, true) && !seen.Now(true, true) && !seen.Now(false, true) && !seen.Now(true, true));
    c.always.clear(), c.focus = 0;
    const optfill::Drawn plain = optfill::Describe(c, MarksFor(true), {}, 0);
    CHECK(plain.windows[static_cast<size_t>(plain.page)].cards[0].paras.size() == 1 && plain.windows[static_cast<size_t>(plain.page)].panes[1].lines == optfill::kHelpLines);
    // its sample of a spoken line: in the middle of its box, one row where it fits, the name as the setting says it
    for (int size = 0; size < 5; ++size)
        for (int names = 0; names < 3; ++names)
        {
            const subsbox::Line n = subsbox::SampleLine(1080, 110, 800, 1810, 1000, size, names, 0x8DDB85, 0);
            CHECK(n.rows.size() == (names == 0 ? 2u : 1u) && n.x == 960 && fabsf(n.top + n.bottom - 1800) < 0.01f && n.gone < 0 && n.px == static_cast<float>(subsbox::PxOf(1080, subsbox::kSizes[size])));
            CHECK(n.rows[0].name == (names == 0 ? 4 : names == 1 ? 6 : 0) && n.rows[0].y > n.top && n.rows.back().y < n.bottom);
        }
    CHECK(subsbox::SampleLine(1080, 0, 0, 860, 0, 4, 0, 0, 0).rows.size() == 3); // (a narrow box's huge letters: the sentence on two)
    CHECK(subsbox::SampleLine(1080, 0, 0, 1500, 0, 99, 2, 0, 0).px == subsbox::SampleLine(1080, 0, 0, 1500, 0, 4, 2, 0, 0).px);
    // ... in the frame's model itself: the module's board, begun anew each frame over the menus too, never has it and never takes it away
    subsbox::Board b;
    h2::Model m2;
    for (int frame = 0; frame < 3; ++frame)
    {
        (void)subsbox::Begin(b, frame / 60.0, false, subsbox::kSizes[1]);
        CHECK(h2subsfill::Fill(b, 0.01, m2) == b.serial && m2.subs.lines.empty());
        h2subsfill::Sample(subsbox::SampleLine(1080, 200, 800, 1720, 1000, 1, 0, 0x8DDB85, 0), true, m2);
        CHECK(m2.subs.lines.size() == 1 && m2.subs.box.v && m2.subs.lines[0].rows.size() == 2 && !m2.subs.lines[0].gone.Has() && b.lines.empty());
    }
    // ... with room of its own on the page: under a brief page's words, over them on a whole one; none where the subtitles are off
    for (const bool brief : {true, false})
    {
        c.brief = brief, c.sample = 0.2f, c.sampleLeast = 0.1f;
        optfill::Drawn o = optfill::Describe(c, MarksFor(true), {}, 0);
        const std::vector<h2::WinPane>& panes = o.windows[static_cast<size_t>(o.page)].panes;
        const h2::WinPane& kept = panes[brief ? 2 : 1];
        CHECK(panes.size() == 3 && kept.kind == h2::kPaneFree && kept.at == optfill::kSampleAt && kept.ofH == 0.2f && kept.ofLeast == 0.1f && !kept.ground);
        c.sample = 0;
        CHECK(optfill::Describe(c, MarksFor(true), {}, 0).windows[static_cast<size_t>(o.page)].panes.size() == 2);
    }
    // RESUME: the key that opens the game's menu, R as well; the key not named where it is the list's own or writes into a name
    const auto resume = [](int vk, int enter, int cancel, bool typing, bool writes) { return ResumeAct(vk, L"K", ListHas(vk, enter, cancel), typing, writes); };
    for (const bool typing : {false, true})
    {
        CHECK(resume(0x70, 0x0D, 0x1B, typing, false).vk == 0x70 && resume(0x70, 0x0D, 0x1B, typing, false).key == L"K" && resume(0x70, 0x0D, 0x1B, typing, false).also == 'R');
        for (const int vk : {0x01, 0x02, 0x04, 0x09, 0x0D, 0x1B, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2E})
            CHECK(!resume(vk, 0x0D, 0x1B, typing, false).vk && resume(vk, 0x0D, 0x1B, typing, false).key.empty() && resume(vk, 0x0D, 0x1B, typing, false).also == 'R');
        CHECK(!resume(0x72, 0x72, 0x1B, typing, false).vk && !resume(0x72, 0x0D, 0x72, typing, false).vk); // (the player's own Enter or Escape)
    }
    CHECK(resume('P', 0x0D, 0x1B, false, true).vk == 'P' && !resume('P', 0x0D, 0x1B, true, true).vk);
    CHECK(MainMenuAct("x").vk == kMainMenuKey && MainMenuAct("x").key == L"M" && MainMenuAct("x").button == kView);
}
