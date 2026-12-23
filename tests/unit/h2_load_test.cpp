// A GAME LOADED FROM SPACE INTO SPACE IS ANOTHER FLIGHT (modules\hud\src\hud2_frame.cpp StepStart, h2_game.cpp FlightLoaded): the crosshair's rows (the
// fight's: h2\h2_middle.cpp) come for a shot, a hostile target, a hit or guns that fire, never for what the ship's own launchers read like as a flight
// begins - which of the four a load sets off is counted here, over two ships one after the other -, and the alerts' edges arm anew.
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_middle.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/hud2_frame.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cstdio>
#include <string>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
bool SolveArch(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
std::string FileText(const char* path)
{
    std::string text;
    FILE* f = nullptr;
    if (fopen_s(&f, (g_test.fixtures + path).c_str(), "rb") || !f)
        return text;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    return text;
}
} // namespace

void Test_h2_load()
{
    using namespace h2;
    std::string why;
    MiddleLook middle;
    CHECK(ReadLook(FileText("\\..\\..\\..\\modules\\hud\\data\\looks\\middle.tsv"), "", middle, why));
    Model calm; // (a fighter with three launchers, nobody near, nothing fired)
    CHECK(h2text::Read(FileText("\\hud2core\\fight.txt"), calm, why));
    calm.target = Target(), calm.target.id.SetNone(), calm.contacts.clear(), calm.situation = Situation();
    for (Gun& g : calm.weapons.guns)
        g.firing.Set(false);
    calm.weapons.launchers.resize(3);
    for (Launcher& l : calm.weapons.launchers)
        l.kind.Set(kLaunchMissile), l.rounds.Set(39), l.reload.Set(1.0f);
    calm.given.W = 1280, calm.given.H = 800, calm.given.t = 100;
    calm.aim.x.Set(0.5f), calm.aim.y.Set(0.5f);
    FrameIn in;
    FontSource fonts;
    fonts.raster = h2test::BoxFace;
    in.fonts = &fonts, in.look = &BaseLook(), in.archSolve = SolveArch, in.layout = &ShippedLayout(), in.middle = &middle;
    const auto rows = [&](Frame& f, const Model& m) { // (whether the crosshair's rows stand)
        CHECK(f.Build(m, in, why));
        const ElementOut* e = f.Find("middle");
        CHECK(e && e->shown && e->ok);
        return e && !e->marks.empty();
    };
    const auto then = [&](const Model& before, Model after, double later, bool aside = false) { // (`before` for a moment, then `after` in the same frame; `aside`: that one was made aside and stands now)
        Frame f;
        Model m = before;
        for (int i = 0; i < 5; ++i, m.given.t += 1 / 60.0)
            CHECK(!rows(f, m));
        after.given.t = m.given.t - 1 / 60.0 + later;
        if (aside)
            f.Arrive();
        bool stood = false; // (they fade in: looked at for a moment)
        for (int i = 0; i < 10; ++i, after.given.t += 1 / 60.0)
            stood = rows(f, after) || stood;
        return stood;
    };
    const double next = 1 / 60.0;
    // ---- the four signs, each alone
    Model target = calm, fires = calm, hit = calm, shot = calm;
    target.target.id.Set(7), target.target.attitude.Set(kHostile);
    fires.weapons.guns[0].firing.Set(true);
    hit.situation.hits[0].band.Set(0), hit.situation.hits[0].share.Set(0.1f);
    shot.weapons.launchers[1].reload.Set(0.01f), shot.weapons.launchers[1].rounds.Set(38);
    for (const Model* m : {&target, &fires, &hit, &shot})
        CHECK(then(calm, *m, next));
    CHECK(!then(calm, calm, next));
    // ---- a load. The same ship: its launchers count up from nothing; another one of as many launchers: fewer rounds too. In the frame of the flight
    // before both read as a shot - nothing else of a calm load does -, so that frame does not go on (h2_game.cpp FlightLoaded); a new one takes neither for one
    Model same = calm, other = calm;
    for (Launcher& l : same.weapons.launchers)
        l.reload.Set(0.02f);
    for (Launcher& l : other.weapons.launchers)
        l.rounds.Set(12);
    for (const Model* m : {&same, &other})
    {
        CHECK(then(calm, *m, next));
        Frame f;
        Model fresh = *m;
        for (int i = 0; i < 30; ++i, fresh.given.t += next)
        {
            for (Launcher& l : fresh.weapons.launchers)
                l.reload.Set(std::min(1.0f, l.reload.v + 0.01f));
            CHECK(!rows(f, fresh));
        }
    }
    // ---- a frame made aside stands up to half a second after the facts it was made of: what changed meanwhile is no shot
    CHECK(!then(calm, same, 0.14, true) && !then(calm, other, 0.5, true) && !then(calm, same, next, true));
    // ---- ... while a slow frame's shot is one, told in the frame after it
    CHECK(then(calm, shot, 0.3) && then(calm, shot, 0.9));
    // ---- a scene in between (the crosshair not measured under its bars): what changed in it is no shot of now
    {
        Frame f;
        Model m = calm;
        for (int i = 0; i < 5; ++i, m.given.t += next)
            CHECK(!rows(f, m));
        m.given.bars = true;
        for (int i = 0; i < 5; ++i, m.given.t += next)
            CHECK(f.Build(m, in, why));
        Model after = same;
        after.given.t = m.given.t;
        for (int i = 0; i < 10; ++i, after.given.t += next)
            CHECK(!rows(f, after));
    }
    // ---- a reload not read is not a full one
    Model unread = calm;
    for (Launcher& l : unread.weapons.launchers)
        l.reload = Fact<float>();
    CHECK(!then(unread, same, next) && !then(same, unread, next));
    // ---- a jump's line: held over the gap between its parts, gone with the scene's bars in the other system though the jump-in is still read
    // (flight 9: "NEW YORK, JUMP CALIFORNIA 0:00" for 0.6 s in California), and a new one is told again
    {
        hud2::JumpTold j;
        const uint32_t ny = 1, ca = 2;
        CHECK(!j.Step(false, L"", ny, false, 10) && j.Step(true, L"CALIFORNIA", ny, false, 11) && j.Step(true, L"CALIFORNIA", ny, true, 20));
        CHECK(j.Step(false, L"", ny, true, 21) && j.toward == L"CALIFORNIA"); // (the gap)
        CHECK(j.Step(true, L"CALIFORNIA", ca, true, 22) && j.Step(false, L"", ca, true, 22.5));
        CHECK(!j.Step(true, L"CALIFORNIA", ca, false, 23) && !j.Step(true, L"CALIFORNIA", ca, false, 23.5) && !j.Step(false, L"", ca, false, 24));
        CHECK(j.Step(true, L"NEW YORK", ca, false, 40) && j.toward == L"NEW YORK");
        CHECK(j.Step(false, L"", ca, false, 41.9) && !j.Step(false, L"", ca, false, 42.1)); // (one called off in the same system: as before)
        hud2::JumpTold g;
        CHECK(g.Step(true, L"CALIFORNIA", ny, true, 1) && g.Step(false, L"", ca, true, 2) && !g.Step(false, L"", ca, false, 2.1)); // (over within the gap)
        CHECK(g.Step(true, L"CALIFORNIA", 0, true, 3)); // (no system read: nothing concluded)
    }
    // ---- the HUD's step: a load that goes on in space enters it, the last flight's alerts gone; without one nothing is entered
    static hud2::FrameState st;
    hud2::FlightWatch flight;
    hud2::FrameHost host;
    host.tickMs = [] { return 1000u; }, host.tickMs64 = [] { return 1000ull; }, host.seconds = [] { return 1.0; };
    hud2::FrameIn step;
    step.dt = 1.0f / 60, step.want = true, step.ctx.space = true, step.gameLoads = 3;
    hud2::StartOut so;
    hud2::StepStart(host, step, st, so);
    CHECK(so.enteredSpace && !so.gameLoad && flight.Step(so));
    hud2::StepStart(host, step, st, so);
    CHECK(!so.enteredSpace && !flight.Step(so));
    // (a scene of the flight's own: space is left and entered, the flight is the same)
    step.ctx.space = false, step.ctx.cutscene = true;
    hud2::StepStart(host, step, st, so);
    CHECK(so.leftSpace && !flight.Step(so));
    step.ctx.space = true, step.ctx.cutscene = false;
    hud2::StepStart(host, step, st, so);
    CHECK(so.enteredSpace && !flight.Step(so));
    // (a base, then a launch's scene: another one)
    step.ctx.space = false;
    hud2::StepStart(host, step, st, so);
    CHECK(!flight.Step(so));
    step.ctx.cutscene = true;
    hud2::StepStart(host, step, st, so);
    CHECK(!flight.Step(so));
    step.ctx.space = true, step.ctx.cutscene = false;
    hud2::StepStart(host, step, st, so);
    CHECK(flight.Step(so));
    hud2::StepStart(host, step, st, so);
    CHECK(!flight.Step(so));
    st.m.alertLeft = 3, st.m.held[0].left = 2;
    step.gameLoads = 4;
    hud2::StepStart(host, step, st, so);
    CHECK(so.gameLoad && so.enteredSpace && !so.leftSpace && flight.Step(so) && st.m.alertLeft == 0 && st.m.held[0].left == 0);
    hud2::StepStart(host, step, st, so);
    CHECK(!so.enteredSpace);
    step.gameLoads = 5, step.ctx.space = false; // (... one that ends elsewhere leaves space as ever)
    hud2::StepStart(host, step, st, so);
    CHECK(so.gameLoad && so.leftSpace && !so.enteredSpace);
}
