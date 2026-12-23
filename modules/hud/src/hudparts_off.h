// The hide switches for the game's target indicator parts: asked by the new flight HUD while its travel marks draw (hud2.cpp), off else. Pure: the memory
// goes through a Mem type (Read(addr, u32&) / Write(addr, u32)) so the unit test runs it over a buffer; hudvis.cpp applies it to the indicators'
// object (indicators::Object) beside the bracket's own nulling (corners +0x7A0, diamond +0x7B4: hudvis.cpp BracketStep, not here).
//
// How a part goes (decompiled 28 Nov 2026, Freelancer.exe HDE 0.7.1, gq.js): each part is a record pointer of VtHudIndicators (the map: core\flexe.h
// VtHudIndicators) that the draws hand to exe::HudDrawPart 0x559900, which returns false at once on a null record (0x559908 TEST EBX,EBX; JNZ;
// XOR AL,AL; RET). Nulled, the part is not drawn; put back, it is. The game writes the records only in the ctor (0x4E8FE0); the dtor 0x4EA7B0
// does not read them.
//   hats    +0x7B0 CurrentTargetHat: read only by 0x4EF030 (0x4EF610, 0x4EF651), passed to HudDrawPart untested - safe by its null test.
//   arrows  what the arrow function 0x4F0900 (0x4F0D85-0x4F128D) and the waypoint draw 0x4F0620 read: +0x7A4 CurrentTargetArrow, +0x7A8 its outline,
//           +0x7AC ArrowHat, +0x7B8 WaypointArrow, +0x7BC LootArrow, +0x7C0 NSTargetArrow, +0x7C4 NSTargetHat, +0x7C8 PlayerArrow, +0x7CC/+0x7D0/
//           +0x7D4/+0x7D8 the backgrounds. Every read there is tested before use (TEST EAX,EAX; JZ past the draw), and the skip of the current
//           target's arrow (0x4F11A3 -> 0x4F1295) lands where its draw ends: the bars after it run as before. One switch for the set (+0x7C8 gates
//           the current target's arrow too, 0x4F11B7). Which of NSTargetHat / ArrowHat shows where is not verified in game.
//           Its two bars (0x4F13C1-0x4F17A9) are quads of two rectangles of its own, four floats each: the hull's +0x608..+0x614, the
//           shield's +0x618..+0x624 (written once, ctor 0x4E9CC5-0x4E9D1F; the on-screen bars' are +0x780..+0x79C). Zero, they have no area.
// Verified in game 28 Nov 2026 (docs\game\hud.md "The off-screen arrows go"): arrows on removes the target's off-screen arrow; off puts it back;
// its bars went with it 9 Dec 2026. Not verified in game: the hat's look (no hat in the frames taken), and that nothing else draws or reads these
// records (the search covered `mov` of [reg + offset] over the whole exe).
#pragma once
#include "common.h"

namespace partsoff
{
enum Group : u32
{
    kHats = 1,
    kArrows = 2,
};
constexpr u32 kDefaultGroups = 0; // nothing off: the game's hats and arrows (hudvis.cpp's switch starts here; the unit test pins it)

struct Field
{
    u32 off;
    u32 group;
};
constexpr Field kFields[] = {
    {0x7B0, kHats},   {0x7A4, kArrows}, {0x7A8, kArrows}, {0x7AC, kArrows}, {0x7B8, kArrows}, {0x7BC, kArrows}, {0x7C0, kArrows},
    {0x7C4, kArrows}, {0x7C8, kArrows}, {0x7CC, kArrows}, {0x7D0, kArrows}, {0x7D4, kArrows}, {0x7D8, kArrows},
    {0x608, kArrows}, {0x60C, kArrows}, {0x610, kArrows}, {0x614, kArrows}, // (the arrow's hull bar)
    {0x618, kArrows}, {0x61C, kArrows}, {0x620, kArrows}, {0x624, kArrows}, // (its shield bar)
};
constexpr int kNumFields = static_cast<int>(sizeof(kFields) / sizeof(kFields[0]));

struct State
{
    uintptr_t obj = 0;        // the object the saved values belong to
    u32 held = 0;             // bit i: field i is nulled by this switch (its value in saved[i])
    u32 saved[kNumFields] = {};
};

// One frame: the groups in `want` nulled on `obj`, the others put back. A new object (a rebuilt HUD) starts whole: the old saved values are
// dropped, never written into it. A field already 0 is held with nothing to put back; a value is put back only over a 0 (the game's own
// rewrite wins), and a held field is never read again (a second hide cannot save its own 0 over the game's value).
template <class Mem>
void Step(State& s, uintptr_t obj, u32 want, Mem& mem)
{
    if (s.obj != obj)
    {
        if (s.held && obj == 0)
        {
            // (no object this frame: nothing to write; the saved values wait for the same object to come back)
            return;
        }
        s = State();
        s.obj = obj;
    }
    if (!obj)
        return;
    for (int i = 0; i < kNumFields; ++i)
    {
        const u32 bit = 1u << i;
        const uintptr_t a = obj + kFields[i].off;
        if (want & kFields[i].group)
        {
            if (s.held & bit)
                continue;
            u32 v = 0;
            if (!mem.Read(a, v))
                continue;
            s.saved[i] = v;
            s.held |= bit;
            if (v)
                mem.Write(a, 0);
        }
        else if (s.held & bit)
        {
            u32 v = 1;
            if (s.saved[i] && mem.Read(a, v) && v == 0)
                mem.Write(a, s.saved[i]);
            s.held &= ~bit, s.saved[i] = 0;
        }
    }
}

// Everything back (a give-back, Apply(false), the module's stop): Step with nothing wanted on the saved object, if it is still `obj`.
template <class Mem>
void Back(State& s, uintptr_t obj, Mem& mem)
{
    if (s.obj && s.obj == obj)
        Step(s, obj, 0, mem);
    s = State();
}
} // namespace partsoff
