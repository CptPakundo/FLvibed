// The bench's press words and frames (tools\bench\plugins\hud2_press.h, bench logic unit 1): a sequence read as the window and
// `flbench press` write it, each press turned into the pad's frames as the shell hands them a page, and those frames run through
// the pages' own pure rules (pageinput.h: the purchase hold, INFO's scroll; screen_rules.h: a list's walk) to the answers the
// game's pages give: a tap never spends, a hold past 0.6 s spends once, a walk stops at the list's ends. The page files
// themselves run in flbench (hud2_press.cpp); tests\game\bench_parity.ps1 asks a press of a recorded scene.
// Unit 2: the runtime's own walks the press runs (modules\hud\src\pages\pagepad.h, which pagerun.cpp runs: a page of bindings'
// pad and prompts, a click's way to the runner or the page's Hit hook, the wheel) and STATUS's filter and sort (status_model.h
// ShowRepsOf, which status_screen.cpp ShowReps runs): the shared code, no copy; the mouse's words and the box under a point.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "test.h"

#include <windows.h>
#include <Xinput.h>

#include "../../modules/hud/src/pages/pageinput.h"
#pragma warning(push)
#pragma warning(disable : 4459) // (views.h's parameters named as its own namespace's `device`)
#include "../../modules/hud/src/pages/pagepad.h"
#pragma warning(pop)
#include "../../tools/bench/plugins/hud2_press.h"
#include "game/screens/screen_rules.h"
#include "game/screens/status_model.h"

#include <functional>

namespace
{
// Every frame of `keys` through `pad` (pressed, held, wheel); false when the words do not read.
bool Drive(const std::string& keys, const std::function<void(const benchpress::Frame&)>& pad)
{
    std::vector<benchpress::Step> steps;
    std::string err;
    if (!benchpress::Parse(keys, steps, err))
        return false;
    for (const benchpress::Step& s : steps)
        for (int t = 0; t < s.times; ++t)
            for (const benchpress::Frame& f : benchpress::FramesOf(s))
                pad(f);
    return true;
}
} // namespace

void Test_bench_press()
{
    using namespace benchpress;
    // the words: names, aliases, holds, repeats; a word that is not one is refused and named
    std::vector<Step> s;
    std::string err;
    CHECK(Parse("down*3, a@0.8 rs_down;DU", s, err));
    CHECK(s.size() == 4);
    CHECK(s[0].in->bits == kDD && s[0].times == 3 && s[0].frames == 1 && s[0].text == "down*3");
    CHECK(s[1].in->bits == kA && s[1].frames == 48 && s[1].text == "a@0.8");
    CHECK(s[2].in->bits == kRsDown && s[2].frames == 6);
    CHECK(s[3].in->bits == kDU && s[3].text == "up");
    CHECK(Parse("", s, err) && s.empty());
    CHECK(!Parse("down jump", s, err) && err.find("'jump'") != std::string::npos);
    CHECK(!Parse("down*0", s, err) && !Parse("a@0", s, err) && !Parse("a@x", s, err) && !Parse("a@31", s, err));
    CHECK(!Parse("down*400 up*101", s, err)); // (at most 500 presses)
    CHECK(Parse("A_HOLD Wheel_Up", s, err) && s.size() == 2 && s[0].frames == 48 && s[1].in->wheel == 1);

    // the frames: a press is one frame down (its edge pressed) and one up; the stick's bits are held only; the wheel once
    CHECK(Parse("x", s, err));
    std::vector<Frame> f = FramesOf(s[0]);
    CHECK(f.size() == 2 && f[0].pressed == kX && f[0].held == kX && f[1].pressed == 0 && f[1].held == 0);
    CHECK(Parse("rs_up", s, err));
    f = FramesOf(s[0]);
    CHECK(f.size() == 7 && f[0].pressed == 0 && f[0].held == kRsUp && f[5].held == kRsUp && f[6].held == 0);
    CHECK(Parse("wheel_down", s, err));
    f = FramesOf(s[0]);
    CHECK(f.size() == 2 && f[0].wheel == -1 && f[1].wheel == 0 && f[0].held == 0);

    // a press and a hold of any length are one press each: what asks before it spends asks once
    for (const auto& c : std::vector<std::pair<const char*, int>>{{"a", 1}, {"a_hold", 1}, {"a@3", 1}, {"a_hold a_hold", 2}, {"a*5", 5}})
    {
        int asked = 0;
        CHECK(Drive(c.first, [&](const Frame& x) { asked += (x.pressed & kA) ? 1 : 0; }));
        CHECK(asked == c.second);
    }

    // a list's walk (screen_rules.h List: INVENTORY's, STATUS's, BEST PRICES'): one row a press, stopped at the ends
    screens::List list;
    list.count = 5, list.rows = 5;
    auto walk = [&](const Frame& x)
    {
        if (x.pressed & kDD)
            list.Step(1);
        if (x.pressed & kDU)
            list.Step(-1);
    };
    CHECK(Drive("down*7", walk) && list.sel == 4);
    CHECK(Drive("up", walk) && list.sel == 3);
    CHECK(Drive("rs_down*3", walk) && list.sel == 3); // (the stick is no D-pad edge: a page reads it in `held`)

    // INFO's text (pageinput.h kInfoTextRepeat, the runtime's scroll): a press a line; held 1 s, the press and 15 lines a second
    // after 0.3 s and a line: 1 + 10
    pageinput::RepeatState rs;
    int lines = 0;
    CHECK(Drive("down@1", [&](const Frame& x) {
        lines += pageinput::ScrollLines(pageinput::kInfoTextRepeat, rs, (x.pressed & kDD) != 0, (x.pressed & kDU) != 0, (x.held & (kDD | kRsDown)) != 0,
                                        (x.held & (kDU | kRsUp)) != 0, kDt);
    }));
    CHECK(lines == 11);

    // ---- the mouse's words: a box by its index or a point; one frame, no hold; a word without its box refused
    CHECK(Parse("click#5 hover:400.5:230 hover#-1 click:10:20*2", s, err));
    CHECK(s.size() == 4 && s[0].mouse == kClick && s[0].box == 5 && !s[0].atPoint && s[0].text == "click#5");
    CHECK(s[1].mouse == kHover && s[1].atPoint && s[1].x == 400.5f && s[1].y == 230 && s[1].text == "hover:400.5:230");
    CHECK(s[2].mouse == kHover && s[2].box == -1 && s[3].times == 2 && s[3].text == "click:10:20*2");
    CHECK(Parse("down", s, err) && s[0].mouse == kNoMouse);
    CHECK(!Parse("click", s, err) && !Parse("hover", s, err) && !Parse("click#-1", s, err) && !Parse("click#x", s, err) && !Parse("click:1", s, err) &&
          !Parse("click#2@1", s, err) && !Parse("click:1:y", s, err));
    CHECK(Parse("click#0", s, err));
    f = FramesOf(s[0]);
    CHECK(f.size() == 2 && f[0].held == 0 && f[0].pressed == 0 && f[0].wheel == 0); // (no button: the click runs after the first frame's pad)

    // the box under a point, the boxes as the skin's click box holds them (whole pixels): inside one, none, an edge, two
    const std::vector<Box> boxes = {{16, 154.4f, 518.4f, 255.2f, 100, 0}, {16, 255.2f, 518.4f, 356, 100, 1}, {544, 756, 631.6f, 788, 3, 0}};
    CHECK(BoxAt(boxes, 200, 200) == 0 && BoxAt(boxes, 200, 300) == 1 && BoxAt(boxes, 600, 770) == 2);
    CHECK(BoxAt(boxes, 700, 200) == kNoBox && BoxAt(boxes, 10, 200) == kNoBox);
    CHECK(BoxAt(boxes, 200, 255.5f) == kGameHitTest); // (rows 0 and 1 meet: both hold y 255 .. 256 in whole pixels)
    CHECK(BoxAt(boxes, 16.2f, 200) == kGameHitTest);  // (a pixel from the left edge)

    // ---- STATUS's filter and sort: the game's ShowRepsOf on a Focus (status_screen.cpp ShowReps runs it on its one)
    {
        statusscreen::Model m;
        const float v[] = {-0.7f, 0.0f, 0.7f, -0.3f, 0.3f};
        const wchar_t* names[] = {L"Bravo", L"Alpha", L"Charlie", L"Delta", L"Echo"};
        for (int i = 0; i < 5; ++i)
        {
            statusscreen::Rep r;
            r.id = 10 + i, r.index = i, r.v = v[i], r.name = names[i];
            m.reps.push_back(r);
        }
        statusscreen::Focus fo;
        fo.list.rows = 3, fo.list.sel = 4;
        statusscreen::ShowRepsOf(m, fo);
        CHECK(m.shown.size() == 5 && fo.list.count == 5 && fo.list.sel == 4);
        CHECK(m.shown[0].name == L"Bravo" && m.shown[1].name == L"Delta" && m.shown[2].name == L"Alpha" && m.shown[4].name == L"Charlie"); // (by standing)
        fo.byName = true;
        statusscreen::ShowRepsOf(m, fo);
        CHECK(m.shown[0].name == L"Alpha" && m.shown[4].name == L"Echo");
        fo.filter = statusrules::Enemies;
        statusscreen::ShowRepsOf(m, fo);
        CHECK(m.shown.size() == 2 && m.shown[0].name == L"Bravo" && m.shown[1].name == L"Delta" && fo.list.count == 2 && fo.list.sel == 1); // (the focus fitted)
        fo.filter = statusrules::Friends;
        statusscreen::ShowRepsOf(m, fo);
        CHECK(m.shown.size() == 2 && m.shown[0].name == L"Charlie" && m.shown[1].name == L"Echo"); // (Warm from over 0.2: Echo 0.3)
        fo.filter = statusrules::Indifferent, fo.byName = false;
        statusscreen::ShowRepsOf(m, fo);
        CHECK(m.shown.size() == 1 && m.shown[0].name == L"Alpha" && fo.list.sel == 0);
    }

    // ---- the runtime's walks (pagepad.h): a page of bindings, its scroll, its prompts; a click's way
    {
        static const screens::ActionDesc kActs[] = {{7, "seven"}, {9, "nine"}};
        static const pageinput::Binding kPad[] = {{XINPUT_GAMEPAD_Y, 0, 7, L"MAP", false, pageinput::Role::Action, 0},
                                                  {XINPUT_GAMEPAD_LEFT_SHOULDER, 0, 9, L"BACK", false, pageinput::Role::Action, 0},
                                                  {XINPUT_GAMEPAD_B, 0, -1, nullptr, false, pageinput::Role::Close, 0}};
        page::PageCore c{};
        c.id = "test", c.pad = kPad, c.nPad = 3, c.actions = kActs, c.nActions = 2, c.scroll = &pageinput::kInfoTextRepeat;
        page::PageState st;
        pageinput::RepeatState rep;
        std::vector<std::pair<int, int>> ran;
        auto run = [&](int a, int g) { ran.push_back({a, g}); };
        unsigned taken = pagepad::Pad(c, nullptr, true, st, rep, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_Y, kDt, run);
        CHECK(ran.size() == 1 && ran[0].first == 7 && ran[0].second == 0);
        CHECK(taken == (XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN));
        CHECK(pagepad::Pad(c, nullptr, true, st, rep, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_B, kDt, run) && ran.size() == 1); // (B: no action, the shell's)
        pagepad::Pad(c, nullptr, true, st, rep, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN, kDt, run);
        CHECK(st.first == 1);
        pagepad::Wheel(c, nullptr, st, 0, 1, kDt, false); // (no hook: the wheel moves the text's first line)
        CHECK(st.first == 0);
        // the prompts: SCROLL first only while the text is longer than the page; the game's glyph table (the face buttons, the
        // shoulders and the D-pad; another has none, -1)
        views::PagePrompt pr[8] = {};
        CHECK(pagepad::Prompts(c, nullptr, true, st, pr, 8) == 2 && pr[0].id == glyphs::Y && pr[1].id == glyphs::LB && pr[1].id2 == -1);
        st.scrolls = true;
        CHECK(pagepad::Prompts(c, nullptr, true, st, pr, 8) == 3 && pr[0].id == glyphs::DU && pr[0].id2 == glyphs::DD && pr[1].id == glyphs::Y);
        CHECK(pagepad::GlyphOf(XINPUT_GAMEPAD_X) == glyphs::X && pagepad::GlyphOf(XINPUT_GAMEPAD_RIGHT_SHOULDER) == glyphs::RB);
        CHECK(pagepad::GlyphOf(XINPUT_GAMEPAD_RIGHT_THUMB) == -1);
        // a click: an action of the table to the runner with its arg; else the page's Hit hook with the pad's form; the arg's low
        // 16 bits only (the click box's one int)
        ran.clear();
        pagepad::Click(c, nullptr, pagepad::HitCode(9, 3), false, run);
        CHECK(ran.size() == 1 && ran[0].first == 9 && ran[0].second == 3);
        pagepad::Click(c, nullptr, pagepad::HitCode(7, -1), false, run);
        CHECK(ran.size() == 2 && ran[1].second == 0xFFFF);
        static int s_hit[3];
        static const page::PageInput kIn = {nullptr, nullptr, nullptr, [](void*, int a, int g, bool pad) { s_hit[0] = a, s_hit[1] = g, s_hit[2] = pad ? 1 : 0; }};
        c.input = &kIn;
        pagepad::Click(c, nullptr, pagepad::HitCode(100, 4), true, run);
        CHECK(ran.size() == 2 && s_hit[0] == 100 && s_hit[1] == 4 && s_hit[2] == 1);
        // a page with its own input but no Pad hook: the bindings still walk (none here); with no Prompts hook, the bindings' prompts
        CHECK(pagepad::Prompts(c, nullptr, false, st, pr, 8) == 3);
    }
}
