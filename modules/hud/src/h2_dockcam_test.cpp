// TEST ONLY: the dealer camera's recorder and its verb `hud2 core cam ...` (h2_dockcam.h Command). It stands in for the page that feeds the
// camera and reads how it flew; nothing of the mod's calls it but the test surface, and Say returns at once without the verb's `on`.
#include "h2_dockcam_state.h"

#include "game/fl.h"
#include "game/flhash.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace h2dockcam
{
void Say(float dt)
{
    if (!g.test)
        return;
    if (g.trace.size() < kTrace)
        g.trace.resize(kTrace);
    Trace& t = g.trace[g.traceAt++ % kTrace];
    memcpy(t.eye, g.wrote.p, 12);
    const bool game = g.steer.seen;
    const V3 at = game ? (g.steer.on ? g.steer.atTo : At(g.wrote)) : g.mover.At();
    t.at[0] = at.x, t.at[1] = at.y, t.at[2] = at.z, t.stage = game ? 3 : g.stage, t.dt = dt; // (3: the game's own move)
    // what the picture written shows of the room's and the ship's insides (the near plane's box, dockcam.h NearCut)
    // (judged with the near plane the picture has: the one asked of the game's move this frame where it is steered; the camera's own
    // where the game moves it alone; ours, written this frame - the game's own given back with its view at home - else; and beside it
    // the box as deep as before 18 Dec 23:00, our near plane never under 1 m, so a change of the measure is seen apart from the flight's)
    const dockcam::Walls& w = WallsNow();
    dockcam::Lens l = LensNow();
    const bool home = !game && g.wroteNear == g.homeNear && g.wroteNear != OwnNear();
    if (game && g.steer.on)
        l.nearZ = g.steerNear, l.tanX = g.steerTan[0], l.tanY = g.steerTan[1];
    else if (game || g.stage == kOff)
        l.nearZ = g.now.nearZ;
    else
        l.nearZ = g.wroteNear > 0 ? g.wroteNear : OwnNear();
    const V3 eye = At(g.wrote);
    t.wallCut = dockcam::WallCut(w, eye, g.wrote.r, l);
    t.shipCut = dockcam::ShipCut(g.body, eye, g.wrote.r, l);
    {
        constexpr float kOldNear = 1.0f;
        dockcam::Lens l1 = l;
        if (!game && g.stage != kOff && !home)
            l1.nearZ = std::min(g.homeNear, kOldNear);
        t.wallCut1 = dockcam::WallCut(w, eye, g.wrote.r, l1), t.shipCut1 = dockcam::ShipCut(g.body, eye, g.wrote.r, l1);
    }
    t.wallNear = w.Near(eye, 9), t.behind = g.stage == kFlies && w.Ray(eye, at, true) < 0.95f;
    static Pose last; // (the pose of the frame before, when that frame was traced)
    static long lastTick = -2;
    const bool after = g.tick == lastTick + 1;
    t.crossed = after && w.Ray(At(last), eye, true) < 1 ? 1 : 0;
    t.moved = !after ? 2 : memcmp(last.p, g.wrote.p, 12) != 0 || memcmp(last.r, g.wrote.r, 36) != 0 ? 1 : 0;
    last = g.wrote, lastTick = g.tick;
    t.hand[0] = g.hand.turn, t.hand[1] = g.hand.tilt, t.hand[2] = g.hand.zoom;
    t.apart = dockcam::Len(eye - g.body.mid), t.reaches = g.body.ok() ? g.body.Support(dockcam::Unit(eye - g.body.mid)) : 0;
    t.steered = game && g.steer.nothing ? 3 : game && g.steer.on ? (g.steer.straight ? 1 : 2) : 0;
    t.flying = game || g.flight.on || (g.stage != kOff && !g.mover.Rests()) ? 1 : 0;
    t.drift = g.drift;
}

std::string Command(std::istream& in)
{
    std::string v;
    in >> v;
    char s[600];
    if (v == "on")
    {
        g.test = true, g.testAsk = Ask(), g.testHand = dockcam::HandIn();
        in >> g.testAsk.hardpoint;
        if (g.testAsk.hardpoint == "-")
            g.testAsk.hardpoint.clear();
        for (std::string w; in >> w;)
            if (w.rfind("paint=", 0) == 0)
                sscanf_s(w.c_str() + 6, "%f", &g.testAsk.paint);
            else if (w.rfind("item=", 0) == 0)
                g.testAsk.item = flhash::CreateId(w.substr(5));
            else if (w.rfind("win=", 0) == 0)
                sscanf_s(w.c_str() + 4, "%f,%f,%f,%f", &g.testAsk.window.x0, &g.testAsk.window.y0, &g.testAsk.window.x1, &g.testAsk.window.y1);
        return "hud2 core cam on " + g.testAsk.hardpoint;
    }
    if (v == "off")
        return g.testAsk.hardpoint = "off", g.testHand = dockcam::HandIn(), "hud2 core cam off";
    if (v == "stick")
        return in >> g.testHand.stickX >> g.testHand.stickY, "hud2 core cam stick";
    if (v == "hold")
        return in >> g.testHand.held, "hud2 core cam hold";
    if (v == "blind")
        return in >> g.blind, "hud2 core cam blind";
    if (v == "straight")
        return in >> g.straight, "hud2 core cam straight";
    if (v == "near")
        return in >> g.testNear, "hud2 core cam near";
    if (v == "drag")
        return in >> g.testHand.dragX >> g.testHand.dragY, "hud2 core cam drag";
    if (v == "wheel")
        return in >> g.testHand.notches, "hud2 core cam wheel";
    if (v == "trigger") // as the page asks each frame: LT RT pressed so far; what is left for the page, and the camera's pull
    {
        float lt = 0, rt = 0;
        in >> lt >> rt;
        TakeTriggers(false, lt, rt);
        sprintf_s(s, "hud2 core cam trigger page %.2f %.2f camera %.2f", lt, rt, g.pull);
        return s;
    }
    if (v == "points")
    {
        std::string o = "hud2 core cam points\n";
        roomship::Now n;
        std::vector<roomship::Hardpoint> p;
        if (!roomship::Read(n) || !roomship::Hardpoints(n, p))
            return o + "none read";
        for (const roomship::Hardpoint& h : p)
            o += h.name + (h.instance == -1 ? "" : "*") + " ";
        return o;
    }
    if (v == "things") // every model the engine holds: instance, place, file
    {
        std::string o = "hud2 core cam things\n";
        std::vector<h2dockroom::Thing> all;
        modelslot::Engine e;
        if (modelslot::EngineNow(e))
            h2dockroom::Things(e.engine, all);
        for (const h2dockroom::Thing& t : all)
            sprintf_s(s, "%d %.2f %.2f %.2f %s\n", t.instance, t.at.p[0], t.at.p[1], t.at.p[2], t.name.c_str()), o += s;
        return o;
    }
    if (v == "places") // where every hardpoint is in the room: name, x y z
    {
        std::string o = "hud2 core cam places\n";
        roomship::Now n;
        std::vector<roomship::Hardpoint> p;
        modelslot::Engine e;
        if (!modelslot::EngineNow(e) || !roomship::Read(n) || !roomship::Hardpoints(n, p))
            return o + "none read";
        for (const roomship::Hardpoint& h : p)
        {
            Pose w;
            if (PointNow(e, h, w))
                sprintf_s(s, "%s %.4f %.4f %.4f\n", h.name.c_str(), w.p[0], w.p[1], w.p[2]), o += s;
            else
                o += h.name + " ?\n";
        }
        return o;
    }
    if (v == "path") // the frames since the last `path`: eye, what it looks at, the stage
    {
        std::string a;
        in >> a;
        std::string path = DllDir() + "dockcam_path.tsv";
        FILE* f = nullptr;
        if (a != "clear" && fopen_s(&f, path.c_str(), "wb") == 0 && f)
        {
            const size_t n = std::min<size_t>(g.traceAt, kTrace);
            for (size_t i = g.traceAt - n; i < g.traceAt; ++i)
            {
                const Trace& t = g.trace[i % kTrace];
                fprintf(f, "%d\t%.5f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.3f\t%.3f\t%.3f\t%d\t%.3f\t%.3f\t%.3f\t%d\t%.3f\t%.3f\t%d\t%d\t%d\t%.4f\t%.3f\t%.3f\n", t.stage, t.dt, t.eye[0], t.eye[1], t.eye[2], t.at[0],
                        t.at[1], t.at[2], t.wallCut, t.shipCut, t.wallNear, t.behind, t.hand[0], t.hand[1], t.hand[2], t.crossed, t.apart, t.reaches, t.steered, t.flying, t.moved, t.drift,
                        t.wallCut1, t.shipCut1);
            }
            fclose(f);
            sprintf_s(s, "hud2 core cam path %zu frames: %s", n, path.c_str());
            return g.traceAt = 0, s;
        }
        return g.traceAt = 0, "hud2 core cam path cleared";
    }
    Pose root;
    modelslot::Engine e;
    const bool placed = modelslot::EngineNow(e) && roomship::Read(g.now) && PlaceNow(e, g.now.instance, root);
    const dockcam::Lens l = LensNow();
    sprintf_s(s, "hud2 core cam stage=%d why=\"%s\" drew=\"%s\" key=\"%s\" rests=%d moving=%d\neye %.3f %.3f %.3f at %.3f %.3f %.3f seen=%.2f size=%.2f tried=%d hand %.3f %.3f %.3f\n",
              g.stage, g.why, g.drew, g.key.c_str(), g.mover.Rests() ? 1 : 0, g.now.moving ? 1 : 0, g.now.eye.p[0], g.now.eye.p[1], g.now.eye.p[2], g.shot.at.x, g.shot.at.y, g.shot.at.z,
              g.shot.seen, g.shot.size, g.shot.tried, g.hand.turn, g.hand.tilt, g.hand.zoom);
    std::string o = s;
    sprintf_s(s, "ship mid %.2f %.2f %.2f radius %.2f tris %zu mounts %zu room ball %.2f floor %.2f ceiling %.2f tan %.4f %.4f screen %.0f %.0f near %.2f far %.0f\n", g.body.mid.x, g.body.mid.y,
              g.body.mid.z, g.body.radius, g.body.ownerOf.size(), g.mounts.size(), g.space.ball, g.space.floor, g.space.ceiling, l.tanX, l.tanY, l.W, l.H, g.now.nearZ, g.now.farZ);
    o += s;
    {
        // (the room's move fields as they stand, run or not: the last move's goal beside the camera - a click that moves nothing told
        // apart from a move not seen)
        roomship::Move mv;
        bool running = false;
        const bool got = g.now.room && roomship::ReadMove(g.now, mv, &running);
        sprintf_s(s, "room move fields: read=%d running=%d goal %.3f %.3f %.3f start %.3f %.3f %.3f; the camera from its goal %.3f m\n", got ? 1 : 0, running ? 1 : 0,
                  mv.to.p[0], mv.to.p[1], mv.to.p[2], mv.from.p[0], mv.from.p[1], mv.from.p[2], got ? dockcam::Len(At(g.now.eye) - At(mv.to)) : -1.0f);
        o += s;
    }
    sprintf_s(s, "the game's moves: %d seen, %d steered; this one seen=%d steered=%d bad=%d at %.2f of %.2f s; drawn %d, from another pose than asked %d; drift %.4f\n",
              g.steer.count, g.steer.steered, g.steer.seen ? 1 : 0, g.steer.on ? 1 : 0, g.steer.bad, g.steer.t, g.steer.length, g.steerDrawn, g.steerElse, g.drift);
    o += s;
    {
        const dockcam::Quat a = dockcam::QuatOf(g.steer.move.from.r), b = dockcam::QuatOf(g.steer.move.to.r);
        const float c = std::min(1.0f, std::fabs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z));
        sprintf_s(s, "  its way %.3f m, its turn %.3f degrees, nothing=%d landed=%d\n", dockcam::Len(At(g.steer.move.to) - At(g.steer.move.from)),
                  2 * std::acos(c) * 180 / dockcam::kPi, g.steer.nothing ? 1 : 0, g.steer.landed ? 1 : 0);
        o += s;
    }
    sprintf_s(s, "our flight: planned=%d at %.2f of %.2f s, its way %.1f m, bad %d; jumps glided %d, off %.2f m; asked %.3f %.3f %.3f, the way's %.3f %.3f %.3f, share %.2f\n",
              g.flight.on ? 1 : 0, g.flight.t, g.flight.length, g.flight.way.Length(), g.flight.way.bad, g.glide.caught, dockcam::Len(g.glide.off), g.glide.e.x, g.glide.e.y,
              g.glide.e.z, g.flight.way.Eye(g.flight.on ? dockcam::Ease(g.flight.t / g.flight.length) : 1.0f).x,
              g.flight.way.Eye(g.flight.on ? dockcam::Ease(g.flight.t / g.flight.length) : 1.0f).y, g.flight.way.Eye(g.flight.on ? dockcam::Ease(g.flight.t / g.flight.length) : 1.0f).z,
              g.share);
    o += s;
    if (g.body.ok()) // (the written eye against the ship's rule: its distance from the middle, and how far the ship reaches toward it)
    {
        const V3 d = At(g.wrote) - g.body.mid;
        sprintf_s(s, "written eye from the ship's middle %.2f, the ship's support toward it %.2f, points %zu\n", dockcam::Len(d), g.body.Support(dockcam::Unit(d)), g.body.points.size());
        o += s;
    }
    sprintf_s(s, "root %d: %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f at %.4f %.4f %.4f; mark %.4f %.4f %.4f\n", placed ? 1 : 0, root.r[0], root.r[1], root.r[2], root.r[3], root.r[4], root.r[5],
              root.r[6], root.r[7], root.r[8], root.p[0], root.p[1], root.p[2], g.now.body.p[0], g.now.body.p[1], g.now.body.p[2]);
    o += s;
    const dockcam::Walls& w = WallsNow();
    o += "walls of " + g.wallsOf + "\n";
    sprintf_s(s, "walls %zu cells %zu of %.120s (%.80s) near %.2f ray %.3f veil %.2f way %d %.0f us share %.2f\n", w.size(), w.first.size(), g.walls && g.walls->back ? g.walls->file.c_str() : "",
              g.walls && g.walls->back ? g.walls->why.c_str() : "not read", w.Near(At(g.now.eye), 9), w.Ray(At(g.now.eye), g.shot.at, true), g.shot.veil, g.way, g.usWay, g.share);
    o += s;
    sprintf_s(s, "cost us: update %.1f most %.1f, under %.1f most %.1f, shot %.0f, build %.0f (%ld frames, %ld drawn)\n", g.frames ? g.usUpdate / g.frames : 0, g.usUpdateMost,
              g.under_ ? g.usUnder / g.under_ : 0, g.usUnderMost, g.usShot, g.usBuild, g.frames, g.under_);
    o += s;
    sprintf_s(s, "mouse %d %d right=%d turning=%d window %.0f %.0f %.0f %.0f fed by %s", fl::MouseX(), fl::MouseY(), g.wasDown ? 1 : 0, g.turning ? 1 : 0, g.ask.window.x0, g.ask.window.y0,
              g.ask.window.x1, g.ask.window.y1, g.test ? "the test word" : "the page");
    o += s;
    g.usUpdate = g.usUpdateMost = g.usUnder = g.usUnderMost = 0, g.frames = g.under_ = 0;
    return o;
}
} // namespace h2dockcam
