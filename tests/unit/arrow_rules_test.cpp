// modules\controller\src\impl\arrow_rules.h (pure, mode tests U2 seam S6; issue 62, 0d43256b): padbases.cpp Overlay's
// stand-down and arrow decision against the code before the seam, written out here as Old. A difference is a change of
// behaviour, and so is a different call of a fact (each reads the game or the device: asked only where the old code asked).
#include "test.h"

#include "../../modules/controller/src/impl/arrow_rules.h"

namespace
{
struct Facts
{
    bool pad, iobj, base, tab, held;
    int asked[5] = {}; // pad, iobj, base, tab, held
};
struct Out
{
    int idle;
    bool running, hidden; // hidden: meaningful when running (else the arrow is given back)
};
// padbases.cpp Overlay before the seam.
Out Old(int idle, bool wantHidden, bool baseFrame, Facts& f)
{
    auto Pad = [&] { ++f.asked[0]; return f.pad; };
    auto PlayerIObj = [&] { ++f.asked[1]; return f.iobj; };
    auto PlayerBase = [&] { ++f.asked[2]; return f.base; };
    auto OpenTab = [&] { ++f.asked[3]; return f.tab ? 2 : -1; };
    auto Held = [&] { ++f.asked[4]; return f.held ? 1u : 0u; };
    if (idle < 99)
        ++idle;
    const bool running = idle <= 2 && Pad();
    if (!running)
        return {idle, false, false};
    const bool flightWindow = !baseFrame && PlayerIObj() && !PlayerBase() && (OpenTab() >= 0 || Held() != 0);
    return {idle, true, wantHidden || flightWindow};
}
Out New(int idle, bool wantHidden, bool baseFrame, Facts& f)
{
    idle = arrowrule::Tick(idle);
    const bool running = arrowrule::Running(idle, [&] { ++f.asked[0]; return f.pad; });
    if (!running)
        return {idle, false, false};
    const bool hidden = arrowrule::Hidden(
        wantHidden, baseFrame, [&] { return ++f.asked[1], f.iobj && (++f.asked[2], !f.base); },
        [&] { return (++f.asked[3], f.tab) || (++f.asked[4], f.held); });
    return {idle, true, hidden};
}
} // namespace

void Test_arrow_rules()
{
    const int idles[] = {0, 1, 2, 3, 50, 98, 99};
    for (int idle : idles)
        for (int bits = 0; bits < 128; ++bits)
        {
            const bool want = bits & 1, baseFrame = bits & 2;
            Facts a{(bits & 4) != 0, (bits & 8) != 0, (bits & 16) != 0, (bits & 32) != 0, (bits & 64) != 0};
            Facts b = a;
            const Out o = Old(idle, want, baseFrame, a), n = New(idle, want, baseFrame, b);
            CHECK(o.idle == n.idle && o.running == n.running && o.hidden == n.hidden);
            for (int i = 0; i < 5; ++i)
                CHECK(a.asked[i] == b.asked[i]);
        }
    CHECK(arrowrule::kIdleCap == 99 && arrowrule::Tick(99) == 99 && arrowrule::Tick(0) == 1);
    // the named cases: issue 62, a NeuroNet window opening over the flight before the mode reads it (no Update this frame)
    // hides the arrow; once Update decided, its rule alone; docked, the window does not count; the mouse stands the layer down
    CHECK(arrowrule::Hidden(false, false, [] { return true; }, [] { return true; }));
    CHECK(!arrowrule::Hidden(false, true, [] { return true; }, [] { return true; }));
    CHECK(!arrowrule::Hidden(false, false, [] { return false; }, [] { return true; }));
    CHECK(!arrowrule::Running(0, [] { return false; }) && !arrowrule::Running(3, [] { return true; }));
}
