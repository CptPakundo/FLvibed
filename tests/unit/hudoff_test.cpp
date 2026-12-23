// S2's hide switches and HUD 2's lead points (pure): modules\hud\src\hudparts_off.h over a buffer standing in for the indicators' object,
// hud2_roots.h ChatKept, core\game\aimlead.h (the game's rule, docs\game\hud.md "The lead points").
#include "test.h"

#include "../../core/game/aimlead.h"
#include "../../core/game/commwin.h"
#include "../../core/game/hudhide.h"
#include "../../core/game/indicators.h"
#include "../../core/ui/hud2_roots.h"
#include "../../modules/hud/src/hudparts_off.h"

#include <cmath>
#include <limits>
#include <map>

namespace
{
struct FakeMem
{
    std::map<uintptr_t, u32> m;
    int writes = 0;
    bool Read(uintptr_t a, u32& v)
    {
        auto it = m.find(a);
        if (it == m.end())
            return false;
        v = it->second;
        return true;
    }
    void Write(uintptr_t a, u32 v)
    {
        m[a] = v;
        ++writes;
    }
};

// an object at `obj` whose records are 0x1000 + offset (a non-zero art pointer each)
void Fill(FakeMem& mem, uintptr_t obj)
{
    for (const partsoff::Field& f : partsoff::kFields)
        mem.m[obj + f.off] = 0x1000 + f.off;
}

bool Whole(FakeMem& mem, uintptr_t obj)
{
    for (const partsoff::Field& f : partsoff::kFields)
        if (mem.m[obj + f.off] != 0x1000 + f.off)
            return false;
    return true;
}
} // namespace

void Test_hudoff()
{
    using namespace partsoff;
    static_assert(kDefaultGroups == 0, "built, not called: nothing off by default");
    // the field map: the hat alone in kHats, the twelve arrow records and the eight numbers of the arrow's two bars in kArrows, none twice,
    // none of the bracket's own (+0x7A0, +0x7B4, its bars +0x780..+0x79C)
    int hats = 0, arrows = 0, bars = 0;
    for (int i = 0; i < kNumFields; ++i)
    {
        hats += kFields[i].group == kHats, arrows += kFields[i].group == kArrows;
        CHECK(kFields[i].off != 0x7A0 && kFields[i].off != 0x7B4);
        const bool bar = kFields[i].off >= 0x608 && kFields[i].off <= 0x624;
        bars += bar;
        CHECK((bar || (kFields[i].off >= 0x7A0 && kFields[i].off <= 0x7D8)) && kFields[i].off % 4 == 0);
        for (int j = 0; j < i; ++j)
            CHECK(kFields[i].off != kFields[j].off);
    }
    CHECK(hats == 1 && arrows == 20 && bars == 8 && kNumFields <= 32);

    const uintptr_t obj = 0x10000, obj2 = 0x20000;
    {
        // nothing wanted: nothing written
        FakeMem mem;
        Fill(mem, obj);
        State s;
        Step(s, obj, kDefaultGroups, mem);
        CHECK(mem.writes == 0 && s.held == 0 && Whole(mem, obj));
    }
    {
        // hats only: +0x7B0 nulled, the arrows untouched; then off: back
        FakeMem mem;
        Fill(mem, obj);
        State s;
        Step(s, obj, kHats, mem);
        CHECK(mem.m[obj + 0x7B0] == 0 && mem.m[obj + 0x7A4] == 0x17A4);
        Step(s, obj, kHats, mem); // a second hide reads nothing again: the saved value stays the game's
        CHECK(s.saved[0] == 0x17B0 && mem.writes == 1);
        Step(s, obj, 0, mem);
        CHECK(Whole(mem, obj) && s.held == 0);
    }
    {
        // arrows: every arrow record nulled, the hat kept; Back puts them back
        FakeMem mem;
        Fill(mem, obj);
        State s;
        Step(s, obj, kArrows, mem);
        bool allNull = true;
        for (const Field& f : kFields)
            if (f.group == kArrows)
                allNull = allNull && mem.m[obj + f.off] == 0;
        CHECK(allNull && mem.m[obj + 0x7B0] == 0x17B0);
        Back(s, obj, mem);
        CHECK(Whole(mem, obj) && s.held == 0 && s.obj == 0);
    }
    {
        // the game rewrote a record while it was off: its value wins, not the saved one
        FakeMem mem;
        Fill(mem, obj);
        State s;
        Step(s, obj, kHats, mem);
        mem.m[obj + 0x7B0] = 0x5555;
        Step(s, obj, 0, mem);
        CHECK(mem.m[obj + 0x7B0] == 0x5555);
    }
    {
        // a record the game left null: held with nothing to put back, never written
        FakeMem mem;
        Fill(mem, obj);
        mem.m[obj + 0x7B0] = 0;
        State s;
        Step(s, obj, kHats, mem);
        Step(s, obj, 0, mem);
        CHECK(mem.m[obj + 0x7B0] == 0 && mem.writes == 0);
    }
    {
        // a rebuilt HUD (a new object): the old saved values are dropped, the new object starts whole, then the switch nulls it
        FakeMem mem;
        Fill(mem, obj), Fill(mem, obj2);
        State s;
        Step(s, obj, kArrows | kHats, mem);
        Step(s, obj2, 0, mem);
        CHECK(Whole(mem, obj2) && s.obj == obj2 && s.held == 0);
        Step(s, obj2, kHats, mem);
        CHECK(mem.m[obj2 + 0x7B0] == 0);
        // Back on an object that is no longer the saved one writes nothing
        const int w = mem.writes;
        Back(s, obj, mem);
        CHECK(mem.writes == w && s.held == 0);
    }
    {
        // no object for a frame (a load): the saved values wait, and come back on the same object
        FakeMem mem;
        Fill(mem, obj);
        State s;
        Step(s, obj, kHats, mem);
        Step(s, 0, kHats, mem);
        CHECK(s.obj == obj && s.held != 0);
        Step(s, obj, 0, mem);
        CHECK(Whole(mem, obj));
    }
    {
        // an unreadable record: not held, nothing written
        FakeMem mem;
        State s;
        Step(s, obj, kHats | kArrows, mem);
        CHECK(s.held == 0 && mem.writes == 0);
    }

    // the chat window while typing: kept unless the switch hides it; never kept while not typing
    CHECK(hudroots::ChatKept(true, false));
    CHECK(!hudroots::ChatKept(true, true));
    CHECK(!hudroots::ChatKept(false, false) && !hudroots::ChatKept(false, true));

    // HUD 2's lead points (aimlead.h): the class, who gets one, the guns' facts, the point, the scanner and the aim snap
    {
        using namespace aimlead;
        CHECK(Classify(0x10000) == kShip && Classify(0x4000000) == kShip && Classify(kAsteroidType) == kAsteroid && Classify(0) == kOther);
        CHECK(Classify(0x200000) == kOther); // (a type outside the mask: no mark of its own)
        CHECK(Wanted(false, 0x10000, true, false) && !Wanted(false, 0x10000, false, false)); // a ship: hostile only
        CHECK(Wanted(true, 0x10000, false, false) && !Wanted(true, 0x100, true, false));     // the target: whoever it is, never a base
        CHECK(Wanted(false, kMissileType, false, true) && !Wanted(false, kMissileType, true, false) && Wanted(false, kMineType, false, false));
        Guns g;
        Add(g, 600, 500, false), Add(g, 800, 900, false), Add(g, 100, 5000, true);
        Close(g);
        CHECK(g.n == 2 && g.launchers == 1 && g.speed == 700 && g.range == 900 && g.launcherRange == 5000);
        const float o[3] = {}, still[3] = {}, at[3] = {0, 0, -700}, across[3] = {100, 0, 0}, away[3] = {0, 0, -700}, toMe[3] = {0, 0, 700};
        float t = 0, p[3] = {};
        CHECK(MeetTime(at, still, 700, t) && std::fabs(t - 1) < 1e-5f);
        CHECK(!MeetTime(at, away, 700, t));                                  // as fast as the shot and away: never
        CHECK(MeetTime(at, toMe, 700, t) && std::fabs(t - 0.5f) < 1e-5f);    // as fast as the shot and nearing: no division by zero
        CHECK(Point(g, o, still, at, at, across, p) && std::fabs(p[0] - 101.0f) < 0.1f && p[2] == -700); // t = 700 / sqrt(700^2 - 100^2)
        CHECK(Point(g, o, across, at, at, across, p) && p[0] == 0);          // the same speed: straight ahead
        g.range = 700;
        CHECK(!Point(g, o, still, at, at, still, p)); // at the range exactly: out, as the game
        const Guns none;
        CHECK(!Point(none, o, still, at, at, still, p));
        CHECK(Scanned(o, at, 2500, 0, 0) && !Scanned(o, at, 2500, 0, 0.9f) && !Scanned(o, at, 0, 0, 0));
        Lead l[2];
        l[0].sx = 900, l[0].sy = 500, l[0].world[2] = -600;
        l[1].sx = 910, l[1].sy = 500, l[1].world[2] = -300;
        CHECK(Snap(l, 2, 905, 500, 1920, 1080, o) == 1 && Snap(l, 2, 100, 500, 1920, 1080, o) == -1); // the nearer one; none there
        CHECK(Snap(l, 2, 905, 500, 1920, 1080, o, 200.0 * 200.0) == -1);                              // something stands before it
        l[0].target = true;
        CHECK(Snap(l, 1, 1000, 500, 1920, 1080, o) == 0 && (l[0].target = false, Snap(l, 1, 1000, 500, 1920, 1080, o)) == -1); // the target's reach is wider
    }

    // D10: the off-screen bearing (indicators::Bearing): degrees, 0 right, clockwise on a screen whose y runs down (sy < 0, as
    // the game's camera: up in the camera is up on the screen); a point behind gives the side it lies on, never the mirror
    {
        const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, at[3] = {0, 0, 0};
        float d = 99;
        const auto B = [&](const float* rot, float x, float y, float z, float& out)
        {
            const float w[3] = {x, y, z};
            return indicators::Bearing(rot, at, 1000, -1000, w, out);
        };
        CHECK(B(id, 1, 0, -10, d) && std::fabs(d) < 1e-4f);      // ahead, right
        CHECK(B(id, 0, 1, -10, d) && std::fabs(d + 90) < 1e-4f); // ahead, up: counter-clockwise
        CHECK(B(id, 1, 0, 10, d) && std::fabs(d) < 1e-4f);       // behind, right: still right
        CHECK(B(id, 0, -1, 10, d) && std::fabs(d - 90) < 1e-4f); // behind, below: down
        CHECK(B(id, -1, 0, 5, d) && std::fabs(std::fabs(d) - 180) < 1e-4f);
        CHECK(B(id, 1, 1, -3, d) && std::fabs(d + 45) < 1e-4f);
        d = 7;
        CHECK(!B(id, 0, 0, -10, d) && !B(id, 0, 0, 10, d) && d == 7); // on the view axis: no side, the value untouched
        CHECK(!B(id, std::numeric_limits<float>::quiet_NaN(), 0, -1, d) && d == 7);
        // a camera looking along -x (back +x, right -z): a point at its right is at world -z
        const float yaw[9] = {0, 0, 1, 0, 1, 0, -1, 0, 0};
        CHECK(B(yaw, -10, 0, -3, d) && std::fabs(d) < 1e-4f);
        CHECK(B(yaw, -10, 0, 3, d) && std::fabs(std::fabs(d) - 180) < 1e-4f);
        // the camera's own place counts: the same point seen from beside it
        const float from[3] = {5, 0, 0}, w[3] = {1, 0, -10};
        CHECK(indicators::Bearing(id, from, 1000, -1000, w, d) && std::fabs(std::fabs(d) - 180) < 1e-4f);
        // agrees with the projection on the screen (fl.cpp WorldToScreen: c + s * v / -z) for a point in front
        const float p[3] = {3, -2, -7};
        const float sx = 1000 * 3.0f / -p[2], sy = -1000 * -2.0f / -p[2];
        CHECK(indicators::Bearing(id, at, 1000, -1000, p, d) && std::fabs(d - atan2f(sy, sx) * 57.29577951f) < 1e-3f);
    }

    // D10: a waypoint record reads only in flight and only when it stands (indicators::WaypointFrom; the launch cutscene's
    // standing record at 0,0 is no waypoint)
    {
        u8 rec[indicators::kStride] = {};
        const float x = 640, y = 360;
        const u32 id = 0x1234;
        memcpy(rec + 4, &x, 4), memcpy(rec + 8, &y, 4), memcpy(rec + 0x1C, &id, 4);
        rec[indicators::kWaypointShown] = 1;
        indicators::Mark m;
        m.id = 7;
        CHECK(!indicators::WaypointFrom(false, rec, m) && m.id == 7); // out of flight: none, `out` untouched
        CHECK(indicators::WaypointFrom(true, rec, m) && m.id == id && m.x == x && m.y == y);
        rec[indicators::kWaypointShown] = 0;
        m.id = 7;
        CHECK(!indicators::WaypointFrom(true, rec, m) && m.id == 7); // in flight, not standing: none
        CHECK(!indicators::WaypointFrom(true, nullptr, m));
    }

    // the places the player is sent to (indicators::ReadWay; the maintainer's flight of 21 Dec 2026, no line in the whole first
    // mission): the line runs to the objective's place when the player set none; an objective without a record is the marked
    // object its own line names (M01a: 21845, 21850, 21830, 21660)
    {
        CHECK(indicators::LineTo(true, true) == indicators::kWayOwn && indicators::LineTo(true, false) == indicators::kWayOwn);
        CHECK(indicators::LineTo(false, true) == indicators::kWayGoal && indicators::LineTo(false, false) == -1);
        CHECK(indicators::Says(L"Fly to the Transport USV Brandt", L"USV Brandt"));
        CHECK(indicators::Says(L"ENTER FORMATION WITH THE USV BRANDT.", L"USV Brandt"));
        CHECK(!indicators::Says(L"Fly to the Transport USV Brandt", L"USV Champion") && !indicators::Says(L"Fly to the Transport USV Brandt", L"King"));
        CHECK(!indicators::Says(L"Destroy the Hostile Ships", L"King") && !indicators::Says(L"Awaiting Mission Objective", L"King"));
        CHECK(!indicators::Says(L"Docking with the station", L"King") && indicators::Says(L"Meet King in Space above Planet Manhattan", L"King"));
        CHECK(!indicators::Says(L"Go to it", L"it") && !indicators::Says(L"", L"") && !indicators::Says(L"King", L""));
        indicators::Mark m;
        CHECK(!indicators::Placed(m)); // (the record's fallback at the system's middle, no object: no place)
        m.id = 5;
        CHECK(indicators::Placed(m));
        m.id = 0, m.world[2] = -30104;
        CHECK(indicators::Placed(m));
    }

    // D9: the comm window's rectangle (commwin::ScreenRect) is Place's sums turned round: a slot placed by them reads back
    {
        const float cx0 = 960, cy0 = 540, kx = 1302.5f, ky = -1302.5f; // (a UI camera's centre and scale; ky's sign as the game's)
        const float cx = 140, cy = 260, ww = 118, wh = 118, z = -2.392f;
        const float pos[3] = {(cx - cx0) / kx * -z, (cy - cy0) / ky * -z, z};
        const float size[2] = {ww * -z / std::fabs(kx), wh * -z / std::fabs(ky)};
        float r[4] = {};
        CHECK(commwin::ScreenRect(pos, size, cx0, cy0, kx, ky, r));
        CHECK_NEAR(r[0], cx - ww / 2, 1e-3f);
        CHECK_NEAR(r[1], cy - wh / 2, 1e-3f);
        CHECK_NEAR(r[2], cx + ww / 2, 1e-3f);
        CHECK_NEAR(r[3], cy + wh / 2, 1e-3f);
        // the opening animation: a flat window keeps its centre
        const float flat[2] = {size[0], size[1] * 0.25f};
        CHECK(commwin::ScreenRect(pos, flat, cx0, cy0, kx, ky, r) && std::fabs((r[1] + r[3]) / 2 - cy) < 1e-3f && std::fabs(r[3] - r[1] - wh / 4) < 1e-3f);
        // no depth in front, or a camera with no scale: not read, the rectangle untouched
        float q[4] = {1, 2, 3, 4};
        const float atEye[3] = {pos[0], pos[1], -0.005f}, behind[3] = {pos[0], pos[1], 1};
        CHECK(!commwin::ScreenRect(atEye, size, cx0, cy0, kx, ky, q) && !commwin::ScreenRect(behind, size, cx0, cy0, kx, ky, q));
        CHECK(!commwin::ScreenRect(pos, size, cx0, cy0, 0, ky, q) && !commwin::ScreenRect(pos, size, cx0, cy0, kx, 0.5f, q));
        const float nanPos[3] = {pos[0], pos[1], std::numeric_limits<float>::quiet_NaN()};
        CHECK(!commwin::ScreenRect(nanPos, size, cx0, cy0, kx, ky, q) && q[0] == 1 && q[3] == 4);
    }
    // hud_hidden (core\game\hudhide.h): held only in free flight with only the HUD up, every unknown shows the HUD; the table's values
    // written back exactly as found
    {
        hudhide::In in;
        in.setting = in.flightView = in.noWindow = in.tableKnown = in.pauseKnown = true;
        CHECK(hudhide::Hold(in));
        hudhide::In off = in;
        off.setting = false;
        CHECK(!hudhide::Hold(off)); // the row off (the default)
        off = in, off.flightView = false;
        CHECK(!hudhide::Hold(off)); // docked, a menu, a box or a text window
        off = in, off.noWindow = false;
        CHECK(!hudhide::Hold(off)); // a NeuroNet window, or the window manager not read
        // the game's two windows that draw with its HUD off: the chat but for typing, the speaker's picture but beside a subtitle
        CHECK(hudhide::HidesChat(true, false) && !hudhide::HidesChat(true, true) && !hudhide::HidesChat(false, false));
        CHECK(hudhide::HidesComm(true, false) && !hudhide::HidesComm(true, true) && !hudhide::HidesComm(false, false));
        CHECK(hudhide::HidesTarget(true) && !hudhide::HidesTarget(false)); // and the target's picture
        off = in, off.paused = true;
        CHECK(!hudhide::Hold(off)); // the pause menu: the way back
        off = in, off.optionsOpen = true;
        CHECK(!hudhide::Hold(off)); // FLvibed's options page
        off = in, off.tableKnown = false;
        CHECK(!hudhide::Hold(off)); // fails closed: the table unresolved
        off = in, off.pauseKnown = false;
        CHECK(!hudhide::Hold(off)); // ... or the paused test
        CHECK(hudhide::Step(false, true) == hudhide::Act::Begin && hudhide::Step(true, true) == hudhide::Act::Keep);
        CHECK(hudhide::Step(true, false) == hudhide::Act::End && hudhide::Step(false, false) == hudhide::Act::None);
        // a table as the game fills it (option 9 reads 2), then held, written over by HUDless's key, then given back exactly
        std::map<int, int> table = {{9, 2}, {10, 1}, {14, 1}, {22, 1}};
        auto rd = [&](int o) { return table[o]; };
        auto wr = [&](int o, int v) { table[o] = v; };
        hudhide::Found found;
        CHECK(!hudhide::Apply(hudhide::Act::None, found, rd, wr) && table[9] == 2);
        CHECK(hudhide::Apply(hudhide::Act::Begin, found, rd, wr) && table[9] == 0 && table[10] == 0 && table[14] == 0 && table[22] == 0);
        table[10] = 1, table[14] = 1; // HUDless's key while held
        CHECK(hudhide::Apply(hudhide::Act::Keep, found, rd, wr) && table[10] == 0 && table[14] == 0);
        CHECK(!hudhide::Apply(hudhide::Act::End, found, rd, wr) && table[9] == 2 && table[10] == 1 && table[14] == 1 && table[22] == 1);
        // HUDless had hidden the HUD before the hold: its 0s stay 0 after it (no 0 made 1: its own key brings the HUD back)
        table = {{9, 0}, {10, 0}, {14, 1}, {22, 0}};
        hudhide::Found before;
        hudhide::Apply(hudhide::Act::Begin, before, rd, wr);
        hudhide::Apply(hudhide::Act::End, before, rd, wr);
        CHECK(table[9] == 0 && table[10] == 0 && table[14] == 1 && table[22] == 0);
    }
}
