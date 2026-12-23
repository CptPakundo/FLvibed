// FLvibed - the page runtime's input walks, pure (the HUD 2 page framework): what pagerun.cpp does with a frame's wheel, a
// frame's pad, a click on one of the view's boxes and the prompts of the standing page, written once so the bench's press
// (tools\bench\plugins\hud2_press.cpp, bench logic unit 2) runs the runtime's own code on a recorded scene instead of a copy.
// The game's half comes in as arguments: the runner (`run`: pagerun.cpp Run, an action through screens::Runner; the bench
// records it), the window (`root`), the pad's form. No game call; tests\unit\bench_press_test.cpp holds it.
#pragma once
#include "pagerun.h" // (page::PageInput, the hooks)
#include "ui/glyphs.h"

#include <Xinput.h>

namespace pagepad
{
// The frame's wheel (pagerun::Frame, after the read): the page's own frame (Tick, with its window, the notches, the frame's
// time and the pad's form), else its Wheel hook, else the text's first line.
inline void Wheel(const page::PageCore& c, void* model, page::PageState& st, u32 root, int notches, float dt, bool pad)
{
    if (c.input && c.input->Tick)
        c.input->Tick(model, root, notches, dt, pad);
    else if (c.input && c.input->Wheel)
        c.input->Wheel(model, notches);
    else
        st.first -= notches;
}

// The frame's pad (pagerun::Pad): the page's own Pad hook (nothing while its model is not built), or its bindings - each
// pressed one's action through `run(action, 0)` - and its scroll (the D-pad up / down a line a press, a held D-pad or right
// stick by the page's repeat). The buttons the page takes from the game.
template <class Run>
unsigned Pad(const page::PageCore& c, void* model, bool built, page::PageState& st, pageinput::RepeatState& repeat, unsigned pressed, unsigned held,
             float dt, Run run)
{
    if (c.input && c.input->Pad)
        return built ? c.input->Pad(model, pressed, held, dt) | c.padTakes : 0;
    unsigned taken = c.padTakes;
    for (int b = 0; b < c.nPad; ++b)
    {
        taken |= c.pad[b].pad;
        if ((pressed & c.pad[b].pad) && c.pad[b].action >= 0)
            run(c.pad[b].action, 0);
    }
    if (c.scroll)
    {
        // a press a line, a held D-pad or right stick by the page's repeat
        taken |= XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN;
        st.first += pageinput::ScrollLines(*c.scroll, repeat, (pressed & XINPUT_GAMEPAD_DPAD_DOWN) != 0, (pressed & XINPUT_GAMEPAD_DPAD_UP) != 0,
                                           (held & (XINPUT_GAMEPAD_DPAD_DOWN | views::kPagePadRsDown)) != 0,
                                           (held & (XINPUT_GAMEPAD_DPAD_UP | views::kPagePadRsUp)) != 0, dt);
    }
    return taken;
}

// The pad button's glyph for a binding's prompt (the face buttons, the shoulders and the D-pad; -1 another).
inline int GlyphOf(unsigned pad)
{
    using namespace glyphs;
    const struct
    {
        unsigned bit;
        int glyph;
    } kMap[] = {{XINPUT_GAMEPAD_A, A}, {XINPUT_GAMEPAD_B, B}, {XINPUT_GAMEPAD_X, X}, {XINPUT_GAMEPAD_Y, Y},
                {XINPUT_GAMEPAD_LEFT_SHOULDER, LB}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, RB},
                {XINPUT_GAMEPAD_DPAD_UP, DU}, {XINPUT_GAMEPAD_DPAD_DOWN, DD}, {XINPUT_GAMEPAD_DPAD_LEFT, DL},
                {XINPUT_GAMEPAD_DPAD_RIGHT, DR}};
    for (const auto& k : kMap)
        if (pad & k.bit)
            return k.glyph;
    return -1;
}

// The page's prompts (pagerun::Prompts): its own Prompts hook (none while its model is not built), or SCROLL first while its
// text is longer than the page, then its bindings whose action may run (page.h Prompts). How many, at most `max`.
inline int Prompts(const page::PageCore& c, const void* model, bool built, const page::PageState& st, views::PagePrompt* out, int max)
{
    if (c.input && c.input->Prompts)
        return built ? c.input->Prompts(model, out, max) : 0;
    int n = 0;
    auto add = [&](int id, const wchar_t* word, int id2 = -1)
    {
        if (n < max)
            out[n++] = {id, id2, word, false};
    };
    if (c.scroll && st.scrolls) // (a prompt only where its press does something: the text longer than the page)
        add(glyphs::DU, L"SCROLL", glyphs::DD);
    int shown[promptlane::kMax];
    const int k = page::Prompts(c, c.pad, c.nPad, model, 0, shown);
    for (int j = 0; j < k; ++j)
        add(GlyphOf(c.pad[shown[j]].pad), c.pad[shown[j]].word);
    return n;
}

// A view's box as the skin's click box carries it: its action and argument in one int (the argument's low 16 bits).
inline int HitCode(int action, int arg) { return (action << 16) | (arg & 0xFFFF); }

// A click on one of the view's boxes (pagerun.cpp HitClick, the box's code): an action of the page's table through `run(action,
// arg)`, else the page's own Hit hook (a row's pick) with the pad's form. (A box whose action is < 0 has no click: HitNothing.)
template <class Run>
void Click(const page::PageCore& c, void* model, int code, bool pad, Run run)
{
    const int action = code >> 16, arg = code & 0xFFFF;
    for (int a = 0; a < c.nActions; ++a)
        if (c.actions[a].id == action)
        {
            run(action, arg);
            return;
        }
    if (c.input && c.input->Hit)
        c.input->Hit(model, action, arg, pad);
}
} // namespace pagepad
