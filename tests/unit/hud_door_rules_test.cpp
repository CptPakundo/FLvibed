// core\ui\hud_door_rules.h (pure): the door's decision (Enter / Leave), its "a load still runs" and a load frame's choice, each against
// the code core\ui\hud_door.cpp ran before the seam, written out here as Old*. A difference is a change of behaviour. The calls into HUD 2
// are the host's: the hud_modules, classic and fault_giveback nets cover them.
#include "test.h"

#include "../../core/ui/hud_door_rules.h"

using namespace doorrules;

namespace
{
// Frame's decision before the seam: 1 Enter, 2 Leave, 0 neither.
int OldDecide(bool present, bool hasEnter, int style, bool entered, bool loading)
{
    const bool want = present && hasEnter && style != 0;
    if (want && !entered && !loading)
        return 1;
    else if (!want && entered)
        return 2;
    return 0;
}

bool OldLoading(unsigned long loadAt, unsigned long now) { return loadAt && now - loadAt < 1000; }

// LoadDraw before the seam over its state; `called` / `arg`: whether HUD 2's LoadDraw was called, with what.
struct OldLoad
{
    bool gameSeen = false, hud2Drew = false;
    unsigned hud2 = 0, game = 0, refused = 0;
    bool called = false, arg = false;
    void Frame(bool entered, int style, bool hasLoadDraw)
    {
        const bool h = entered && style != 0;
        if (h && gameSeen)
            ++refused;
        gameSeen |= !h;
        const bool draw = h && !gameSeen;
        ++(draw ? hud2 : game);
        called = hasLoadDraw && (draw || hud2Drew), arg = draw;
        hud2Drew = draw;
    }
};
} // namespace

void Test_hud_door_rules()
{
    // the decision: every input
    for (int bits = 0; bits < 16; ++bits)
        for (int style : {0, 2})
        {
            const bool present = (bits & 1) != 0, hasEnter = (bits & 2) != 0, entered = (bits & 4) != 0, loading = (bits & 8) != 0;
            const Step s = Decide(Want(present, hasEnter, style), entered, loading);
            const int old = OldDecide(present, hasEnter, style, entered, loading);
            CHECK(static_cast<int>(s) == old);
        }
    CHECK(Decide(true, false, true) == Step::Stay);   // no Enter inside a load
    CHECK(Decide(false, true, true) == Step::Leave);  // a leave at once, a load or not
    CHECK(!Want(true, true, 0));                      // hud_style 0: classic
    CHECK(!Want(false, true, 2));                     // no HUD module: classic

    // a load still runs: a load frame within the last second; none yet (0) never; the tick counter's wrap
    const unsigned long ats[] = {0ul, 1ul, 500ul, 0xFFFFFF00ul, 0xFFFFFFFFul};
    const unsigned long gaps[] = {0ul, 1ul, 999ul, 1000ul, 1001ul, 0x80000000ul};
    for (unsigned long at : ats)
        for (unsigned long gap : gaps)
            CHECK(Loading(at, at + gap) == OldLoading(at, at + gap));
    CHECK(!Loading(0, 10));
    CHECK(Loading(0xFFFFFF00ul, 0x10ul)); // 272 ms across the wrap
    CHECK(!Loading(100, 1100));

    // a load's frames: HUD 2 draws while selected until the game's screen showed once; then the load stays the game's
    for (int seq = 0; seq < 4096; ++seq)
    {
        LoadState st;
        OldLoad old;
        const bool hasLoadDraw = (seq & 1) != 0;
        for (int i = 0; i < 11; ++i) // (a load drew 7 to 11 frames)
        {
            const bool entered = ((seq >> (1 + i)) & 1) != 0;
            const int style = (i % 3 == 2 && (seq & 2048)) ? 0 : 2;
            const LoadFrame f = Choose(st, entered, style, hasLoadDraw);
            old.Frame(entered, style, hasLoadDraw);
            CHECK(f.draw == old.arg);
            CHECK(f.callHud2 == old.called);
            CHECK(st.gameSeen == old.gameSeen && st.hud2Drew == old.hud2Drew);
            CHECK(f.refused == (entered && style != 0 && !f.draw));
        }
    }
    // named: HUD 2, then the style turns 0 mid-load, then back: the game's screen to the load's end, HUD 2 called once to give back
    {
        LoadState st;
        LoadFrame f = Choose(st, true, 2, true);
        CHECK(f.draw && f.callHud2 && !f.refused);
        f = Choose(st, true, 0, true);
        CHECK(!f.draw && f.callHud2 && !f.refused); // its screen given back
        f = Choose(st, true, 2, true);
        CHECK(!f.draw && !f.callHud2 && f.refused); // no HUD 2 frame after a game frame in the same load
        st = LoadState{}; // the load over (Frame clears it)
        f = Choose(st, true, 2, true);
        CHECK(f.draw && f.callHud2);
    }
}
