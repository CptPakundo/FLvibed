// modules\hud\src\h2\h2_frame.*, h2_elements.*, h2_panels*.cpp, h2_arch.cpp (pure; HUD2CORE B3): HUD 2's new renderer on
// the bench's fight model (tests\unit\fixtures\hud2core\fight.txt). Every element shows and paints; the plan stays inside
// design.md's bar - an unchanged frame sends nothing and looks up no glyph, one number changing sends one word, a fight
// moving every range stays under 1,500 vertices, never more than 20 draws, the kept total under 40,000 vertices (the area's
// 0.9 screens is missed: about 2, held from growing); an element failing fails alone; a press on a contact's row asks to
// target that contact by id, the bench adapter performs it (the card shows it the next frame) and refuses an id no longer
// in the model; an element reading an unknown fact draws its row's form and names the fact, every fact made unknown alone
// leaves the rest drawing; every screen from 800x600 to 3840x2160 shows all five elements, none over another.
#include "../../core/ui/ease.h"
#include "../../modules/hud/src/h2/h2_allies.h"
#include "../../modules/hud/src/h2/h2_barlook.h"
#include "../../modules/hud/src/h2/h2_chat.h"
#include "../../modules/hud/src/h2/h2_comm.h"
#include "../../modules/hud/src/h2/h2_middle.h"
#include "../../modules/hud/src/h2/h2_sense.h"
#include "../../modules/hud/src/h2/h2_travel.h"
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_grow.h"
#include "../../modules/hud/src/h2/h2_input.h"
#include "../../modules/hud/src/h2/h2_lb.h"
#include "../../modules/hud/src/h2/h2_pattern.h"
#include "../../modules/hud/src/h2/h2_situation.h"
#include "../../modules/hud/src/h2/h2_sphere.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_winlook.h"
#include "../../modules/hud/src/h2_askfill.h"
#include "../../modules/hud/src/h2_subsfill.h"
#include "../../modules/hud/src/pages/menus/options_fill.h"
#include "../../modules/hud/src/reticle_view.h"
#include "../../tools/bench/flight/space.h"
#include "../../tools/bench/growcase.h"

#include "h2_layout_fixture.h"
#include "ui/lbmod.h"
#include "test.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
// the arch's solve as the game's adapter hands it (reticleview::Solve at its full size)
bool ArchSolve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}

// the edges look with the side chat's rows the shipped one has (modules\hud\data\looks\edges.tsv chat_lines; the code's own default draws none)
h2::EdgesLook TalkLook()
{
    h2::EdgesLook k;
    k.chatLines = 8;
    return k;
}
bool FileText(const std::string& path, std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    return true;
}
// (the situation as the game fills it, read from the file's own facts - h2_situation.h: fight.txt's is no calm one, in which
// the contact list would be hidden whole)
bool LoadFixture(const char* name, h2::Model& m)
{
    std::string text, err;
    if (!FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) || !h2text::Read(text, m, err))
        return false;
    h2::SitCarry none;
    m.given.situation = h2::SituationOf(m, none);
    return true;
}

// the docked pages (plan_050 unit 13): the two pages as the game filled them once, with the shipped look, at every size and
// HUD size: each window the page describes stands, whole on the screen and in the page's bar (h2_frame.h PageBar) - drawn,
// left alone, the row in hand moved, the list scrolled, the texture never growing after the page opened; its unit the flight
// table's (OW 2172), Small under Normal under Large on every screen (OW 2117)
void DockedPages(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    for (const char* page : {"dock_live_market", "dock_live_equipment"})
        for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}})
            for (int size = 0; size < h2::kSizeSteps; ++size)
            {
                h2::Model m;
                CHECK(LoadFixture(page, m) && m.windows.size() == 4 && m.windows[0].lists.size() == 2);
                if (m.windows.empty() || m.windows[0].lists.size() != 2)
                    return;
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
                h2::WinList& l = m.windows[0].lists[1];
                h2::Frame fr;
                auto step = [&](int row, size_t most) {
                    l.focus = row;
                    CHECK(fr.Build(m, in, why));
                    CHECK(fr.cost.sent <= most && fr.cost.kept <= h2::CostBar::kept && fr.cost.draws <= h2::CostBar::draws);
                };
                step(0, h2::CostBar::kept);
                for (const h2::ElementOut& e : fr.els)
                {
                    const int i = e.row && e.row->described && !strncmp(e.row->id, "window", 6) ? e.row->id[6] - '0' : -1;
                    CHECK(i < 0 ? !e.shown : e.shown == (i < static_cast<int>(m.windows.size())) && e.ok);
                }
                const float s = static_cast<float>(sz.second) / h2::kOneBaseH, em[h2::kSizeSteps] = {18, 21, 27}; // (the table's body ems at the base)
                CHECK(fabsf(fr.U() - em[size] / 24 * s) < 1e-3f);
                step(0, h2::CostBar::unchangedSent);
                CHECK(!fr.cost.lookups); // (nothing measured again)
                step(1, h2::PageBar::handSent);
                for (int row = 2; row < static_cast<int>(l.rows.size()); ++row)
                {
                    step(row, h2::PageBar::scrollSent);
                    CHECK(!fr.cost.atlasGrew);
                }
            }
}

// a docked page with a pop-up over it (h2_window.h Window::top, a frame with panes), at every size and HUD size: it stands
// whole, no word of it cut, its pieces on the screen and inside each other; every draw of it after every draw of the page, the
// page's own as without it; no press goes past it; a list longer than it shows scrolls without its panel or its words made again
void DockedPopup(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
        {
            h2::Model m;
            CHECK(LoadFixture("dock_popup", m) && m.windows.size() == 5 && m.windows[4].top && m.windows[4].lists.size() == 2);
            if (m.windows.size() != 5 || m.windows[4].lists.size() != 2)
                return;
            m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
            h2::WinList& buy = m.windows[4].lists[1];
            const h2::WinRow row = buy.rows[0];
            while (buy.rows.size() < 40) // (more than any screen holds: the pop-up shows every row it can, h2_winplace.cpp BoxLay)
                buy.rows.push_back(row);
            buy.scroll = 0;
            h2::Model bare = m;
            bare.windows.resize(3); // (the page without the pop-up and without its prompts, which wait while one is up)
            h2::Frame page, fr;
            CHECK(page.Build(bare, in, why) && fr.Build(m, in, why));
            const h2::ElementOut* e = fr.Find("window4");
            CHECK(e && e->shown && e->ok && e->top && e->gave.empty() && !fr.Find("window3")->shown);
            if (!e)
                return;
            // the draws: the page's alone, then the pop-up's
            auto under = [](const h2::Draw& d) { return d.pass != h2::kPassTop; };
            CHECK(std::is_partitioned(fr.plan.begin(), fr.plan.end(), under));
            CHECK(std::all_of(page.plan.begin(), page.plan.end(), under));
            // (the page under it draws no more than alone: what lies in the pop-up's clear room is not drawn, h2_winplace.cpp CoverOf)
            size_t mine = 0, theirs = 0, alone = 0;
            for (const h2::Draw& d : fr.plan)
                (under(d) ? theirs : mine) += d.wash ? 0 : d.count;
            for (const h2::Draw& d : page.plan)
                alone += d.wash ? 0 : d.count;
            CHECK(mine > 0 && theirs > 0 && theirs <= alone && fr.cost.kept <= h2::CostBar::kept);
            // where its pieces stand, and what a press means
            int lists = 0, acts = 0;
            for (const h2::HitBox& b : e->hits)
            {
                const h2::WinHit h = h2::WinHitOf(b.subject);
                CHECK(h.window == 4 && b.x0 >= 0 && b.y0 >= 0 && b.x1 <= sz.first && b.y1 <= sz.second);
                lists += h.part == h2::kPartList, acts += h.part == h2::kPartAct;
            }
            CHECK(lists == 2 && acts == 3);
            h2::Action a;
            CHECK(fr.Press(2, sz.second - 2.0f, a) && h2::WinHitOf(a.subject).window == 4 && h2::WinHitOf(a.subject).part == h2::kPartGround);
            // left alone, then its longer list one row on
            CHECK(fr.Build(m, in, why) && fr.cost.sent <= h2::CostBar::unchangedSent && !fr.cost.lookups);
            buy.scroll = 1;
            CHECK(fr.Build(m, in, why) && fr.cost.sent <= h2::PageBar::scrollSent && !fr.cost.atlasGrew);
            e = fr.Find("window4");
            CHECK(e && !e->fresh && !e->freshWords);
        }
}

// a box of long words (the story's tutorial, "BASICS OF COMBAT"), at every size and HUD size: whole on the screen and no tower - no
// higher than 1.15 of its width, where a short one stays as narrow as its words (the maintainer, 21 Dec 2026: "Tutorial boxes are a bit
// narrow, they could be more square-ish")
void TutorialBox(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    h2askfill::Question q;
    q.title = L"BASICS OF COMBAT", q.live = true, q.lit = 0, q.answers.resize(1), q.answers[0].word = L"OK", q.answers[0].key.key.Set(L"ENTER");
    q.paras = {L"SHIP MOVEMENT CONTROL:", L"\x2022 FREE FLIGHT: Hold down the left mouse button and move your mouse in the direction you want to turn.",
               L"\x2022 MOUSE FLIGHT: Spacebar turns Mouse Flight on. Your ship now turns toward the mouse cursor. To interact with the heads-up display, tap spacebar again.", L"",
               L"SHIP SPEED CONTROL:", L"\x2022 W key accelerates your ship; S key decelerates your ship.", L"\x2022 Tab key (held down) activates afterburner speed boost.", L"", L"COMBAT CONTROL:",
               L"\x2022 Right mouse click fires active weapons; left mouse click on a target to select it.", L"\x2022 R key selects the closest hostile target."};
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 1024}, {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
        {
            const auto box = [&](const h2askfill::Question& of, h2::HitBox& out) {
                h2::Model m;
                CHECK(LoadFixture("calm", m));
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
                m.windows = {h2askfill::Describe(of, 0)};
                h2::Frame fr;
                CHECK(fr.Build(m, in, why));
                const h2::ElementOut* e = fr.Find("window0");
                CHECK(e && e->shown && e->ok && e->gave.empty());
                for (size_t i = 0; e && i < e->hits.size(); ++i)
                    if (h2::WinHitOf(e->hits[i].subject).part == h2::kPartGround)
                        return out = e->hits[i], true;
                return false;
            };
            h2::HitBox b, s;
            CHECK(box(q, b) && b.x0 >= 0 && b.y0 >= 0 && b.x1 <= sz.first && b.y1 <= sz.second);
            if (sz.first >= 1280)
                CHECK(b.y1 - b.y0 <= 1.15f * (b.x1 - b.x0));
            h2askfill::Question small = q;
            small.paras = {L"Hand over your Nanobots(15) or I'll open fire!"};
            CHECK(box(small, s) && s.x1 - s.x0 < b.x1 - b.x0 && s.y1 - s.y0 < s.x1 - s.x0);
        }
}

// a box of more words than any screen holds (a mod's offer): it stays on the screen with every answer on it, a bar beside its words, one band a
// line that can stand at their top; from any line on, past the last one too, the box and its answers stand where they stood
void LongBox(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    h2askfill::Question q;
    q.title = L"MISSION", q.lit = 0, q.answers.resize(2), q.answers[0].word = L"ACCEPT", q.answers[1].word = L"DECLINE";
    q.terms = {{L"Difficulty", L"3"}, {L"Reward", L"12,000"}};
    for (int i = 0; i < 60; ++i)
        q.paras.push_back(L"Paragraph " + std::to_wstring(i) + L" of a mod's offer that has a great deal to say about what is asked of the player and why it matters.");
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 1024}, {1920, 1080}, {3840, 2160}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
        {
            std::vector<h2::HitBox> was;
            int most = 0;
            for (const int first : {0, 7, 100000})
            {
                h2::Model m;
                CHECK(LoadFixture("calm", m));
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
                q.first = first;
                m.windows = {h2askfill::Describe(q, 0)};
                h2::Frame fr;
                CHECK(fr.Build(m, in, why));
                const h2::ElementOut* e = fr.Find("window0");
                CHECK(e && e->shown && e->ok && e->gave.empty());
                std::vector<h2::HitBox> now; // (the answers')
                int bands = 0, top = -1;
                for (size_t i = 0; e && i < e->hits.size(); ++i)
                {
                    const h2::HitBox& b = e->hits[i];
                    const h2::WinHit w = h2::WinHitOf(b.subject);
                    CHECK(b.x0 >= 0 && b.y0 >= 0 && b.x1 <= static_cast<float>(sz.first) && b.y1 <= static_cast<float>(sz.second));
                    if (w.part == h2::kPartAct)
                        now.push_back(b);
                    bands += w.part == h2::kPartTrack;
                    top = w.part == h2::kPartText ? w.index : top;
                }
                CHECK(now.size() == 2 && bands > 60 && top == std::min(first, bands - 1));
                CHECK(most == 0 || bands == most);
                for (size_t i = 0; i < was.size() && i < now.size(); ++i)
                    CHECK(was[i].y0 == now[i].y0 && was[i].x0 == now[i].x0);
                was = now, most = bands;
            }
        }
}

// a page that sets the subtitles, over the main menu (the first start's card; the options' SUBTITLES tab, short and with every setting shown):
// at every text size its sample line stands in the frame, whole in the room the page keeps free for it
void SamplePage(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    for (const auto& sz : {std::pair<int, int>{1280, 800}, {1280, 1024}, {1920, 1080}, {3440, 1440}, {3840, 2160}})
        for (const int rows : {4, 5, 24}) // (4: the card)
            for (int letters = 0; letters < static_cast<int>(std::size(subsbox::kSizes)); ++letters)
            {
                const float W = static_cast<float>(sz.first), H = static_cast<float>(sz.second), wide = 0.8f * W;
                const auto room = [&](int size) { const subsbox::Line l = subsbox::SampleLine(H, 0, 0, wide, 0, size, 0, 0x8DDB85, 0); return (l.bottom - l.top) / H + 0.024f; };
                optfill::Screen c;
                c.title = L"OPTIONS", c.brief = rows == 4, c.focus = 0, c.items.resize(static_cast<size_t>(rows)), c.sample = room(c.brief ? 4 : letters), c.sampleLeast = c.brief ? room(letters) : 0;
                for (optfill::Item& i : c.items)
                    i.name = L"TEXT SIZE", i.value = L"MEDIUM", i.help = L"The size of the subtitles only. The sample above shows it.";
                c.always = c.brief ? L"The HUD flashes and flickers in fights. Hit effects: Soft halves most of its flashes, Off removes them and holds its blinks steady." : L"";
                h2::Model m;
                CHECK(LoadFixture("calm", m));
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = 1, m.given.scene = h2::kSceneMenu;
                const optfill::Drawn d = optfill::Describe(c, {}, {}, 0);
                m.windows = d.windows;
                h2::Frame fr;
                CHECK(fr.Build(m, in, why));
                bool stood = false, words = false; // (the sample's room, the words of the row in hand)
                for (const h2::ElementOut& e : fr.els)
                    for (const h2::HitBox& b : e.hits)
                        if (const h2::WinHit w = h2::WinHitOf(b.subject); b.kind == h2::ActionKind::Window && w.window == d.page && w.part == h2::kPartCard)
                            words = true;
                        else if (b.kind == h2::ActionKind::Window && w.window == d.page && w.part == h2::kPartView && w.at == optfill::kSampleAt)
                        {
                            const float x = (b.x0 + b.x1) / 2;
                            const subsbox::Line l = subsbox::SampleLine(H, x - wide / 2, b.y0, x + wide / 2, b.y1, letters, 0, 0x8DDB85, 0);
                            stood = l.top >= b.y0 && l.bottom <= b.y1 && b.y0 >= 0 && b.y1 <= H;
                            h2subsfill::Sample(l, false, m);
                        }
                CHECK(stood && words);
                if (!stood || !words)
                    printf("  sample page %dx%d rows %d size %d: room %d words %d\n", sz.first, sz.second, rows, letters, stood, words);
                CHECK(fr.Build(m, in, why));
                const h2::ElementOut* s = fr.Find("subs");
                CHECK(s && s->shown && s->ok);
            }
}

// a setting away from its default, in hand: its mark is the sign that puts it back, with a place of its own to press inside its row; no other row has one.
// And a prompt about the row in hand (CHANGE, RESET ROW) is no place to press, the page's own (DEFAULT, BACK) are, each by its number
void ResetSigns(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 800}, {1920, 1080}, {3840, 2160}})
        for (int hand = 0; hand < 4; ++hand)
        {
            optfill::Screen c;
            c.title = L"OPTIONS", c.focus = hand, c.items.resize(4);
            for (optfill::Item& i : c.items)
                i.name = L"SHIELD AND HULL NUMBERS", i.value = L"WHEN LOW", i.help = L"-", i.sub = L"*";
            c.items[1].changed = c.items[1].resets = true, c.items[2].changed = true; // (2: a row the game tells no default for)
            c.items[3].changed = c.items[3].resets = true, c.items[3].form = h2::kSetMeter, c.items[3].share = 0.4f;
            for (const auto& [id, ofRow] : {std::pair<const char*, bool>{"change", true}, {"reset", true}, {"default", false}, {"back", false}})
            {
                optfill::Act a;
                a.id = id, a.word = L"PROMPT", a.ofRow = ofRow;
                c.acts.push_back(a);
            }
            h2::Model m;
            CHECK(LoadFixture("calm", m));
            m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = 1, m.given.scene = h2::kSceneMenu;
            const optfill::Drawn d = optfill::Describe(c, {}, {}, 0);
            m.windows = d.windows;
            h2::Frame fr;
            CHECK(fr.Build(m, in, why));
            std::set<int> prompts;
            for (const h2::ElementOut& e : fr.els)
                for (const h2::HitBox& b : e.hits)
                    if (const h2::WinHit w = h2::WinHitOf(b.subject); b.kind == h2::ActionKind::Window && w.window == d.lane && w.part == h2::kPartAct)
                        prompts.insert(w.index);
            CHECK((prompts == std::set<int>{2, 3}));
            std::map<int, h2::HitBox> rows, signs, others;
            for (const h2::ElementOut& e : fr.els)
                for (const h2::HitBox& b : e.hits)
                    if (const h2::WinHit w = h2::WinHitOf(b.subject); b.kind == h2::ActionKind::Window && w.window == d.page && w.part == h2::kPartRow)
                    {
                        const h2::SlimHit s = h2::SlimHitOf(w.index);
                        (s.cell < 0 ? rows : s.cell == h2::kSlimReset ? signs : others)[s.row * 16 + std::max(0, s.cell)] = b;
                    }
            const bool wanted = hand == 1 || hand == 3;
            CHECK(rows.size() == 4 && signs.size() == (wanted ? 1u : 0u) && signs.count(hand * 16 + h2::kSlimReset) == (wanted ? 1u : 0u));
            for (const auto& [at, s] : signs)
            {
                const h2::HitBox& r = rows[hand * 16];
                CHECK(s.x0 > r.x0 && s.x1 < r.x1 && s.y0 >= r.y0 && s.y1 <= r.y1 && s.x1 - s.x0 >= 16);
                for (const auto& [n, o] : others)
                    CHECK(o.x0 >= s.x1 || o.x1 <= s.x0);
                h2::Action a; // (what a press there means)
                CHECK(fr.Press((s.x0 + s.x1) / 2, (s.y0 + s.y1) / 2, a) && h2::WinHitOf(a.subject).index == h2::SlimIndex(hand, h2::kSlimReset));
            }
        }
}

// rows that come and go above the row in hand (SHOW ALL SETTINGS): it stays where it stands, to the nearest whole row, and the frame after too; back
// again the same; the rows without ids are the list that can't know its row: there it moves. With no room to scroll the list stands at its top
void RowStays(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    constexpr int kOver = 8; // (rows over the one in hand, and as many more: as SHOW ALL SETTINGS has them)
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 800}, {1920, 1080}, {3440, 1440}, {3840, 2160}})
        for (const float scroll : {-2.0f, -1.0f})
            for (const bool known : {true, false})
            {
                h2::Model m;
                CHECK(LoadFixture("calm", m));
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = 1, m.given.scene = h2::kSceneMenu;
                h2::Frame fr;
                const auto stands = [&](bool all, int under) { // (the hand's box)
                    optfill::Screen c;
                    c.title = L"OPTIONS", c.scroll = scroll;
                    const auto add = [&](const std::string& id, bool head) {
                        optfill::Item i;
                        i.id = known && !head ? id : "", i.head = head, i.name = L"A SETTING", i.value = L"ON", i.help = L"-";
                        c.items.push_back(i);
                    };
                    for (int i = 0; i < kOver; ++i)
                    {
                        add("few" + std::to_string(i), i == 3);
                        if (all)
                            add("more" + std::to_string(i), i == 5);
                    }
                    c.focus = static_cast<int>(c.items.size());
                    add("show_all", false);
                    for (int i = 0; i < under; ++i)
                        add("under" + std::to_string(i), false);
                    const optfill::Drawn d = optfill::Describe(c, {}, {}, 0);
                    m.windows = d.windows;
                    CHECK(fr.Build(m, in, why));
                    h2::HitBox at{};
                    for (const h2::ElementOut& e : fr.els)
                        for (const h2::HitBox& b : e.hits)
                            if (const h2::WinHit w = h2::WinHitOf(b.subject); b.kind == h2::ActionKind::Window && w.window == d.page && w.part == h2::kPartRow && w.index == h2::SlimIndex(c.focus, -1))
                                at = b;
                    return at;
                };
                const h2::HitBox few = stands(false, 30), all = stands(true, 30), still = stands(true, 30), back = stands(false, 30);
                const float high = few.y1 - few.y0;
                CHECK(high > 0 && all.y1 > all.y0 && still.y0 == all.y0);
                if (known)
                    CHECK(fabsf(all.y0 - few.y0) <= high / 2 + 1 && fabsf(back.y0 - few.y0) <= high / 2 + 1);
                else if (sz.first == 1920)
                    CHECK(all.y0 - few.y0 > high);
                const h2::HitBox end = stands(true, 0), fits = stands(false, 0); // (its last row: nothing to scroll by)
                CHECK(end.y1 > end.y0 && fits.y1 > fits.y0);
            }
}

// a docked page whose list in hand grows (h2_winlook.h handGrow, the maintainer 17 Dec 19:44; here twice the shipped share), the hand to the other side: the widths
// go over in handMs and then stand, the page's outer edges, the card's width, the gaps and every row's height the same in each frame,
// a press meaning what is drawn there; a change in the middle of it turns round with no jump; at once with the motion reduced
void DockedGrow(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    look.handGrow = 0.2f;
    h2::FrameIn in = base;
    in.windows = &look;
    struct Page // the two lists and the card between them, and the first row of each list
    {
        h2::HitBox pane[3], row[2];
    };
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1920, 1080}, {2560, 1080}})
    {
        h2::Model m;
        CHECK(LoadFixture("dock_live_equipment", m) && !m.windows.empty() && m.windows[0].lists.size() == 2);
        if (m.windows.empty() || m.windows[0].lists.size() != 2)
            return;
        m.given.W = sz.first, m.given.H = sz.second, m.given.motion = 0;
        std::vector<h2::WinList>& lists = m.windows[0].lists;
        h2::Frame fr;
        auto build = [&] {
            m.given.t += 1 / 60.0;
            CHECK(fr.Build(m, in, why));
            Page p;
            if (const h2::ElementOut* e = fr.Find("window0"))
                for (const h2::HitBox& b : e->hits)
                {
                    const h2::WinHit h = h2::WinHitOf(b.subject);
                    if (h.part == h2::kPartList && h.at < 2)
                        p.pane[2 * h.at] = b;
                    else if (h.part == h2::kPartCard)
                        p.pane[1] = b;
                    else if (h.part == h2::kPartRow && !h.index && h.at < 2)
                        p.row[h.at] = b;
                }
            return p;
        };
        auto hand = [&](int side) { lists[0].resting = side != 0, lists[1].resting = side != 1; };
        auto wide = [](const h2::HitBox& b) { return b.x1 - b.x0; };
        hand(1);
        const Page right = build();
        // (by the look's share, or by less where the other's tabs, with the signs at their ends, fill it from side to side: `filled`, below; 1.31 times at 800x600)
        const bool share = wide(right.pane[2]) > 1.4f * wide(right.pane[0]);
        CHECK(wide(right.pane[2]) >= 1.25f * wide(right.pane[0]) && wide(right.pane[2]) < 1.6f * wide(right.pane[0]) && (share || sz.first == 800));
        build();
        CHECK(fr.cost.sent <= h2::CostBar::unchangedSent);
        // (each frame on the way)
        auto holds = [&](const Page& p) {
            CHECK(p.pane[0].x0 == right.pane[0].x0 && p.pane[2].x1 == right.pane[2].x1 && wide(p.pane[1]) == wide(right.pane[1]));
            CHECK(p.pane[1].x0 - p.pane[0].x1 == right.pane[1].x0 - right.pane[0].x1 && p.pane[2].x0 - p.pane[1].x1 == right.pane[2].x0 - right.pane[1].x1);
            for (int i = 0; i < 2; ++i)
                CHECK(p.row[i].y0 == right.row[i].y0 && p.row[i].y1 == right.row[i].y1 && p.row[i].x0 > p.pane[2 * i].x0 && p.row[i].x1 < p.pane[2 * i].x1);
            h2::Action a;
            CHECK(fr.Press(p.row[0].x1 - 2, p.row[0].y0 + 2, a) && h2::WinHitOf(a.subject).part == h2::kPartRow && h2::WinHitOf(a.subject).at == 0);
            CHECK(fr.Press(p.row[1].x0 + 2, p.row[1].y0 + 2, a) && h2::WinHitOf(a.subject).part == h2::kPartRow && h2::WinHitOf(a.subject).at == 1);
            CHECK(!fr.cost.atlasGrew && fr.cost.draws <= h2::CostBar::draws);
        };
        hand(0);
        Page was = right, p = right;
        int frames = 0;
        float most = 0;
        for (; frames < 60; ++frames)
        {
            p = build();
            if (fr.cost.sent <= h2::CostBar::unchangedSent)
                break;
            holds(p);
            CHECK(p.pane[0].x1 >= was.pane[0].x1);
            most = std::max(most, p.pane[0].x1 - was.pane[0].x1), was = p;
        }
        CHECK(frames >= 8 && frames <= 13); // (180 ms)
        CHECK(wide(p.pane[0]) == wide(right.pane[2]) && wide(p.pane[2]) == wide(right.pane[0]));
        if (const h2::ElementOut* e = share ? nullptr : fr.Find("window0"))
        {
            float x0 = 1e9f, x1 = 0;
            for (const h2::HitBox& b : e->hits)
                if (const h2::WinHit h = h2::WinHitOf(b.subject); h.part == h2::kPartFilter && h.at == 1)
                    x0 = std::min(x0, b.x0), x1 = std::max(x1, b.x1);
            const bool filled = x1 > 0 && fabsf((x0 - p.pane[2].x0) - (p.pane[2].x1 - x1)) <= 3;
            CHECK(filled);
            if (!filled)
                printf("  GROW %dx%d: the tabs %.1f to %.1f in the pane %.1f to %.1f\n", sz.first, sz.second, x0, x1, p.pane[2].x0, p.pane[2].x1);
        }
        // (and turned round in the middle of it: from where it is)
        hand(1), was = build(), was = build(), was = build();
        CHECK(was.pane[0].x1 < p.pane[0].x1 && was.pane[0].x1 > right.pane[0].x1);
        hand(0);
        for (int i = 0; i < 60; ++i)
        {
            const Page q = build();
            holds(q);
            CHECK(fabsf(q.pane[0].x1 - was.pane[0].x1) <= most + 1);
            was = q;
        }
        CHECK(was.pane[0].x1 == p.pane[0].x1 && fr.cost.sent <= h2::CostBar::unchangedSent);
        m.given.motion = 1, hand(1);
        CHECK(build().pane[0].x1 == right.pane[0].x1);
    }
}
// the same page's card folded (WinCard::folded) and opened: its height goes over and then stands, its sides and the lists never move,
// the view it leaves free is the scene's; folded it stands as high for another thing; at once with the motion reduced. The row a place
// is chosen for (kMarkPlacing) breathes and sends nothing
void DockedFold(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1920, 1080}})
    {
        h2::Model m;
        CHECK(LoadFixture("dock_live_equipment", m) && !m.windows.empty() && m.windows[0].cards.size() == 1 && !m.windows[0].lists.empty());
        if (m.windows.empty() || m.windows[0].cards.empty() || m.windows[0].lists.empty() || m.windows[0].lists[0].rows.empty())
            return;
        m.given.W = sz.first, m.given.H = sz.second, m.given.motion = 0;
        h2::WinCard& card = m.windows[0].cards[0];
        h2::Frame fr;
        h2::HitBox box, view, list;
        auto build = [&](double dt) {
            m.given.t += dt, box = view = list = {};
            CHECK(fr.Build(m, in, why));
            if (const h2::ElementOut* e = fr.Find("window0"))
                for (const h2::HitBox& b : e->hits)
                {
                    const h2::WinHit h = h2::WinHitOf(b.subject);
                    if (h.part == h2::kPartCard)
                        box = b;
                    else if (h.part == h2::kPartView)
                        view = b;
                    else if (h.part == h2::kPartList && !h.at)
                        list = b;
                }
        };
        card.folded = false, build(0);
        const h2::HitBox whole = box, side = list;
        CHECK(view.x1 <= view.x0); // (a whole card leaves none)
        card.folded = true;
        float was = whole.y1 - whole.y0;
        int frames = 0;
        for (; frames < 60; ++frames)
        {
            build(1 / 60.0);
            if (frames && fr.cost.sent <= h2::CostBar::unchangedSent)
                break;
            CHECK(box.y1 - box.y0 <= was + 1 && box.x0 == whole.x0 && box.x1 == whole.x1 && list.x0 == side.x0 && list.x1 == side.x1);
            CHECK(!fr.cost.atlasGrew && fr.cost.draws <= h2::CostBar::draws);
            was = box.y1 - box.y0;
        }
        CHECK(frames > 3 && frames < 60 && was < 0.8f * (whole.y1 - whole.y0));
        CHECK(view.x1 > view.x0 && view.y1 > view.y0 && (view.y1 <= box.y0 + 1 || view.y0 >= box.y1 - 1));
        const h2::HitBox shut = box;
        card.paras.clear(), card.name.s = L"ANOTHER"; // (another thing in hand: as high)
        build(1 / 60.0), build(1);
        CHECK(box.y0 == shut.y0 && box.y1 == shut.y1);
        m.windows[0].lists[0].rows[0].marks |= h2::kMarkPlacing;
        build(1 / 60.0);
        for (int i = 0; i < 12; ++i)
        {
            build(h2::kPlacingS / 12);
            CHECK(fr.cost.sent <= h2::CostBar::unchangedSent);
        }
        m.given.motion = 1, card.folded = false, build(1 / 60.0);
        CHECK(box.y1 - box.y0 > shut.y1 - shut.y0);
        build(1 / 60.0);
        CHECK(fr.cost.sent <= h2::CostBar::unchangedSent);
    }
}
} // namespace

// the panels grow and shrink as a transition (h2_grow.h, the maintainer 17 Dec 03:11): three hostiles gone, the contact list's drawn top
// goes down frame by frame and its foot stands, inside GrowBar and with no draw more; there it is vertex for vertex the list as a frame
// that never moved paints it, and the next frame sends nothing. One that comes and goes does not move it; motion reduced: at once
void Growing(const h2::Model& fight, const h2::FrameIn& in)
{
    h2::Model m = fight;
    std::string why;
    h2::Frame fr;
    auto build = [&](h2::Frame& f, double dt) {
        m.given.t += dt;
        return f.Build(m, in, why);
    };
    auto gone = [&](int n, bool is) {
        for (int i = 0; i < n; ++i)
            m.contacts[static_cast<size_t>(i)].solar.Set(is);
    };
    auto top = [](const h2::Frame& f) { // (the highest of what is drawn of its panel's body)
        float y = 1e9f;
        if (const h2::ElementOut* e = f.Find("list"))
            for (const h2::V& v : e->kept.v[h2::kLDim])
                y = std::min(y, v.y);
        return y;
    };
    const double dt = 1 / 60.0;
    CHECK(m.contacts.size() >= 6 && build(fr, dt) && build(fr, dt));
    const float was = top(fr), box = fr.Find("list")->y0;
    const size_t draws = fr.cost.draws;
    gone(3, true);
    CHECK(build(fr, dt));
    const float to = fr.Find("list")->y0;
    CHECK(to > box + 10);
    float at = top(fr);
    CHECK(at > was && at < was + (to - box) - 5);
    int frames = 0;
    for (; frames < 60 && fr.Find("list")->grow.by.On(); ++frames)
    {
        CHECK(fr.cost.sent <= h2::GrowBar::sent && fr.cost.draws <= draws);
        CHECK(build(fr, dt) && top(fr) >= at - 0.01f);
        at = top(fr);
    }
    CHECK(frames > 8 && frames < 40 && build(fr, dt) && fr.cost.sent <= h2::CostBar::unchangedSent);
    h2::Frame still;
    CHECK(still.Build(m, in, why));
    const h2::ElementOut *a = fr.Find("list"), *b = still.Find("list");
    for (int L = 0; L < h2::kLayers; ++L)
    {
        CHECK(a->kept.v[L].size() == b->kept.v[L].size() && a->words.v[L].size() == b->words.v[L].size());
        for (size_t i = 0; i < std::min(a->kept.v[L].size(), b->kept.v[L].size()); ++i)
            CHECK(a->kept.v[L][i].x == b->kept.v[L][i].x && a->kept.v[L][i].y == b->kept.v[L][i].y);
    }
    // (it comes and goes every 0.1 s: opened once, then held)
    gone(3, false);
    for (int i = 0; i < 60; ++i)
        CHECK(build(fr, dt));
    const float open = fr.Find("list")->y0;
    m.contacts[0].solar.Set(true), m.contacts[1].solar.Set(true), m.contacts[2].solar.Set(true);
    CHECK(build(fr, dt) && fr.Find("list")->y0 > open); // (nothing asked for the room anew for a while: it closes at once)
    for (int i = 0; i < 10; ++i)
    {
        gone(3, i & 1);
        for (int k = 0; k < 6; ++k)
            CHECK(build(fr, dt) && fr.Find("list")->y0 == open);
    }
    m.given.motion = 1, gone(3, false);
    h2::Frame less;
    CHECK(build(less, dt) && build(less, dt));
    gone(3, true);
    CHECK(build(less, dt) && less.Find("list")->fresh && build(less, dt) && !less.Find("list")->fresh);
}
// the list, the card and the Neural Net, every frame inside GrowBar and at rest after; a row under the Neural Net's spoken line goes down
// with the outline, never back, as far as it was painted; a clock gone back ends a hold; a size kept costs a later panel nothing
// The held modifier's drawers in calm flight, the HUD asleep (hud_fade on): each panel with an open drawer is awake while the layer
// is shown and asleep again after it, no other; the autopilot's chip comes down and goes back up, never gone at once (OW 2530); and
// the weapons box stands with its right edge for its drawer's time alone, the way back with it
void LayerWakes(const h2::FrameIn& base)
{
    const h2::EdgesLook edges = TalkLook();
    const h2::LbLook lb;
    h2::FrameIn in = base;
    in.edges = &edges, in.lb = &lb, in.buttons = true;
    h2::Model m;
    std::string why, text;
    for (const char* name : {"calm", "edges", "lb_map1", "asleep"})
    {
        std::string one;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
        text += one + "\n";
    }
    CHECK(h2text::Read(text, m, why));
    h2::SitCarry none;
    m.given.situation = h2::SituationOf(m, none);
    m.input.family.Set(h2::kPadXbox);
    m.pad.shown.Set(false);
    CHECK(h2::SitPeace(m.given.situation) && m.given.wake == 0);
    h2::Frame fr;
    auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60 + 0.5); ++i)
        {
            m.given.t += 1 / 60.0;
            if (!fr.Build(m, in, why))
                return false;
        }
        return true;
    };
    CHECK(run(1.5));
    const h2::ElementOut *box = fr.Find("weapons"), *nn = fr.Find("nn"), *ship = fr.Find("ownship"), *chip = fr.Find("lbtop");
    CHECK(box->shown && nn->shown && !(box->light > 0) && !(nn->light > 0) && !chip->shown);
    m.pad.shown.Set(true);
    CHECK(run(0.05) && box->grow.fromRight && chip->shown && chip->light < 1 && chip->grow.now[1] < chip->grow.to[1] - 1);
    CHECK(run(1.5));
    if (!(box->light == 1 && nn->light == 1))
        printf("  the layer shown: weapons light %.2f drawer %.0f, nn light %.2f drawer %.0f\n", box->light, box->drawer, nn->light, nn->drawer);
    CHECK(box->drawer > 0 && nn->drawer > 0 && box->light == 1 && nn->light == 1 && !(ship->light > 0) && chip->light == 1);
    const float stood = chip->grow.now[1];
    m.pad.shown.Set(false);
    CHECK(run(0.05) && !(box->drawer > 0) && box->grow.fromRight && box->light > 0);
    CHECK(!chip->shown && chip->leaving && chip->light > 0 && chip->grow.now[1] < stood);
    CHECK(run(1.5) && !box->grow.fromRight && !chip->leaving && !(box->light > 0) && !(nn->light > 0));
}
// A DRAWER THAT SHUTS GOES BACK WITH WHAT IT HELD (OW 2530; h2_grow.h): the card's, the Neural Net panel's and the weapons box's, that one with the
// weapon groups' editor in it too, let go after a while and after a moment: words and inks in it for as long as half of it is still out, none past
// the outline as it is drawn, nothing of it once it is back, and the panel as it was before
void DrawersShut(const h2::FrameIn& base)
{
    const h2::EdgesLook edges = TalkLook();
    const h2::LbLook lb;
    h2::FrameIn in = base;
    in.edges = &edges, in.lb = &lb, in.buttons = true;
    std::string why;
    h2::Model fight;
    for (const char* name : {"lb_fight", "edges", "lb_map1", "groups_ten"})
    {
        std::string one;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
        CHECK(!strcmp(name, "lb_fight") ? h2text::Read(one, fight, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, fight, why));
    }
    const h2::GroupEdit editor = fight.pad.groupEdit;
    for (const auto& wh : {std::pair<int, int>{1920, 1080}, {1280, 1024}})
        for (const bool groups : {false, true})
            for (const int held : {60, 10})
                for (const char* id : {"weapons", "nn", "card"})
                {
                    if (groups && strcmp(id, "weapons"))
                        continue;
                    h2::Model m = fight;
                    m.given.W = wh.first, m.given.H = wh.second, m.given.situation = h2::kSitCombat, m.input.family.Set(h2::kPadXbox);
                    h2::Frame f;
                    size_t before = 0;
                    float open[4] = {}, shut[4] = {};
                    int halves = 0, empty = 0, past = 0;
                    for (int i = 0; i < 90 + held + 120; ++i)
                    {
                        const bool out = i >= 90 && i < 90 + held;
                        m.pad.shown.Set(out && !groups), m.given.t += 1 / 60.0;
                        m.pad.groupEdit = out && groups ? editor : h2::GroupEdit();
                        m.pad.groupEdit.open.Set(out && groups);
                        CHECK(f.Build(m, in, why));
                        const h2::ElementOut& e = *f.Find(id);
                        const h2::Growth& g = e.grow;
                        if (i == 89)
                            before = e.kept.Count(), std::copy(g.now, g.now + 4, shut);
                        if (i == 89 + held)
                        {
                            std::copy(g.now, g.now + 4, open);
                            CHECK(e.drawer > 0);
                        }
                        if (i < 90 + held)
                            continue;
                        // (what of the drawer is still out: its box between the outline's edge and the panel's own)
                        const bool right = !strcmp(id, "nn");
                        const float x0 = right ? shut[2] : g.now[0], x1 = right ? g.now[2] : shut[0], all = right ? open[2] - shut[2] : shut[0] - open[0];
                        size_t inside = 0;
                        for (const int L : {static_cast<int>(h2::kLInk), static_cast<int>(h2::kLWords)})
                            for (const h2::V& v : e.kept.v[L])
                            {
                                inside += v.x > x0 && v.x < x1 && v.y > g.now[1] && v.y < g.now[3];
                                past += v.x < g.now[0] - 1 || v.x > g.now[2] + 1;
                            }
                        if (all > 8 && x1 - x0 > all / 2)
                            ++halves, empty += !inside;
                    }
                    const h2::ElementOut& e = *f.Find(id);
                    if (!halves || empty || past || e.kept.Count() != before)
                        printf("  the drawer of %s at %dx%d, %s, held %d frames: %d frames half out, %d of them empty, %d corners past the outline; %zu vertices after, %zu before\n", id, wh.first, wh.second,
                               groups ? "the weapon groups" : "LB", held, halves, empty, past, e.kept.Count(), before);
                    CHECK(halves > 0 && !empty && !past && e.kept.Count() == before && !e.grow.drawer.Count());
                }
}
// THE WAY OF WHAT MOVES (core/ui/ease.h Glide): there in its time, whatever the frames, its first step the least
void SoftWay()
{
    float at = 1, speed = 0, one = 1, v = 0;
    uiease::Glide(at, speed, 0, 1 / 60.0f);
    CHECK(at > 0.9f);
    for (int i = 1; i < 12; ++i)
        uiease::Glide(at, speed, 0, 1 / 60.0f);
    CHECK(at > 0.03f && at < 0.07f); // (~95 % in 0.2 s)
    uiease::Glide(one, v, 0, 0.2f);
    CHECK(fabsf(one - at) < 1e-3f);
}
// ANOTHER TARGET, AND A MARK THAT LEAVES (the maintainer, 23 Dec 2026: every coming and going): the card's words and figures cross with the last one's,
// a waypoint's marks no more there go from where they stood, each over its family's time and nothing of them after it
void WhatLeaves(const h2::FrameIn& base)
{
    const h2::TravelLook travel;
    h2::FrameIn in = base;
    in.travel = &travel;
    h2::Model m;
    std::string why;
    CHECK(LoadFixture("fight", m));
    m.given.motion = 0, m.travel.ways.clear();
    h2::Frame fr;
    const auto run = [&](int frames) {
        bool built = true;
        for (int i = 0; i < frames && built; ++i)
            m.given.t += 1 / 60.0, built = fr.Build(m, in, why);
        return built;
    };
    CHECK(run(40));
    const h2::ElementOut& card = *fr.Find("card");
    CHECK(card.shown && card.grow.crossWords >= 1 && !card.grow.wordsGone.lists.Count());
    m.target.id.Set(m.target.id.v + 1000); // (another of the same name: its figures are its own)
    CHECK(run(2));
    CHECK(card.grow.crossWords < 1 && card.grow.wordsGone.lists.Count() > 0 && card.slotsUsed > 0);
    for (size_t i = 0; i < card.slotsUsed; ++i)
        CHECK(card.slots[i].fade < 0.3f * card.light);
    CHECK(run(18) && card.grow.crossWords >= 1 && !card.grow.wordsGone.lists.Count());
    for (size_t i = 0; i < card.slotsUsed; ++i)
        CHECK(card.slots[i].fade == card.light);
    // (through several at once: the card's words and ship never dark, what goes and what comes at one light together, the last one's own at the end)
    for (int i = 0; i < 30; ++i)
    {
        if (i % 4 == 0)
            m.target.id.Set(m.target.id.v + 1);
        const float was = card.grow.lit[5];
        const uint64_t from = card.says;
        CHECK(run(1) && (card.grow.crossWords >= 1 || card.grow.wordsGone.lists.Count() > 0));
        const float step = card.grow.lit[5] - was;
        CHECK(card.says == from ? step > 0 || was == 1 : card.grow.wordsGone.is != card.says);
        CHECK(card.grow.wordsWere.lists.Count() == 0);
    }
    CHECK(run(18) && card.grow.lit[5] == 1 && card.says == m.target.id.v);
    m.aim.tx.Set(0.4f), m.aim.ty.Set(0.4f);
    CHECK(run(30) && fr.Find("travel")->left.Count() == 0);
    m.target.id.Set(m.target.id.v + 1);
    CHECK(run(2) && fr.Find("travel")->left.Count() > 0);
    for (uint64_t k = 1; k < 2000 && !fr.atlas.ProfilesFull(); ++k) // (the atlas made anew: nothing painted with the old one stays)
        fr.atlas.Profile(0xABCD0000 + k, 0, 1, [](float, const float*) { return 1.0f; }, nullptr, 0, 0);
    CHECK(run(1) && fr.cost.atlasRepaint > 0 && fr.Find("travel")->left.Count() == 0 && run(18));
    const auto marks = [&] {
        size_t n = 0;
        const h2::ElementOut& e = *fr.Find("travel");
        for (size_t i = 0; i < e.slotsUsed; ++i)
            n += e.slots[i].v.Count();
        return n;
    };
    const size_t none = marks();
    h2::Way w;
    w.kind.Set(h2::kWayWaypoint), w.id.Set(77), w.x.Set(0.36f), w.y.Set(0.4f), w.range.Set(12000), w.name.Set(L"Waypoint");
    m.travel.ways.push_back(w);
    CHECK(run(30) && marks() > none);
    m.travel.ways.clear();
    CHECK(run(8) && marks() > none && run(10) && marks() == none);
}
// EVERY DRAWER THAT LB OPENS, and the weapon groups', on the one course (OW 2611; the maintainer, 23 Dec 2026: "all transitions and fades smoothened
// out, LB stuff included"): the outline and what it holds together, no step over the set share of its depth or its light in any frame, the first
// the least; let go half way it turns round from where it is; fades alone with the motion reduced, at once with none
void DrawersCourse(const h2::FrameIn& base)
{
    const h2::EdgesLook edges = TalkLook();
    const h2::LbLook lb;
    h2::FrameIn in = base;
    in.edges = &edges, in.lb = &lb, in.buttons = true;
    std::string why;
    h2::Model fight;
    for (const char* name : {"lb_fight", "edges", "lb_map1", "groups_ten"})
    {
        std::string one;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
        CHECK(!strcmp(name, "lb_fight") ? h2text::Read(one, fight, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, fight, why));
    }
    const h2::GroupEdit editor = fight.pad.groupEdit;
    float most = 0, first = 0;
    for (const int motion : {0, 1, 2})
        for (const bool groups : {false, true})
            for (const int held : {60, 4})
                for (const char* id : {"weapons", "nn", "card"})
                {
                    if (groups && strcmp(id, "weapons"))
                        continue;
                    h2::Model m = fight;
                    m.given.W = 1920, m.given.H = 1080, m.given.situation = h2::kSitCombat, m.given.motion = motion, m.input.family.Set(h2::kPadXbox);
                    h2::Frame f;
                    float light = 0, out[2] = {}, turn = 0;
                    for (int i = 0; i < 90 + held + 60; ++i)
                    {
                        const bool open = i >= 90 && i < 90 + held;
                        m.pad.shown.Set(open && !groups), m.given.t += 1 / 60.0;
                        m.pad.groupEdit = open && groups ? editor : h2::GroupEdit(), m.pad.groupEdit.open.Set(open && groups);
                        CHECK(f.Build(m, in, why));
                        const h2::ElementOut& e = *f.Find(id);
                        const h2::ElementOut::Slide& s = e.slide;
                        const float now[2] = {fabsf(s.out[0]) + fabsf(s.out[2]), fabsf(s.out[1])}, deep[2] = {fabsf(s.deep[0]) + fabsf(s.deep[2]), fabsf(s.deep[1])};
                        if (i == 90 + held)
                            turn = light;
                        for (int k = 0; k < 2; ++k)
                        {
                            CHECK(motion || fabsf(now[k] - out[k]) <= 0.19f * deep[k] + 1);
                            most = motion || !(deep[k] > 20) ? most : std::max(most, fabsf(now[k] - out[k]) / deep[k]);
                            CHECK(motion == 0 || now[k] == 0 || now[k] == deep[k]);
                            out[k] = now[k];
                        }
                        CHECK(motion == 2 || fabsf(s.light - light) <= 0.19f);
                        first = motion == 0 && i == 90 ? std::max(first, s.light) : first;
                        light = s.light;
                        CHECK(open || i < 90 || light <= turn);
                        CHECK(motion < 2 || light == (open ? 1.0f : 0.0f));
                        // (the outline is where the drawer's edge is, and what the drawer holds no brighter than its light)
                        if (!strcmp(id, "card") || !strcmp(id, "nn"))
                            CHECK(fabsf((e.grow.now[2] - e.grow.now[0]) - (e.grow.shell[2] - e.grow.shell[0]) - now[0]) < 1.1f);
                        if (i == 89 + held)
                            CHECK(held < 30 ? light > 0 && (motion == 2 || light < 0.6f) : light == 1 && deep[0] > 0);
                    }
                    CHECK(light == 0 && out[0] == 0 && out[1] == 0 && !f.Find(id)->grow.drawer.Count());
                }
    CHECK(first < 0.05f);
    if (g_test.verbose)
        printf("  the LB drawers: at most %.3f of their depth a frame, %.3f of their light in the first\n", most, first);
}
// WHO SPEAKS IS A DRAWER (the maintainer, 21 Dec 2026 16:43: "a drawer for an existing panel at the top center if one exists, or a drawer
// from the top center screen edge if no panel is there"; h2_elements.h drawerDown): with the maneuver row its top on that row's foot
// and as wide, else its top on the screen's edge; it comes out of that edge and goes back, nothing of it ever over the edge nor
// its light far under its foot; the head that speaks never stands alone while it goes
void SpokenDrawer(const h2::FrameIn& base)
{
    h2::EdgesLook edges;
    h2::HouseForm house = h2::BaseForm(); // (a house whose ornaments reach outside its outline)
    for (h2::PanelForm* f : {&house.left, &house.generic})
        f->reach[0] = f->reach[2] = 5, f->reach[1] = 3, f->reach[3] = 9;
    house.key = 77;
    h2::Look look = *base.look;
    look.form = &house;
    h2::FrameIn in = base;
    in.edges = &edges, in.look = &look;
    for (const bool bar : {false, true})
    {
        h2::Model m;
        std::string why, text;
        for (const char* name : {"calm", "edges", "speaking", "comm", "keyboard", "maneuvers"})
        {
            if (!bar && !strcmp(name, "keyboard"))
                break;
            std::string one;
            h2text::Overlay over;
            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
            CHECK(text.empty() ? h2text::Read(text = one, m, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, m, why));
        }
        h2::ChatLine line = m.edges.spoken.front();
        line.live.Set(2);
        m.edges.spoken.clear(), m.comm.head.SetNone();
        h2::Frame fr;
        double said = -1;
        const h2::ElementOut *spoken = nullptr, *row = nullptr;
        // (as drawn: nothing over its edge, its light no further under its foot than when it stands)
        float edge = 0, reach = 0;
        auto run = [&](double seconds) {
            for (int i = 0; i < static_cast<int>(seconds * 60 + 0.5); ++i)
            {
                m.given.t += 1 / 60.0;
                if (said >= 0)
                    line.age.Set(static_cast<float>(m.given.t - said)), m.edges.spoken.assign(1, line);
                if (!fr.Build(m, in, why))
                    return false;
                spoken = fr.Find("spoken"), row = fr.Find("maneuvers");
                CHECK(!(fr.Find("comm")->shown && spoken->Drawn()));
                if (bar && said >= 0) // (the bar's one outline round both, open or on its way: never over its own foot, never over what the drawer holds)
                    CHECK(row->down == (spoken->Drawn() || spoken->shown ? spoken->slide.out[3] : row->down) && row->grow.now[3] >= row->y1 - 0.6f && (!spoken->Drawn() || row->grow.now[3] - row->reach[3] >= spoken->grow.now[3] - 0.6f));
                if (!spoken->Drawn() || !spoken->grow.has || (bar && fabsf(spoken->grow.now[3] - spoken->y1) < 1)) // (standing, its head's light may lie on the bar's glass)
                    continue;
                float top = 1e9f, foot = -1e9f;
                for (const h2::V& v : spoken->kept.v[h2::kLLight])
                    top = std::min(top, v.y), foot = std::max(foot, v.y);
                CHECK(spoken->kept.v[h2::kLLight].empty() || (top >= edge - 0.6f && (!(reach > 0) || foot <= spoken->grow.now[3] + reach + 1)));
            }
            return true;
        };
        CHECK(run(1) && !spoken->shown && row->shown == bar);
        // (the OUTLINE's foot, over its house's ornaments: OW 2607, 2608)
        CHECK(!bar || (row->reach[0] > 0 && row->reach[2] > 0 && row->reach[3] > 0));
        // (... joined to it, OW 2609-2611: from just over that foot, the bar's own outline going down round it and back)
        edge = bar ? row->y1 - row->reach[3] - roundf(10 * row->u) : 0.0f;
        CHECK(!bar || row->down == 0);
        said = m.given.t, m.comm.head.Set(100);
        // (its light comes with it, joined to a panel too - a share on top of that one's, OW 2610, 2611: at full light at once until 23 Dec 2026
        // 04:57, "we lost the smooth fade/transition when a comm panel opens or closes, it'd be nice to have it back")
        CHECK(run(0.05) && spoken->shown && spoken->grow.fromFoot && spoken->light > 0 && spoken->light < 0.5f && spoken->grow.now[3] < spoken->grow.to[3] - 1);
        CHECK(run(1.5) && spoken->light == 1 && spoken->grow.now[3] == spoken->y1 && spoken->y0 == edge);
        CHECK(!bar || (fabsf(spoken->x0 - row->x0 - row->reach[0]) < 0.6f && fabsf(spoken->x1 - row->x1 + row->reach[2]) < 0.6f));
        CHECK(!bar || (fabsf(row->y1 + row->down - row->reach[3] - spoken->y1) < 0.1f && row->grow.now[3] == row->y1 + row->down && row->pass == spoken->pass));
        float foot = 0;
        for (const h2::V& v : spoken->kept.v[h2::kLLight])
            foot = std::max(foot, v.y);
        reach = foot - spoken->y1;
        CHECK(bar || reach > 0);
        const float stood = spoken->grow.now[3];
        CHECK(run(0.55) && !spoken->shown && spoken->leaving && spoken->light > 0 && spoken->grow.now[3] < stood && spoken->grow.now[1] == edge);
        // (the portrait goes with its drawer: still drawn, cut at the edge as the rest)
        CHECK(spoken->HostDrawn() && spoken->hostDrawn > 0 && std::any_of(fr.plan.begin(), fr.plan.end(), [](const h2::Draw& d) { return d.tex != 0; }));
        CHECK(run(0.8) && !spoken->Drawn() && (!bar || row->grow.now[3] == row->y1));
        if (!bar)
            continue;
        // (the maneuver row turned off by the player: no panel is there, so out of the screen's edge, in a frame of its own; on again, joined again)
        m.given.partsOff = static_cast<int>(hudparts::Read("man").off);
        edge = reach = 0, said = -1, m.edges.spoken.clear(), m.comm.head.SetNone();
        CHECK(run(1) && !row->shown);
        line.age.Set(1), m.edges.spoken.assign(1, line);
        auto second = [&] {
            bool built = true;
            for (int i = 0; i < 60 && built; ++i)
                m.given.t += 1 / 60.0, built = fr.Build(m, in, why);
            return built;
        };
        CHECK(second() && spoken->shown && spoken->y0 == 0 && spoken->joins == 0 && !spoken->hangsFrom && row->down == 0);
        m.given.partsOff = 0;
        CHECK(second() && row->shown && spoken->shown && spoken->joins > 0 && row->down > 0);
    }
}
// ... AND ITS COURSE (the maintainer, 23 Dec 2026 04:57): how far it is out and its light go together, slow at both ends, from wherever they are:
// no step over an eighth of its depth and a little in any frame, in, out, round again before it is shut, from one speaker to the next and as a
// skipped scene takes its line; the panel it hangs from painted at that height (never stretched) and never dimmer for it
void SpokenCourse(const h2::FrameIn& base)
{
    const h2::EdgesLook edges;
    h2::FrameIn in = base;
    in.edges = &edges;
    h2::Model m;
    std::string why, text;
    for (const char* name : {"calm", "edges", "speaking", "comm", "keyboard", "maneuvers"})
    {
        std::string one;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
        CHECK(text.empty() ? h2text::Read(text = one, m, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, m, why));
    }
    h2::ChatLine line = m.edges.spoken.front();
    m.edges.spoken.clear(), m.comm.head.SetNone();
    h2::Frame fr;
    double said = -1;
    float out = 0, light = 0, most = 0, dim = 0;
    const h2::ElementOut *spoken = nullptr, *row = nullptr;
    auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i)
        {
            m.given.t += 1 / 60.0;
            if (said >= 0)
                line.age.Set(static_cast<float>(m.given.t - said)), m.edges.spoken.assign(1, line);
            if (!fr.Build(m, in, why))
                return false;
            spoken = fr.Find("spoken"), row = fr.Find("maneuvers");
            const float now = spoken->slide.out[3], deep = std::max({1.0f, spoken->slide.was[3], spoken->slide.to[3]}), lit = spoken->Drawn() ? spoken->light : 0;
            if (m.given.motion == 0)
            {
                most = std::max(most, fabsf(now - out) / deep), dim = std::max(dim, fabsf(lit - light));
                CHECK(fabsf(now - out) <= 0.15f * deep + 1 && fabsf(lit - light) <= 0.15f);
            }
            out = now, light = lit;
            CHECK(row->shown && row->light == 1 && row->down == now && row->grow.by.ey == 0 && lit <= row->light);
            CHECK(!spoken->Drawn() || !spoken->grow.has || fabsf(spoken->grow.now[3] - (row->y1 - row->reach[3] + now)) < 1.1f);
            CHECK(!(fr.Find("comm")->shown && spoken->Drawn())); // (never the head a second time)
            for (const h2::Draw& d : fr.plan) // (its outline, head and words at one light)
                CHECK(d.element < 0 || &fr.els[static_cast<size_t>(d.element)] != spoken || d.wash || fabsf(d.light - lit) < 1e-4f);
        }
        return true;
    };
    auto says = [&](const wchar_t* who, const wchar_t* words, float live) { line.who.Set(who), line.text.Set(words), line.live.Set(live), said = m.given.t; };
    const wchar_t* const three = L"That's the Donau, Admiral Schultzky's flagship. He's visiting Manhattan to attend a high-level meeting with President Jacobi, and nobody is to come near her until he has gone aboard again. Keep your distance, all of you, and stay in formation behind me.";
    CHECK(run(30) && !spoken->Drawn() && out == 0);
    says(L"King", three, 1), m.comm.head.Set(100);
    CHECK(run(2) && light < 0.1f && out < 0.1f * spoken->slide.to[3]); // (no step as it starts)
    CHECK(run(10) && light > 0.85f && out > 0.8f * spoken->slide.to[3] && run(5) && light == 1 && fabsf(out - (spoken->y1 - spoken->hangsY)) < 0.01f); // (over h2::kDrawerIn)
    const float tall = out;
    CHECK(run(51) && !spoken->shown && spoken->leaving && light > 0.3f && light < 1 && out > 0.3f * tall && run(12) && !spoken->Drawn() && row->down == 0);
    // (another line as it closes: out again from where it is, no way back first)
    said = -1, m.edges.spoken.clear(), says(L"King", three, 1);
    CHECK(run(68) && !spoken->shown && spoken->leaving);
    float turn = out;
    CHECK(turn > 0 && turn < tall);
    says(L"Juni", L"Trent, are you there?", 3);
    CHECK(run(1) && spoken->shown && out > turn - 0.15f * tall); // (the step under way ends)
    turn = out;
    for (int i = 0; i < 40; ++i)
        CHECK(run(1) && spoken->shown && out >= std::min(turn, spoken->slide.to[3]) - 1.1f);
    CHECK(light == 1 && fabsf(out - spoken->slide.to[3]) < 0.01f && out < tall);
    // (one after another: it never shuts between them; the last one's words, name and face go, then his come (the maintainer, 23 Dec 2026: "a fade out
    // and then fade in whenever a comm panel switches characters"), out over h2::kDrawerOut, in over h2::kDrawerIn, no two at once, empty no longer than the turning point)
    turn = out, says(L"King", three, 3);
    float came = 0;
    int crossed = 0, none = 0, going = 0;
    for (int i = 0; i < 36; ++i)
    {
        CHECK(run(1) && spoken->shown && light == 1 && out >= turn - 1.1f);
        const h2::Growth& g = spoken->grow;
        CHECK(g.lit[1] >= came && g.lit[1] - came <= 0.19f && g.lit[2] == g.lit[1]);
        CHECK((g.lit[1] < 1) == (g.drawer.Count() > 0) && (g.lit[2] < 1) == (g.face.Count() > 0) && (spoken->hostGone > 0) == (g.lit[4] > 0));
        CHECK(g.lit[1] * g.lit[3] == 0 && g.lit[4] == g.lit[3]);
        came = g.lit[1], crossed += came < 1, none += came < 0.03f && g.lit[3] < 0.03f, going += g.lit[3] > 0;
        const bool gone = std::any_of(fr.plan.begin(), fr.plan.end(), [](const h2::Draw& d) { return d.tex == h2::kHostHeadGone; });
        CHECK(gone == (spoken->hostGone > 0) && spoken->HostDrawn());
    }
    CHECK(fabsf(out - tall) < 0.01f && came == 1 && crossed >= 25 && crossed <= 28 && going >= 13 && going <= 15 && none <= 4);
    // (a third line before the second was seen: the first goes on going, the third comes)
    says(L"Juni", L"Trent, are you there?", 3);
    CHECK(run(8));
    float went = spoken->grow.lit[3];
    says(L"Newark Station", three, 3);
    CHECK(run(1) && spoken->grow.lit[3] <= went && spoken->grow.lit[3] > went - 0.19f && spoken->grow.lit[1] == 0 && run(36) && spoken->grow.lit[1] == 1);
    // (and the first one's own again: they turn round from the light they have, never out and in)
    says(L"King", three, 3);
    CHECK(run(40));
    says(L"Juni", L"Trent, are you there?", 3);
    CHECK(run(8));
    went = spoken->grow.lit[3], says(L"King", three, 3);
    CHECK(went > 0.2f && went < 0.8f && run(1) && spoken->grow.lit[1] >= went && spoken->grow.lit[1] < went + 0.19f && spoken->grow.lit[2] == spoken->grow.lit[1] && !spoken->hostGone && run(20) && spoken->grow.lit[1] == 1);
    // (a face that comes some frames after its words: the last one's goes on going, never cut)
    m.comm.head.SetNone(), says(L"Juni", L"Trent, are you there?", 3);
    CHECK(run(3) && spoken->grow.lit[4] > 0 && spoken->hostGone > 0);
    const float going3 = spoken->grow.lit[4];
    m.comm.head.Set(100);
    CHECK(run(1) && spoken->hostGone > 0 && spoken->grow.lit[4] > going3 - 0.19f && spoken->grow.lit[2] == 0 && run(36) && spoken->grow.lit[2] == 1 && spoken->HostDrawn());
    says(L"King", three, 3);
    CHECK(run(36));
    // (the same one's next words: the words cross, the face stands)
    says(L"King", L"Trent, are you there?", 3);
    CHECK(run(3) && spoken->grow.lit[1] < 1 && spoken->grow.lit[2] == 1 && spoken->grow.drawer.Count() > 0 && !spoken->grow.face.Count() && !spoken->hostGone && spoken->grow.lit[4] == 0);
    // (and one without a face: his goes as the new words come)
    CHECK(run(40));
    m.comm.head.SetNone(), says(L"Newark Station", three, 3);
    CHECK(run(3) && spoken->grow.face.Count() > 0 && spoken->hostGone > 0 && spoken->grow.lit[2] < 1 && run(40) && !spoken->hostGone && !spoken->HostDrawn());
    m.comm.head.Set(100), says(L"King", three, 3);
    CHECK(run(3) && spoken->grow.lit[2] == 0 && !spoken->hostGone && run(40) && spoken->HostDrawn() && fabsf(out - tall) < 0.01f);
    // (a skipped scene: its line is gone at once, the game's head still there)
    said = -1, m.edges.spoken.clear();
    CHECK(run(1) && !spoken->shown && spoken->leaving && out > 0.9f * tall && run(8) && spoken->Drawn() && run(9) && !spoken->Drawn() && out == 0);
    // (a page of one row: its words stand until the foot is at them)
    m.comm.head.SetNone();
    CHECK(run(5));
    says(L"King", three, 1);
    CHECK(run(66));
    CHECK(spoken->leaving && spoken->grow.by.ey < 0 && spoken->grow.by.held.band[0].dy >= spoken->grow.by.ey && spoken->grow.by.held.soft > 0);
    CHECK(run(20) && !spoken->Drawn());
    if (g_test.verbose)
        printf("  who speaks: at most %.3f of its depth and %.3f of its light a frame\n", most, dim);
    // (the atlas made anew as it closes: what is on its way out goes at once, and its panel with it - never a panel round an empty place)
    says(L"King", three, 1);
    CHECK(run(65) && spoken->leaving && row->down > 0);
    for (uint64_t k = 1; k < 2000 && !fr.atlas.ProfilesFull(); ++k)
        fr.atlas.Profile(0xABCD0000 + k, 0, 1, [](float, const float*) { return 1.0f; }, nullptr, 0, 0);
    m.given.t += 1 / 60.0, m.edges.spoken.clear(), said = -1;
    CHECK(fr.Build(m, in, why) && fr.cost.atlasRepaint > 0 && !spoken->Drawn() && row->down == 0 && row->grow.now[3] == row->y1);
    out = light = 0;
    CHECK(run(2) && row->down == 0);
    // (fades alone: it stands at its size while its light comes and goes; no motion: at once)
    m.given.motion = 1, says(L"King", three, 1);
    CHECK(run(3) && light > 0 && light < 0.6f && out == spoken->slide.to[3] && run(62) && spoken->leaving && out == spoken->slide.to[3] && run(20) && out == 0);
    m.given.motion = 2, says(L"King", three, 1);
    CHECK(run(1) && light == 1 && out == spoken->slide.to[3] && run(65) && !spoken->Drawn() && out == 0);
}
// CENTRED IN ITS DRAWER (the maintainer, 23 Dec 2026: "I want the subtitles to be center-aligned in their drawer"): each row's ink, the name's
// too, on the middle of the outline it stands in, or of the room a head at its left leaves; at every HUD size, joined to a panel or not
void SpokenCentred(const h2::FrameIn& base)
{
    const h2::EdgesLook edges;
    h2::FrameIn in = base;
    in.edges = &edges;
    int rows[4] = {}, seen = 0;
    float worst = 0;
    constexpr float kFaceIn = 3; // (u: h2_comm.cpp kInset)
    uint32_t edge = 0; // (their letters' dark edge: the same joined to a panel as in an outline of its own)
    for (const bool bar : {true, false})
        for (const auto& wh : {std::pair{1920, 1080}, std::pair{1280, 800}, std::pair{800, 600}})
            for (const int size : {0, 1, 2})
                for (const bool head : {false, true})
                    for (const wchar_t* words : {L"Keep your distance.", L"That's the Donau, Admiral Schultzky's flagship.", L"He's visiting Manhattan to attend a high-level meeting with President Jacobi. Keep your distance.",
                                                 L"That's the Donau, Admiral Schultzky's flagship. He's visiting Manhattan to attend a high-level meeting with President Jacobi, and nobody is to come near her until he has gone aboard."})
                    {
                        h2::Model m;
                        std::string why, text;
                        for (const char* name : {"calm", "edges", "speaking", "comm", "keyboard", "maneuvers"})
                        {
                            if (!bar && !strcmp(name, "keyboard"))
                                break;
                            std::string one;
                            h2text::Overlay over;
                            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
                            CHECK(text.empty() ? h2text::Read(text = one, m, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, m, why));
                        }
                        m.given.W = wh.first, m.given.H = wh.second, m.given.hudSize = size;
                        h2::ChatLine& l = m.edges.spoken.front();
                        l.who.Set(L"King"), l.text.Set(words), l.age.Set(0.5f), l.live.Set(30);
                        if (!head)
                            m.comm.head.SetNone();
                        h2::Frame fr;
                        CHECK(fr.Build(m, in, why));
                        const h2::ElementOut* e = fr.Find("spoken");
                        CHECK(e->shown);
                        // (its rows: the letters' boxes, by where their middles stand)
                        std::vector<std::array<float, 3>> found; // (middle, left, right)
                        const std::vector<h2::V>& v = e->kept.v[h2::kLWords];
                        for (size_t i = 0; i + 6 <= v.size(); i += 6)
                        {
                            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
                            for (size_t k = i; k < i + 6; ++k)
                                x0 = std::min(x0, v[k].x), x1 = std::max(x1, v[k].x), y0 = std::min(y0, v[k].y), y1 = std::max(y1, v[k].y);
                            const float y = (y0 + y1) / 2;
                            auto r = std::find_if(found.begin(), found.end(), [&](const std::array<float, 3>& f) { return fabsf(f[0] - y) < 10 * e->u; });
                            if (r == found.end())
                                found.push_back({y, x0, x1});
                            else
                                (*r)[1] = std::min((*r)[1], x0), (*r)[2] = std::max((*r)[2], x1);
                        }
                        CHECK(found.size() >= 2 && found.size() <= 5);
                        uint32_t dark = 0;
                        for (const h2::V& q : e->kept.v[h2::kLStroke])
                            dark = std::max(dark, q.col >> 24);
                        edge = edge ? edge : dark;
                        CHECK(dark > 0 && dark == edge);
                        float faceX = -1e9f;
                        for (const h2::V& q : e->host)
                            faceX = std::max(faceX, q.x);
                        const bool beside = !e->host.empty() && faceX < (e->x0 + e->x1) / 2;
                        CHECK(!head || !e->host.empty() || size > 0 || wh.first < 1920);
                        const float mid = ((beside ? faceX + (e->joins > 0 ? kFaceIn : kFaceIn + 6) * e->u : e->x0) + e->x1) / 2; // (kFaceIn: the head's frame round its picture)
                        for (const auto& r : found)
                        {
                            worst = std::max(worst, fabsf((r[1] + r[2]) / 2 - mid));
                            CHECK(fabsf((r[1] + r[2]) / 2 - mid) <= 1.5f);
                        }
                        if (!e->host.empty() && !beside) // (over the name: on it too)
                        {
                            float faceL = 1e9f;
                            for (const h2::V& q : e->host)
                                faceL = std::min(faceL, q.x);
                            CHECK(fabsf((faceL + faceX) / 2 - mid) <= 1.5f);
                        }
                        ++rows[std::min<size_t>(3, found.size() - 1)], ++seen;
                    }
    if (!(rows[1] > 0 && rows[2] > 0 && rows[3] > 0))
        printf("  who speaks: rows of words 1: %d, 2: %d, 3: %d\n", rows[1], rows[2], rows[3]);
    CHECK(rows[1] > 0 && rows[2] > 0 && rows[3] > 0);
    if (g_test.verbose || worst > 1)
        printf("  who speaks, centred: %d drawers (%d, %d, %d of one, two, three rows), at most %.2f px off\n", seen, rows[1], rows[2], rows[3], worst);
}
void GrowingRows(const h2::FrameIn& base)
{
    const h2::EdgesLook talks = TalkLook(); // (the Neural Net's line and the chat's: with no edges look handed in neither is drawn)
    h2::FrameIn in = base;
    in.edges = &talks;
    h2::Model m;
    std::string why, fight, edges;
    CHECK(FileText(g_test.fixtures + "\\hud2core\\fight.txt", fight) && FileText(g_test.fixtures + "\\hud2core\\edges.txt", edges));
    CHECK(h2text::Read(fight + "\n" + edges, m, why));
    h2::SitCarry none;
    m.given.situation = h2::SituationOf(m, none); // (as LoadFixture's)
    {
        h2::Frame fr;
        const std::vector<growcase::Worst> all = growcase::Run(m, fr, [&](const h2::Model& now) { return fr.Build(now, in, why); });
        CHECK(all.size() == 6);
        for (const growcase::Worst& w : all)
            if (w.sent > h2::GrowBar::sent || !w.rests || w.frames <= 8 || w.frames >= 45)
                printf("  grow, %s: %d frames, sent %zu, rests %d\n", w.name, w.frames, w.sent, w.rests);
        for (const growcase::Worst& w : all)
            CHECK(w.frames > 8 && w.frames < 45 && w.sent <= h2::GrowBar::sent && w.rests);
    }
    h2::Frame fr;
    auto build = [&](double dt) {
        m.given.t += dt;
        return fr.Build(m, in, why);
    };
    const double dt = 1 / 60.0;
    m.edges.nn.lag.Set(true); // (a state row: what stands under the spoken line)
    CHECK(build(dt) && build(dt));
    const h2::ElementOut* nn = fr.Find("nn");
    CHECK(nn && nn->shown && !nn->kept.rows.empty());
    h2::NnSaid& said = m.edges.nn.said;
    said.text.Set(L"Warning. Your cargo has been jettisoned and is now drifting in open space behind your ship.");
    said.severity.Set(1), said.live.Set(1.5f), said.age.Set(0.02f); // (at 0 its words have no light yet, and take no line: h2_comm.h TalkIn)
    const std::vector<h2::Growth::RowWay> before = nn->grow.rows;
    CHECK(!before.empty()); // (no row: nothing below was looked at)
    if (before.empty())
        return;
    const bool toldNow = build(dt);
    CHECK(toldNow && nn->grow.by.On() && !nn->grow.rows.empty());
    // (what is under the line: the lowest row, whichever was painted last - the spoken line comes before the lesser rows since d00daf737)
    const h2::Growth::RowWay low = *std::max_element(before.begin(), before.end(), [](const h2::Growth::RowWay& a, const h2::Growth::RowWay& b) { return a.now < b.now; });
    const uint64_t last = low.id;
    float at = low.now;
    for (int i = 0; i < 60; ++i)
    {
        const auto row = std::find_if(nn->grow.rows.begin(), nn->grow.rows.end(), [&](const h2::Growth::RowWay& w) { return w.id == last; });
        CHECK(row != nn->grow.rows.end());
        if (row == nn->grow.rows.end())
            return;
        CHECK(row->now >= at - 0.01f && row->now <= row->to + 0.01f);
        if (i == 0 && !(row->to > at + 10 && row->now < row->to - 5))
            for (const h2::Growth::RowWay& w : nn->grow.rows)
                printf("  the line said: row %llx from %.1f now %.1f to %.1f\n", static_cast<unsigned long long>(w.id), at, w.now, w.to);
        CHECK(i > 0 || (row->to > at + 10 && row->now < row->to - 5));
        at = row->now;
        CHECK(build(dt));
    }
    CHECK(!nn->grow.by.On());
    // (the list sorted anew (Contact::place), two neighbours changing places, then all its rows turned round: on the way no two are drawn
    // over one another, none jumps, and never more is hidden than what the one that moves passes: a row's height of two neighbours, two of all)
    if (const h2::ElementOut* const list = fr.Find("list"); list && list->shown && list->grow.rows.size() > 3)
    {
        for (int i = 0; i < 40; ++i)
            CHECK(build(dt));
        const int n = static_cast<int>(m.contacts.size());
        std::vector<h2::Growth::RowWay> was = list->grow.rows;
        const auto place = [&](int i, bool round) { m.contacts[static_cast<size_t>(i)].place.Set(round ? n - i : i < 2 ? 1 - i : i); };
        for (int i = 0; i < n; ++i)
            place(i, false);
        int moved = 0, last = 0;
        for (int i = 0; i < 120; ++i)
        {
            for (int k = 0; i == 60 && k < n; ++k)
                place(k, true);
            CHECK(build(dt));
            const std::vector<h2::Growth::RowWay>& rows = list->grow.rows;
            for (const h2::Growth::RowWay& r : rows)
                for (const h2::Growth::RowWay& b : was)
                    CHECK(r.id != b.id || fabsf(r.now - b.now) < 0.4f * (rows.back().at - rows.front().at) + 1);
            was = rows;
            const h2::GrowBy::Held& h = list->grow.by.held;
            if (std::none_of(rows.begin(), rows.end(), [](const h2::Growth::RowWay& r) { return r.now != r.to; }))
                continue;
            moved += 1, last = i;
            float seen = 0, whole = 0, tall = 0;
            std::vector<std::pair<float, float>> drawn;
            for (size_t k = 0; k + 1 < rows.size(); ++k)
            {
                const h2::GrowBy::Held::Band& b = h.band[h.At(rows[k].at + 1)];
                const float y0 = std::max(rows[k].at + b.dy, b.y0), y1 = std::min(rows[k + 1].at + b.dy, b.y1);
                whole += rows[k + 1].at - rows[k].at, tall = std::max(tall, rows[k + 1].at - rows[k].at);
                if (y1 <= y0)
                    continue;
                for (const auto& [a0, a1] : drawn)
                    CHECK(y1 <= a0 + 1.5f || y0 >= a1 - 1.5f);
                drawn.push_back({y0, y1}), seen += y1 - y0;
            }
            CHECK(seen > whole - (i < 60 ? 1 : 2) * tall - 2);
        }
        // (one ship twice in it for a frame: the rows stand again at once, none goes on changing places)
        m.contacts.push_back(m.contacts[0]);
        CHECK(build(dt) && build(dt));
        m.contacts.pop_back();
        for (int i = 0; i < 60; ++i)
            CHECK(build(dt));
        CHECK(!list->grow.by.On() && list->grow.order.size() == list->grow.rows.size());
        CHECK(moved > 16 && last < 60 + 55 && !list->grow.by.On()); // (the whole list turned round stands within a second)
    }
    else
        CHECK(!"the fight's list with its rows");
    // (its warning's outline beats while it lives; fading, with its words and steady)
    const size_t beats = nn->beat.Count();
    said.age.Set(1.6f);
    CHECK(beats > 0 && build(dt) && !nn->grow.by.On() && nn->beat.Count() < beats);
    // (a hold, and the clock back to before it began: over)
    h2::Growth g;
    g.has = true, g.size[1] = 200, g.opened[1] = 100;
    float h = 100;
    CHECK(h2::GrowHolds(g, 1, h, 100.2, 1080) && h == 200);
    h = 100;
    CHECK(!h2::GrowHolds(g, 1, h, 40, 1080) && h == 100);
    // (800 x 600, every panel as a frame that keeps nothing places it, or standing: a hostile that comes and goes hides none)
    h2::Frame small;
    m.given.W = 800, m.given.H = 600;
    for (int i = 0; i < 40; ++i)
    {
        m.contacts[0].solar.Set((i / 6) & 1);
        m.given.t += dt;
        h2::Frame still;
        CHECK(small.Build(m, in, why) && still.Build(m, in, why));
        for (size_t k = 0; k < still.els.size(); ++k)
            CHECK(!still.els[k].shown || small.els[k].shown);
    }
    // (the column under the Neural Net panel at 800 x 600, OW 2271: with every number of contacts the chat shows right under that
    // panel, as the pad's player types, the letter block at the right (typing_pad.txt), and with a window in its column, the test's
    // own - the game has none there -: its foot over what stands under it, the typing box right under it, never over another)
    {
        h2::EdgesLook talks = TalkLook();
        h2::FrameIn with = in;
        with.edges = &talks;
        h2::Model t;
        CHECK(h2text::Read(fight, t, why));
        for (const char* name : {"talk", "typing_pad"})
        {
            std::string text;
            h2text::Overlay over;
            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, t, why));
        }
        t.given.situation = h2::SituationOf(t, none), t.given.W = 800, t.given.H = 600;
        for (bool window : {false, true})
        {
            if (window)
                t.edges.typing.x0.Set(0.02f), t.edges.typing.y0.Set(0.6f), t.edges.typing.x1.Set(0.3f), t.edges.typing.y1.Set(0.66f);
            for (size_t gone = 0; gone <= t.contacts.size(); ++gone)
            {
                for (size_t k = 0; k < t.contacts.size(); ++k)
                    t.contacts[k].solar.Set(k < gone);
                h2::Frame f;
                CHECK(f.Build(t, with, why));
                const h2::ElementOut *chat = f.Find("chat"), *typing = f.Find("typing"), *nn = f.Find("nn"), *list = f.Find("list");
                CHECK(chat->shown && chat->gave.empty() && typing->shown && fabsf(typing->y0 - chat->y1) < 1.5f); // (at its foot, its own drawer)
                CHECK(!nn->shown || (chat->y0 > nn->y1 && chat->y0 - nn->y1 < 12));
                CHECK(!list->shown || typing->y1 < list->y0);
                CHECK(!window || typing->y1 < 0.6f * 600);
            }
        }
    }
    // (calm.chat.stays with the glide, at both sizes: contacts that come and go, every 0.4 s, then every 0.1 s, the list hidden, shown by the
    // pointer and hidden again: the chat and the typing box stand still, placed and drawn; the list closes once for the quick ones, then
    // keeps its size through them, and fades out with the typing box open - under another module's window too, the test's own: the game has
    // none there)
    h2::EdgesLook look = TalkLook();
    h2::FrameIn with = in;
    with.edges = &look;
    h2::Model calm;
    CHECK(h2text::Read(fight, calm, why));
    for (const char* name : {"keyboard", "tabs", "talk", "hover"})
    {
        std::string text;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, calm, why));
    }
    calm.given.situation = h2::kSitCalm;
    const float on[2] = {calm.aim.x.v, calm.aim.y.v};
    const float sizes[4][3] = {{1920, 1080, 0}, {800, 600, 0}, {1920, 1080, 1}, {800, 600, 1}}; // (the third: that window stands)
    for (const auto& size : sizes)
    {
        calm.given.W = size[0], calm.given.H = size[1];
        if (size[2] > 0)
            calm.edges.typing.x0.Set(0.02f), calm.edges.typing.y0.Set(0.6f), calm.edges.typing.x1.Set(0.3f), calm.edges.typing.y1.Set(0.66f);
        h2::Frame f;
        float place[2] = {}, top = 0;
        int shown = 0, glides = 0;
        for (int i = 0; i < 240; ++i)
        {
            const bool over = i >= 60 && i < 180, quick = i >= 120 && i < 180;
            calm.aim.x.Set(over ? on[0] : 0.5f), calm.aim.y.Set(over ? on[1] : 0.35f);
            for (size_t k = 0; k < 3; ++k)
                calm.contacts[k].solar.Set((i / (quick ? 6 : 24)) & 1);
            calm.given.t += dt;
            CHECK(f.Build(calm, with, why));
            const h2::ElementOut *two[2] = {f.Find("chat"), f.Find("typing")}, *list = f.Find("list");
            shown += list->shown, glides += list->grow.by.On();
            if (i == 132) // (back for the first time: from here it is kept)
                top = list->y0;
            if (quick && i > 132)
                CHECK(list->shown && list->y0 == top);
            if (i == 181)
                CHECK(!list->shown && list->leaving && list->fade > 0.5f);
            for (int k = 0; k < 2; ++k)
            {
                if (!i)
                    place[k] = two[k]->y1;
                CHECK(two[k]->shown && two[k]->y1 == place[k] && !two[k]->grow.by.On());
            }
        }
        CHECK(shown > 60 && glides > 0);
    }
}
// what every bar wears (h2_barlook.h): each archetype asked for once; a bar whose picture is read, failed or never named draws
// plain and says so; one that came is drawn, in no draw of its own; the kept panels are made again when it comes and at no other
// time, not when the list's rows change places
void BarsWear(const h2::Model& fight, const h2::FrameIn& base)
{
    h2::Model m = fight;
    m.target.shield.Set(0.6f), m.target.hull.Set(0.4f), m.target.hullKey.Set(21), m.target.shieldKey.Set(11);
    CHECK(m.contacts.size() >= 2);
    if (m.contacts.size() < 2)
        return;
    for (size_t i = 0; i < m.contacts.size(); ++i)
        m.contacts[i].shield.Set(0.9f), m.contacts[i].hull.Set(0.8f), m.contacts[i].arch.Set(21), m.contacts[i].shieldKey.Set(i ? 11 : 12);
    const std::vector<std::pair<int, uint32_t>> asked = h2::BarLooksAsked(m);
    CHECK(asked.size() == 3 && std::count(asked.begin(), asked.end(), std::pair<int, uint32_t>(1, 21)) == 1);

    auto picture = [](const char* name, uint32_t odd) {
        auto p = std::make_shared<h2::PatternIn>();
        p->ok = true, p->item = p->effect = name, p->capacity = 100;
        p->tile.key = p->tile.tex = name, p->tile.w = p->tile.h = 16, p->tile.argb.assign(256, 0xFF000000u);
        for (uint32_t i = 0; i < 256; ++i)
            if ((i / 16 + (odd ? i : 16 - i % 16)) % 8 < 3)
                p->tile.argb[i] = 0xFFFFFFFFu;
        return std::shared_ptr<const h2::PatternIn>(std::move(p));
    };
    h2::BarLooks looks;
    for (const auto& [band, arch] : asked)
        looks.all.push_back({band, arch, "", nullptr});
    auto said = [](const std::vector<std::string>& in, const char* what) {
        size_t n = 0;
        for (const std::string& s : in)
            n += s.find(what) != std::string::npos;
        return n;
    };
    h2::FrameIn in = base;
    in.barLooks = &looks;
    std::string why;
    h2::Frame fr;
    CHECK(fr.Build(m, in, why));
    const h2::ElementOut *card = fr.Find("card"), *list = fr.Find("list");
    CHECK(card && list && said(card->pending, "FALLBACK plain (its equipment's picture is being read)") == 2 && !said(card->drew, "bar's pattern"));
    const size_t draws = fr.cost.draws;

    for (h2::BarLooks::One& o : looks.all)
        o.look = picture(o.band ? "hull" : o.arch == 11 ? "ring" : "bolt", o.arch == 12), o.item = o.look->item;
    CHECK(fr.Build(m, in, why));
    card = fr.Find("card"), list = fr.Find("list");
    CHECK(card->fresh && said(card->drew, "the target's shield bar's pattern ring") == 1 && said(card->drew, "the target's hull bar's pattern hull") == 1);
    CHECK(!said(card->pending, "bar: FALLBACK") && !said(list->pending, "bar: FALLBACK") && said(list->drew, "bar's pattern bolt") == 1);
    CHECK(fr.cost.draws == draws);
    CHECK(fr.Build(m, in, why) && !fr.Find("card")->fresh && !fr.Find("list")->fresh && fr.cost.sent <= h2::CostBar::unchangedSent);
    std::swap(m.contacts[0].shieldKey, m.contacts[1].shieldKey); // (as two rows changing places)
    CHECK(fr.Build(m, in, why) && !fr.Find("list")->fresh && !fr.Find("card")->fresh);

    auto broken = std::make_shared<h2::PatternIn>();
    broken->why = "texture unreadable: x", broken->fallback = "plain band";
    looks.all[0].look = broken, looks.all[0].item = "shield_x";
    m.target.hullKey = h2::Fact<uint32_t>(); // (a player the client names no hull of)
    CHECK(fr.Build(m, in, why));
    card = fr.Find("card");
    CHECK(card->fresh && said(card->pending, "shield bar: FALLBACK plain (shield_x: texture unreadable: x)") == 1);
    CHECK(said(card->pending, "hull bar: FALLBACK plain (the game names no archetype of it)") == 1 && !said(card->drew, "bar's pattern"));
    CHECK(h2::BarLooksText(looks).find("FALLBACK plain band (shield_x: texture unreadable: x)") != std::string::npos);
    CHECK(!said(card->pending, h2::kBarLost));
    m.target.shieldKey.Set(0); // (no generator named, though a shield is shown: as none)
    CHECK(fr.Build(m, in, why) && said(fr.Find("card")->pending, "shield bar: FALLBACK plain (the game names no shield generator of it)") == 1);
    m.target.shieldKey.Set(77); // (one no host was asked for: a fault, said as one)
    CHECK(fr.Build(m, in, why) && said(fr.Find("card")->pending, h2::kBarLost) == 1);
}

// What the HUD yields to (Given::over, fade, list_off): a press goes by its point and by whether the window there takes it; a
// covered part dims under either kind; the list off leaves its place and every other element's where they stand
void Yields(const h2::Model& fight, const h2::FrameIn& in)
{
    const std::vector<h2::OverWindow> two = {{0.1f, 0.1f, 0.3f, 0.3f, true}, {0.6f, 0.6f, 0.9f, 0.9f, false}};
    CHECK(h2::TakenAt(two, 0.1f, 0.1f) && h2::TakenAt(two, 0.2f, 0.29f));
    CHECK(!h2::TakenAt(two, 0.3f, 0.2f) && !h2::TakenAt(two, 0.5f, 0.5f) && !h2::TakenAt(two, 0.7f, 0.7f) && !h2::TakenAt({}, 0.2f, 0.2f));

    std::string why;
    h2::Model m = fight;
    h2::Frame plain;
    CHECK(plain.Build(m, in, why));
    const h2::ElementOut* list = plain.Find("list");
    const h2::HitBox* row = nullptr;
    for (size_t i = 0; list && i < list->hits.size() && !row; ++i)
        if (list->hits[i].kind == h2::ActionKind::Target)
            row = &list->hits[i];
    CHECK(row && plain.Find("card")->share == 1 && list->share == 1);
    if (!row)
        return;
    const h2::HitBox box = *row;
    const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H), y = (box.y0 + box.y1) / 2;
    auto at = [&](float part) { return box.x0 + part * (box.x1 - box.x0); };
    auto focusable = [&](const h2::Frame& f) {
        std::vector<h2::FocusBox> boxes;
        h2::Focusables(f, boxes);
        return std::any_of(boxes.begin(), boxes.end(), [&](const h2::FocusBox& b) { return b.h->kind == box.kind && b.h->subject == box.subject; });
    };
    CHECK(focusable(plain));
    struct
    {
        float part; // of the row, from its left end, under the window
        bool takes;
        bool left, right, pad; // does the row answer a press at a fifth of it, at four fifths, and the pad
    } const rows[] = {{0.4f, true, false, true, true}, {0.6f, true, false, true, false}, {0.6f, false, true, true, true}, {1.0f, false, true, true, true}};
    for (const auto& r : rows)
    {
        m.given.over = {{box.x0 / W, box.y0 / H, at(r.part) / W, box.y1 / H, r.takes}};
        h2::Frame f;
        CHECK(f.Build(m, in, why));
        h2::Action a;
        CHECK(f.Press(at(0.2f), y, a) == r.left);
        CHECK(f.Press(at(0.8f), y, a) == r.right && a.kind == box.kind && a.subject == box.subject);
        CHECK(focusable(f) == r.pad);
        CHECK_NEAR(f.Find("list")->share, 0.15f, 1e-4f); // (dimmed whole, whoever takes the mouse)
        CHECK(f.Find("arch")->share == 1);
    }
    // the dimming's way, half of its 0.15 s; then the whole flight HUD's own share, on every element but those that stand with it hidden
    h2::Frame eased;
    m.given.over.clear();
    CHECK(eased.Build(m, in, why));
    m.given.over = {{box.x0 / W, box.y0 / H, box.x1 / W, box.y1 / H, false}}, m.given.t += 0.075;
    CHECK(eased.Build(m, in, why));
    CHECK_NEAR(eased.Find("list")->share, 1 - 0.85f / 2, 1e-3f);
    m.given.over.clear(), m.given.fade = 0.5f;
    h2::Frame coming;
    CHECK(coming.Build(m, in, why));
    for (const h2::ElementOut& e : coming.els)
        if (e.shown && e.ok && e.row)
            CHECK_NEAR(e.share, e.row->bars ? 1.0f : 0.5f, 1e-4f);

    // the list off
    h2::Model without = fight;
    without.given.partsOff = static_cast<int>(hudparts::Read("list").off);
    h2::Frame off;
    CHECK(off.Build(without, in, why));
    const h2::ElementOut* gone = off.Find("list");
    CHECK(gone && !gone->shown && gone->gave.find("hud_parts") != std::string::npos);
    for (const h2::ElementOut& e : plain.els)
        if (const h2::ElementOut* o = e.row && e.shown && e.ok && &e != list ? off.Find(e.row->id) : nullptr)
            CHECK(o->shown && o->ok && o->x0 == e.x0 && o->y0 == e.y0 && o->x1 == e.x1 && o->y1 == e.y1);
    h2::Action a;
    CHECK(plain.Press(at(0.2f), y, a) && !off.Press(at(0.2f), y, a));
}

// the context prompts at rest (Edges::promptsRest; OW 2324): both lanes' elements fade out where they stand, in a fight too, their
// place and every other element's kept; they come back the same way
void PromptsFade(const h2::Model& fight, const h2::FrameIn& base)
{
    h2::EdgesLook look;
    h2::FrameIn in = base;
    in.edges = &look;
    h2::Model m = fight;
    m.edges.prompts.resize(2);
    m.edges.prompts[0].key.glyph.Set(1), m.edges.prompts[0].key.hold.Set(false), m.edges.prompts[0].word.Set(L"REVERSE"), m.edges.prompts[0].lane.Set(0);
    m.edges.prompts[1].key.glyph.Set(2), m.edges.prompts[1].key.hold.Set(false), m.edges.prompts[1].word.Set(L"TURRET"), m.edges.prompts[1].lane.Set(1);
    std::string why;
    h2::Frame f;
    CHECK(f.Build(m, in, why));
    const struct
    {
        bool rest;
        double after;
        float fade;
    } steps[] = {{true, h2::kHandOut / 2, 0.5f}, {true, h2::kHandOut, 0}, {false, h2::kHandIn / 2, 0.5f}, {false, h2::kHandIn, 1}};
    for (const char* id : {"prompts", "moves"})
        CHECK(f.Find(id)->shown && f.Find(id)->ok && f.Find(id)->light == 1);
    h2::Frame was;
    CHECK(was.Build(m, in, why));
    for (const auto& s : steps)
    {
        m.edges.promptsRest.Set(s.rest), m.given.t += s.after;
        CHECK(f.Build(m, in, why));
        for (const char* id : {"prompts", "moves"})
            CHECK_NEAR(f.Find(id)->fade, s.fade, 1e-3f);
        for (const h2::ElementOut& e : was.els)
            if (const h2::ElementOut* o = e.row && e.shown && e.ok ? f.Find(e.row->id) : nullptr)
                CHECK(o->shown && o->x0 == e.x0 && o->y0 == e.y0 && o->x1 == e.x1 && o->y1 == e.y1);
        CHECK(f.Find("weapons")->fade == 1);
    }
    // (while somebody with a face speaks too: his head alone, the next element, is what his drawer takes the place of)
    h2::ChatLine line;
    line.who.Set(L"King"), line.text.Set(L"Stay close."), line.age.Set(1), line.live.Set(9), line.portrait.Set(true);
    m.edges.spoken.assign(1, line), m.comm.head.Set(h2::kHostHead), m.comm.face.Set(1);
    for (int i = 0; i < 40; ++i)
    {
        m.given.t += 1 / 60.0;
        CHECK(f.Build(m, in, why));
    }
    CHECK(f.Find("spoken")->shown && f.Find("spoken")->HostDrawn() && f.Find("prompts")->fade == 1);
    m.edges.prompts.clear(), m.given.t += 1 / 60.0;
    CHECK(f.Build(m, in, why) && !f.Find("comm")->shown);
    for (const char* id : {"prompts", "moves"})
        CHECK(!f.Find(id)->shown && f.Find(id)->leaving && f.Find(id)->fade > 0.8f && f.Find(id)->Drawn());
}

// A change of pages (h2_frame.cpp Turn): the last page goes in a free row while the new one, its boxes laid from its first frame, waits and
// comes; what stands before and after does not move its light; the darkened scene keeps its own; a second change in the middle is taken at
// once; motion off: at once. A page that goes for nothing goes too
void PagesTurn(const h2::FrameIn& base)
{
    std::string text, why;
    h2::WinLook look;
    CHECK(FileText(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv", text) && h2::ReadLook(text, "", look, why));
    h2::FrameIn in = base;
    in.windows = &look;
    h2::Model a;
    CHECK(LoadFixture("dock_live_market", a) && a.windows.size() == 4);
    if (a.windows.size() != 4)
        return;
    h2::Frame f;
    double t = 100;
    const auto step = [&](h2::Model& m, double dt) { return m.given.t = t += dt, f.Build(m, in, why); };
    const auto page = [&](const char* id) { return f.Find(id); };
    const auto leaves = [&] { return std::count_if(f.els.begin(), f.els.end(), [](const h2::ElementOut& e) { return e.turned && e.leaving && e.Drawn() && e.kept.Count() + e.words.Count() > 0; }); };
    const auto dark = [&] { // (the light the darkened scene is drawn at: one of them alone)
        float most = 0;
        for (const h2::ElementOut& e : f.els)
            most = std::max(most, e.Drawn() ? e.scrimLight : 0); // (one that waits unseen darkens nothing)
        return most;
    };
    CHECK(step(a, 0) && step(a, 0.016) && page("window0")->light == 1 && !leaves() && dark() == 1);
    h2::Model b = a;
    b.windows[0].shows = "another";
    CHECK(step(b, 0.016) && leaves() == 1);
    CHECK(page("window0")->shown && page("window0")->light == 0 && !page("window0")->hits.empty()); // (it takes a press before it is seen)
    CHECK(page("window1")->light == 1 && page("window3")->light == 1 && dark() == 1);
    for (int i = 0; i < 10; ++i) // (0.18 s in: the last one gone past its clear share at 0.11 s, this one on its way)
        CHECK(step(b, 0.016) && dark() == 1);
    CHECK(page("window0")->light > 0 && page("window0")->light < 1);
    h2::Model c = b; // (another in the middle of it: no wait, never more than the free rows hold)
    c.windows[0].shows = "a third";
    CHECK(step(c, 0.016) && leaves() >= 1 && page("window0")->shown);
    for (int i = 0; i < 40; ++i)
        CHECK(step(c, 0.016));
    CHECK(page("window0")->light == 1 && !leaves() && f.WindowsLeft());
    h2::Model none = c;
    none.windows.clear();
    CHECK(step(none, 0.016) && page("window0")->leaving && f.WindowsLeft());
    h2::Model d = c; // (another opened while that one goes: it goes on, in a free row, and the new one waits for it)
    d.windows.resize(1), d.windows[0].shows = "a fourth";
    CHECK(step(none, 0.016) && step(d, 0.016) && page("window0")->shown && page("window0")->light == 0 && leaves() >= 1);
    for (int i = 0; i < 40; ++i)
        CHECK(step(d, 0.016));
    CHECK(page("window0")->light == 1 && !leaves());
    for (int i = 0; i < 40; ++i)
        (void)step(none, 0.016);
    CHECK(!f.WindowsLeft());
    h2::Frame g;
    a.given.t = 1, g.Arrive();
    CHECK(g.Build(a, in, why) && g.Find("window0")->light == 0); // (a frame that takes another's place: its page comes)
    h2::Frame k; // (... but one that stood in that other: the HUD's size changed under it; the one beside it is new)
    std::vector<std::string> stood = g.Pages();
    CHECK(stood.size() == 4);
    stood.pop_back();
    k.Arrive(stood);
    CHECK(k.Build(a, in, why) && k.Find("window0")->light == 1 && k.Find("window3")->light == 0);
    // the frame not built for a while (a room's scene): the page comes; within a second it stands as it did
    k.Rested(1.5, false);
    a.given.t = 1.5;
    CHECK(k.Build(a, in, why) && k.Find("window0")->light == 1);
    k.Rested(4, true); // (the game itself stood still, the page in every frame it had: neither it nor its dark goes)
    a.given.t = 4;
    CHECK(k.Build(a, in, why) && k.Find("window0")->light == 1 && k.Find("window0")->scrimLight == 1);
    k.Rested(6, false);
    a.given.t = 6;
    CHECK(k.Build(a, in, why) && k.Find("window0")->light == 0);
    // a pop-up that closes: over its page to its end, and its dark goes with its light, no step of either
    h2::Model over;
    CHECK(LoadFixture("dock_popup", over) && over.windows.size() == 5 && over.windows[4].top);
    h2::Model under = over;
    under.windows.resize(3);
    h2::Frame q;
    over.given.t = 1;
    CHECK(q.Build(over, in, why) && q.Find("window4")->light == 1);
    float was = 1;
    int going = 0;
    for (int i = 1; i < 40; ++i)
    {
        under.given.t = 1 + i * 0.016;
        CHECK(q.Build(under, in, why));
        const h2::ElementOut& pop = *q.Find("window4");
        CHECK(!pop.Drawn() || (pop.top && pop.pass == h2::kPassTop && pop.scrimLight < 0));
        CHECK((pop.Drawn() ? pop.light : 0) > was - 0.17f && q.Find("window0")->light == 1); // (over h2::kTurnOut, as a page goes)
        was = pop.Drawn() ? pop.light : 0, going += pop.Drawn();
    }
    CHECK(going >= 8 && going <= 10 && was == 0 && !q.Find("window4")->top);
    // a live ship's quads go with the page they stand on
    h2::ElementOut e;
    e.ok = e.shown = true, e.light = 1, e.hostTex = h2::kHostShips;
    CHECK(e.HostDrawn());
    e.shown = false, e.leaving = true;
    CHECK(e.HostDrawn());
    e.leaving = false;
    CHECK(!e.HostDrawn());
}
// every line the contact list draws stands inside its own panel's line, the escorts' under its ships with it: 0 to 6 escorts, 1 to 8 ships
// (none: no list), the threat scope open and shut, the pad and the mouse's filter tabs, the three HUD sizes, four screens. Judged on what
// was painted - the words, the bars' cells -, not on the layout's numbers (a round and a burst leave the panel on purpose: posed slots)
void ListInside(const h2::FrameIn& base)
{
    const h2::EdgesLook edges;
    h2::SphereLook sphere;
    sphere.scope = true; // (the shipped one's: modules\hud\data\looks\sphere.tsv)
    h2::FrameIn in = base;
    in.edges = &edges, in.sphere = &sphere;
    std::string why, fight, threats;
    CHECK(FileText(g_test.fixtures + "\\hud2core\\fight.txt", fight) && FileText(g_test.fixtures + "\\hud2core\\threats.txt", threats));
    h2::Model whole;
    CHECK(h2text::Read(fight + "\n" + threats, whole, why) && !whole.contacts.empty());
    if (whole.contacts.empty())
        return;
    h2::SitCarry none;
    whole.given.situation = h2::SituationOf(whole, none);
    whole.given.partsOff = static_cast<int>(hudparts::Read("nn,card,guns,arch,pad,man,chat,comm,goal,aim,marks,nav,near,scan,ship,note,keys").off); // (the list and the scope alone)
    const std::vector<h2::Contact> given = whole.contacts;
    const wchar_t* const names[6] = {L"Rookie Helen Dettweiler", L"Juni", L"Transport SIS Gamagori", L"Liberty Navy Patriot", L"Jay", L"Percy"};
    const int screens[4][2] = {{1920, 1080}, {1280, 1024}, {800, 600}, {3840, 2160}};
    int cells = 0, out = 0, opened = 0, foes0 = 0;
    float globeAt[2] = {};
    float ships0 = 0, most = -1e9f; // (px; the most, base px)
    for (const auto& wh : screens)
        for (int size = 0; size < 3; ++size)
        {
            h2::Frame f; // (one a screen and size: its letters are made once)
            for (int form = 0; form < 4; ++form) // (bit 0: the scope open; bit 1: the mouse's filter tabs)
                for (int ships = 1; ships <= 8; ++ships)
                    for (int with = 0; with <= 6; ++with)
                    {
                        const bool open = (form & 1) != 0;
                        h2::Model m = whole;
                        m.given.W = wh[0], m.given.H = wh[1], m.given.hudSize = size;
                        m.contacts.clear();
                        for (int i = 0; i < ships; ++i)
                        {
                            h2::Contact c = given[static_cast<size_t>(i) % given.size()];
                            c.id.Set(900u + static_cast<uint32_t>(i)), c.solar.Set(false), c.place.Set(i);
                            c.shield.Set(0.5f), c.hull.Set(0.8f); // (meters as the allies': the last row's light is the same, whoever's it is)
                            m.contacts.push_back(c);
                        }
                        m.target.id.Set(900u);
                        if (!open)
                            m.threats = h2::Threats(), m.situation.tail.SetNone();
                        if (form & 2)
                            m.input.device.Set(h2::kDeviceKeys), m.filter.Set(1);
                        m.allies.clear();
                        for (int i = 0; i < with; ++i)
                        {
                            h2::Contact s;
                            s.id.Set(300u + static_cast<uint32_t>(i)), s.name.Set(names[i]), s.hull.Set(0.8f), s.shield.Set(0.5f), s.attitude.Set(h2::kFriendly), s.foe.Set(names[5 - i]);
                            m.allies.push_back(s);
                        }
                        m.given.t = 1e6 - cells; // (the clock back: nothing glides from the cell before, nothing it held is kept - h2_grow.cpp Grow)
                        CHECK(f.Build(m, in, why));
                        const h2::ElementOut *l = f.Find("list"), *globe = f.Find("sphere");
                        CHECK(l && l->shown && l->ok && !l->kept.frames.empty());
                        if (!l || !l->shown || l->kept.frames.empty())
                            continue;
                        CHECK((globe && globe->shown) == open);
                        opened += globe && globe->shown;
                        // (each ship's row and each ally's takes a click: one ally at least, three at most)
                        const auto at = [&](uint32_t from, uint32_t to) { return std::count_if(l->hits.begin(), l->hits.end(), [&](const h2::HitBox& b) { return b.kind == h2::ActionKind::Target && b.subject >= from && b.subject < to; }); };
                        CHECK(at(900, 1000) == l->rows && at(300, 400) >= std::min(with, 1) && at(300, 400) <= std::min(with, 3) && l->rows >= std::min(ships, 3));
                        // (the enemies first: up to five as many rows as with no ally - four at Large, where one of the names takes two lines -,
                        // over that two fewer at most; and an ally's row one line, whatever his name)
                        if (!with)
                            foes0 = l->rows;
                        const bool first = l->rows == foes0 || (with && l->rows >= std::max(size == 2 ? 4 : 5, foes0 - 2));
                        if (!first)
                            printf("  %d of %d ships' rows with %d allies, %d with none: %dx%d size %d form %d\n", l->rows, ships, with, foes0, wh[0], wh[1], size, form);
                        CHECK(first);
                        float least = 1e9f, tall = 0;
                        for (const h2::HitBox& b : l->hits)
                            if (b.kind == h2::ActionKind::Target && b.subject >= 300 && b.subject < 400)
                                least = std::min(least, b.y1 - b.y0), tall = std::max(tall, b.y1 - b.y0);
                            else if (b.kind == h2::ActionKind::Target && b.subject == 900) // (a contact's of one word)
                                least = std::min(least, b.y1 - b.y0);
                        CHECK(with == 0 || tall <= least + 0.01f);
                        const h2::Framed& panel = l->kept.frames.back();
                        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, lit = -1e9f;
                        auto add = [&](const h2::Lists& of) {
                            for (const h2::V& v : of.v[h2::kLCells]) // (the meters' soft light down)
                                lit = std::max(lit, v.y - 4 * m.given.H / 1080.0f);
                            for (const int layer : {static_cast<int>(h2::kLWords), static_cast<int>(h2::kLCells)})
                            {
                                const float r = layer == h2::kLCells ? 4 * m.given.H / 1080.0f : 0.0f; // (a cell's soft light, past the cell: Painter::CellLight)
                                for (const h2::V& v : of.v[layer])
                                    x0 = std::min(x0, v.x + r), y0 = std::min(y0, v.y + r), x1 = std::max(x1, v.x - r), y1 = layer == h2::kLCells ? y1 : std::max(y1, v.y);
                            }
                        };
                        add(l->kept), add(l->words);
                        for (size_t i = 0; i < l->slotsUsed; ++i)
                            if (!l->slots[i].posed)
                                add(l->slots[i].v);
                        if (open && globe && globe->shown && globe->slotsUsed > 0)
                        {
                            // (THE GLOBE FILLS ITS ROOM, the maintainer, 21 Dec 2026: its ring, the first it draws, a true circle in the panel's middle,
                            // a mark's room free over it, beside it and down to the list's first ink; larger than the approved one by a fifth at
                            // Small and Normal - at Large the panel's width holds it -; and one place, whoever is listed. Its ring as drawn: with its stroke)
                            const h2::Slot& ring = globe->slots[0];
                            float gx = 0, gy = 0;
                            for (const h2::V& v : ring.v.v[h2::kLInk])
                                gx = std::max(gx, v.x), gy = std::max(gy, v.y);
                            const float r = 0.07f * wh[1] * h2::ScopeK(m), mark = 0.75f * std::max(18.0f, r / 4); // (a fighter's: 0.030 of a globe of 0.120; the rest the ring's stroke, 3 px at 800x600, and the insets' whole px)
                            const float cx = ring.pose.x0, cy = ring.pose.y0;
                            CHECK(fabsf(gx - gy) < 0.02f * gx && fabsf(cx - (panel.x0 + panel.x1) / 2) < 1);
                            const float least = std::min({cy - gy - panel.y0, y0 - cy - gy, panel.x1 - cx - gx});
                            CHECK(least > mark);
                            if (!(least > mark))
                                printf("  the globe at %dx%d, size %d, tabs %d, %d ships, %d escorts: over it %.1f, down to the list %.1f, beside it %.1f, a mark %.1f\n", wh[0], wh[1], size, form >> 1, ships, with,
                                       cy - gy - panel.y0, y0 - cy - gy, panel.x1 - cx - gx, mark);
                            CHECK(gx > (size == 2 ? 1.1f : 1.2f) * r);
                            if (ships == 1 && with == 0 && !(form & 2))
                                globeAt[0] = cx, globeAt[1] = cy,
                                printf("  the globe at %dx%d, size %d: ring %.1f (approved %.1f), over it %.1f, beside it %.1f, down to the list %.1f\n", wh[0], wh[1], size, gx, r, cy - gy - panel.y0, panel.x1 - cx - gx, y0 - cy - gy);
                            // (its one place; higher only where the allies' least foot asked room past the cap: h2_panels_list.cpp FootCap)
                            const float up = globeAt[1] - cy;
                            CHECK(fabsf(cx - globeAt[0]) < 1 && ((form & 2) || (up > -1 && up < (size == 2 ? 0.08f * wh[1] : 1.0f))));
                        }
                        ++cells;
                        // (the last row's light past the panel's foot: with no ally the ships' own, a few px; an ally's row no more)
                        if (!with)
                            ships0 = lit - panel.y1, most = std::max(most, ships0 * 1080 / m.given.H);
                        CHECK(lit - panel.y1 <= ships0 + 1.01f);
                        if (x0 >= panel.x0 && y0 >= panel.y0 && x1 <= panel.x1 && y1 <= panel.y1)
                            continue;
                        if (++out % 40 == 1)
                            printf("  the list at %dx%d, size %d, scope %d, tabs %d, %d ships, %d escorts: painted %.1f %.1f to %.1f %.1f, its panel %.1f %.1f to %.1f %.1f\n", wh[0], wh[1], size,
                                   open, form >> 1, ships, with, x0, y0, x1, y1, panel.x0, panel.y0, panel.x1, panel.y1);
                    }
        }
    printf("  the list's lines inside its panel: %d cells, %d with the scope open, %d with a line outside\n", cells, opened, out);
    printf("  the ships' last meters' light past the panel's foot with no ally: %.1f base px at most\n", most);
    CHECK(cells == 4 * 3 * 4 * 8 * 7 && opened == cells / 2 && out == 0 && most < 6);
}

// EVERY ALLY A PICKED FILTER LISTS HAS ONE ROW, wherever the list's cap leaves room: at the foot, or over it where the foot has none for
// him, and a click on it targets him - four and five allies under SHIPS and ALL (a station among them), one to four foes, the held target
// none, a foe, an ally past the foot's rows; no filter picked, the foot's alone. The cap is a height: a name on two lines (Large's
// longest) takes more of it than a row. The rows as drawn are the rows as clicked; the frames
// after the first change none (the foot is settled before the rows over it: h2_panels_list.cpp PlanRows)
void ListAllies(const h2::FrameIn& base)
{
    const h2::EdgesLook edges;
    h2::SphereLook sphere;
    sphere.scope = true;
    h2::FrameIn in = base;
    in.edges = &edges, in.sphere = &sphere;
    std::string why, fight, threats;
    CHECK(FileText(g_test.fixtures + "\\hud2core\\fight.txt", fight) && FileText(g_test.fixtures + "\\hud2core\\threats.txt", threats));
    h2::Model whole;
    CHECK(h2text::Read(fight + "\n" + threats, whole, why) && !whole.contacts.empty());
    if (whole.contacts.empty())
        return;
    h2::SitCarry none;
    whole.given.situation = h2::SituationOf(whole, none);
    whole.given.partsOff = static_cast<int>(hudparts::Read("nn,card,guns,arch,pad,man,chat,comm,goal,aim,marks,nav,near,scan,ship,note,keys").off);
    whole.input.device.Set(h2::kDeviceKeys);
    const h2::Contact foe = whole.contacts[0];
    const wchar_t* const names[5] = {L"King", L"Juni", L"Percy", L"Jay", L"Ralph Lee"};
    const int screens[3][2] = {{1920, 1080}, {1280, 1024}, {800, 600}}, filters[3] = {h2::kFilterShips, h2::kFilterAll, h2::kFilterNone}, nearest[5] = {3, 0, 4, 2, 1};
    int cells = 0, roomy = 0, over = 0, rowless = 0, lined = 0, clicked = 0;
    for (const auto& wh : screens)
        for (int size = 0; size < 3; ++size)
        {
            h2::Frame f; // (one a screen and size: its letters are made once)
            // (each contact's row's height over the foot, its name's lines in it: read off lists with room for all they list, the two longest
            // names in each, so each stands as wide as the lists below)
            std::map<uint32_t, float> tall;
            for (int half = 0; half < 2; ++half)
            {
                h2::Model m = whole;
                m.given.W = wh[0], m.given.H = wh[1], m.given.hudSize = size, m.given.t = 2e6 + half;
                m.threats = h2::Threats(), m.situation.tail.SetNone(), m.filter.Set(h2::kFilterAll), m.target.id.SetNone();
                m.contacts.clear(), m.allies.clear();
                h2::Contact c = foe;
                const std::pair<uint32_t, const wchar_t*> listed[5] = {{900, L"HALE"}, {500, L"Pittsburgh"}, {304, names[4]}, {300u + 2 * half, names[2 * half]}, {301u + 2 * half, names[2 * half + 1]}};
                for (const auto& [id, name] : listed)
                    c.id.Set(id), c.name.Set(name), m.contacts.push_back(c);
                CHECK(f.Build(m, in, why));
                for (const h2::HitBox& b : f.Find("list")->hits)
                    if (b.kind == h2::ActionKind::Target)
                        tall[b.subject] = b.y1 - b.y0;
            }
            CHECK(tall.size() == 7);
            if (tall.size() != 7)
                continue;
            for (uint32_t id = 901; id < 904; ++id) // (every foe is a HALE)
                tall[id] = tall[900];
            for (int form = 0; form < 2; ++form) // (the scope shut, open)
                for (const int filter : filters)
                    for (int foes = 1; foes <= 4; ++foes)
                        for (int with = 4; with <= 5; ++with)
                            for (const uint32_t target : {0u, 900u, 300u + static_cast<uint32_t>(with) - 1})
                            {
                                h2::Model m = whole;
                                m.given.W = wh[0], m.given.H = wh[1], m.given.hudSize = size;
                                m.filter.Set(filter);
                                if (!form)
                                    m.threats = h2::Threats(), m.situation.tail.SetNone();
                                target ? m.target.id.Set(target) : m.target.id.SetNone();
                                m.contacts.clear(), m.allies.clear();
                                for (int i = 0; i < foes; ++i)
                                {
                                    h2::Contact c = foe;
                                    c.id.Set(900u + static_cast<uint32_t>(i)), c.name.Set(L"HALE"), c.place.Set(i);
                                    m.contacts.push_back(c);
                                }
                                h2::Contact s;
                                s.hull.Set(0.8f), s.shield.Set(0.5f), s.range.Set(400), s.firing.Set(false), s.hitting.Set(false);
                                for (int i = 0; i < with; ++i)
                                {
                                    s.id.Set(300u + static_cast<uint32_t>(i)), s.name.Set(names[i]), s.attitude.Set(h2::kFriendly), s.foe.Set(L"HALE");
                                    m.allies.push_back(s);
                                }
                                s.foe.SetNone();
                                for (const int i : nearest) // (the filter's rows, the nearest first; the held target's row whatever is picked)
                                    if (i < with && (filter != h2::kFilterNone || target == 300u + static_cast<uint32_t>(i)))
                                        s.id.Set(300u + static_cast<uint32_t>(i)), s.name.Set(names[i]), m.contacts.push_back(s);
                                if (filter == h2::kFilterAll)
                                    s.id.Set(500), s.name.Set(L"Pittsburgh"), s.attitude.Set(h2::kNeutral), m.contacts.insert(m.contacts.end() - 2, s);
                                m.given.t = 1e6 - 10 * cells; // (the clock back: nothing held from the cell before)
                                std::vector<uint32_t> first;
                                for (int frame = 0; frame < 6; ++frame, m.given.t += 0.4)
                                {
                                    CHECK(f.Build(m, in, why));
                                    const h2::ElementOut* l = f.Find("list");
                                    CHECK(l && l->shown && l->ok);
                                    if (!l || !l->shown)
                                        break;
                                    std::vector<uint32_t> rows;
                                    std::vector<std::pair<float, float>> at; // (each one's top and foot)
                                    float under = -1e9f;
                                    for (const h2::HitBox& b : l->hits)
                                        if (b.kind == h2::ActionKind::Target)
                                        {
                                            CHECK(b.y0 >= under - 0.01f && b.y1 > b.y0);
                                            under = b.y1, rows.push_back(b.subject), at.push_back({b.y0, b.y1});
                                        }
                                    if (!frame)
                                        first = rows;
                                    CHECK(rows == first);
                                    if (frame < 5)
                                        continue;
                                    int cap = 0;
                                    for (const std::string& said : l->drew)
                                        sscanf_s(said.c_str(), "the list's hard cap: %d", &cap);
                                    const auto has = [&](uint32_t id) { return std::count(rows.begin(), rows.end(), id); };
                                    const int all = static_cast<int>(rows.size()), asked = foes + with + (filter == h2::kFilterAll);
                                    int stand = 0;
                                    for (uint32_t id = 300; id < 300u + static_cast<uint32_t>(with); ++id)
                                    {
                                        CHECK(has(id) <= 1);
                                        stand += has(id) == 1;
                                    }
                                    CHECK(cap > 0 && l->rows <= all && has(900) == 1 && (target == 0 || has(target) == 1));
                                    if (filter == h2::kFilterNone) // (the held target's own row over it, where there is room: OW 896)
                                        CHECK(stand == all - l->rows + (l->rows > foes) && l->rows <= foes + (target >= 300 && target < 400));
                                    else
                                    {
                                        // (the cap's height, a row of one line its measure; the heading's; what stands. Room for all of
                                        // them: all; less: the foot as many as fit under the contacts that are no allies - so it never
                                        // changes with the allies over it -, then over it as many as fit, in the list's order)
                                        const int foot = all - l->rows, footAll = std::min(with, h2::kAllyRowsMost);
                                        CHECK(foot > 0 && l->rows > 0);
                                        if (foot <= 0 || l->rows <= 0)
                                            continue;
                                        for (int i = 0; i < l->rows; ++i)
                                            CHECK(fabsf(tall[rows[i]] - (at[i].second - at[i].first)) < 0.01f);
                                        const float one = tall[900], room = cap * one + 0.6f * wh[1] / 1080, head = at[l->rows].first - at[l->rows - 1].second;
                                        float stands = head + foot * one, others = head, whole = head + footAll * one;
                                        const h2::Contact* next = nullptr; // (the first the list has no row for)
                                        int left = with - footAll;
                                        for (const h2::Contact& c : m.contacts)
                                        {
                                            const bool ally = c.id.v >= 300 && c.id.v < 400, stood = has(c.id.v) == 1;
                                            if (stood && std::find(rows.begin(), rows.begin() + l->rows, c.id.v) != rows.begin() + l->rows)
                                                stands += tall[c.id.v];
                                            else if (!stood && !next)
                                                next = &c;
                                            if (!ally)
                                                others += tall[c.id.v], whole += tall[c.id.v];
                                            else if (c.id.v >= 300u + footAll)
                                                whole += tall[c.id.v], --left;
                                        }
                                        CHECK(left == 0);
                                        roomy += whole <= room;
                                        CHECK(whole > room || stand == with);
                                        CHECK(foot == footAll || others + (foot + 1) * one > room);
                                        CHECK(!next || stands + tall[next->id.v] > room);
                                        lined += whole > room && asked + 1 <= cap;
                                        over += all - l->rows < stand, rowless += stand < with;
                                    }
                                    if (form) // (what the panel's rows are named by as they are drawn: PaintList)
                                    {
                                        size_t at = 0;
                                        for (const auto& r : l->kept.rows)
                                            if (at < rows.size() && r.id == h2::Hash().I(0x115701).I(rows[at]).h)
                                                ++at;
                                        CHECK(at == rows.size());
                                    }
                                    for (const h2::HitBox& b : l->hits)
                                        if (h2::Action a; b.kind == h2::ActionKind::Target)
                                            CHECK(f.Press((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, a) && a.kind == h2::ActionKind::Target && a.subject == b.subject);
                                    ++cells;
                                    // (a click changes no row: whoever is targeted by it stands where he stood, and every other)
                                    for (const uint32_t id : target < 300 || target >= 400 ? rows : std::vector<uint32_t>())
                                    {
                                        m.given.t += 0.1, m.target.id.Set(id);
                                        CHECK(f.Build(m, in, why));
                                        std::vector<uint32_t> after;
                                        for (const h2::HitBox& b : f.Find("list")->hits)
                                            if (b.kind == h2::ActionKind::Target)
                                                after.push_back(b.subject);
                                        CHECK(after == rows);
                                        ++clicked;
                                    }
                                }
                            }
        }
    printf("  a click on each row of the lists: %d, no row moved by it\n", clicked);
    CHECK(clicked > 1000);
    printf("  the allies' rows: %d lists, %d with an ally over the foot; with a filter picked %d have room for every row, in %d an ally has none; %d short of it by names on two lines alone\n", cells, over, roomy, rowless, lined);
    CHECK(cells == 3 * 3 * 2 * 3 * 4 * 2 * 3 && roomy > 100 && over > 100);
}

// THE BOTTOM PROMPTS STAND STILL SIDEWAYS (the maintainer, 21 Dec 2026): the movement prompts' left edge is one number whatever the
// list beside them does - ships of short and long names, none, the threat scope, the list switched off, calm with the pointer over its
// place and away -, the use prompts' right edge whatever the weapons box does, LB held and let go too. And THE LIST COMES ON HOVER WITH
// NOTHING LISTED: in calm its header and filters show while the pointer is where they would stand, or just off it, no higher
void PromptsStand(const h2::Model& fight, const h2::FrameIn& base)
{
    h2::EdgesLook look;
    h2::FrameIn in = base;
    in.edges = &look;
    h2::Model whole = fight;
    whole.edges.prompts.resize(2);
    whole.edges.prompts[0].key.glyph.Set(1), whole.edges.prompts[0].key.hold.Set(false), whole.edges.prompts[0].word.Set(L"REVERSE"), whole.edges.prompts[0].lane.Set(0);
    whole.edges.prompts[1].key.glyph.Set(2), whole.edges.prompts[1].key.hold.Set(false), whole.edges.prompts[1].word.Set(L"TURRET"), whole.edges.prompts[1].lane.Set(1);
    whole.input.device.Set(h2::kDeviceKeys), whole.input.mouseFlightOn.Set(false), whole.filter.Set(h2::kFilterNone);
    whole.sense = h2::Sense();
    std::string why;
    for (const auto& wh : {std::pair<int, int>{1920, 1080}, {3840, 2160}, {1280, 1024}})
    {
        float left = -1, right = -1;
        std::string first; // (why the use prompts stood where they first did)
        int seen = 0;
        double t = 1000;
        h2::Frame f;
        for (int state = 0; state < 9; ++state)
        {
            h2::Model m = whole;
            m.given.W = wh.first, m.given.H = wh.second;
            m.aim.x.Set(0.5f), m.aim.y.Set(0.35f);
            const bool calm = state >= 5;
            if (calm)
                m.given.situation = h2::kSitCalm, m.threats = h2::Threats();
            if (state == 1) // (long names)
                for (h2::Contact& c : m.contacts)
                    c.name.Set(L"Liberty Navy Patriot Wingman");
            if (state == 2 || state == 3)
                m.contacts.resize(1), m.contacts[0].name.Set(L"Lee");
            if (state == 3 || state >= 6)
                m.contacts.clear(), m.target = h2::Target();
            if (state == 4)
                m.given.partsOff = static_cast<int>(hudparts::Read("list").off), m.weapons.guns.resize(1);
            if (state == 7) // (over the empty list's place, at its foot)
                m.aim.x.Set(0.05f), m.aim.y.Set(0.96f);
            if (state == 8) // (just over the box it stood in)
                m.aim.x.Set(0.05f), m.aim.y.Set((f.Find("list")->y0 - 0.01f * wh.second) / wh.second);
            for (int i = 0; i < 3; ++i) // (what grows or fades is on its way for some frames)
            {
                m.given.t = t += 0.2;
                CHECK(f.Build(m, in, why));
                const h2::ElementOut *a = f.Find("moves"), *b = f.Find("prompts");
                CHECK(a && a->shown && b && b->shown);
                if (!a || !b || !a->shown || !b->shown)
                {
                    printf("  the prompts at %dx%d, state %d: %s / %s\n", wh.first, wh.second, state, a ? a->gave.c_str() : "", b ? b->gave.c_str() : "");
                    continue;
                }
                if (left < 0)
                    left = a->x0, right = b->x1, first = b->gave + (f.Find("pad")->shown ? ", pad " + std::to_string(f.Find("pad")->x0) + " " + std::to_string(f.Find("pad")->y0) + " " + std::to_string(f.Find("pad")->y1) + ", box " + std::to_string(f.Find("weapons")->x0) + " " + std::to_string(f.Find("weapons")->y0) : "");
                if (a->x0 != left || b->x1 != right)
                {
                    const h2::ElementOut *l = f.Find("list"), *w = f.Find("weapons");
                    printf("  the prompts at %dx%d, state %d: moved %.2f (list %s %.2f..%.2f) / %.2f (weapons %s %.2f..%.2f, %.2f..%.2f); now %.2f..%.2f, %.2f..%.2f \"%s\", first \"%s\"\n", wh.first, wh.second, state, a->x0 - left,
                           l->shown ? "shown" : "off", l->x0, l->x1, b->x1 - right, w->shown ? "shown" : "off", w->x0, w->x1, w->y0, w->y1, b->x0, b->x1, b->y0, b->y1, b->gave.c_str(), first.c_str());
                }
                CHECK(a->x0 == left && b->x1 == right);
                ++seen;
            }
            const h2::ElementOut* l = f.Find("list");
            CHECK(l != nullptr);
            if (l && calm)
                CHECK(l->shown == (state >= 7));
            if (l && l->shown && state >= 7)
            {
                int tabs = 0;
                for (const h2::HitBox& h : l->hits)
                    tabs += h.kind == h2::ActionKind::Filter;
                CHECK(l->rows == 0 && tabs == h2::kFilters);
            }
        }
        CHECK(seen == 27);
        // (higher than the empty list would stand, though its rows could: a list drawn low never opens from up there)
        h2::Model m = whole;
        m.given.W = wh.first, m.given.H = wh.second, m.given.situation = h2::kSitCalm, m.threats = h2::Threats();
        m.contacts.clear(), m.target = h2::Target();
        m.aim.x.Set(0.05f), m.aim.y.Set((f.Find("list")->y0 - 0.06f * wh.second) / wh.second), m.given.t = t += 1;
        CHECK(f.Build(m, in, why) && !f.Find("list")->shown);
    }
    // LB HELD (h2_lb.h THE SHARED LB DRAWER: the weapons box as wide as its drawer more): the layer's hints stand in the prompts' place;
    // let go, they are back where they were from their first frame, though the box keeps its size a while
    const h2::LbLook lb;
    in.lb = &lb, in.buttons = true;
    h2::Model held;
    for (const char* name : {"lb_fight", "edges", "lb_map1"})
    {
        std::string one;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", one));
        CHECK(!strcmp(name, "lb_fight") ? h2text::Read(one, held, why) : h2text::ReadOverlay(one, over, why) && h2text::LayOver(over, held, why));
    }
    // ITS ACTIONS BESIDE THE TARGET CARD (h2_panels_card.cpp DrawerRoom): laid out for who speaks, spoken or not, so a line that comes changes
    // nothing; the card stands where it stood, its right end at rest
    h2::EdgesLook shippedEdges;
    h2::LbLook shippedLb;
    CHECK(h2::ReadLook(ShippedLookText("edges"), "", shippedEdges, why) && h2::ReadLook(ShippedLookText("lb"), "", shippedLb, why));
    h2::FrameIn played = in; // (the looks the game has)
    played.edges = &shippedEdges, played.lb = &shippedLb;
    for (const auto& wh : {std::pair<int, int>{1920, 1080}, {1280, 800}, {1280, 1024}, {800, 600}})
        for (int size = 0; size < 3; ++size)
        {
            float x0[2] = {}, x1[3] = {}, line = 0;
            for (int spoken = 0; spoken < 3; ++spoken) // (2: LB let go)
            {
                h2::Model m = held;
                m.given.W = wh.first, m.given.H = wh.second, m.given.hudSize = size, m.given.situation = h2::kSitCombat, m.input.family.Set(h2::kPadXbox);
                m.pad.shown.Set(spoken < 2);
                if (spoken == 1)
                {
                    h2::ChatLine l;
                    l.who.Set(L"King"), l.text.Set(L"That's the Donau, Admiral Schultzky's flagship. Keep your distance."), l.age.Set(1.5f), l.live.Set(10.0f);
                    m.edges.spoken.push_back(l);
                }
                h2::Frame f;
                CHECK(f.Build(m, played, why));
                const h2::ElementOut* const card = f.Find("card");
                CHECK(card->shown);
                x1[spoken] = card->x1;
                if (spoken < 2)
                    x0[spoken] = card->x0;
                if (const h2::ElementOut* s = f.Find("spoken"); spoken == 1 && s && s->shown)
                    line = s->x1;
            }
            CHECK(x0[0] == x0[1] && x1[0] == x1[1] && x1[0] == x1[2] && line > 0);
            // (and as many actions as there can be: the card reaches down for them, every button clear of the next and of the outline, and back)
            h2::Model m = held;
            m.given.W = wh.first, m.given.H = wh.second, m.given.hudSize = size, m.given.situation = h2::kSitCombat, m.input.family.Set(h2::kPadXbox);
            m.pad.entries.clear();
            for (const lbmod::Act act : {lbmod::Act::Order, lbmod::Act::Scan, lbmod::Act::Comms, lbmod::Act::Formation, lbmod::Act::NextPart})
            {
                h2::LbEntry e;
                e.act.Set(static_cast<int>(act)), e.button.Set(static_cast<int>(m.pad.entries.size())), e.ready.Set(true), e.word.Set(L"ACTION"), e.icon.SetNone();
                m.pad.entries.push_back(e);
            }
            float high[2] = {};
            for (const bool shown : {false, true})
            {
                h2::Frame f;
                m.pad.shown.Set(shown);
                CHECK(f.Build(m, played, why));
                const h2::ElementOut* const card = f.Find("card");
                high[shown] = card->y1 - card->y0;
                CHECK(!shown || high[1] - card->reach[1] - card->reach[3] >= 5 * f.SceneNow().sign + 4 * 2 + 4);
            }
            CHECK(high[1] >= high[0] && high[1] < high[0] * 1.25f);
        }
    for (const auto& wh : {std::pair<int, int>{1920, 1080}, {1280, 1024}, {800, 600}})
        for (int size = 0; size < 3; ++size)
        {
            h2::Model m = held;
            m.given.W = wh.first, m.given.H = wh.second, m.given.hudSize = size, m.given.situation = h2::kSitCombat, m.input.family.Set(h2::kPadXbox);
            m.target = h2::Target();
            h2::Frame f;
            float right = -1, drawer = 0;
            int back = 0;
            for (int i = 0; i < 240; ++i) // (a second at rest, one held, two after)
            {
                m.pad.shown.Set(i >= 60 && i < 120), m.given.t += 1 / 60.0;
                CHECK(f.Build(m, in, why));
                const h2::ElementOut *b = f.Find("prompts"), *box = f.Find("weapons");
                drawer = std::max(drawer, box->drawer);
                CHECK(!b->shown || !(i >= 60 && i < 120));
                if (!b->shown)
                    continue;
                if (right < 0)
                    right = b->x1;
                back += i >= 120;
                if (b->x1 != right)
                {
                    CHECK(b->x1 == right);
                    printf("  the prompts at %dx%d, size %d, frame %d: right %.1f, was %.1f\n", wh.first, wh.second, size, i, b->x1, right);
                    break;
                }
            }
            if (right >= 0) // (no room for them at all on the narrowest: Row::leaves)
                CHECK(drawer > 0 && back == 120);
            else
                printf("  the prompts at %dx%d, size %d: no room\n", wh.first, wh.second, size);
        }
}

// THE SHIP TO PROTECT in the Neural Net panel (h2_edges.h ProtectShown): said by its name, while its hull is hurt or something
// threatens; whole in calm, or with no name, nothing - and the panel as high as with none
void ProtectSaid(const h2::Model& fight, const h2::FrameIn& base)
{
    h2::EdgesLook look;
    h2::FrameIn in = base;
    in.edges = &look;
    h2::Model m = fight;
    m.edges.nn.objective.Set(L"Protect the Brandt");
    std::string why;
    auto high = [&](int situation, float hull, const wchar_t* name) {
        h2::Model q = m;
        q.given.situation = situation;
        if (hull >= 0)
            q.edges.nn.protect.Set(hull);
        else
            q.edges.nn.protect.SetNone();
        if (name)
            q.edges.nn.protectName.Set(name);
        else
            q.edges.nn.protectName.SetNone();
        h2::Frame f;
        CHECK(f.Build(q, in, why));
        const h2::ElementOut* nn = f.Find("nn");
        CHECK(nn && nn->shown);
        return std::pair<bool, float>{h2::ProtectShown(q), nn ? nn->y1 - nn->y0 : 0};
    };
    const auto bare = high(h2::kSitCalm, -1, nullptr);
    CHECK(!bare.first);
    CHECK(high(h2::kSitCalm, 1.0f, L"Brandt") == bare);
    CHECK(high(h2::kSitCalm, 0.6f, nullptr) == bare);
    for (const auto& [situation, hull] : {std::pair<int, float>{h2::kSitCalm, 0.6f}, {h2::kSitCombat, 1.0f}, {h2::kSitDanger, 0.3f}})
    {
        const auto said = high(situation, hull, L"Brandt");
        CHECK(said.first && said.second > bare.second);
    }
}

// A NAME THAT CHANGES ITS SIZE GOES WITH ITS ROW (OW 2530): an ally held as the target at Large takes his row under the ships', and their names
// of two lines a step smaller letters (h2_panels_list.cpp StepLetters): no ship's row and no letter hops there or back, with the threat scope
// over the list or none; a reduced motion changes all at once; at rest nothing of the way is left
void NamesGlide(const h2::FrameIn& base)
{
    const h2::EdgesLook edges = TalkLook();
    h2::SphereLook sphere;
    h2::FrameIn in = base;
    h2::FontSource narrow;
    narrow.raster = [](void* v, int px, render::Raster& r) { // (letters as wide as the game's face has them)
        const bool ok = h2test::BoxFace(v, px, r);
        for (render::RasterGlyph& g : r.glyphs)
            g.g.advance = g.g.advance * 7 / 10, g.g.w = g.g.w * 7 / 10;
        return ok;
    };
    sphere.scope = true;
    in.edges = &edges, in.sphere = &sphere, in.fonts = &narrow;
    std::string why;
    for (const bool scope : {false, true})
        for (const int motion : {0, 2})
        {
            std::string text, more;
            h2::Model m;
            CHECK(FileText(g_test.fixtures + "\\hud2core\\fight.txt", text) && FileText(g_test.fixtures + "\\hud2core\\edges.txt", more));
            CHECK(h2text::Read(text + "\n" + more, m, why));
            for (const char* name : {"keyboard", "tabs", scope ? "threats" : ""})
                if (*name)
                {
                    std::string facts;
                    h2text::Overlay over;
                    CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", facts) && h2text::ReadOverlay(facts, over, why) && h2text::LayOver(over, m, why));
                }
            m.given.W = 1920, m.given.H = 1080, m.given.hudSize = 2, m.given.motion = motion;
            h2::SitCarry none;
            m.given.situation = h2::SituationOf(m, none);
            CHECK(m.contacts.size() >= 4 && m.allies.size() >= 2);
            if (m.contacts.size() < 4 || m.allies.size() < 2)
                return;
            float line = 0, high = 0; // (names that only just ask a second line: in the smaller letters they stand on one)
            for (std::wstring name = L"Rachel Kress"; name.size() < 60 && high <= 1.3f * line; name += L'n')
            {
                for (h2::Contact& c : m.contacts)
                    c.name.Set(name);
                h2::Frame still;
                CHECK(still.Build(m, in, why));
                high = 0;
                for (const h2::HitBox& h : still.Find("list")->hits)
                    if (h.kind == h2::ActionKind::Target)
                        high = std::max(high, h.y1 - h.y0);
                line = line > 0 ? line : high;
            }
            CHECK(high > 1.3f * line);
            h2::Frame fr;
            auto build = [&] { return m.given.t += 1 / 60.0, fr.Build(m, in, why); };
            for (int i = 0; i < 120; ++i) // (the scope's room open, the panel at rest)
                CHECK(build());
            const h2::ElementOut* list = fr.Find("list");
            auto going = [&] { return std::count_if(list->slots.begin(), list->slots.end(), [](const h2::Slot& s) { return !std::isnan(s.row) && s.key > 1; }); };
            for (const uint32_t held : {m.allies.back().id.v, m.contacts[0].id.v})
            {
                CHECK(!going() && !list->grow.by.On());
                std::vector<h2::Growth::RowWay> before = list->grow.rows;
                m.target.id.Set(held);
                float hop = 0, way = 0;
                int turned = 0;
                for (int i = 0; i < 60; ++i)
                {
                    CHECK(build());
                    for (const h2::Growth::RowWay& r : list->grow.rows)
                        for (const h2::Growth::RowWay& b : before)
                            if (r.id == b.id)
                                hop = std::max(hop, fabsf(r.now - b.now)), way = std::max(way, i ? 0.0f : fabsf(r.to - b.now));
                    before = list->grow.rows;
                    turned += going() > 0;
                }
                // (without the scope the list may have the room for him, and nothing gives way)
                const bool right = !turned && way < 0.5f ? !scope : motion ? turned == 0 && hop >= way - 0.6f : hop < 0.3f * way + 1 && (!scope || (way > 5 && turned > 5 && turned < 30));
                for (size_t k = 0; !right && k < list->drew.size(); ++k)
                    printf("  %s\n", list->drew[k].c_str());
                if (!right)
                    printf("  names at Large, scope %d, motion %d, %u held: a row's way %.1f px, its longest step %.1f, names on their way in %d frames\n", scope, motion, held, way, hop, turned);
                CHECK(right);
            }
            CHECK(!going() && !list->grow.by.On());
            // (the held ally's row: his name to its end, no distance over it though the target's is known)
            m.target.id = m.allies.back().id;
            const auto drawn = [&](float range) {
                h2::Model q = m;
                range > 0 ? q.allies.back().range.Set(range) : q.allies.back().range.SetNone();
                h2::Frame f;
                CHECK(f.Build(q, in, why));
                const h2::ElementOut* const l = f.Find("list");
                size_t n = l->kept.Count() + l->words.Count();
                for (const h2::Slot& x : l->slots)
                    n += x.v.Count();
                return n;
            };
            CHECK(drawn(237) == drawn(0));
        }
}

void SpaceLimits()
{
    using namespace flight;
    // (its own shape's; a larger screen's of a shape the base draws the same; any other the strictest, by the height)
    for (int state = 0; state < kStates; ++state)
        for (int size = 0; size < 3; ++size)
        {
            const State s = static_cast<State>(state);
            double strict = 1e9;
            for (int i = 0; i < 4; ++i)
            {
                CHECK_NEAR(Ceiling(s, size, kShapes[i].W, kShapes[i].H), kMostPc[state][size][i] / 100.0, 1e-9);
                strict = std::min(strict, kMostPc[state][size][i] / 100.0 * kShapes[i].W / kShapes[i].H);
                CHECK(size == 0 || kMostPc[state][size][i] > kMostPc[state][size - 1][i]);
                CHECK((state != kSpoken && state != kLbHeld) || kMostPc[state][size][i] > kMostPc[kAtRest][size][i]); // (they add to what stands)
                CHECK(state % 2 == 0 || kMostPc[state][size][i] > kMostPc[state - 1][size][i]);                      // (the scope over the same without it)
            }
            CHECK(Ceiling(s, size, 3840, 2160) == Ceiling(s, size, 1920, 1080));
            for (const Shape& o : {Shape{2560, 1080}, Shape{2560, 1600}, Shape{1024, 768}})
                CHECK_NEAR(Ceiling(s, size, o.W, o.H), strict * o.H / o.W, 1e-9);
        }
    CHECK(Ceiling(kAtRest, -1, 800, 600) == Ceiling(kAtRest, 0, 800, 600) && Ceiling(kAtRest, 9, 800, 600) == Ceiling(kAtRest, 2, 800, 600));
}

// THE LIST WOKEN IN CALM TAKES A CLICK ONLY FROM A FREE POINTER (h2_wake.h), at once as mouse flight turns on or off, whatever else stands
// still in the frame
void WokenClicks(const h2::Model& fight, const h2::FrameIn& base)
{
    h2::EdgesLook look;
    h2::FrameIn in = base;
    in.edges = &look;
    h2::Model m = fight;
    std::string why;
    for (const char* name : {"keyboard", "tabs", "awake"})
    {
        std::string text;
        h2text::Overlay over;
        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, m, why));
    }
    m.given.situation = h2::kSitCalm, m.input.device.Set(h2::kDeviceKeys), m.aim.x.Set(0.5f), m.aim.y.Set(0.35f);
    h2::Frame f;
    for (int i = 0; i < 6; ++i)
    {
        const bool steers = i < 2 || i == 4; // (on, on, free, free, on, free)
        m.input.mouseFlightOn.Set(steers);
        CHECK(f.Build(m, in, why));
        const h2::ElementOut* l = f.Find("list");
        CHECK(l && l->shown && l->rows > 0);
        int rows = 0, tabs = 0; // (the title bar's box is every panel's own)
        for (const h2::HitBox& b : l ? l->hits : std::vector<h2::HitBox>())
            rows += b.kind == h2::ActionKind::Target, tabs += b.kind == h2::ActionKind::Filter;
        CHECK(rows == (steers || !l ? 0 : l->rows) && tabs == (steers ? 0 : h2::kFilters));
    }
}

// THE FRAME'S TEST IN PARTS, each with a stack frame of its own (all their models and frames in one function's took 916 KB of the 1 MB in the
// AddressSanitizer build, which gives no block's room back). One model, one set of looks and one frame go through them in this order
namespace
{
// the five elements, the calm, the focus, the hit flash, the shield's break, the patterns
void WhatStands(h2::Model& m, h2::FrameIn& in, h2::Frame& fr)
{
    std::string why;
    for (const char* id : {"arch", "card", "list", "weapons", "pad"})
    {
        const h2::ElementOut* e = fr.Find(id);
        CHECK(e && e->shown && e->ok);
    }
    // the same ship in calm: the contact list hidden whole, said (OW 1900 "Hide it all"; h2_sense.h CalmHides)
    {
        h2::Model calm = m;
        calm.given.situation = h2::kSitCalm;
        h2::Frame fc;
        CHECK(fc.Build(calm, in, why));
        const h2::ElementOut* l = fc.Find("list");
        CHECK(l && !l->shown && l->gave.find("hidden in calm") != std::string::npos);
        CHECK(fc.Find("arch")->shown && fc.Find("card")->shown);
    }
    // the pad's focus (FrameIn::focus) draws SELECTED on its row - not on the held row (HELD wins): the list's words block is
    // made again when the focus comes or moves (its kept block, the panel, not), kept while it stays
    {
        h2::Frame ff;
        CHECK(ff.Build(m, in, why));
        const h2::ElementOut* l0 = ff.Find("list");
        const size_t before = l0 ? l0->words.Count() : 0;
        h2::Focus focus;
        focus.element = "list";
        for (size_t i = 0; l0 && i < l0->hits.size() && !focus.subject; ++i)
            if (!(m.target.id.Has() && l0->hits[i].subject == m.target.id.v))
                focus.subject = l0->hits[i].subject;
        CHECK(focus.subject != 0);
        h2::FrameIn fin = in;
        fin.focus = &focus;
        CHECK(ff.Build(m, fin, why));
        const h2::ElementOut* l1 = ff.Find("list");
        CHECK(l1 && l1->freshWords && !l1->fresh && l1->words.Count() != before);
        CHECK(ff.Build(m, fin, why));
        CHECK(ff.Find("list") && !ff.Find("list")->fresh && !ff.Find("list")->freshWords);
        focus.subject = m.target.id.Has() ? m.target.id.v : 0; // (on the held row: HELD's drawing alone, as with no focus)
        CHECK(ff.Build(m, fin, why));
        CHECK(ff.Find("list") && ff.Find("list")->words.Count() == before);
    }
    // the whole-HUD look's hit flash (h2_hudlook.h, the cost rule of 3 Dec): each panel's light - body, outline, lit top - takes
    // its colour from the light map (h2_light.h), so a hit makes no block again - no element fresh - and adds no draw but a light
    // over 1's further coats (the same vertices again, LightMap::kOneCoat): texels are written, none once the flash is over; the
    // buffers end to end hold every draw
    {
        const h2::HudLook hl;
        h2::FrameIn hin = in;
        hin.hud = &hl;
        h2::Model hm = m;
        h2::Frame hf;
        hm.given.t = 100;
        CHECK(hf.Build(hm, hin, why));
        hm.given.t += 1 / 60.0;
        CHECK(hf.Build(hm, hin, why));
        const size_t restDraws = hf.cost.draws - hf.cost.coats;
        size_t worn = 0, white = 0;
        for (const h2::ElementOut& e : hf.els)
            for (const h2::LitSpan& q : e.kept.lit)
                for (size_t i = q.first; i < q.first + q.count; ++i)
                    ++worn, white += (e.kept.v[q.layer][i].col & 0xFFFFFFu) == 0xFFFFFFu;
        CHECK(worn > 0 && white == worn);
        auto fresh = [&] {
            int n = 0;
            for (const h2::ElementOut& e : hf.els)
                n += e.fresh || e.freshWords;
            return n;
        };
        hm.situation.hits[0].share.Set(0.3f), hm.given.t += 1 / 60.0;
        CHECK(hf.Build(hm, hin, why));
        CHECK(fresh() == 0 && hf.HudNowOf().panelHeat == 1 && hf.cost.draws - hf.cost.coats == restDraws && hf.cost.lightBytes > 0);
        hm.situation.hits[0].share.SetNone();
        int built = 0, madeAgain = 0;
        for (int f = 0; f < 50; ++f) // (held 0.5 s, then a third of the way out)
        {
            hm.given.t += 1 / 60.0;
            built += hf.Build(hm, hin, why) ? 1 : 0, madeAgain += fresh();
        }
        CHECK(built == 50 && madeAgain == 0);
        CHECK(hf.HudNowOf().panelHeat > 0 && hf.HudNowOf().panelHeat < 1 && hf.cost.lightBytes > 0 && hf.cost.draws - hf.cost.coats == restDraws);
        printf("  hud flash: draws %zu (%zu of them coats; at rest %zu, the bar %zu), sent %zu, kept %zu (the bar %zu; heat %.2f)\n", hf.cost.draws, hf.cost.coats, restDraws, h2::CostBar::draws,
               hf.cost.sent, hf.cost.kept, h2::CostBar::kept, hf.HudNowOf().panelHeat);
        CHECK(hf.cost.draws <= h2::CostBar::draws && hf.cost.sent < h2::CostBar::fightSent && hf.cost.kept <= h2::CostBar::kept);
        size_t total = 0, planned = 0, past = 0;
        std::vector<h2::Piece> kept, live;
        for (int L = 0; L < h2::kLayers; ++L)
        {
            hf.Buffers(L, kept, live);
            size_t n = 0;
            for (const h2::Piece& p : kept)
                n += p.n;
            total += n;
            for (const h2::Draw& d : hf.plan)
                if (d.layer == L && d.element >= 0 && !d.tex && !d.wash)
                    planned = std::max(planned, d.first + d.count), past += d.first + d.count > n;
        }
        CHECK(total > 0 && planned > 0 && past == 0);
    }
    // a slot's dimmed copy is of what it holds now (Slot::Settle): drawn at half its light, made again with other content while at
    // its whole light, then at half again with nothing made - the new content dimmed, never the old one
    {
        h2::Slot s;
        auto hold = [&](uint32_t col) { s.Remake(1).v[h2::kLInk].assign(3, h2::V{0, 0, 0, 1, col, 0, 0}); };
        auto shown = [&](float light) {
            s.light = light, s.Settle();
            const std::vector<h2::V>& v = s.Shown().v[h2::kLInk];
            s.made = false; // (the next frame)
            return v.empty() ? 0u : v[0].col;
        };
        hold(0xFF0000AAu);
        const uint32_t was = shown(0.5f);
        hold(0xFF00BB00u);
        const uint32_t whole = shown(1), half = shown(0.5f);
        printf("  a slot's light: %08X at half, made again %08X, at half again %08X\n", was, whole, half);
        CHECK(was == 0x800000AAu && whole == 0xFF00BB00u && half == 0x8000BB00u);
        s.Remake(0);
        CHECK(shown(0.5f) == 0);
        // ... and stands at its pose (Slot::pose): moved with nothing made, its light on top, its painted content as it was
        s.Remake(1).v[h2::kLInk].assign(3, h2::V{10, 2, 0, 1, 0xFF0000AAu, 0, 0});
        s.posed = true, s.pose = h2::Pose::Turn({100, 50}, {0, 1}, 2, 3); // (pointing down, twice as long, three times as wide)
        const uint32_t posed = shown(0.5f);
        const h2::V at = s.Shown().v[h2::kLInk][0];
        CHECK(posed == 0x800000AAu && fabsf(at.x - 94) < 1e-3f && fabsf(at.y - 70) < 1e-3f && s.v.v[h2::kLInk][0].x == 10);
    }
    // the shield's break (h2_arch.cpp; the cost rule of 3 Dec): its second of moving light, the failed shield's beats after it
    // and the hit's flash over them, inside a fight's bars in every frame but the break's own, which opens the plate (the
    // arch's kept block made once)
    {
        const h2::HudLook hl;
        h2::FrameIn bin = in;
        bin.hud = &hl;
        h2::Model bm = m;
        h2::Frame bf;
        bm.given.t = 200, bm.own.shield.Set(0.27f), bm.own.shieldState.Set(h2::kShieldUp);
        CHECK(bf.Build(bm, bin, why));
        bm.given.t += 1 / 60.0;
        CHECK(bf.Build(bm, bin, why));
        bm.own.shield.Set(0), bm.own.shieldState.Set(h2::kShieldRebuilding), bm.situation.hits[0].share.Set(0.27f);
        size_t sent = 0, draws = 0, moved = 0, sentAt = 0, drawsAt = 0;
        int built = 0, made = 0, others = 0; // (others: one block at most beside the break's)
        // THE TEAR over it (h2_grow.cpp Tear; 18502a1b0, 19 Dec, ten days younger than this check; approved: OW 1679 "Between the two",
        // 2411 "the tear when you are hit"): a torn panel is made again, so an element is the tear's in a frame where its own strips
        // changed (Growth::by: torn now, or a frame ago) and in no other; what else is made in that frame counts as ever. The
        // blow of a break stands 0.45 s in pictures of 0.075 s (h2_life.cpp): six, the first in the break's own frame, so five
        // changes and the return to whole. No bar holds what these frames send: printed (docs\STOPGAPS.md, 10 Dec)
        constexpr int kTearFrames = 6;
        int tears = 0;
        size_t tornLeast = static_cast<size_t>(-1), tornMost = 0;
        std::vector<h2::GrowBy> drawn(bf.els.size()); // (each element's a frame ago)
        for (size_t f = 0; f < 180; ++f)
        {
            bm.given.t += 1 / 60.0;
            built += bf.Build(bm, bin, why) ? 1 : 0;
            bm.situation.hits[0].share.SetNone();
            std::vector<char> torn(bf.els.size());
            drawn.resize(bf.els.size());
            bool tear = false;
            for (size_t i = 0; i < bf.els.size(); ++i)
            {
                const h2::GrowBy& by = bf.els[i].grow.by;
                torn[i] = !(by == drawn[i]) && (by.held.Torn() || drawn[i].held.Torn());
                tear = tear || torn[i], drawn[i] = by;
            }
            if (bf.cost.draws > draws)
                draws = bf.cost.draws, drawsAt = f;
            if (!f)
                continue;
            const h2::ElementOut* a = bf.Find("arch");
            bool other = false;
            for (size_t i = 0; i < bf.els.size(); ++i)
            {
                const h2::ElementOut& e = bf.els[i];
                const bool again = !torn[i] && (e.fresh || e.freshWords);
                other = other || (&e != a && e.shown && e.ok && again), made += &e == a && again;
            }
            moved += bf.cost.sent > 0, others += other;
            if (tear)
                ++tears, tornLeast = std::min(tornLeast, bf.cost.sent), tornMost = std::max(tornMost, bf.cost.sent);
            else if (bf.cost.sent > sent)
                sent = bf.cost.sent, sentAt = f;
        }
        printf("  shield break: the tear in %d frames after the break's own (its rule's most: %d), %zu .. %zu sent in each; beside it the arch made %d, others %d\n",
               tears, kTearFrames, tears ? tornLeast : 0, tornMost, made, others);
        printf("  shield break: worst sent %zu at frame %zu (the bar %zu), worst draws %zu at frame %zu (the bar %zu), %zu frames of 180 sent\n", sent, sentAt,
               h2::CostBar::fightSent, draws, drawsAt, h2::CostBar::draws, moved);
        CHECK(built == 180 && made == 0 && others <= 1 && moved > 40 && sent <= h2::CostBar::fightSent && draws <= h2::CostBar::draws);
        CHECK(tears > 0 && tears <= kTearFrames);
    }
    // the meters' patterns handed in (FrameIn::patterns, h2_pattern.h; the patterns plan's slices 1-2): every meter fallen
    // back, the frame is the one without them (every layer's kept and live vertices, the plan; the report names each band's
    // fallback); a shield resolved to a picture, the shield band's cells carry it - more kept cells, no draw more, said in the
    // report - kept across frames, made again when its tone changes.
    // (a pattern lies over the lit cells in the ink: in slots of its own, claimed ahead of the bands' life, so that no copy of
    // an unlit cell cuts its run: h2_panels.cpp MeterOverSlots)
    {
        CHECK(m.given.situation == h2::kSitCombat);
        auto sameBuffers = [](const h2::Frame& a, const h2::Frame& b) {
            bool same = a.plan.size() == b.plan.size() && a.cost.draws == b.cost.draws;
            for (int l = 0; l < h2::kLayers && same; ++l)
            {
                std::vector<h2::Piece> k0, k1, v0, v1;
                a.Buffers(l, k0, v0), b.Buffers(l, k1, v1);
                auto eq = [](const std::vector<h2::Piece>& x, const std::vector<h2::Piece>& y) {
                    if (x.size() != y.size())
                        return false;
                    for (size_t i = 0; i < x.size(); ++i)
                        if (x[i].n != y[i].n || (x[i].n && memcmp(x[i].v, y[i].v, x[i].n * sizeof(h2::V)) != 0))
                            return false;
                    return true;
                };
                same = eq(k0, k1) && eq(v0, v1);
            }
            return same;
        };
        h2::Patterns pats;
        h2::PatternsOf(nullptr, "a test's reason", pats);
        h2::FrameIn pin = in;
        pin.patterns = &pats;
        h2::Frame without, with;
        CHECK(without.Build(m, in, why) && with.Build(m, pin, why));
        CHECK(sameBuffers(without, with));
        CHECK(with.Report().find("the shield's pattern: FALLBACK") != std::string::npos);
        // a picture: a ring, 16 texels, untraced (its picture drawn, the base's values)
        h2::PatternIn& sh = pats.meter[h2::kPatShield];
        sh.ok = true, sh.tone = 0xFF8040, sh.tile.key = "ring|test", sh.tile.tex = "ring", sh.tile.w = sh.tile.h = 16, sh.why.clear();
        sh.tile.argb.assign(256, 0);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
            {
                const float r = hypotf(x - 7.5f, y - 7.5f);
                sh.tile.argb[static_cast<size_t>(y) * 16 + x] = r > 4 && r < 7 ? 0xFFFFFFFFu : 0xFF000000u;
            }
        pats.print = "test";
        h2::Frame drawn;
        CHECK(drawn.Build(m, pin, why));
        const h2::ElementOut* a0 = without.Find("arch");
        const h2::ElementOut* a1 = drawn.Find("arch");
        CHECK(a0 && a1 && a1->ok && a1->kept.v[h2::kLCells].size() > a0->kept.v[h2::kLCells].size());
        CHECK(a1 && a1->kept.v[h2::kLLight].size() > a0->kept.v[h2::kLLight].size());
        CHECK(drawn.cost.draws == without.cost.draws);
        // (said once among what the arch says it drew: its rim, its bursts and its bands' life are said there too)
        std::vector<std::string> says;
        for (const std::string& d : a1 ? a1->drew : std::vector<std::string>())
            if (d.compare(0, 15, "shield pattern ") == 0)
                says.push_back(d);
        CHECK(says.size() == 1);
        printf("  pattern: %s; kept cells %zu -> %zu, light %zu -> %zu, draws %zu\n", says.empty() ? "-" : says[0].c_str(),
               a0 ? a0->kept.v[h2::kLCells].size() : 0, a1 ? a1->kept.v[h2::kLCells].size() : 0, a0 ? a0->kept.v[h2::kLLight].size() : 0,
               a1 ? a1->kept.v[h2::kLLight].size() : 0, drawn.cost.draws);
        CHECK(drawn.Build(m, pin, why) && drawn.Find("arch") && !drawn.Find("arch")->fresh);
        sh.tone = 0x40FF80;
        CHECK(drawn.Build(m, pin, why) && drawn.Find("arch") && drawn.Find("arch")->fresh);
        // the throttle (slice 3): the engine's flame and its cruise effect in the throttle's cells - more kept cells, no draw
        // more; the engine's state changed: the arch painted again for its live key only (no kept block made, no vertex
        // sent), the atlas box written with the cruise's face; back to the throttle: written again
        h2::PatternIn& fl = pats.meter[h2::kPatFlame];
        fl = sh, fl.tone = 0, fl.states = 1, fl.source = "flame_effect", fl.state[0].lit = true;
        for (uint32_t& c : fl.state[0].ramp)
            c = 0xFF8000;
        h2::PatternIn& en = pats.meter[h2::kPatEngine];
        en = fl, en.states = 2, en.source = "trail_effect_player", en.state[1] = fl.state[0];
        for (uint32_t& c : en.state[1].ramp)
            c = 0x4060FF;
        h2::Model me = m;
        me.own.engine.Set(h2::kEngNormal);
        h2::Frame eng;
        CHECK(eng.Build(me, pin, why) && eng.Build(me, pin, why));
        const h2::ElementOut* a2 = eng.Find("arch");
        bool said = false;
        for (size_t i = 0; a2 && i < a2->drew.size(); ++i)
            said |= a2->drew[i].compare(0, 15, "engine pattern ") == 0;
        CHECK(a2 && a2->ok && said && a2->patternBox != 0 && eng.cost.draws == without.cost.draws && !a2->fresh && eng.cost.sent == 0);
        CHECK(a2 && a1 && a2->kept.v[h2::kLCells].size() > a1->kept.v[h2::kLCells].size());
        me.own.engine.Set(h2::kEngCruise);
        const uint32_t ver = eng.atlas.Version();
        CHECK(eng.Build(me, pin, why) && eng.Find("arch") && !eng.Find("arch")->fresh && eng.cost.sent == 0 && eng.atlas.Version() > ver);
        const uint32_t ver2 = eng.atlas.Version();
        CHECK(eng.Build(me, pin, why) && eng.atlas.Version() == ver2 && eng.cost.sent == 0);
        me.own.engine.Set(h2::kEngBurner); // (no thruster: the burn's face is the throttle's)
        CHECK(eng.Build(me, pin, why) && eng.atlas.Version() > ver2 && eng.cost.sent == 0 && eng.cost.draws == without.cost.draws);
        printf("  engine: %s\n", a2 && !a2->drew.empty() ? a2->drew.back().c_str() : "-");
    }
}
// the bar on every frame, the sizes, a fight, a target switch, what fails alone, the unknown model
void WhatItCosts(h2::Model& m, h2::FrameIn& in, h2::Frame& fr)
{
    std::string why;
    // the bar (design.md section 4): the first frame. The area is MISSED (1.6 screens against the bar's 0.9 since the text
    // lift's share, unit 3: the frames' and cells' glows, design.md's deviations): held here only against growing (a limit
    // that may only go down, OW 1193)
    CHECK(fr.cost.draws <= h2::CostBar::draws && fr.cost.kept <= h2::CostBar::kept);
    CHECK(fr.cost.area <= 1.75);
    // THE SIZES (h2_elements.h SizesFor; OW 2117, 2172): one table for every scene - the body 18, 21 and 27 px at 1920 x 1080,
    // times the screen's height over 1080 on every other -, so Small, Normal and Large differ on every screen, in flight, docked
    // and in a menu alike
    for (const uint32_t scene : {static_cast<uint32_t>(h2::kInFlight), static_cast<uint32_t>(h2::kInDocked), static_cast<uint32_t>(h2::kInMenu)})
    {
        for (const auto& sz : {std::pair<float, float>{800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1366, 768}, {1600, 1200}, {1920, 1080},
                               {2560, 1080}, {3840, 1080}, {5120, 1440}, {3840, 2160}})
        {
            h2::SizeChoice c[h2::kSizeSteps];
            h2::SizesFor(sz.first, sz.second, 0, scene, c);
            const float s = sz.second / h2::kOneBaseH, em[h2::kSizeSteps] = {18, 21, 27};
            for (int i = 0; i < h2::kSizeSteps; ++i)
                CHECK(c[i].same < 0 && fabsf(c[i].u - em[i] / 24 * s) < 1e-4f && c[i].u == h2::LiftU(sz.first, sz.second, 0, i, scene));
            CHECK(c[0].u < c[1].u && c[1].u < c[2].u);
        }
        const float n1080 = h2::LiftU(1920, 1080, 0, 1, scene); // (another value: Normal's)
        CHECK(h2::LiftU(1920, 1080, 0, -1, scene) == n1080 && h2::LiftU(1920, 1080, 0, 3, scene) == n1080);
    }
    {
        // the floor after the house (OW 1278 "Floor after house"): a type scale under 1 never takes the smallest text under
        // 14 px (LI's 0.952 at 800 x 600's 14 px floor made 13), above the floor the scale stays whole, over 1 untouched
        CHECK(h2::TypeEm(14, 0.952f) == 14 && h2::TypeEm(17 * h2::LiftU(800, 600, 0, 0, h2::kInFlight), 0.9f) >= 14);
        CHECK(h2::TypeEm(25, 0.952f) == 24 && h2::TypeEm(14, 1.178f) == 16 && h2::TypeEm(30, 1) == 30);
        float cardW[3] = {};
        for (int size = 0; size < 3; ++size) // (each size draws a different frame: its card's box)
        {
            h2::Model ms = m;
            ms.given.hudSize = size;
            h2::Frame fs;
            CHECK(fs.Build(ms, in, why) && fs.Find("card")->shown);
            cardW[size] = fs.Find("card")->x1 - fs.Find("card")->x0;
            printf("  hud size %d: card %.0f x %.0f px\n", size, cardW[size], fs.Find("card")->y1 - fs.Find("card")->y0);
        }
        CHECK(cardW[0] < cardW[1] && cardW[1] < cardW[2]);
    }

    // an unchanged frame: nothing sent, no glyph looked up, no list grown
    // (the rim lights for what is new, 7e1d7ce7d h2_archrim.cpp RimEvents: one slot made in the second frame of a new HUD, empty again
    // within 1.3 s; no other frame sends more than the bar)
    int early = 0, late = 0;
    size_t most = 0;
    for (int i = 0; i < 120; ++i) // (the clock moves: no block is made from it)
    {
        m.given.t += 1.0 / 60;
        CHECK(fr.Build(m, in, why));
        (i < 84 ? early : late) += fr.cost.sent > h2::CostBar::unchangedSent || fr.cost.blockBytes || fr.cost.lookups;
        most = std::max(most, fr.cost.sent);
    }
    printf("  unchanged: over the bar %d of the first 84 frames and %d of the 36 after, at most %zu sent\n", early, late, most);
    CHECK(early <= 1 && late == 0 && most <= 600);
    printf("  unchanged: sent %zu, lookups %zu, grown %zu, draws %zu\n", fr.cost.sent, fr.cost.lookups, fr.cost.grows, fr.cost.draws);
    CHECK(fr.cost.sent <= h2::CostBar::unchangedSent && fr.cost.blockBytes == 0 && fr.cost.lookups == 0 && fr.cost.grows == 0 &&
          fr.cost.draws <= h2::CostBar::draws);

    // the place is the outlines' alone (h2_frame.cpp Extent; the maintainer 5 Dec 22:5x: "Glows, blooms and other VFX ... are
    // no reason to move panels"): what an element draws moves no box - the arch's low hull and shield (their plate and
    // glow), new words on the card - on any screen or size. The card itself is as large as its own target's words ask since 17 Dec
    // (h2_panels_kit.h; the maintainer, 17 Dec 20:21: no empty room) and stays in its corner (`fits`): nothing else moves for it
    {
        auto same = [](const h2::Frame& a, const h2::Frame& b, const char* fits = "") {
            bool eq = a.els.size() == b.els.size();
            for (size_t i = 0; eq && i < a.els.size(); ++i)
            {
                const h2::ElementOut &x = a.els[i], &y = b.els[i];
                eq = x.shown == y.shown && x.y0 == y.y0 && x.x1 == y.x1 && ((x.row && !strcmp(x.row->id, fits)) || (x.x0 == y.x0 && x.y1 == y.y1));
                if (!eq)
                    printf("  %s: box %.1f,%.1f-%.1f,%.1f against %.1f,%.1f-%.1f,%.1f\n", x.row ? x.row->id : "?", x.x0, x.y0, x.x1, x.y1, y.x0,
                           y.y0, y.x1, y.y1);
            }
            return eq;
        };
        for (int size : {0, 1, 2})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 800}, {1920, 1080}, {3440, 1440}})
            {
                h2::Model a = m, low = m, words = m;
                a.given.W = low.given.W = words.given.W = sz.first, a.given.H = low.given.H = words.given.H = sz.second;
                a.given.hudSize = low.given.hudSize = words.given.hudSize = size;
                low.own.hull.Set(0.2f), low.own.shield.Set(0.1f);
                words.target.name.Set(L"Quorvak Kress");
                h2::Frame fa, fl, fw, run;
                CHECK(fa.Build(a, in, why) && fl.Build(low, in, why) && fw.Build(words, in, why) && same(fa, fl) && same(fa, fw, "card"));
                CHECK(run.Build(a, in, why) && run.Build(low, in, why) && same(run, fa) && run.Build(words, in, why) && same(run, fa, "card"));
            }
    }

    // the clear centre (h2_elements.h kCentreClear; OW 6 Dec 01:09 "completely encroaches on the center of the screen"): on
    // every screen and size every element shown, each outline kExtentGap out of the ellipse through the quarter lines - or
    // standing in it, said ("in the clear centre": a fixture, or at its last give-way step); the trim (h2_panels_kit.h): the card, the list and
    // the weapons box no wider than their rows' widths, narrower at 1920 x 1080 with the fixture's words
    {
        for (int size : {0, 1, 2})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1366, 768}, {1920, 1080}, {3440, 1440}})
            {
                h2::Model g = m;
                g.given.W = sz.first, g.given.H = sz.second, g.given.hudSize = size;
                h2::Frame f;
                CHECK(f.Build(g, in, why));
                const float W = static_cast<float>(sz.first), H = static_cast<float>(sz.second);
                for (const h2::ElementOut& e : f.els)
                {
                    // (an element that draws only with its look handed in - the edges', the middle, the travel marks, the pad's
                    // layer, the sphere, the cue: none here, so not shown, the look named; the edges' rows held to the clear
                    // centre with a look: OWED, no unit test of the edges yet)
                    if (!e.row || e.row->kind == h2::kElArch)
                        continue;
                    if (e.need)
                    {
                        CHECK(!e.shown);
                        continue;
                    }
                    if (e.row->described) // (a window stands where the model describes one: DockedPages; none in a flight)
                    {
                        CHECK(!e.shown);
                        continue;
                    }
                    CHECK(e.shown);
                    const float a = h2::kCentreClear * W / 2, b = h2::kCentreClear * H / 2;
                    const float x = std::max(e.x0, std::min(W / 2, e.x1)) - W / 2, y = std::max(e.y0, std::min(H / 2, e.y1)) - H / 2;
                    const bool inside = (x / a) * (x / a) + (y / b) * (y / b) < 1;
                    if (inside)
                        printf("  %dx%d size %d: %s in the clear centre (%s)\n", sz.first, sz.second, size, e.row->id, e.gave.c_str());
                    CHECK(!inside || e.gave.find("in the clear centre") != std::string::npos);
                }
            }
        h2::Model g = m;
        g.given.W = 1920, g.given.H = 1080, g.given.hudSize = 1;
        h2::Frame f;
        CHECK(f.Build(g, in, why));
        for (const char* id : {"card", "list", "weapons"})
        {
            const h2::ElementOut* e = f.Find(id);
            const float most = e && e->row ? e->row->w * f.U() : 0;
            printf("  trim at 1920 x 1080: %s %.0f px wide (its row's most %.0f)\n", id, e ? e->x1 - e->x0 : 0.0f, most);
            CHECK(e && e->shown && e->x1 - e->x0 < most + 1); // (its house's reach either side: none in the base)
        }
        // the card is as wide as its own target's words (h2_panels_card.cpp CardWidth): wider words widen it, never past its row's
        // width; shorter ones never do
        {
            const h2::ElementOut* c0 = f.Find("card");
            h2::Model wide = g, fits = g;
            wide.target.name.Set(L"Maximilian Oberholzer-Vance"), wide.target.faction.Set(L"Bounty Hunters Guild");
            fits.target.name.Set(L"Kress Quorvak"), fits.target.faction.Set(L"Xenos");
            h2::Frame fw2, ff2;
            CHECK(fw2.Build(wide, in, why) && ff2.Build(fits, in, why));
            const h2::ElementOut *cw = fw2.Find("card"), *cf = ff2.Find("card");
            printf("  card room: the fixture %.0f px, a wider target %.0f px, one that fits %.0f px (the row's most %.0f)\n", c0->x1 - c0->x0,
                   cw->x1 - cw->x0, cf->x1 - cf->x0, c0->row->w * f.U());
            // (the test's type fills the row with the room already: a wider target cannot widen it here - the bench's
            // card_names sheets show it widening, round 6)
            CHECK(cf->x1 - cf->x0 <= c0->x1 - c0->x0 && cw->x1 - cw->x0 >= c0->x1 - c0->x0 && cw->x1 - cw->x0 < c0->row->w * f.U() + 1);
        }
    }

    // one number changes: the launcher's rounds
    m.weapons.launchers[0].rounds.v = 38;
    CHECK(fr.Build(m, in, why));
    printf("  one number: sent %zu, lookups %zu, grown %zu\n", fr.cost.sent, fr.cost.lookups, fr.cost.grows);
    CHECK(fr.cost.sent <= h2::CostBar::oneNumberSent && fr.cost.blockBytes == 0 && fr.cost.lookups <= h2::CostBar::oneNumberLookups);

    // a fight: every range, both meters, the target's bars and the speed moving every frame (beside it the same frames with
    // the wash-out pass off: what the pass adds)
    size_t worstSent = 0, worstDraws = 0, worstLook = 0, grown = 0, worstSentOff = 0;
    h2::Look fightOff = h2::BaseLook();
    fightOff.wash.method = h2::kWashOff;
    h2::FrameIn fightOffIn = in;
    fightOffIn.look = &fightOff;
    h2::Frame frOff;
    CHECK(frOff.Build(m, fightOffIn, why));
    for (int f = 0; f < 30; ++f)
    {
        m.own.shield.v = 0.8f - 0.013f * f, m.own.hull.v = 0.9f - 0.007f * f, m.own.speed.v = 82.0f + f;
        m.target.range.v = 427.0f - 3 * f, m.target.closing.v = 85.0f + f, m.target.shield.v = 0.3f - 0.009f * f;
        for (h2::Contact& c : m.contacts)
            if (c.range.Has())
                c.range.v -= 2;
        CHECK(fr.Build(m, in, why) && frOff.Build(m, fightOffIn, why));
        worstSentOff = std::max(worstSentOff, frOff.cost.sent);
        worstSent = std::max(worstSent, fr.cost.sent), worstDraws = std::max(worstDraws, fr.cost.draws);
        worstLook = std::max(worstLook, fr.cost.lookups);
        if (f > 2)
            grown += fr.cost.grows;
        CHECK(fr.cost.blockBytes == 0);
    }
    printf("  fight: worst sent %zu (the wash-out pass off: %zu), worst lookups %zu, worst draws %zu, grown after the third frame %zu\n", worstSent,
           worstSentOff, worstLook, worstDraws, grown);
    CHECK(worstSent <= h2::CostBar::fightSent && worstLook <= h2::CostBar::fightLookups && worstDraws <= h2::CostBar::draws && grown == 0);

    // fails alone
    {
        h2::FrameIn bad = in;
        bad.fail = {"card"};
        h2::Frame f2;
        CHECK(f2.Build(m, bad, why));
        CHECK(!f2.Find("card")->ok && f2.Find("card")->kept.Count() == 0);
        for (const char* id : {"arch", "list", "weapons", "pad"})
            CHECK(f2.Find(id)->ok && f2.Find(id)->kept.Count() > 0);
        // no arch solver: the arch alone is not shown, and says why
        h2::FrameIn noArch = in;
        noArch.archSolve = nullptr;
        h2::Frame f5;
        CHECK(f5.Build(m, noArch, why));
        CHECK(!f5.Find("arch")->shown && f5.Find("arch")->gave.find("solver") != std::string::npos && f5.Find("card")->shown);
    }

    // capable: a press on KRESS's row targets KRESS by id; performed; the card shows it the next frame; a stale id refused
    {
        const h2::ElementOut* list = fr.Find("list");
        uint32_t kress = 0;
        for (const h2::Contact& c : m.contacts)
            if (c.name.Has() && c.name.v == L"KRESS")
                kress = c.id.v;
        const h2::HitBox* row = nullptr;
        for (const h2::HitBox& h : list->hits)
            if (h.subject == kress)
                row = &h;
        CHECK(row != nullptr);
        h2::Action a;
        CHECK(row && fr.Press((row->x0 + row->x1) / 2, (row->y0 + row->y1) / 2, a));
        CHECK(a.kind == h2::ActionKind::Target && a.subject == kress && a.from == "list");
        CHECK(h2::Perform(m, a).answer == h2::Answer::Done);
        CHECK(m.target.id.v == kress && m.target.name.v == L"KRESS");
        CHECK(fr.Build(m, in, why));
        CHECK(fr.Find("card")->freshWords); // (the card's words made again for its new target)
        h2::Action stale = a;
        stale.subject = 9999;
        const h2::Outcome o = h2::Perform(m, stale);
        CHECK(o.answer == h2::Answer::Refused && o.why.find("stale") != std::string::npos);
        h2::Action none;
        CHECK(!fr.Press(5, 5, none)); // (no hit box in the top-left corner)
    }
    // efficient, the target switch (h2_kinds.h KindFns::words): another target with the same facts known - only the card's and
    // the list's words blocks are made again (the only block bytes written), their kept blocks (the panels, the range's line,
    // the bars) and the kept keys as they were, nothing else made; the frame's blocks, unknowns and plan then equal a frame
    // drawn fresh for that target (places and colours: the atlas holds the first target's glyphs too). A fact the chrome
    // reads changing its kind (the shield's bar unknown: its form) makes the card's kept block again
    {
        h2::Frame fa, fb;
        h2::Model fm; // (the fixture as read: the press above performed on m)
        CHECK(LoadFixture("fight", fm));
        CHECK(fa.Build(fm, in, why));
        const h2::ElementOut *ca = fa.Find("card"), *la = fa.Find("list");
        CHECK(ca && la && ca->words.Count() > 0 && la->words.Count() > 0 && ca->kept.Count() > ca->words.Count());
        const uint64_t cardKept = ca ? ca->keyKept : 0, listKept = la ? la->keyKept : 0, cardWords = ca ? ca->keyWords : 0;
        // (KRESS's row held, as the game fills a target: every fact the card reads known, as the fixture's target's; its name of the
        // fixture's own letters, so the card is as wide: a card is as wide as its target's words)
        h2::Model sw = fm;
        sw.target.id.Set(105), sw.target.name.Set(L"Leinenbach Dustin"), sw.target.shield.Set(0.92f), sw.target.hull.Set(0.55f), sw.target.range.Set(280), sw.target.closing.Set(-40);
        CHECK(fa.Build(sw, in, why) && fa.cost.atlasRepaint == 0);
        // (the boxes stand: the card's words are as wide, and the list's names are measured in the held voice too, ListWidth)
        CHECK(ca->freshWords && !ca->fresh && ca->keyKept == cardKept && ca->keyWords != cardWords);
        CHECK(la->freshWords && !la->fresh && la->keyKept == listKept); // (the held row moved)
        for (const char* id : {"arch", "weapons", "pad"})
            CHECK(!fa.Find(id)->fresh && !fa.Find(id)->freshWords);
        CHECK(fa.cost.blockBytes == (ca->words.Count() + la->words.Count()) * sizeof(h2::V));
        CHECK(fb.Build(sw, in, why));
        bool same = fa.els.size() == fb.els.size() && fa.plan.size() == fb.plan.size();
        for (size_t i = 0; same && i < fa.els.size(); ++i)
        {
            const h2::ElementOut &x = fa.els[i], &y = fb.els[i];
            same = x.shown == y.shown && x.unknown == y.unknown && x.gaps.size() == y.gaps.size();
            for (int L = 0; same && L < h2::kLayers; ++L)
                for (const auto& lists : {std::make_pair(&x.kept, &y.kept), std::make_pair(&x.words, &y.words)})
                {
                    const auto &a = lists.first->v[L], &b = lists.second->v[L];
                    same = same && a.size() == b.size();
                    for (size_t k = 0; same && k < a.size(); ++k)
                        same = a[k].x == b[k].x && a[k].y == b[k].y && a[k].col == b[k].col;
                }
        }
        for (size_t i = 0; same && i < fa.plan.size(); ++i)
            same = fa.plan[i].layer == fb.plan[i].layer && fa.plan[i].element == fb.plan[i].element && fa.plan[i].first == fb.plan[i].first &&
                   fa.plan[i].count == fb.plan[i].count;
        CHECK(same);
        h2::Model gone = sw;
        gone.target.shield.Clear();
        CHECK(fa.Build(gone, in, why) && ca->fresh && ca->keyKept != cardKept);
    }

    // robust: the unknown model builds, every element whose facts are all unknown not drawn at all ("Hide the panel too",
    // OW 4 Dec 20:55), naming what it does not know; one fact known again draws its element, its unknowns hidden
    {
        h2::Model u;
        CHECK(LoadFixture("unknown", u));
        h2::Frame f3;
        CHECK(f3.Build(u, in, why));
        const h2::ElementOut *arch = f3.Find("arch"), *card = f3.Find("card");
        CHECK(!arch->shown && arch->allUnknown && !arch->unknown.empty());
        CHECK(!card->shown && card->allUnknown && std::find(card->unknown.begin(), card->unknown.end(), "target.range") != card->unknown.end());
        // (no weapons known, no supply count given: neither drawn - "Hide unknowns", OW 4 Dec 18:41)
        CHECK(!f3.Find("weapons")->shown && !f3.Find("pad")->shown);
        printf("%s", f3.Report().c_str());
        u.target.name.Set(L"Dustin"), u.own.speed.Set(80);
        CHECK(f3.Build(u, in, why) && f3.Find("card")->shown && !f3.Find("card")->allUnknown && f3.Find("arch")->shown);
    }
}
// parents that are not there, the fixtures, every fact unknown alone, the walk of what is known
void WhereItStands(h2::Model& m, h2::FrameIn& in, h2::Frame& fr)
{
    std::string why;
    // general: an element whose parent is not shown takes the place its parent would have had (h2_frame.cpp Place) - a
    // ship with no guns and no launchers (tests\unit\fixtures\hud2core\noweapons.txt) keeps its pad's cross, at the weapons
    // box's corner: its right edge and foot the box's (the fight's box, at a screen where neither gives way); at every screen
    // and HUD size shown at Normal, none over another; a parent that names no element still hides it (fails closed)
    {
        h2::Model fm, nw;
        CHECK(LoadFixture("fight", fm) && LoadFixture("noweapons", nw));
        CHECK(nw.weapons.guns.empty() && nw.weapons.launchers.empty() && nw.supplies.nano.Has());
        h2::Frame ff, fn;
        CHECK(ff.Build(fm, in, why) && fn.Build(nw, in, why));
        const h2::ElementOut *box = ff.Find("weapons"), *pad = fn.Find("pad");
        printf("  no weapons: weapons %s (%s); pad %s at %.0f,%.0f-%.0f,%.0f (%s); the fight's box %.0f,%.0f-%.0f,%.0f\n",
               fn.Find("weapons")->shown ? "shown" : "not shown", fn.Find("weapons")->gave.c_str(), pad->shown ? "shown" : "not shown",
               pad->x0, pad->y0, pad->x1, pad->y1, pad->gave.c_str(), box->x0, box->y0, box->x1, box->y1);
        CHECK(!fn.Find("weapons")->shown && fn.Find("weapons")->gave == "no weapons");
        CHECK(pad->shown && pad->ok && pad->kept.Count() > 0 && pad->gave.find("weapons") != std::string::npos);
        // (the pad's foot where the box's home puts its foot)
        const h2::Row* wr = fn.Find("weapons")->row; // (as the layout placed it)
        CHECK(box->shown && pad->gave.find("gave way") == std::string::npos);
        float room = -1; // (the box's corner room from the edges: h2_elements.h EdgeGap)
        CHECK(h2::EdgeGap(ShippedLayout(), wr->home, static_cast<float>(nw.given.H), room));
        CHECK(pad->x1 == box->x1 && fabsf(pad->y1 - (nw.given.H - room)) < 0.01f && pad->x1 - pad->x0 < box->x1 - box->x0);
        for (int size : {1, 0, 2})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1920, 1080}, {2560, 1080}, {3840, 2160}})
            {
                h2::Model g = nw;
                g.given.W = sz.first, g.given.H = sz.second, g.given.hudSize = size;
                h2::Frame f7;
                CHECK(f7.Build(g, in, why));
                int over = 0;
                for (const h2::ElementOut& a : f7.els)
                    for (const h2::ElementOut& c : f7.els)
                        if (&a < &c && a.shown && c.shown && a.x0 < c.x1 && c.x0 < a.x1 && a.y0 < c.y1 && c.y0 < a.y1 && !a.circle && !c.circle)
                            ++over;
                const h2::ElementOut* p = f7.Find("pad");
                if (!p->shown || over)
                    printf("  no weapons %dx%d size %d: pad %s (%s), %d boxes over another\n", sz.first, sz.second, size,
                           p->shown ? "shown" : "not shown", p->gave.c_str(), over);
                CHECK((p->shown || size != 1) && over == 0);
            }
        {
            // a corner home's room (px): the shipped layout's edge_gap, 18 all round at 1080, 10 at 600; not a corner home:
            // false; another look's edge_gap moves all four corners alike (one distance, the bench plan section 9 item 1)
            const h2::Layout& lay = ShippedLayout();
            float g = 0;
            CHECK(lay.edgeGap == 18 && h2::EdgeGap(lay, h2::Home::BottomRight, 1080, g) && fabsf(g - 18) < 1e-3f);
            CHECK(h2::EdgeGap(lay, h2::Home::TopLeft, 600, g) && fabsf(g - 10) < 1e-3f);
            CHECK(!h2::EdgeGap(lay, h2::Home::TopCentre, 1080, g) && !h2::EdgeGap(lay, h2::Home::Parent, 1080, g));
            h2::Layout wide;
            std::string no;
            CHECK(h2::ReadLook(ShippedLayoutText() + "look\twide\tstandard\nset\twide\tedge_gap\t30\n", "wide", wide, no) && wide.stamp != lay.stamp);
            for (h2::Home h : {h2::Home::TopLeft, h2::Home::TopRight, h2::Home::BottomLeft, h2::Home::BottomRight})
                CHECK(h2::EdgeGap(wide, h, 1080, g) && fabsf(g - 30) < 1e-3f);
        }
        // the anti-overlap rule (h2_frame.cpp Extent, h2_elements.h kExtentGap; the maintainer 5 Dec 18:41 / 22:5x): on every
        // screen and size, no two shown elements' outlines (box, the arch's rim circle) come nearer than kExtentGap, their
        // light not counted; every five shown at Normal; every box whole on the screen, the card at its corner's room from the
        // edges (h2_elements.h EdgeGap)
        for (int size : {1, 0, 2})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1600, 1200}, {1280, 800}, {1920, 1200}, {1280, 720}, {1920, 1080},
                                   {2560, 1080}, {3440, 1440}, {3840, 1080}, {5120, 1440}, {1280, 1024}})
            {
                h2::Model g = fm;
                g.given.W = sz.first, g.given.H = sz.second, g.given.hudSize = size;
                h2::Frame f8;
                CHECK(f8.Build(g, in, why));
                {
                    const h2::ElementOut* c = f8.Find("card");
                    const h2::Row* cr = c ? c->row : nullptr;
                    float room = -1;
                    CHECK(cr && c && h2::EdgeGap(ShippedLayout(), cr->home, static_cast<float>(g.given.H), room));
                    CHECK(c && c->shown && fabsf(c->x1 - (g.given.W - room)) < 0.01f && (c->y0 >= room - 0.01f));
                }
                struct B
                {
                    bool circle = false;
                    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, cx = 0, cy = 0, r = 0;
                    std::vector<h2::P> drawn; // (a bottom corner's panel: its cut corners beside the arch)
                };
                auto outline = [](const h2::ElementOut& e) {
                    B b;
                    b.circle = e.circle, b.cx = e.cx, b.cy = e.cy, b.r = e.r;
                    b.x0 = e.x0, b.y0 = e.y0, b.x1 = e.x1, b.y1 = e.y1;
                    const bool right = e.row->home == h2::Home::BottomRight;
                    if (right || e.row->home == h2::Home::BottomLeft)
                        b.drawn = h2::OutlineOf(h2::BaseForm().left.panel, e.x0, e.y0, e.x1, e.y1, e.u);
                    if (right)
                        b.drawn = h2::MirrorX(b.drawn, e.x0, e.x1);
                    return b;
                };
                auto nearer = [H = static_cast<float>(sz.second)](const B& a, const B& c, float gap) {
                    if (a.circle == c.circle)
                        return !(a.x1 + gap <= c.x0 || c.x1 + gap <= a.x0 || a.y1 + gap <= c.y0 || c.y1 + gap <= a.y0);
                    const B& o = a.circle ? a : c;
                    const B& q = a.circle ? c : a;
                    if (!q.drawn.empty()) // (its drawn line kFootClearH off the rim: h2_elements.h)
                    {
                        float least = 1e9f;
                        for (size_t k = 0; k < q.drawn.size(); ++k)
                            for (int s = 0; s <= 64; ++s)
                            {
                                const h2::P &f = q.drawn[k], &t = q.drawn[(k + 1) % q.drawn.size()];
                                least = std::min(least, hypotf(f.x + (t.x - f.x) * s / 64 - o.cx, f.y + (t.y - f.y) * s / 64 - o.cy));
                            }
                        return least < o.r + h2::kFootClearH * H - 1;
                    }
                    const float x = std::max(q.x0, std::min(o.cx, q.x1)), y = std::max(q.y0, std::min(o.cy, q.y1));
                    return hypotf(x - o.cx, y - o.cy) < o.r + gap;
                };
                const float gap = h2::kExtentGap * f8.Find("card")->uN - 1; // (Normal's at every HUD size; a pixel's slack: the slide's own +1)
                int near = 0, off = 0, shown = 0;
                for (size_t i = 0; i < f8.els.size(); ++i)
                {
                    const h2::ElementOut& a = f8.els[i];
                    if (!a.shown)
                        continue;
                    ++shown;
                    const bool out = a.x0 < 0 || a.y0 < 0 || a.x1 > sz.first || a.y1 > sz.second;
                    if (out)
                        printf("  %dx%d size %d: %s outside the screen: %.1f,%.1f-%.1f,%.1f\n", sz.first, sz.second, size, a.row->id, a.x0, a.y0, a.x1, a.y1);
                    off += out;
                    for (size_t j = i + 1; j < f8.els.size(); ++j)
                    {
                        const h2::ElementOut& c = f8.els[j];
                        if (c.shown && nearer(outline(a), outline(c), gap))
                            ++near, printf("  %dx%d size %d: %s and %s outlines nearer than the gap\n", sz.first, sz.second, size, a.row->id, c.row->id);
                    }
                }
                CHECK(near == 0 && off == 0 && f8.Find("arch")->shown && f8.Find("card")->shown);
                CHECK(shown == 5);
            }
    }
    // THE PANELS ARE FIXTURES (h2_elements.h ElementDef::fixture; the maintainer, 17 Dec 16:43: they "must NEVER move or give way to
    // something else"): at every screen and HUD size, with the keyboard and the pad, in a fight and in calm, alone or with every card,
    // warning and the pad's letters up, ten guns or four, the card, the list and the weapons box stand at their own corner, shown, never slid,
    // of one width whatever else stands; a row for the target, for each attacker and for each gun; the warnings and what the player
    // types are never hidden; HUD size leaves the arch its size (ElementDef::sized)
    {
        h2::EdgesLook look = TalkLook();
        h2::FrameIn with = in;
        with.edges = &look;
        const auto scene = [&](const std::vector<const char*>& over, h2::Model& out) {
            out = h2::Model();
            CHECK(LoadFixture("fight", out));
            for (const char* name : over)
            {
                std::string text;
                h2text::Overlay o;
                CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, o, why) && h2text::LayOver(o, out, why));
            }
            out.given.situation = h2::kSitCombat;
        };
        // (a panel's size is never the fight's: OW 2000 "I don't want panel size to be dependant on combat state". Each scene again in
        // calm: every fixture shown in both stands in the same box, none slid; the calm layer may hide one - h2_sense.h CalmHides)
        const auto calmSame = [&](const h2::Model& fight, const h2::Frame& f, const char* what) {
            h2::Model calm = fight;
            calm.given.situation = h2::kSitCalm;
            h2::Frame fc;
            CHECK(fc.Build(calm, with, why));
            int both = 0;
            for (const char* id : {"card", "list", "weapons", "pad", "nn"})
            {
                const h2::ElementOut *a = f.Find(id), *b = fc.Find(id);
                if (!a || !b || !a->shown || !b->shown)
                    continue;
                ++both;
                const bool same = a->x0 == b->x0 && a->x1 == b->x1 && a->y0 == b->y0 && a->y1 == b->y1;
                if (!same)
                    printf("  fixtures %s: %s %.1f,%.1f-%.1f,%.1f in a fight, %.1f,%.1f-%.1f,%.1f in calm\n", what, id, a->x0, a->y0, a->x1, a->y1, b->x0,
                           b->y0, b->x1, b->y1);
                CHECK(same);
            }
            for (const h2::ElementOut& e : fc.els)
                if (e.row && e.row->fixture)
                    CHECK(!e.noRoom && e.gave.find("slid") == std::string::npos);
            CHECK(both > 0);
        };
        const std::vector<std::vector<const char*>> scenes = { // (vectors: an initializer_list kept past its line names nothing)
            {}, {"talk"}, {"edges", "comm", "maneuvers"}, {"talk", "typing_pad"}, {"many_guns"}, {"many_guns", "edges", "talk", "comm", "maneuvers"}};
        for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 800}, {1280, 1024}, {1920, 1080}, {2560, 1080}, {3840, 2160}})
            for (bool keys : {false, true})
            {
                float archR = 0;
                for (int size : {1, 0, 2})
                {
                    float wide[2] = {}, escorted = 0; // (the list's and the four guns' box's width, the first scene's; the list's with escorts in it)
                    for (size_t k = 0; k < scenes.size(); ++k)
                    {
                        h2::Model one;
                        scene(scenes[k], one);
                        if (keys)
                        {
                            std::string text;
                            h2text::Overlay o;
                            CHECK(FileText(g_test.fixtures + "\\hud2core\\keyboard.txt", text) && h2text::ReadOverlay(text, o, why) && h2text::LayOver(o, one, why));
                        }
                        one.given.W = sz.first, one.given.H = sz.second, one.given.hudSize = size;
                        h2::Frame f;
                        CHECK(f.Build(one, with, why));
                        float room = -1;
                        CHECK(h2::EdgeGap(ShippedLayout(), h2::Home::BottomLeft, one.given.H, room));
                        const h2::ElementOut *card = f.Find("card"), *list = f.Find("list"), *box = f.Find("weapons"), *arch = f.Find("arch");
                        const bool home = card->shown && list->shown && box->shown && fabsf(card->y0 - room) < 0.51f && fabsf(card->x1 - (one.given.W - room)) < 0.51f &&
                                          fabsf(list->x0 - room) < 0.51f && fabsf(list->y1 - (one.given.H - room)) < 0.51f &&
                                          fabsf(box->x1 - (one.given.W - room)) < 0.51f && fabsf(box->y1 - (one.given.H - room)) < 0.51f;
                        if (!home)
                            printf("  fixtures %dx%d size %d %s scene %zu: card (%s), list (%s), weapons (%s; %.1f,%.1f) not at home\n", sz.first, sz.second, size,
                                   keys ? "keys" : "pad", k, card->gave.c_str(), list->gave.c_str(), box->gave.c_str(), box->x0, box->y1);
                        CHECK(home);
                        {
                            char what[64];
                            snprintf(what, sizeof what, "%dx%d size %d %s scene %zu", sz.first, sz.second, size, keys ? "keys" : "pad", k);
                            calmSame(one, f, what);
                        }
                        for (const h2::ElementOut& e : f.els)
                        {
                            if (e.row && e.row->fixture)
                                CHECK(!e.noRoom && e.gave.find("slid") == std::string::npos && e.gave.find("rows") == std::string::npos);
                            if (e.row && e.row->always)
                                CHECK(!e.noRoom);
                        }
                        // (its width: the same with every card and warning up - the list's everywhere, the box's while its guns are the same)
                        if (!wide[0])
                            wide[0] = list->x1 - list->x0, wide[1] = box->x1 - box->x0;
                        // (the escorts stand in the list, which is as wide as its names ask, 564a26aa9: wider with theirs, and one width in every scene with them)
                        const float list0 = list->x1 - list->x0;
                        if (!one.allies.empty() && !escorted)
                            escorted = list0;
                        CHECK(list0 == (one.allies.empty() ? wide[0] : escorted) && list0 >= wide[0] && (k >= 4 || box->x1 - box->x0 == wide[1]));
                        // (its rows: the target, each attacker; each gun and launcher)
                        size_t mustMiss = 0;
                        for (const h2::Contact& c : one.contacts)
                            if (h2::Listed(c) && c.id.Has() && ((one.target.id.Has() && c.id.v == one.target.id.v) || (c.firing.Has() && c.firing.v)))
                                mustMiss += std::none_of(list->hits.begin(), list->hits.end(), [&](const h2::HitBox& h) { return h.subject == c.id.v; });
                        CHECK(mustMiss == 0);
                        CHECK(box->kept.rows.size() >= one.weapons.guns.size() + one.weapons.gone.size());
                        if (!archR)
                            archR = arch->r;
                        CHECK(arch->r == archR);
                    }
                }
            }
        // (a contact's name longer than the two the list is sized by: the list widens to hold it whole at 1920 x 1080, no cut said -
        // h2_panels_list.cpp ListWidth; OW 1157 "Cut only when the panel would otherwise overrun the arch" - and stays at home)
        for (int size : {0, 1, 2})
            for (bool keys : {false, true})
            {
                h2::Model plain, longer;
                scene(keys ? std::initializer_list<const char*>{"keyboard", "tabs"} : std::initializer_list<const char*>{}, plain);
                scene(keys ? std::initializer_list<const char*>{"keyboard", "tabs", "longname"} : std::initializer_list<const char*>{"longname"}, longer);
                for (h2::Model* one : {&plain, &longer})
                    one->given.W = 1920, one->given.H = 1080, one->given.hudSize = size;
                h2::Frame fp, fl;
                CHECK(fp.Build(plain, with, why) && fl.Build(longer, with, why));
                const h2::ElementOut *lp = fp.Find("list"), *ll = fl.Find("list");
                // (at the width's cap its name goes on under itself, OW 2212, 31cdc07ba, 7e9fcd177: the list grows upward, or, where a name of
                // the plain list asks as many lines, its own row stands on more lines than a short name's)
                const auto high = [&](uint32_t id) {
                    for (const h2::HitBox& b : ll ? ll->hits : std::vector<h2::HitBox>())
                        if (b.kind == h2::ActionKind::Target && b.subject == id)
                            return b.y1 - b.y0;
                    return 0.0f;
                };
                const float line = std::min(high(106) > 0 ? high(106) : 1e9f, high(105) > 0 ? high(105) : 1e9f); // (HALE's, KRESS's: one)
                const float grew = lp && ll ? ll->x1 - ll->x0 - (lp->x1 - lp->x0) : -1;
                CHECK(grew >= 0 && lp->shown && ll->shown && (grew > 0 || ll->y0 < lp->y0 || high(4) > 1.4f * line) && ll->x0 == lp->x0 && ll->y1 == lp->y1);
                CHECK(ll && std::none_of(ll->pending.begin(), ll->pending.end(), [](const std::string& s) { return s.find("contact's name cut") != std::string::npos; }));
            }
    }
    // robust, fact by fact (design.md section 4): every fact of the fight model made unknown alone - the frame still draws,
    // no element that drew fails, an element that does not read the fact names no new unknown; the fact is drawn as its
    // row's unknown form (named), or an element reading it is not shown (named), or it is read and not drawn (listed)
    {
        h2::Model base = m;
        h2::Frame f0;
        CHECK(f0.Build(base, in, why));
        int facts = 0;
        h2text::Walk(base, [&](const std::string&, h2::Known&) { ++facts; });
        int drawn = 0, hidden = 0, unread = 0, quiet = 0, worse = 0;
        std::string hiddenBy, unreadList, quietList;
        for (int i = 0; i < facts; ++i)
        {
            h2::Model one = base;
            std::string path;
            int at = 0;
            h2text::Walk(one, [&](const std::string& p, h2::Known& k) {
                if (at++ == i)
                    path = p, k = h2::Known::Unknown;
            });
            h2::Frame f;
            if (!f.Build(one, in, why))
            {
                ++worse;
                printf("  robust: %s unknown: the frame refused: %s\n", path.c_str(), why.c_str());
                continue;
            }
            bool named = false, gone = false;
            for (size_t e = 0; e < f.els.size(); ++e)
            {
                const h2::ElementOut& a = f.els[e];
                const h2::ElementOut& was = f0.els[e];
                const bool reads = h2::ReadsReach(a.row->reads, path.c_str(), false); // (the frame's own matcher)
                if (was.shown && was.ok && a.shown && !a.ok)
                    ++worse, printf("  robust: %s unknown: %s failed: %s\n", path.c_str(), a.row->id, a.why.c_str());
                for (const std::string& u : a.unknown)
                    if (u == path)
                        named = true;
                    else if (!reads && std::find(was.unknown.begin(), was.unknown.end(), u) == was.unknown.end())
                        ++worse, printf("  robust: %s unknown: %s (not reading it) names %s\n", path.c_str(), a.row->id, u.c_str());
                if (was.shown && !a.shown && reads)
                    gone = true, hiddenBy += " " + path + " (" + a.row->id + ": " + a.gave + ")";
            }
            bool read = false;
            for (const h2::ElementOut& a : f.els)
                read = read || h2::ReadsReach(a.row->reads, path.c_str(), false);
            if (named)
                ++drawn;
            else if (gone)
                ++hidden;
            else if (!read)
                ++unread, unreadList += " " + path;
            else
                ++quiet, quietList += " " + path;
        }
        // (read and not drawn as unknown: a row reads it and draws nothing for it unknown - a pending part, a fact used
        // only as a key (ids), or one whose unknown has no form yet (firing / hitting chevrons): the list says which)
        printf("  robust: %d facts each unknown alone: %d drawn unknown, %d with a reader not shown, %d read by no row, "
               "%d read and not drawn as unknown, %d worse\n", facts, drawn, hidden, unread, quiet, worse);
        printf("    not shown:%s\n    read by no row:%s\n    read, not drawn as unknown:%s\n", hiddenBy.c_str(), unreadList.c_str(), quietList.c_str());
        CHECK(facts > 50 && worse == 0 && drawn > 0);
    }
    // the known-facts walk goes into a part of the model only where a row may read below it (h2::ReadsReach's `below`, the
    // walk's Meets): the same rows known as a walk of all - for every row and every fact of the fight model, a fact under a
    // row's reads has each part it stands in (each prefix ending on a field's edge) met by that row
    {
        CHECK(h2::ReadsReach("target.range", "target", true) && !h2::ReadsReach("target.range", "target", false));
        CHECK(h2::ReadsReach("contacts[].name", "contacts", true) && h2::ReadsReach("contacts[].name", "contacts[3]", true));
        CHECK(h2::ReadsReach("contacts[].name", "contacts[3].name", false) && h2::ReadsReach("target", "target.range", false));
        CHECK(!h2::ReadsReach("target.range", "targetx", true) && !h2::ReadsReach("target.ran", "target.range", true) && !h2::ReadsReach("target.range", "targ", true));
        CHECK(h2::ReadsReach("own.hull,target.range", "target", true) && !h2::ReadsReach("own.hull,target.range", "own.shield", true));
        h2::Model base = m;
        std::vector<std::string> paths;
        h2text::Walk(base, [&](const std::string& p, h2::Known&) { paths.push_back(p); });
        int nRows = 0, under = 0, missed = 0;
        const h2::ElementDef* rows = h2::Elements(nRows);
        for (int i = 0; i < nRows; ++i)
            for (const std::string& p : paths)
            {
                if (!rows[i].reads || !rows[i].reads[0] || !h2::ReadsReach(rows[i].reads, p.c_str(), false))
                    continue;
                ++under;
                for (size_t c = 1; c < p.size(); ++c)
                    if (p[c] == '.' || p[c] == '[')
                        if (const std::string part = p.substr(0, c); !h2::ReadsReach(rows[i].reads, part.c_str(), true))
                            ++missed, printf("  known walk: %s reads %s but the walk would skip %s\n", rows[i].id, p.c_str(), part.c_str());
            }
        printf("  known walk: %zu facts, %d rows, %d (row, fact) pairs read, %d parts skipped wrongly\n", paths.size(), nRows, under, missed);
        CHECK(paths.size() > 50 && under > 50 && missed == 0);
    }
}
// the hold of who hits us, the list's cap and its room beside the chat, the scope and the notices
void TheListsRoom(h2::Model& m, h2::FrameIn& in, h2::Frame& fr)
{
    std::string why;
    // the renderer holds "hitting us" 1.5 s by contact id (the model carries this frame's hits); "firing at us" carries
    // the game's threat rules' own hold in the fact and is not held again
    {
        h2::Model hm = m;
        for (h2::Contact& c : hm.contacts)
            c.hitting.Set(false);
        hm.given.t = 100;
        h2::Frame fh;
        CHECK(fh.Build(hm, in, why));
        // (a row's chevrons are a slot of their own: a flip makes that slot again, never the list's words or kept block)
        auto slotMade = [](const h2::ElementOut* e) {
            bool any = false;
            for (size_t i = 0; e && i < e->slotsUsed; ++i)
                any = any || e->slots[i].made;
            return any;
        };
        auto still = [](const h2::ElementOut* e) { return e && !e->fresh && !e->freshWords; };
        hm.contacts[0].hitting.Set(true);
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && slotMade(fh.Find("list"))); // (hit: the row's chevrons change)
        hm.contacts[0].hitting.Set(false), hm.given.t = 100.5;
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && !slotMade(fh.Find("list"))); // (held: unchanged)
        hm.given.t = 102;
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && slotMade(fh.Find("list"))); // (the hold over)
        hm.contacts[0].firing.Set(!(hm.contacts[0].firing.Has() && hm.contacts[0].firing.v));
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && slotMade(fh.Find("list"))); // (firing flips)
        // (a row's meters, h2_panels_list.cpp RowMeters: one known for the first time draws its cells; a step inside one cell makes
        // that cell's slot alone, a smaller one nothing)
        auto made = [](const h2::ElementOut* e) {
            int n = 0;
            for (size_t i = 0; e && i < e->slotsUsed; ++i)
                n += e->slots[i].made;
            return n;
        };
        hm.contacts[0].hull.Set(0.95f), hm.contacts[0].shield.SetNone();
        CHECK(fh.Build(hm, in, why) && fh.Find("list")->fresh);
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && made(fh.Find("list")) == 0);
        hm.contacts[0].hull.Set(0.92f);
        // (... and the bar's one light, which reaches as far as it is lit: a straight row of cells lights as one thing, bb33b61bb, OW 2366)
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && made(fh.Find("list")) == 2);
        hm.contacts[0].hull.Set(0.915f);
        CHECK(fh.Build(hm, in, why) && still(fh.Find("list")) && made(fh.Find("list")) == 0);
    }
    // the escorts as the list's last rows take the room of as many contacts at most (h2_panels_list.cpp MeasureList, the room search of
    // h2_frame.cpp Place): no count between skipped
    {
        h2::EdgesLook look;
        h2::FrameIn with = in;
        with.edges = &look;
        for (int size : {1, 2})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1080}})
            {
                h2::Model em = m;
                em.given.W = sz.first, em.given.H = sz.second, em.given.hudSize = size;
                h2::Frame alone, both;
                CHECK(alone.Build(em, in, why));
                em.allies.resize(2);
                for (h2::Contact& s : em.allies)
                    s.name.Set(L"Juni"), s.hull.Set(1);
                CHECK(both.Build(em, with, why));
                const h2::ElementOut *a = alone.Find("list"), *b = both.Find("list");
                CHECK(a->shown && b->shown && (b->rows == a->rows || (b->rows < a->rows && b->rows >= std::max(5, a->rows - 2)))); // (the enemies first)
            }
    }
    // the list's hard cap and the chat's least lines (OW 2271): whatever the size and the screen, with the Neural Net panel tall, eight
    // ships, two escorts and the typing box open, the chat keeps its least lines and nothing in the column meets; the target has its
    // row, the escorts theirs, and no name is cut
    {
        h2::EdgesLook look = TalkLook();
        h2::FrameIn with = in;
        with.edges = &look;
        for (const char* size : {"", "small", "large"})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1920, 1080}, {1280, 1024}})
            {
                h2::Model one = m;
                for (const char* name : {"edges", "talk", size})
                    if (*name)
                    {
                        std::string text;
                        h2text::Overlay over;
                        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, one, why));
                    }
                one.given.W = sz.first, one.given.H = sz.second;
                while (one.contacts.size() < 8)
                    one.contacts.push_back(one.contacts[0]), one.contacts.back().id.Set(900 + static_cast<uint32_t>(one.contacts.size()));
                for (h2::Contact& c : one.contacts)
                    c.name.Set(L"Brendan Haushalter");
                one.edges.nn.event.Set(L"MISSION UPDATED"), one.edges.nn.radiation.Set(true);
                h2::Frame f;
                CHECK(f.Build(one, with, why));
                const h2::ElementOut *nn = f.Find("nn"), *chat = f.Find("chat"), *typing = f.Find("typing"), *list = f.Find("list");
                CHECK(nn->shown && chat->shown && typing->shown && list->shown && list->rows >= 1);
                CHECK(chat->rows >= look.chatLeast && chat->y0 > nn->y1 && fabsf(typing->y0 - chat->y1) < 1.5f && list->y0 > typing->y1);
                for (const std::string& s : list->pending)
                    CHECK(s.find("cut to fit") == std::string::npos);
                // (two names whose lines pass its limit: whole, and the Neural Net panel and the chat leave them that room)
                h2::Model tall = one;
                for (h2::Contact& c : tall.contacts)
                    c.name.Set(L"Liberty Navy Patriot Heavy Escort Wing Commander Alexandria");
                h2::Frame ft;
                CHECK(ft.Build(tall, with, why));
                const h2::ElementOut *n3 = ft.Find("nn"), *c3 = ft.Find("chat"), *t3 = ft.Find("typing"), *l3 = ft.Find("list");
                CHECK(l3->rows >= 2 && c3->rows >= look.chatLeast && c3->y0 > n3->y1 && fabsf(t3->y0 - c3->y1) < 1.5f && l3->y0 > t3->y1);
                // ITS LIMIT COUNTS SHIPS (OW 2271, 2296): 8 one-line rows, 7 at Large, the escorts' lines in them, and the mouse's
                // filter icons no row (h2_panels_list.cpp CapRows): with short names as many ships with the icons as without; the
                // column still stands with them, a long goal and the window buttons
                for (bool mouse : {false, true})
                {
                    h2::Model most = one;
                    for (const char* name : {"keyboard", "nn_windows", "tabs"})
                    {
                        std::string text;
                        h2text::Overlay over;
                        if (mouse)
                            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, most, why));
                    }
                    most.edges.nn.objective.Set(L"Destroy the Enemy Rogues before they reach the jump gate to New York");
                    for (h2::Contact& c : most.contacts)
                        c.name.Set(L"Juni");
                    most.allies.resize(2);
                    for (h2::Contact& s : most.allies)
                        s.name.Set(L"Juni"), s.hull.Set(1);
                    h2::EdgesLook shows = look;
                    h2::FrameIn its = in;
                    its.edges = &shows;
                    h2::Frame fm2;
                    CHECK(fm2.Build(most, its, why));
                    const h2::ElementOut *n2 = fm2.Find("nn"), *c2 = fm2.Find("chat"), *t2 = fm2.Find("typing"), *l2 = fm2.Find("list");
                    const int cap = std::string(size) == "large" ? 7 : 8;
                    printf("  the list's limit at %dx%d%s%s: %d ships and 2 escorts, %d chat lines\n", sz.first, sz.second, *size ? " " : "", size, l2->rows, c2->rows);
                    CHECK(n2->shown && c2->shown && t2->shown && l2->shown && l2->rows + 1 + 1 == cap); // (an ally's row, and the heading in one's room)
                    CHECK(c2->rows >= shows.chatLeast && c2->y0 > n2->y1 && fabsf(t2->y0 - c2->y1) < 1.5f && l2->y0 > t2->y1);
                }
            }
    }
    // THE THREAT SCOPE LEAVES THE LIST ITS SHIPS: with it open three rows at least at every HUD size and screen (OW 2785), by
    // the pad and by the mouse with its filter tabs - the scope no smaller at Large than at Normal (OW 2117, 2643) -, and no name cut (OW 2226): two very long ones extend the panel, which stays clear of the column over it
    {
        h2::EdgesLook look = TalkLook();
        h2::SphereLook sphere;
        h2::FrameIn with = in;
        with.edges = &look, with.sphere = &sphere;
        for (const char* size : {"", "small", "large"})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 800}, {1280, 1024}, {1920, 1080}, {3840, 2160}})
                for (const bool mouse : {false, true})
                {
                    h2::Model one = m;
                    for (const char* name : {"edges", "threats", size, mouse ? "keyboard" : "", mouse ? "tabs" : ""})
                        if (*name)
                        {
                            std::string text;
                            h2text::Overlay over;
                            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, one, why));
                        }
                    one.given.W = sz.first, one.given.H = sz.second;
                    one.contacts.resize(4);
                    for (h2::Contact& c : one.contacts)
                        c.name.Set(L"Hale");
                    one.target.id = one.contacts[0].id;
                    h2::Frame f;
                    CHECK(f.Build(one, with, why) && h2::ScopeStands(*f.Find("sphere")));
                    const int rows = f.Find("list")->rows;
                    const int most = 3; // (OW 2785)
                    if (rows < most)
                        printf("  the list under the scope at %dx%d %s: %d of 4 ships\n", sz.first, sz.second, size, rows);
                    CHECK(rows >= most);
                    CHECK(std::string(size) == "small" || h2::ScopeK(one) == 1);
                    // (an ally held as the target has his row, whatever room the foot has: OW 896)
                    {
                        h2::Model his = one;
                        his.target.id = his.allies.back().id;
                        h2::Frame fa;
                        CHECK(fa.Build(his, with, why));
                        const std::vector<h2::HitBox>& hits = fa.Find("list")->hits;
                        CHECK(std::count_if(hits.begin(), hits.end(), [&](const h2::HitBox& b) { return b.kind == h2::ActionKind::Target && b.subject == his.target.id.v; }) == 1);
                        // (... in the place of no ship: three stand over him)
                        CHECK(std::count_if(hits.begin(), hits.end(), [&](const h2::HitBox& b) {
                                  return b.kind == h2::ActionKind::Target && std::any_of(his.contacts.begin(), his.contacts.end(), [&](const h2::Contact& c) { return c.id.v == b.subject; });
                              }) >= 3);
                        // (awake in calm too, whatever their names ask)
                        h2::Model calm = one;
                        calm.threats = h2::Threats(), calm.situation.tail.SetNone(), calm.given.situation = h2::kSitCalm;
                        for (h2::Contact& c : calm.contacts)
                            c.name.Set(L"Rheinland Military Valkyrie");
                        calm.awake.on.Set(true), calm.awake.rows = calm.contacts;
                        h2::Frame fc;
                        CHECK(fc.Build(calm, with, why) && h2::CalmWakes(calm) && fc.Find("list")->shown && fc.Find("list")->rows >= 3);
                    }
                    for (h2::Contact& c : one.contacts)
                        c.name.Set(L"Liberty Navy Patriot Heavy Escort Wing Commander Alexandria");
                    h2::Frame ft;
                    CHECK(ft.Build(one, with, why));
                    const h2::ElementOut *list = ft.Find("list"), *nn = ft.Find("nn"), *chat = ft.Find("chat");
                    // (whole: every row as tall as the others, its name on the lines it asks; one cut would stand a line lower)
                    // (the enemies' rows: an ally's at the foot is one line whatever his name)
                    float least = 1e9f, tall = 0, low = 0;
                    int foes = 0;
                    for (const h2::HitBox& b : list->hits)
                        if (b.kind == h2::ActionKind::Target && std::any_of(one.contacts.begin(), one.contacts.end(), [&](const h2::Contact& c) { return c.id.Has() && c.id.v == b.subject; }))
                            ++foes, least = std::min(least, b.y1 - b.y0), tall = std::max(tall, b.y1 - b.y0);
                    for (const h2::HitBox& b : f.Find("list")->hits)
                        if (b.kind == h2::ActionKind::Target)
                            low = std::max(low, b.y1 - b.y0);
                    if (!(tall - least < 0.5f && tall > 1.5f * low))
                        printf("  long names under the scope at %dx%d %s, mouse %d: %d rows %.1f to %.1f px high, a short name's %.1f\n", sz.first, sz.second, size, mouse, list->rows, least, tall, low);
                    CHECK(foes == list->rows && tall - least < 0.5f && tall > 1.5f * low);
                    CHECK(list->rows >= 3 && list->y0 > nn->y1 && (!chat->shown || list->y0 > chat->y1));
                    // (THREE SHIPS UNDER ANY NAMES, OW 2785: all three the longest the game can make - 38 letters: its pilots' longest first and last
                    // name, faction_prop.ini -, one of 90 letters beside two of them, all of 90. In letters as wide as the game's face has them: no name
                    // cut, by what its row is high; the first two clear of the panels over the list)
                    {
                        h2::FrameIn real = with;
                        h2::FontSource narrow;
                        narrow.raster = [](void* v, int px, render::Raster& r) {
                            const bool ok = h2test::BoxFace(v, px, r);
                            for (render::RasterGlyph& g : r.glyphs)
                                g.g.advance = g.g.advance * 7 / 10, g.g.w = g.g.w * 7 / 10;
                            return ok;
                        };
                        real.fonts = &narrow;
                        const std::wstring pilot = L"Hans-Joachim Souchay De La Duboissiere", ninety = L"Rheinland Military Heavy Escort Wing Commander Hans-Joachim Souchay De La Duboissiere Esq.";
                        CHECK(ninety.size() == 90);
                        // (an ally held as the target beside three names of two words: his row and the ships' three, the list no taller than with none held -
                        // the heading over him gives way at Large, h2_panels_list.cpp GivesOf; with short names it stands)
                        {
                            float tall[2] = {};
                            for (h2::Contact& c : one.contacts)
                                c.name.Set(L"Emil Dettweiler");
                            for (int held = 0; held < 2; ++held)
                            {
                                h2::Model two = one;
                                if (held)
                                    two.target.id = two.allies.back().id;
                                h2::Frame fw;
                                CHECK(fw.Build(two, real, why));
                                const h2::ElementOut* l = fw.Find("list");
                                int ships = 0, his = 0;
                                for (const h2::HitBox& b : l->hits)
                                    if (b.kind == h2::ActionKind::Target)
                                        ships += std::any_of(two.contacts.begin(), two.contacts.end(), [&](const h2::Contact& c) { return c.id.v == b.subject; }), his += b.subject == two.allies.back().id.v;
                                CHECK(ships >= 3 && (!held || his == 1));
                                tall[held] = l->y1 - l->y0;
                            }
                            CHECK(std::string(size) != "large" || tall[1] <= tall[0] + 0.5f);
                        }
                        for (int many = 0; many < 4; many += many ? 2 : 1) // (how many of 90 letters: none, one, three)
                        {
                            for (size_t i = 0; i < one.contacts.size(); ++i)
                                one.contacts[i].name.Set(static_cast<int>(i) < many ? ninety : pilot);
                            h2::Frame fr;
                            CHECK(fr.Build(one, real, why));
                            const h2::ElementOut *rl = fr.Find("list"), *rn = fr.Find("nn"), *rc = fr.Find("chat");
                            const int rows = static_cast<int>(std::count_if(rl->hits.begin(), rl->hits.end(), [&](const h2::HitBox& b) {
                                return b.kind == h2::ActionKind::Target && std::any_of(one.contacts.begin(), one.contacts.end(), [&](const h2::Contact& c) { return c.id.v == b.subject; });
                            }));
                            const bool clear = rl->y0 > rn->y1 && (!rc->shown || rl->y0 > rc->y1);
                            if (rows < 3 || !clear)
                                printf("  %d names of 90 letters, under the scope at %dx%d %s, mouse %d: %d rows, the list from %.0f to %.0f, the Neural Net to %.0f, the chat to %.0f\n", many, sz.first, sz.second, size, mouse, rows,
                                       rl->y0, rl->y1, rn->y1, rc->shown ? rc->y1 : 0.0f);
                            CHECK(rows >= 3 && (clear || many == 3) && rl->y0 >= 0);
                        }
                    }
                }
    }
    // A NOTICE NEVER FOLDS FOR ITS WORDS' WIDTH (19 Dec; h2_frame.cpp Place): a long item's name goes on under itself and the corner
    // grows down beside the clear centre, as wide as this screen's room there and 420 base px at most; no row of it is left out at any
    // screen or size
    {
        h2::EdgesLook look;
        h2::FrameIn with = in;
        with.edges = &look;
        for (const char* size : {"", "small", "large"})
            for (const auto& sz : {std::pair<int, int>{800, 600}, {1920, 1080}, {1280, 1024}})
            {
                h2::Model one = m;
                for (const char* name : {"edges", size})
                    if (*name)
                    {
                        std::string text;
                        h2text::Overlay over;
                        CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, one, why));
                    }
                one.given.W = sz.first, one.given.H = sz.second;
                h2::Frame fs, fl;
                CHECK(fs.Build(one, with, why));
                one.edges.notice.loot[0].name.Set(L"Advanced Prototype Debilitator Turret of the Rheinland Military Academy");
                CHECK(fl.Build(one, with, why));
                const h2::ElementOut *s = fs.Find("notice"), *l = fl.Find("notice");
                CHECK(s->shown && l->shown && l->rows == s->rows && l->y1 - l->y0 > s->y1 - s->y0);
                const float W = static_cast<float>(sz.first), H = static_cast<float>(sz.second), wide = l->x1 - l->x0, room = l->x1 - h2::CentreClear(W, H, 0).x1;
                CHECK(l->gave.find("rows") == std::string::npos && l->x0 > h2::CentreClear(W, H, 0).x1 && wide <= 420 * H / 1080 + 1);
                // (that room used: a plate is as wide as its widest line, so words of one letter fill it to a letter and its space. The
                // check of f9989d690 asked a long word to fill it, and had never run; the 20 u for a letter and a space are this test's)
                std::wstring letters = L"A";
                for (int i = 0; i < 80; ++i)
                    letters += L" A";
                one.edges.notice.loot[0].name.Set(letters);
                h2::Frame ff;
                CHECK(ff.Build(one, with, why));
                const h2::ElementOut* f = ff.Find("notice");
                const float filled = f->x1 - f->x0, asked = std::min(room - 12 * H / 1080, std::min(420.0f, l->row->w * l->u * 1080 / H) * H / 1080);
                if (!(filled >= asked - 2 - 20 * l->u))
                    printf("  notice %s %dx%d: %.1f px wide of %.1f\n", size, sz.first, sz.second, filled, asked);
                CHECK(f->shown && filled >= asked - 2 - 20 * l->u && filled <= 420 * H / 1080 + 1);
            }
    }
    // calm.chat.stays (h2_sense.h, ITS PLACE IS KEPT): in calm with the keyboard and mouse the chat and the typing box stand in
    // one place whatever the list holds - no contact, 1, 3, its most, more; no escort, two - hidden or shown by the pointer on it
    {
        h2::EdgesLook look = TalkLook();
        h2::FrameIn with = in;
        with.edges = &look;
        h2::Model calm = m;
        for (const char* name : {"keyboard", "tabs", "talk", "hover"})
        {
            std::string text;
            h2text::Overlay over;
            CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, calm, why));
        }
        calm.given.situation = h2::kSitCalm;
        while (calm.contacts.size() < 8)
            calm.contacts.push_back(calm.contacts[0]), calm.contacts.back().id.Set(900 + static_cast<uint32_t>(calm.contacts.size()));
        for (const auto& sz : {std::pair<int, int>{800, 600}, {1920, 1080}})
        {
            float chat = 0, typing = 0;
            for (size_t contacts : {0, 1, 3, 6, 8})
                for (int how = 0; how < 4; ++how) // (bit 0: the pointer on the list; bit 1: two escorts)
                {
                    h2::Model one = calm;
                    one.contacts.resize(contacts), one.given.W = sz.first, one.given.H = sz.second;
                    if (!(how & 1))
                        one.aim.x.Set(0.5f), one.aim.y.Set(0.35f);
                    // (bit 1: awake in calm, h2_wake.h - shown wherever the pointer is, the chat in its place)
                    const bool awake = (how & 2) != 0;
                    one.awake.on.Set(awake), one.awake.rows.assign(awake ? contacts + 1 : 0, calm.contacts[0]);
                    h2::Frame f;
                    CHECK(f.Build(one, with, why));
                    const h2::ElementOut *c = f.Find("chat"), *t = f.Find("typing"), *l = f.Find("list");
                    CHECK(c->shown && t->shown && l->shown == (how != 0) && l->base.up && (!l->shown || l->y0 >= l->base.y0 - 0.01f));
                    if (chat == 0)
                        chat = c->y1, typing = t->y1;
                    CHECK(c->y1 == chat && t->y1 == typing);
                }
        }
        // ... and a living cue vouches for its own bare row alone: the list hidden whole when every fact it reads is unknown
        h2::Model blank = calm;
        blank.contacts.assign(2, h2::Contact());
        blank.target = h2::Target(), blank.hostiles = h2::Fact<int>(), blank.filter = h2::Fact<int>(), blank.input.targets = h2::Model().input.targets;
        for (bool cue : {false, true})
        {
            if (cue)
                blank.sense.id.Set(5), blank.sense.name.Set(L"Liberty Navy"), blank.sense.age.Set(0.5f), blank.sense.left.Set(3);
            h2::Frame f;
            CHECK(f.Build(blank, with, why));
            const h2::ElementOut* l = f.Find("list");
            CHECK(l->noneKnown && l->allUnknown == !cue && l->shown == cue && l->bare == cue);
        }
    }
}
// the icons' marks, every screen and size, the wash-out pass
void PicturesAndWash(h2::Model& m, h2::FrameIn& in, h2::Frame& fr)
{
    std::string why;
    // the icons' pictures (h2_pictures.h): every kind has its mark, no two the same; an archetype keeps its id, none of it a mark's
    {
        std::vector<h2::Picture> marks(h2::kThingKinds);
        for (int k = 0; k < h2::kThingKinds; ++k)
        {
            CHECK(h2::ThingPicture(k, marks[static_cast<size_t>(k)]));
            for (int j = 0; j < k; ++j)
                CHECK(marks[static_cast<size_t>(j)].argb != marks[static_cast<size_t>(k)].argb);
        }
        h2::Picture none;
        CHECK(!h2::ThingPicture(h2::kThingKinds, none));
        h2::PictureList list;
        bool fresh = false;
        const int a = list.ShapeId(7, &fresh);
        CHECK(fresh && a >= h2::PicId(h2::kPicShape, h2::kShapeMarks));
        CHECK(list.ShapeId(8, &fresh) != a && fresh && list.ShapeId(7, &fresh) == a && !fresh);
    }
    // general: at every screen and HUD size the fight model's five elements show, none over another
    for (int size : {1, 0, 2})
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1920, 1080}, {2560, 1080}, {3840, 2160}})
    {
        h2::Model g = m;
        g.given.W = sz.first, g.given.H = sz.second, g.given.hudSize = size;
        h2::Frame f6;
        CHECK(f6.Build(g, in, why));
        int shown = 0, over = 0;
        for (const h2::ElementOut& a : f6.els)
        {
            shown += a.shown;
            for (const h2::ElementOut& c : f6.els)
                if (&a < &c && a.shown && c.shown && a.x0 < c.x1 && c.x0 < a.x1 && a.y0 < c.y1 && c.y0 < a.y1 && !a.circle && !c.circle)
                    ++over;
        }
        std::string gave;
        for (const h2::ElementOut& a : f6.els)
            if (!a.gave.empty())
                gave += std::string(" ") + a.row->id + " (" + a.gave + ")";
        printf("  %dx%d size %d: %d of 5 shown, %d boxes over another;%s\n", sz.first, sz.second, size, shown, over, gave.c_str());
        CHECK(shown == 5 && over == 0);
    }
    // a refused given draws nothing
    {
        h2::Model g = m;
        g.given.W = 0;
        h2::Frame f4;
        CHECK(!f4.Build(g, in, why) && !why.empty());
    }
    // the wash-out pass (h2_wash.h Wash): by default the guard over a copy of the scene (OW 10 Dec 20:39); method off: none;
    // with a method, ONE draw first in the plan, of its own list, and the plan after it is the frame's without it
    {
        const h2::Wash def;
        CHECK(h2::BaseLook().wash.method == h2::kWashNavy && def.method == h2::kWashNavy && def.outline == 1 && def.colour == 0x3A4E96u &&
              def.ceiling == 0x3A4E86u && h2::WashDrawn(def) == h2::kWashNavy);
        h2::Look offLook = h2::BaseLook();
        offLook.wash.method = h2::kWashOff;
        h2::FrameIn oi = in;
        oi.look = &offLook;
        h2::Frame base;
        CHECK(base.Build(m, oi, why));
        size_t passes = 0;
        for (const h2::Draw& d : base.plan)
            passes += d.wash;
        CHECK(passes == 0 && base.WashList().empty());
        h2::Look k = h2::BaseLook();
        h2::FrameIn wi = in;
        wi.look = &k;
        h2::Frame w;
        CHECK(w.Build(m, wi, why));
        size_t washes = 0, at = 0;
        bool same = true;
        for (const h2::Draw& d : w.plan)
        {
            washes += d.wash;
            CHECK(!d.wash || (d.count == w.WashList().size() && d.count % 3 == 0 && d.layer == h2::kLDim && d.element < 0));
            if (!d.wash)
            {
                same = same && at < base.plan.size() && base.plan[at].layer == d.layer && base.plan[at].first == d.first && base.plan[at].count == d.count;
                ++at;
            }
        }
        CHECK(washes == 1 && w.plan[0].wash && same && at == base.plan.size());
        CHECK(w.cost.kept == base.cost.kept + w.WashList().size() && w.cost.draws == base.cost.draws + 1);
        // its list: every dim vertex, and the strokes outside the bodies only (far fewer than all the strokes);
        // an unchanged frame writes none of it again
        size_t dim = 0, stroke = 0;
        for (const h2::ElementOut& e : w.els)
            if (e.shown && e.ok)
            {
                dim += e.kept.v[h2::kLDim].size() + e.words.v[h2::kLDim].size(), stroke += e.kept.v[h2::kLStroke].size() + e.words.v[h2::kLStroke].size();
                for (size_t i = 0; i < e.slotsUsed; ++i)
                    dim += e.slots[i].v.v[h2::kLDim].size(), stroke += e.slots[i].v.v[h2::kLStroke].size();
            }
        printf("  the wash-out list: %zu vertices (dim %zu, strokes outside the bodies %zu of %zu)\n", w.WashList().size(), dim, w.WashList().size() - dim, stroke);
        CHECK(w.WashList().size() > dim && w.WashList().size() - dim < stroke / 2);
        CHECK(w.Build(m, wi, why) && base.Build(m, oi, why));
        CHECK(w.cost.sent == base.cost.sent && w.cost.kept == base.cost.kept + w.WashList().size());
        // the parameters: no outline, the bodies' dim alone; the fallback one draw of the same list
        k.wash.outline = 0;
        h2::Frame o;
        CHECK(o.Build(m, wi, why) && o.WashList().size() == dim);
        k.wash.outline = 1, k.wash.method = h2::kWashCeiling;
        h2::Frame t;
        CHECK(t.Build(m, wi, why) && t.plan[0].wash && t.WashList().size() == w.WashList().size() && t.cost.draws == base.cost.draws + 1);
        // who speaks lies over the target card's open drawer (OW 2578; h2_frame.h kPassAtop): it stands where it does with the
        // drawer shut, is drawn after every other panel, and before its layers its own part of the wash-out list again - with
        // the drawer shut, and with the fallback, never
        {
            h2::EdgesLook look;
            h2::Look navy = h2::BaseLook(), ceiling = navy;
            ceiling.wash.method = h2::kWashCeiling;
            h2::Model one = m;
            for (const char* name : {"edges", "speaking", "large"})
            {
                std::string text;
                h2text::Overlay over;
                CHECK(FileText(g_test.fixtures + "\\hud2core\\" + name + ".txt", text) && h2text::ReadOverlay(text, over, why) && h2text::LayOver(over, one, why));
            }
            one.given.W = 1280, one.given.H = 1024;
            one.target.subAt = {}, one.target.subCount = {};
            float at[2] = {};
            for (const bool open : {false, true})
                for (const h2::Look* q : {&navy, &ceiling})
                {
                    one.target.scanned.Set(open);
                    h2::FrameIn si = in;
                    si.edges = &look, si.look = q;
                    h2::Frame s;
                    CHECK(s.Build(one, si, why));
                    const h2::ElementOut *said = s.Find("spoken"), *card = s.Find("card");
                    CHECK(said->shown && card->shown && (card->drawer > 0) == open);
                    at[open] = said->x0;
                    CHECK((said->pass == h2::kPassAtop) == (said->x1 > card->x0 && said->y1 > card->y0) && (said->pass == h2::kPassAtop) == open);
                    size_t part = said->wash.size(), again = 0;
                    for (size_t i = 0; i < said->slotsUsed; ++i)
                        part += said->slots[i].wash.size();
                    int pass = 0;
                    for (const h2::Draw& d : s.plan)
                    {
                        CHECK(d.pass >= pass && (d.pass != h2::kPassAtop || d.wash || d.element < 0 || s.els[static_cast<size_t>(d.element)].row == said->row));
                        pass = d.pass, again += d.wash && d.pass == h2::kPassAtop ? d.count : 0;
                    }
                    CHECK(again == (open && q == &navy ? part : 0) && part > 0);
                }
            CHECK(at[0] == at[1]);
        }
        // the guard's device numbers (TFACTOR alpha 0.486 x 255, the navy itself; the weights 0.5 + w 1.7 / 4); a black navy has
        // none: the fallback drawn (fails closed); an unknown method: no pass
        h2::Wash bad;
        bad.colour = 0;
        CHECK(h2::WashDrawn(bad) == h2::kWashCeiling);
        bad.method = 9;
        CHECK(h2::WashDrawn(bad) == h2::kWashOff);
        const h2::NavyK nk = h2::NavyKOf(0x546890);
        CHECK(nk.tf == 0x7C546890u && nk.rgb == 0x97CD87u);
        CHECK(h2::NavyKOf(0).tf == 0 && h2::NavyKOf(0xFF000000u).tf == 0);
    }
}
} // namespace
void Test_h2_frame()
{
    h2::Model m;
    CHECK(LoadFixture("fight", m));
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &h2::BaseLook(), in.area = true, in.archSolve = ArchSolve, in.layout = &ShippedLayout();
    h2::Frame fr;
    std::string why;
    CHECK(fr.Build(m, in, why));
    printf("%s", fr.Report().c_str());
    DockedPages(in);
    DockedPopup(in);
    TutorialBox(in);
    LongBox(in);
    SamplePage(in);
    ResetSigns(in);
    RowStays(in);
    DockedGrow(in);
    DockedFold(in);
    BarsWear(m, in);
    Growing(m, in);
    GrowingRows(in);
    SpokenDrawer(in);
    SpokenCourse(in);
    SpokenCentred(in);
    LayerWakes(in);
    DrawersShut(in);
    DrawersCourse(in);
    SoftWay();
    WhatLeaves(in);
    Yields(m, in);
    PagesTurn(in);
    PromptsFade(m, in);
    PromptsStand(m, in);
    ProtectSaid(m, in);
    SpaceLimits();
    ListInside(in);
    ListAllies(in);
    NamesGlide(in);
    WokenClicks(m, in);
    WhatStands(m, in, fr);
    WhatItCosts(m, in, fr);
    WhereItStands(m, in, fr);
    TheListsRoom(m, in, fr);
    PicturesAndWash(m, in, fr);
}
