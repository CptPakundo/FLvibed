// The side chat as a scrolling chat (modules\hud\src\h2\h2_chat.h, h2_edges.cpp BodyTalk; core\ui\talk.h; the maintainer, 21 Dec 2026):
// the box keeps the lines in the order said; the frame shows the last ones on end, the newest at the foot; what a new line pushes
// out goes over the top, cut at it; all leave together after the quiet; the pointer over its place brings them back. And a line goes
// with the scene the player skipped (talk::EndScenes, scenes::EndsLine).
#include "../../core/ui/talk.h"
#include "../../modules/hud/src/h2_talkfill.h"
#include "../../modules/hud/src/h2/h2_chat.h"
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"
#include "../../modules/subtitles/src/impl/scenes.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
std::string FileOf(const char* name)
{
    std::ifstream f(g_test.fixtures + "\\hud2core\\" + name + ".txt", std::ios::binary);
    std::ostringstream text;
    text << f.rdbuf();
    return text.str();
}

void Rule()
{
    using h2::ChatTime;
    // (said at 0, 3 and 20 s, each live 2 s, looked at at 21 s: the last quiet was 15 s long)
    const std::vector<ChatTime> t = {{true, 21, 2}, {true, 18, 2}, {true, 1, 2}};
    auto at = [&](size_t i) { return t[i]; };
    CHECK(h2::ChatRun(3, at, 6) == 2 && h2::ChatRun(2, at, 6) == 0 && h2::ChatRun(3, at, 20) == 0);
    CHECK_NEAR(h2::ChatQuiet(3, at), -1, 0.001);
    CHECK_NEAR(h2::ChatQuiet(2, at), 16, 0.001);
    CHECK(h2::ChatGo(6, 6) == 1 && h2::ChatGo(6.25f, 6) == 0.5f && h2::ChatGo(7, 6) == 0);
    // (a line still live when the next one comes is no quiet; one with no clock is said now)
    const std::vector<ChatTime> live = {{true, 30, 29}, {true, 1, 2}, {}};
    auto on = [&](size_t i) { return live[i]; };
    CHECK(h2::ChatRun(3, on, 6) == 0 && h2::ChatQuiet(3, on) < 0);
    // the last ones on end: a tall line ends them, a short one behind it is not fetched past it
    const int rows[] = {1, 4, 2, 2};
    auto high = [&](size_t i) { return rows[i]; };
    CHECK(h2::ChatFirst(0, 4, 8, high) == 1 && h2::ChatFirst(0, 4, 7, high) == 2 && h2::ChatFirst(0, 4, 9, high) == 0);
    CHECK(h2::ChatFirst(0, 4, 1, high) == 3 && h2::ChatFirst(3, 3, 8, high) == 3);
    // a burst: four one-row lines in a chat of three, then three more 0.05 s apart, the last just now - each line pushed out goes by the
    // time of the one that pushed it, none is gone at once
    const float ages[] = {9, 8, 7, 6, 0.1f, 0.05f, 0};
    auto one = [](size_t) { return 1; };
    auto when = [&](size_t i) { return ChatTime{true, ages[i], 2}; };
    CHECK(h2::ChatFirst(0, 7, 3, one) == 4);
    CHECK_NEAR(h2::ChatLeaves(3, 0, 7, 3, one, when), 1, 0.001);
    CHECK_NEAR(h2::ChatLeaves(2, 0, 7, 3, one, when), 0.8, 0.001);
    CHECK_NEAR(h2::ChatLeaves(1, 0, 7, 3, one, when), 0.6, 0.001);
    CHECK(h2::ChatLeaves(0, 0, 7, 3, one, when) == 0);
    CHECK(h2::ChatPast(0, true, 0.075f) == 0.5f && h2::ChatPast(0.5f, false, 1) == 0);
}

double g_now = 0; // (the test's boxes' clock)
void Box()
{
    talk::Box b([] { return g_now; });
    auto say = [&](const wchar_t* who, const wchar_t* text, double now, int cls = talk::kChatter, uint32_t scene = 0) {
        talk::Line l;
        l.name = who, l.text = text, l.cls = cls, l.voice = 2, l.live = 3, l.scene = scene;
        g_now = now, talk::Post(b, l);
    };
    // the order said, whoever said it before
    say(L"Alpha 1", L"a", 0), say(L"Alpha 2", L"b", 1), say(L"Alpha 1", L"c", 2);
    CHECK(b.side.size() == 3 && b.side[0].text == L"a" && b.side[1].text == L"b" && b.side[2].text == L"c");
    for (int i = 0; i < 20; ++i)
        say(L"Alpha 3", std::to_wstring(i).c_str(), 3 + i);
    CHECK(b.side.size() == talk::kKept && b.side.back().text == L"19" && b.side.front().text == std::to_wstring(20 - talk::kKept));
    // the top: a speaker going on replaces a line said to its end; one cut off, or another's, goes to the chat's foot as said now
    talk::Clear(b);
    say(L"King", L"one", 0, talk::kStory), say(L"King", L"two", 2.5, talk::kStory);
    // (the finished one in the history alone, done when the next came)
    CHECK(b.top.text == L"two" && b.side.size() == 1 && b.side[0].text == L"one" && b.side[0].past && b.side[0].start == 0);
    CHECK_NEAR(b.side[0].live, 2.5, 0.001);
    say(L"King", L"three", 3.5, talk::kStory);
    CHECK(b.top.text == L"three" && b.side.size() == 2 && b.side[1].text == L"two" && b.side[1].start == 3.5 && !b.side[1].past);
    CHECK_NEAR(b.side[1].live, 2, 0.001);
    say(L"Juni", L"four", 5, talk::kStory);
    CHECK(b.side.size() == 3 && b.side[2].text == L"three" && !b.side[2].past);
    // (... in the order said, with chatter that came meanwhile; one long done too)
    say(L"Alpha 1", L"meanwhile", 7), say(L"King", L"five", 30, talk::kStory);
    CHECK(b.side.size() == 5 && b.side[3].text == L"four" && b.side[3].past && b.side[4].text == L"meanwhile");
    // a scene over by itself takes nothing, its last line's voice on or not; one skipped takes what is being said, nothing that was done
    CHECK(!scenes::EndsLine(scenes::kPlays) && !scenes::EndsLine(scenes::kOver) && scenes::EndsLine(scenes::kSkipped));
    for (const scenes::State s : {scenes::kPlays, scenes::kOver, scenes::kSkipped})
        for (const double now : {1.0, 2.5, 4.0})
        {
            talk::Clear(b);
            say(L"Juni", L"in a scene", 0, talk::kStory, 7), say(L"Alpha 1", L"in it too", 0, talk::kChatter, 7), say(L"Alpha 1", L"outside", 0);
            g_now = now, talk::EndScenes(b, [&](uint32_t) { return scenes::EndsLine(s); });
            const bool goes = s == scenes::kSkipped && now < 3;
            CHECK(b.hasTop == !goes && b.side.size() == (goes ? 1u : 2u) && b.side.back().text == L"outside");
        }
    // what others write (Arrive): come with the chat standing, at its foot and live 4 s at the least; come while none stood, seen from now on,
    // or - longer ago than the game's own window shows a line - in the history alone, where its time puts it
    talk::Clear(b);
    say(L"Alpha 1", L"spoken", 100);
    auto typed = [&](const wchar_t* text, double at, double now) {
        talk::Line l;
        l.name = L"ataru", l.text = text, l.cls = talk::kTyped, l.live = talk::TypedSec(text);
        g_now = now, talk::Arrive(b, l, now - at);
    };
    typed(L"old", 90, 101), typed(L"new", 95, 101), typed(L"now", 102, 102);
    CHECK(b.side.size() == 4 && b.side[0].text == L"old" && b.side[0].past && b.side[0].start == 90 && b.side[1].text == L"spoken");
    CHECK(b.side[2].text == L"new" && !b.side[2].past && b.side[2].start == 101 && b.side[3].text == L"now" && !b.side[3].past);
    CHECK(b.side[3].live == 4);
    CHECK_NEAR(talk::TypedSec(L"a b c d e f g h i j k l m n o p q r s t"), 6, 0.001);
    CHECK(b.side[1].serial < b.side[0].serial && b.side[0].serial < b.side[2].serial);
    // when the words are said, in one text: what is over at 0, a word not placed kept so
    CHECK(talk::Starts({}).empty() && talk::Starts({0, 0.32f, -1, 1.5f}) == L"0,320,-1,1500" && talk::Starts({0, 0.32f, -1, 1.5f}, 1) == L"0,0,-1,500");
}

// THE GAME'S OWN BOX THROUGH A PAUSE: what is said, typed, ended and read has the voices' clock, which stood while the game did
double g_wall = 0;
int __cdecl Wall(unsigned long long* ms, double* s)
{
    if (ms)
        *ms = static_cast<unsigned long long>(g_wall * 1000);
    if (s)
        *s = g_wall;
    return 1;
}
void Paused()
{
    const flclock_VirtualFn was = flclock_virtual;
    flclock_virtual = Wall;
    gameclock::Reset();
    talk::Box b(talk::box.reads);
    talk::Line said, typed;
    said.name = L"Juni", said.text = L"in a scene", said.cls = talk::kStory, said.live = said.voice = 3, said.scene = 7;
    typed.name = L"ataru", typed.text = L"hello", typed.cls = talk::kTyped, typed.live = talk::TypedSec(typed.text);
    g_wall = 100, gameclock::HoldSpeech(false, g_wall), talk::Post(b, said);
    g_wall = 101, gameclock::HoldSpeech(true, g_wall);
    g_wall = 161;
    CHECK_NEAR(b.Now() - b.top.start, 1, 1e-6); // (a minute paused: the line is as old as it was)
    gameclock::HoldSpeech(false, g_wall);
    // written after the pause: come now, never in the future (its light at most whole), and gone with its quiet
    talk::Arrive(b, typed, 0);
    h2::Model m;
    h2talkfill::Fill(b, m);
    CHECK(m.edges.chat.size() == 1 && m.edges.spoken.size() == 1);
    CHECK_NEAR(m.edges.chat[0].age.v, 0, 1e-6);
    CHECK_NEAR(m.edges.spoken[0].age.v, 1, 1e-6);
    // the scene skipped after the pause takes what is being said
    g_wall = 162, talk::EndScenes(b, [](uint32_t) { return true; });
    CHECK(!b.hasTop && b.side.size() == 1);
    // one that came while the game was paused, handed over after it
    gameclock::HoldSpeech(true, g_wall);
    g_wall = 200, talk::Arrive(b, typed, 2);
    CHECK_NEAR(b.side.back().start, b.Now(), 1e-6);
    gameclock::HoldSpeech(false, g_wall);
    g_wall = 210;
    h2talkfill::Fill(b, m);
    CHECK_NEAR(m.edges.chat.back().age.v, 10, 1e-4);
    CHECK(h2::ChatGo(m.edges.chat.back().age.v - m.edges.chat.back().live.v, 5) < 1);
    flclock_virtual = was;
    gameclock::Reset();
}

// ON A PAGE (Box::page) the same rule, and the Neural Net's lines each in its turn
void OnPage()
{
    talk::Box b([] { return g_now; });
    const auto line = [](const wchar_t* who, const wchar_t* text, int cls = talk::kStory, bool net = false) {
        talk::Line l;
        l.name = who, l.text = text, l.cls = cls, l.net = net, l.severity = net ? 2 : 0, l.voice = 2, l.live = 3;
        return l;
    };
    const auto at = [&](double t) { g_now = t, talk::Next(b); };
    const auto net = [&](const wchar_t* text) { talk::Post(b, line(L"Neural Net", text, talk::kDirected, true)); };
    // 1: heard while someone speaks, read after them, whole; two of them one after the other, the same words once
    b.page = true;
    g_now = 0;
    CHECK(talk::Post(b, line(L"Juni", L"one")) == talk::kNobody);
    g_now = 1, net(L"cargo hold full"), net(L"cargo hold full"), net(L"shields failing"), at(1);
    CHECK(b.top.text == L"one" && b.waits.size() == 2);
    at(3.1);
    CHECK(b.top.text == L"cargo hold full" && b.top.start == 3.1 && b.top.live == 3 && b.waits.size() == 1);
    // ... a speaker takes the place at once; what was not read yet comes back whole, one that was read does not
    g_now = 3.5, talk::Post(b, line(L"King", L"two")), at(3.5);
    CHECK(b.top.text == L"two" && b.waits.size() == 2 && b.waits[0].text == L"cargo hold full");
    at(6.6);
    CHECK(b.top.text == L"cargo hold full" && b.top.start == 6.6);
    g_now = 8.5, talk::Post(b, line(L"King", L"three")), at(8.5);
    CHECK(b.top.text == L"three" && b.waits.size() == 1 && b.waits[0].text == L"shields failing");
    // 2: every speaker's line done at the top stands in the history, none of the Neural Net's
    at(11.6);
    CHECK(b.top.text == L"shields failing" && b.side.size() == 3);
    for (const talk::Line& l : b.side)
        CHECK(l.past && !l.net);
    CHECK(b.side[0].text == L"one" && b.side[1].text == L"two" && b.side[2].text == L"three");
    // the page gone in flight: the Neural Net's own panel says the rest, one after the other
    net(L"cruise disrupted"), b.page = false, b.nnCore = true, at(11.7);
    CHECK(!b.hasTop && b.hasNn && b.nn.text == L"shields failing" && b.nn.severity == 2 && b.waits.size() == 1);
    at(13);
    CHECK(b.waits.size() == 1);
    at(14.8);
    CHECK(b.nn.text == L"cruise disrupted" && b.waits.empty());
    // the last line of a flight, said to its end: the page's first one sends it into the history
    talk::ClearNn(b), talk::Clear(b), b.nnCore = false, b.core = true;
    g_now = 20, talk::Post(b, line(L"Juni", L"the flight's last"));
    b.core = false, b.page = true;
    g_now = 30, talk::Post(b, line(L"Bartender", L"welcome"));
    CHECK(b.top.text == L"welcome" && b.side.size() == 1 && b.side[0].text == L"the flight's last" && b.side[0].past);
    // 3: the page takes out its own line alone, by its serial; one done goes into the history
    const uint32_t bar = b.top.serial;
    talk::Line out;
    CHECK(!talk::TakeOut(b, bar + 7, out) && b.hasTop);
    g_now = 31;
    CHECK(talk::TakeOut(b, bar, out) && out.text == L"welcome" && !b.hasTop && b.side.size() == 1);
    talk::Post(b, line(L"Bartender", L"bye"));
    const uint32_t bye = b.top.serial;
    g_now = 40;
    CHECK(!talk::TakeOut(b, bye, out) && !b.hasTop && b.side.back().text == L"bye" && b.side.back().past);
    b.page = false, b.core = true, talk::Post(b, line(L"Juni", L"in flight again"));
    CHECK(!talk::TakeOut(b, bar, out) && !talk::TakeOut(b, bye, out) && b.top.text == L"in flight again");
    talk::ClearNn(b);
    CHECK(b.hasTop);
    // chatter takes no place there and no side chat shows it: for the log
    b.page = true;
    CHECK(talk::Post(b, line(L"Alpha 1", L"nice day", talk::kChatter)) == talk::kTheNew && b.top.text == L"in flight again");
    // THE LINES THE SUBTITLES LENT A PAGE, each way they end or go home
    const auto lent = [&](const wchar_t* who, const wchar_t* text, bool net) {
        talk::Line l = line(who, text, net ? talk::kDirected : talk::kStory, net);
        l.lent = true, talk::Post(b, l);
        return b.serial;
    };
    // the panel's own line goes as a page opens: what waits stays, and is said
    talk::ClearNn(b), talk::Drop(b, b.top.serial), b.side.clear();
    b.core = false, b.page = true, g_now = 100;
    talk::PostNn(b, talk::Said{0, L"the panel's", 1, 0, 3});
    const uint32_t first = lent(L"Neural Net", L"cargo hold full", true), second = lent(L"Neural Net", L"shields failing", true);
    talk::ClearPanelNn(b);
    CHECK(!b.hasNn && b.waits.size() == 2);
    at(100);
    CHECK(b.top.serial == first && b.waits.size() == 1 && b.waits[0].serial == second);
    // read on the page: not taken home to be shown again; not read yet, or still waiting: it is
    g_now = 102;
    CHECK(talk::WasRead(b.top.text, 2) && talk::Live(b.top, g_now) && !talk::TakeOut(b, first, out) && !b.hasTop && b.side.empty());
    CHECK(talk::TakeOut(b, second, out) && out.text == L"shields failing" && b.waits.empty());
    const uint32_t third = lent(L"Neural Net", L"cruise disrupted", true);
    at(102), g_now = 102.5;
    CHECK(b.top.serial == third && talk::TakeOut(b, third, out) && out.live == 3);
    // a conversation done, or its scene skipped: a speaker's line ends at once, or with its voice; the Neural Net's stands to be read
    g_now = 110;
    const uint32_t said = lent(L"Bartender", L"what will it be", false);
    g_now = 111, talk::End(b, said + 1, false);
    CHECK_NEAR(b.top.live, 3, 0.001);
    talk::End(b, said, true);
    CHECK_NEAR(b.top.live, 2, 0.001);
    talk::End(b, said, false);
    CHECK(b.hasTop && !talk::Live(b.top, g_now) && !talk::TakeOut(b, said, out) && b.side.size() == 1 && b.side[0].past);
    const uint32_t warned = lent(L"Neural Net", L"radiation", true);
    at(111), talk::End(b, warned, false);
    CHECK(b.top.serial == warned && talk::Live(b.top, g_now));
    talk::Drop(b, warned);
    CHECK(!b.hasTop && b.side.size() == 1);
    // HUD 2 off in mid-line: its own lines go, the lent one is there for the subtitles to go on with
    g_now = 120;
    const uint32_t kept = lent(L"Bartender", L"on the house", false);
    talk::Clear(b), g_now = 121;
    CHECK(b.side.empty() && talk::TakeOut(b, kept, out) && out.start == 120 && out.live == 3 && !b.hasTop);
    talk::Post(b, line(L"Juni", L"not lent")), talk::Clear(b);
    CHECK(!b.hasTop);
    talk::Post(b, line(L"Juni", L"in flight again"));
    // whose words were not said out (the subtitles write them into the game's log)
    b.page = true;
    CHECK(talk::Post(b, line(L"Fort Bush", L"dock", talk::kDirected)) == talk::kTheNew && talk::Post(b, line(L"King", L"cuts in")) == talk::kTheOld);
}

// eleven lines a second and a half apart in the frame, 60 pictures a second
void Scrolls()
{
    h2::EdgesLook k;
    k.chatLines = 8, k.quietS = 6;
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.edges = &k, in.layout = &ShippedLayout();
    h2::Model m;
    std::string why;
    CHECK(h2text::Read(FileOf("calm") + "\n" + FileOf("edges"), m, why));
    m.input.device.Set(h2::kDeviceKeys), m.input.mouseFlightOn.Set(false), m.aim.x.Set(0.5f), m.aim.y.Set(0.5f);
    h2::Frame f;
    const double t0 = m.given.t;
    auto build = [&] {
        const double now = m.given.t - t0;
        m.edges.chat.clear();
        for (int i = 0; i < 11 && i * 1.5 <= now; ++i)
        {
            h2::ChatLine l;
            l.who.Set(L"Alpha " + std::to_wstring(i % 3)), l.text.Set(L"Line " + std::to_wstring(i)), l.rel.Set(1), l.cls.Set(2);
            l.age.Set(static_cast<float>(now - i * 1.5)), l.live.Set(2);
            m.edges.chat.push_back(l);
        }
        return f.Build(m, in, why);
    };
    auto run = [&](double to, auto&& each) {
        while (m.given.t - t0 < to)
        {
            m.given.t += 1 / 60.0;
            CHECK(build());
            each(*f.Find("chat"));
        }
    };
    size_t rowsMost = 0;
    bool cut = true, out = false, moved = false;
    run(17, [&](const h2::ElementOut& e) {
        if (!e.shown)
            return;
        // (nothing of it is drawn over its top edge but a letter's own light; what leaves is painted over it)
        for (const int L : {h2::kLWords, h2::kLInk})
            for (const h2::V& v : e.kept.v[L])
                cut = cut && (v.y >= e.y0 - 6 * e.u || !e.grow.out);
        out = out || (!e.grow.rows.empty() && e.grow.rows.front().to < e.y0 - 1);
        moved = moved || (e.grow.rows.size() > 3 && e.grow.rows.back().now > e.grow.rows.back().to + 1);
        rowsMost = std::max(rowsMost, e.grow.rows.size());
    });
    const h2::ElementOut* chat = f.Find("chat");
    CHECK(cut && out && moved && chat->shown && rowsMost >= 4);
    // (the newest at its foot, the rows on end)
    CHECK(!chat->grow.rows.empty() && chat->grow.rows.front().to >= chat->y0 - 1);
    // all of it gone together after the quiet: no row leaves before the others
    const size_t stood = chat->grow.rows.size();
    bool together = true;
    run(17 + 6.6, [&](const h2::ElementOut& e) { together = together && (!e.shown || e.grow.rows.size() == stood); });
    CHECK(together && !f.Find("chat")->shown);
    // the pointer over its place: back, at once whole; away: gone
    const h2::ElementOut* nn = f.Find("nn");
    m.aim.x.Set((nn->x0 + 40) / static_cast<float>(m.given.W)), m.aim.y.Set((nn->y1 + 40) / static_cast<float>(m.given.H));
    run(24.5, [](const h2::ElementOut&) {});
    CHECK(f.Find("chat")->shown && f.Find("chat")->grow.rows.size() >= stood);
    m.input.mouseFlightOn.Set(true); // (the mouse steers: no reveal)
    run(25.5, [](const h2::ElementOut&) {});
    CHECK(!f.Find("chat")->shown);
    // the player types: the chat's own drawer comes out at its foot (as wide, no outline, its foot going down), and goes back
    m.edges.typing.open.Set(true), m.edges.typing.text.Set(L"Hold the line"), m.edges.typing.caret.Set(13);
    run(25.6, [](const h2::ElementOut&) {});
    const h2::ElementOut* typing = f.Find("typing");
    CHECK(typing->shown && typing->grow.fromFoot && typing->grow.now[3] < typing->y1 - 1);
    run(27, [](const h2::ElementOut&) {});
    chat = f.Find("chat"), typing = f.Find("typing");
    CHECK(chat->shown && typing->shown && fabsf(typing->grow.now[3] - typing->y1) < 1 && fabsf(typing->y0 - chat->y1) < 1.5f);
    CHECK(fabsf(typing->x0 - chat->x0) < 0.6f && fabsf(typing->x1 - chat->x1) < 0.6f && typing->reach[0] == 0 && typing->reach[3] == 0);
    m.edges.typing.open.Set(false);
    run(27.1, [](const h2::ElementOut&) {});
    CHECK(!f.Find("typing")->shown && f.Find("typing")->leaving);
    // its width: its row's, never into the clear centre, on the narrowest screens at the largest text
    m.edges.typing.open.Set(true);
    const h2::Given was = m.given;
    for (const auto& size : {std::pair<int, int>{800, 600}, {1280, 1024}, {1920, 1080}, {3440, 1440}})
        for (const int text : {0, 1, 2})
        {
            h2::Frame g;
            m.given.W = size.first, m.given.H = size.second, m.given.hudSize = text;
            CHECK(g.Build(m, in, why));
            const h2::ElementOut &c = *g.Find("chat"), &t = *g.Find("typing");
            CHECK(c.shown && t.shown && c.x1 <= h2::CentreClear(static_cast<float>(size.first), static_cast<float>(size.second), 0).x0 && t.x1 <= c.x1 + 0.6f);
            CHECK(size.first < 1900 || fabsf(c.x1 - c.x0 - c.row->w * c.u) < 1);
        }
    m.given = was, m.edges.typing.open.Set(false);
    // three lines in a fight, an older one still being said, one done, one the history's own (said at the top): shown the first two, or,
    // with the look's fight_heard 0, only what is said now
    h2::EdgesLook now = k;
    k.fightHeard = 1, now.fightHeard = 0;
    m.situation.combat.Set(true);
    m.edges.chat.clear();
    for (int i = 0; i < 3; ++i)
    {
        h2::ChatLine l;
        l.who.Set(L"Alpha 1"), l.text.Set(L"Fight " + std::to_wstring(i)), l.rel.Set(1), l.cls.Set(2), l.age.Set(3), l.live.Set(i == 0 ? 5.0f : 1.0f), l.past.Set(i == 2);
        m.edges.chat.push_back(l);
    }
    auto high = [&](const h2::EdgesLook& look) {
        h2::Frame g;
        in.edges = &look;
        for (int i = 0; i < 60; ++i)
        {
            m.given.t += 1 / 60.0;
            CHECK(g.Build(m, in, why));
        }
        const h2::ElementOut& e = *g.Find("chat");
        return e.shown ? e.y1 - e.y0 : 0.0f;
    };
    const float both = high(k), alone = high(now);
    CHECK(alone > 0 && both > alone * 1.5f && both < alone * 2.5f);
}
} // namespace

void Test_h2_chat()
{
    Rule();
    Box();
    Paused();
    OnPage();
    Scrolls();
}
