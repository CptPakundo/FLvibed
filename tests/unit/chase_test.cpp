// The chase camera (core\game\chase_rules.h): the rest of any ship outside its hull, under the crosshair and over the arch; the line of speed, further
// back the faster; a change of speed answered at once; a hit's jerk the way it pushes, over in a quarter second, never adding up; the shake quick and
// small; all of it the same at any frame rate; the way round the crosshair; a jump's tunnel never seen past its back.
#include "game/chase_rules.h"

#include "test.h"

#include <cmath>
#include <cstring>

using namespace chaserules;

static Ship Boxed(float x, float y, float ahead, float hx, float hy, float hz)
{
    Ship s;
    s.mid = {x, y, ahead}, s.half[0] = {hx, 0, 0}, s.half[1] = {0, hy, 0}, s.half[2] = {0, 0, hz};
    return s;
}
static Ship Rested(const float* h, const View& v)
{
    const Stand s = Rest(Boxed(0, h[3], h[4], h[0], h[1], h[2]), v, kCrown);
    return Boxed(0, h[3] - s.up, h[4] + s.back, h[0], h[1], h[2]);
}
static In Flying(float drift, float speed)
{
    In in;
    Flight(in, Vec{speed * std::sin(drift / 57.29578f), 0, speed * std::cos(drift / 57.29578f)});
    return in;
}
static In Struck(Cause by, const Vec& way)
{
    In in = Flying(0, 80);
    in.blow[by - kValues] = way;
    return in;
}

void Test_chase()
{
    const View v;
    const float hulls[][5] = {{2.2f, 1.8f, 6.4f, -6, 25}, {10, 5, 11, -14, 63}, {20, 15, 60, 0, 4}, {150, 200, 620, 0, 4}};
    for (const auto& h : hulls)
    {
        // a fighter, a freighter, a transport and a 1 km hull, the last two with the camera inside: the rest
        const Ship rest = Rested(h, v);
        const float z = rest.mid.z, t = kClear * v.tan, b = (kCrown - 0.5f - kOver) * v.tan;
        CHECK(z >= h[4] && z > h[2]);                               // the camera is outside the hull
        CHECK(rest.mid.y + t * z + Reach(rest, t) <= 1e-2f * z);    // no part over the clear line
        CHECK(-(rest.mid.y + b * z) + Reach(rest, b) <= 1e-2f * z); // and none under the arch's

        // the swing passes: with no cause the ship's height and distance are the game's, and aside it never stands nearer the middle
        for (float swing : {-0.3f, -0.1f, 0.0f, 0.25f, 0.45f})
            for (float aside : {0.0f, 0.2f, 0.4f})
            {
                State st;
                const Ship now = Boxed(aside * z * v.tan, rest.mid.y + swing * z * v.tan, z, h[0], h[1], h[2]);
                const Vec m = Move(st, now, rest, v, Out(), 0, true);
                CHECK(std::fabs(m.y) < 1e-2f * z && std::fabs(m.z) < 1e-2f * z);
                const float x = (now.mid.x - m.x) / ((z - m.z) * v.tan), y = now.mid.y / (z * v.tan);
                CHECK(x >= aside - 1e-2f);
                // and its middle height at the crosshair leaves that clear
                const float rx = ReachRight(now) / (z * v.tan), ry = Reach(now, 0) / (z * v.tan);
                if (std::fabs(y) < 0.3f * ry)
                    CHECK(std::fabs(x) > 0.9f * rx);
            }

        // any speed held, and everything at once: never into the hull, its top never over the clear line's least, never past the ceiling aside
        for (float speed : {0.0f, 80.0f, 300.0f, 2500.0f})
            for (float way : {-1.0f, 0.0f, 1.0f})
            {
                State st;
                Out o = Life(st, Flying(0, speed), 0, true);
                o.near = std::exp(way * kPushFar * kPushMost), o.jerk = {0, -way * kJerkSide, way * kJerkAhead}, o.aside = 0.5f * way;
                const Vec m = Move(st, rest, rest, v, o, 0, true);
                const float at = z - m.z, high = (rest.mid.y - m.y + h[1]) / (at * v.tan), side = std::fabs(rest.mid.x - m.x) / (at * v.tan);
                CHECK(at > h[2] + 1 && high < 0 && side <= kAsideMost + 0.02f);
            }
    }

    // Hold: itself in the middle, never past an end, no jump
    CHECK(Hold(0.0f, -1, 1) == 0.0f && Hold(50.0f, -1, 1) <= 1.0f && Hold(-50.0f, -1, 1) >= -1.0f);
    for (float x = -2; x < 2; x += 0.01f)
        CHECK(Hold(x + 0.01f, -1, 1) >= Hold(x, -1, 1) && Hold(x + 0.01f, -1, 1) - Hold(x, -1, 1) <= 0.0101f);

    // the line: the faster the further back and the wider, with no step in it, past a trade lane's speed too; on the game's marks, on a mod's (cruise 600, lane
    // 5000; a lane at cruise's speed; a ship with no afterburner), and each mark the same look whatever its speed
    for (const Marks& m : {Marks(), Marks{16, 80, 200, 600, 5000}, Marks{16, 60, 0, 300, 2500}, Marks{16, 120, 200, 2500, 2500}})
    {
        for (float speed = 0; speed < 1.4f * m.lane; speed += 5)
        {
            const Point a = LineAt(StepsOf(speed, m)), b = LineAt(StepsOf(speed + 5, m));
            CHECK(b.far > a.far && b.wide > a.wide && b.far < 1.04f * a.far && b.wide < 1.01f * a.wide);
        }
        CHECK(StepsOf(0, m) == 0 && StepsOf(m.full, m) == 1 && std::fabs(StepsOf(m.cruise, m) - 3) < 1e-3f);
        CHECK(StepsOf(m.lane, m) > 2.99f && StepsOf(3 * m.lane, m) > StepsOf(m.lane, m) && StepsOf(1e6f, m) == kMostSteps);
    }
    // ... each mark's look clearly its own: the ship a tenth smaller at the least than at the one before
    for (int i = 2; i <= static_cast<int>(std::size(kLine)) - 1; ++i)
        CHECK(kLine[i].far * kLine[i].wide > 1.1f * kLine[i - 1].far * kLine[i - 1].wide);
    // backwards by its own engine the camera comes nearer; thrown round at speed with the engine off it does not
    {
        Marks m;
        m.reverse = 16;
        In back = Flying(180, 16), spun = Flying(180, 200);
        back.marks = spun.marks = m;
        CHECK(std::fabs(StepsFor(back) + 1) < 1e-3f && std::fabs(StepsFor(spun) - 2) < 1e-3f);
        State st, still;
        CHECK(Life(st, back, 0, true).near < 0.85f * Life(still, Flying(0, 0), 0, true).near);
    }

    // the causes: straight flight moves nothing but the slow drifts; a drift under the dead zone (a hard turn's 23 degrees) does nothing
    for (const In& in : {Flying(0, 80), Flying(23, 90), Flying(0, 0)})
    {
        State st;
        for (int i = 0; i < 600; ++i)
        {
            const Out o = Life(st, in, i ? 1 / 60.0f : 0, i == 0);
            CHECK(std::fabs(o.aside) < 0.02f && std::fabs(o.up) < 0.02f && std::fabs(o.roll) < 0.5f && o.viewMost == 0 && o.placeMost == 0 && Length(o.jerk) == 0);
            CHECK(o.near == 1 && (in.speed > 0 || (o.aside == 0 && o.roll == 0)));
        }
    }
    // no cause in which a gun can fire turns the view: the picture's middle is the shot's
    for (const Steady& c : kSteady)
        CHECK(c.shakes.view == 0 || c.in == kCruise || c.in == kLane || c.in == kGather || c.in == kTunnel || c.in == kRough);

    // a push ahead or back is the camera's own (OW 2636): it goes along the view's axis, whatever the ship is off it, and not up, down or aside with it (OW
    // 2393); the ship grows away from the crosshair or shrinks toward it. Held, the tether takes it back, late; over, the ship stands where it stood. No
    // cause of a change of speed has a height of its own. The same at any frame rate, the hull never out of the picture or over the crosshair
    for (const Steady& c : kSteady)
        CHECK(c.does.up == 0 || (c.in != kGain && c.in != kLoss && c.in != kUnderWay));
    for (int fps : {60, 180})
        for (float aside : {0.0f, 0.3f, -0.3f, -0.45f}) // (the last: where a hard turn holds it)
            for (Cause by : {kShot, kKnock, kBreak}) // (a dolly is no push: it keeps the ship as it stands)
                for (float way : {1.0f, -1.0f})
                {
                    const Ship rest = Rested(hulls[0], v);
                    Ship now = rest;
                    now.mid.x = aside * rest.mid.z * v.tan;
                    State st;
                    float went = 0, off = 0;
                    Vec first, last;
                    for (int i = 0; i <= 3 * fps; ++i)
                    {
                        const float dt = i ? 1.0f / fps : 0;
                        In in = i == fps ? Struck(by, {0, 0, way}) : Flying(0, 80);
                        in.value[kKilled] = 1; // (a push that is held all the while)
                        Out o = Life(st, in, dt, i == 0);
                        o.aside = o.up = o.place[0] = o.place[1] = 0; // (the drifts and the shake are not the push's)
                        const Vec m = Move(st, now, rest, v, o, dt, i == 0);
                        const float k = (now.mid.z - m.z) * v.tan * (1 + o.wide);
                        CHECK((now.mid.y - m.y + Reach(now, 0)) / k < 0 && (now.mid.y - m.y - Reach(now, 0)) / k > -0.5f && (std::fabs(now.mid.x - m.x) + ReachRight(now)) / k < v.half);
                        if (i == fps - 1)
                            first = m;
                        if (i >= fps && i < fps + fps / 4)
                            went = std::max(went, std::fabs(m.z - first.z)), off = std::max(off, std::hypot(m.x - first.x, m.y - first.y));
                        last = m;
                    }
                    // (a crash's whole throw at the picture's edge: there it may not go on)
                    CHECK(went > 1 && (off < 0.07f * went || (aside < -0.4f && by == kKnock && way < 0)) && std::hypot(last.x - first.x, last.y - first.y) < 0.03f * went);
                }
    {
        // one that lasts: at first the camera's, then the tether's, with nothing left of it free
        Free held;
        held.Step(0, kLevelNine, 0, true);
        CHECK(held.Step(0.5f, kLevelNine, 0, false) == 0.5f && held.Step(0.5f, kLevelNine, 0.05f, false) > 0.45f);
        for (int i = 0; i < 180; ++i)
            CHECK(held.Step(0.5f, kLevelNine, 1 / 60.0f, false) >= 0);
        // ... a kick against it is free as well, though the sum is still a push ahead (flown: a hit in a hard turn went along the line to the ship)
        CHECK(held.Step(0.5f, kLevelNine, 1 / 60.0f, false) < 1e-3f && std::fabs(held.Step(0.35f, kLevelNine, 0, false) + 0.15f) < 1e-3f);
        // ... an end of the picture is reached slowly and never passed; from past it nothing goes further
        CHECK(Grown(-0.2f, 1.2f, -0.5f, 0.5f) == -0.2f - 0.2f * (1.2f - 1) && Grown(-0.2f, 9, -0.5f, 0.5f) > -0.5f && Grown(0.6f, 2, -0.5f, 0.5f) == 0.6f && std::fabs(Grown(0.3f, 0.5f, -0.5f, 0.5f) - 0.15f) < 1e-6f);
    }
    // a hit from a side kicks the camera to the other in the picture, as far whatever way the ship lies in it and however it turns meanwhile
    for (float lies : {0.0f, 90.0f, 200.0f})
        for (float turns : {0.0f, 90.0f})
        {
            State st;
            float left = 0, up = 0, ahead = 0;
            for (int i = 0; i <= 90; ++i)
            {
                Ship at = Rested(hulls[0], v);
                const Ship rest = at;
                const float a = (lies + turns * i / 60) / 57.29578f;
                const Vec r = at.half[0], u = at.half[1];
                at.half[0] = {r.x * std::cos(a), r.x * std::sin(a), 0}, at.half[1] = {-u.y * std::sin(a), u.y * std::cos(a), 0};
                const float dt = i ? 1 / 60.0f : 0;
                const Out o = Life(st, i == 60 ? Struck(kShot, {-1, 0, 0}) : Flying(0, 80), dt, i == 0);
                Out calm = o;
                calm.jerk = Vec();
                State other = st;
                const Vec with = Move(st, at, rest, v, o, dt, i == 0), without = Move(other, at, rest, v, calm, dt, i == 0);
                left = std::max(left, without.x - with.x), up = std::max(up, std::fabs(with.y - without.y)), ahead = std::max(ahead, std::fabs(with.z - without.z));
            }
            CHECK(left > 0.7f && left < 1.3f && up < 1e-3f && ahead < 1e-3f);
        }
    // a speed let go: the camera runs up along its own axis, the ship swells downward, and comes home to the height the new speed's distance wants
    for (int fps : {60, 180})
    {
        const Ship rest = Rested(hulls[0], v);
        State st;
        Life(st, Flying(0, 300), 0, true);
        float at = 0, nearest = 0, when = 0, lowest = 0;
        const auto high = [&](const In& in, bool snap) {
            const Out o = Life(st, in, snap ? 0 : 1.0f / fps, snap);
            const Vec m = Move(st, rest, rest, v, o, snap ? 0 : 1.0f / fps, snap);
            at = rest.mid.z - m.z;
            return (rest.mid.y - m.y) / (at * v.tan * (1 + o.wide));
        };
        const float first = high(Flying(0, 300), true), from = at;
        State calm;
        const Out slow = Life(calm, Flying(0, 80), 0, true);
        const Vec there = Move(calm, rest, rest, v, slow, 0, true);
        const float home = (rest.mid.y - there.y) / ((rest.mid.z - there.z) * v.tan * (1 + slow.wide));
        for (int i = 1; i <= 4 * fps; ++i)
        {
            const float t = static_cast<float>(i) / fps;
            In in = Flying(0, 80 + 220 * std::exp(-t / 0.16f));
            in.change = -220 / 0.16f * std::exp(-t / 0.16f), in.eased = i == 1;
            const float y = high(in, false);
            lowest = std::min(lowest, y);
            if (from / at > nearest)
                nearest = from / at, when = t;
            if (i == 4 * fps)
                CHECK(nearest > 1.5f && when < 1 && lowest < first - 0.04f && lowest > -0.4f && std::fabs(y - home) < 0.01f);
        }
    }

    // the lean: a right turn takes the ship to the left and banks the picture right; it stays after the turn, a part of it, for as long as the ship flies
    // straight; a weave carries it a little, a turn the other way over, evenly; a change of the view centres it; calm, half; a jump draws it to the middle
    for (int fps : {30, 60, 180})
    {
        State st;
        const auto fly = [&](float turn, float s, float strength = 1, float pull = 0) {
            Out o;
            float before = 0, step = 0;
            for (int i = 0; i < s * fps; ++i)
            {
                In in = Flying(0, 80);
                in.value[kTurn] = turn, in.strength = strength, in.pull = pull;
                o = Life(st, in, 1.0f / fps, false);
                step = i ? std::max(step, std::fabs(o.aside - before)) : 0, before = o.aside;
            }
            CHECK(step < 2.0f / fps); // (never faster than two heights a second: no snap)
            return o;
        };
        Life(st, Flying(0, 80), 0, true);
        const Out turned = fly(85, 1.2f), after = fly(0, 20);
        CHECK(turned.aside < -0.2f && turned.roll > 2 && after.aside < -0.1f && after.aside > 0.8f * turned.aside && after.roll > 1);
        const Out over = fly(-85, 1.2f), stays = fly(0, 5);
        CHECK(over.aside > 0.2f && stays.aside > 0.1f && std::fabs(stays.aside + after.aside) < 0.04f);
        const Out calm = fly(0, 3, kCalm);
        CHECK(calm.aside < 0.65f * stays.aside);
        CHECK(std::fabs(fly(0, 4, 1, 1).aside) < 0.03f && std::fabs(st.leant) < 0.01f);
        fly(85, 1);
        Life(st, Flying(0, 80), 0, true);
        CHECK(std::fabs(fly(0, 1).aside) < 0.03f);
    }
    // the way into a jump: the ship keeps its size while the camera comes in and the view opens; held in the tunnel; home on the other side, the view first
    {
        CHECK(PullOf(-1, 80, true, -1) == 0 && PullOf(600, 80, true, -1) == 0 && PullOf(0, 80, false, -1) == 1 && PullOf(0, 80, true, 1) == 1);
        CHECK(std::fabs(PullOf(0, 80, true, -1) - PullOf(0, 80, true, 0)) < 1e-6f);
        for (float left = 480; left > 0; left -= 5)
            CHECK(PullOf(left - 5, 80, true, -1) > PullOf(left, 80, true, -1));
        State st;
        In in = Flying(0, 80);
        const Out was = Life(st, in, 0, true);
        Out o;
        for (int i = 0; i < 600; ++i)
            in.pull = std::min(i / 360.0f, 1.0f), in.speed = i > 420 ? -1.0f : 80.0f, o = Life(st, in, 1 / 60.0f, false);
        CHECK(o.far < 0.6f * was.far && 1 + o.wide > 1.7f * (1 + was.wide) && std::fabs(o.far * (1 + o.wide) / (was.far * (1 + was.wide)) - 1) < 0.06f);
        const Out held = o;
        for (int i = 0; i < 600; ++i)
            o = Life(st, in, 1 / 60.0f, false);
        CHECK(std::fabs(o.far - held.far) < 1e-3f && std::fabs(o.wide - held.wide) < 1e-3f);
        // the way out (OW 2422): begun in its first picture, faster and faster until the ship stops, with no halt there; past its place, and home
        in.speed = -1, in.value[kTunnel] = 1;
        for (int i = 0; i < 600; ++i)
            o = Life(st, in, 1 / 60.0f, false);
        const auto size = [](const Out& x) { return x.far * x.near * (1 + x.wide); };
        in.value[kTunnel] = 0, in.out = true;
        float last = size(o), way = 0, least = 99;
        for (int i = 1; i < 60; ++i) // (the 60th picture is the stop itself, kArrive's, below)
        {
            in.pull = 1 - HomeOf(i / 60.0f);
            const float now = size(Life(st, in, 1 / 60.0f, false)), step = std::log(last / now);
            CHECK(step > 0 && (i < 3 || step > way));
            last = now, way = step;
        }
        in = Flying(0, 0), in.out = true, in.blow[kArrive - kValues].z = 1;
        for (int i = 0; i < 240; ++i, in.blow[kArrive - kValues] = Vec())
        {
            const float now = size(Life(st, in, 1 / 60.0f, false));
            CHECK(i > 0 || (now < last && std::log(last / now) > 0.15f * way)); // (flown: a third of it at a gate)
            least = std::min(least, now), last = now;
        }
        CHECK(HomeOf(0) == 0 && std::fabs(HomeOf(1) - 1) < 1e-5f && least < 0.85f * last && std::fabs(last / (LineAt(0).far * LineAt(0).wide) - 1) < 0.03f);
    }
    // what lasts: everything at once under the sums' ceilings
    {
        In every = Flying(0, 100);
        for (const Steady& c : kSteady)
            if (c.in < kGiven)
                every.value[c.in] = c.at.full;
        for (const Blow& b : kBlow)
            every.blow[b.in - kValues] = {0, 0, 5 * (b.from + b.full)};
        State st;
        Life(st, every, 0, true);
        for (int i = 0; i < 60; ++i)
        {
            const Out o = Life(st, every, 1 / 60.0f, false);
            CHECK(std::fabs(o.view[0]) <= 1.001f * kViewMost && std::fabs(o.place[1]) <= 1.001f * kPlaceMost && std::fabs(o.jerk.z) < 2 * kJerkAhead && std::fabs(o.roll) <= kRollMost);
            CHECK(o.far * o.near * (1 + o.wide) <= 1.001f / kSmallest * std::exp(st.away.at) && std::isfinite(o.near) && o.near > std::exp(-kPushFar * kPushMost - kLeaveMost) * 0.9f);
        }
        // the calm setting: half the jerk and half the shake, the distance and the view the same
        State full, calm;
        In hit = Struck(kShot, {0, 0, 1}), soft = hit;
        hit.value[kCruise] = soft.value[kCruise] = 1, soft.strength = kCalm;
        Life(full, hit, 0, true), Life(calm, soft, 0, true);
        const Out a = Life(full, hit, 1 / 60.0f, false), b = Life(calm, soft, 1 / 60.0f, false);
        CHECK(std::fabs(b.jerk.z - kCalm * a.jerk.z) < 1e-4f && a.jerk.z > 0 && std::fabs(b.viewMost - kCalm * a.viewMost) < 1e-4f && a.viewMost > 0);
        CHECK(a.far == b.far && a.near == b.near && a.wide == b.wide);
        // ... and of what the full one adds to ordinary flight it has nothing (OW 2424): its line is the plain one
        State fast[2];
        In cruise = Flying(0, 300);
        const Out f = Life(fast[0], cruise, 0, true);
        cruise.strength = kCalm;
        const Out c = Life(fast[1], cruise, 0, true);
        CHECK(std::fabs(c.far - LineAt(3).far) < 1e-4f && std::fabs(1 + c.wide - LineAt(3).wide) < 1e-4f && f.wide > 1.1f * c.wide && f.far < c.far);
        CHECK(Lively(1) == 1 && Lively(kCalm) == 0);
    }

    // an afterburner: the ship runs away to twice as far within half a second, then the camera catches up with no swing past; at any frame rate. Cruise: as long as
    // it gains speed no picture shows the ship nearer than one before
    const auto eye = [](const Out& o) { return o.far * o.near * (1 + o.wide); }; // how much smaller the ship looks
    for (int fps : {30, 60, 180})
    {
        State st, run;
        Life(st, Flying(0, 80), 0, true), Life(run, Flying(0, 80), 0, true);
        float most = 0, when = 0, last = 0;
        for (int i = 1; i <= 2 * fps; ++i)
        {
            const float t = static_cast<float>(i) / fps;
            last = eye(Life(st, Flying(0, 200 - 120 * std::exp(-t / 0.17f)), 1.0f / fps, false));
            if (last > most)
                most = last, when = t;
        }
        CHECK(most > 2.1f * 1.15f && when > 0.2f && when < 0.6f && most > 1.4f * last && std::fabs(last - LineAt(2).far * LineAt(2).wide * LineAt(2, kLineLively).far * LineAt(2, kLineLively).wide) < 0.05f * last);
        float before = 0;
        for (int i = 1; i <= 3.6f * fps; ++i)
        {
            const float now = eye(Life(run, Flying(0, 80 + 60.0f * i / fps), 1.0f / fps, false));
            CHECK(now > 0.995f * before);
            before = now;
        }
        CHECK(before > 1.15f * LineAt(3).far * LineAt(3).wide);
    }
    // the way out of a trade lane, 2500 to nothing in a second: the ship grows evenly, at most a twentieth a picture, and never past where it ends; the same
    // with the throttle open, which takes the ship to its full speed again at once
    for (float then : {0.0f, 80.0f})
    {
        State st;
        In in = Flying(0, 2500);
        in.value[kLane] = kLaneSteps;
        Life(st, in, 0, true);
        float before = 0, least = 99;
        for (int i = 1; i <= 240; ++i)
        {
            const float v = 2500 * std::max(1 - i / 60.0f, 0.0f);
            In now = Flying(0, v > 0 ? v : then * (1 - std::exp((60 - i) / 10.0f)));
            now.value[kLane] = v > 0 ? StepsOf(v, now.marks) : 0, now.out = i <= 61;
            const float size = eye(Life(st, now, 1 / 60.0f, false));
            CHECK(i == 1 || (size < 1.001f * before && size > 0.95f * before));
            before = size, least = std::min(least, size);
        }
        CHECK(least > 0.97f * before);
        // ... and with the throw of its last ring: forward at once, past where it comes to rest, and back; a ride cut short harder still, but a moment later
        // (OW 2423). The ring that passes in the same moment, whose push is back, does not eat it (it did, OW 2400)
        float nearest[2];
        for (int k = 0; k < 2; ++k)
        {
            const int shown = k == 0 ? 8 : 8 + static_cast<int>(60 * (kCutWaits + kCutOver));
            State at;
            Life(at, in, 0, true);
            float small_ = 99, size = 0, eighth = 0;
            for (int i = 1; i <= 240; ++i)
            {
                In now = Flying(0, 0);
                now.out = i <= 61;
                if (i == 1)
                    now.blow[kLeave - kValues] = {0, 0, k == 1 ? kCutShort : 1.0f}, now.blow[kRing - kValues].z = k == 0 ? 1.0f : 0.0f;
                size = eye(Life(at, now, 1 / 60.0f, false)), small_ = std::min(small_, size);
                if (i == shown)
                    eighth = size;
            }
            // (the last ring's own throw is gentler since OW 2423 and 2442, film approved OW 2450: it no longer passes its place; a ride cut short does)
            CHECK(eighth < 0.8f * eye(Life(at, in, 0, true)) && (k == 0 || small_ < 0.97f * size) && small_ > 0.25f * size);
            if (k == 0)
            {
                State none; // (the same end with no throw: the ring's is felt)
                Life(none, in, 0, true);
                float bare = 0;
                for (int i = 1; i <= shown; ++i)
                {
                    In now = Flying(0, 0);
                    now.out = true;
                    bare = eye(Life(none, now, 1 / 60.0f, false));
                }
                CHECK(eighth < 0.9f * bare);
            }
            nearest[k] = small_;
        }
        CHECK(nearest[1] < nearest[0]);
        // a tunnel (OW 2442): thrown back a little going in; then the camera falls back by as much every second, the view as wide, over the tunnel's own
        // time, whatever it is; held from the flash on (its far side), and when it ends, until the arrival lets go
        for (float time : {5.0f, 2.0f})
        {
            State in_;
            In jump = Flying(0, 0);
            jump.pull = 1, jump.speed = -1, jump.value[kTunnel] = 1, jump.fall = 0;
            const Out at = Life(in_, jump, 0, true);
            float far_[12], thrown = 0;
            const int n = static_cast<int>(time);
            for (int i = 0; i < (2 * n + 1) * 60; ++i)
            {
                jump.value[kTunnel] = i < 2 * n * 60, jump.fall = std::min(i / (60 * time), 1.0f), jump.blow[kFling - kValues].z = i == 0 ? 1.0f : 0.0f;
                const Out o = Life(in_, jump, 1 / 60.0f, false);
                if (i < 30)
                    thrown = std::max(thrown, o.near / at.near);
                if (i % 60 == 59)
                    far_[i / 60] = o.far;
            }
            CHECK(thrown > 1.15f && thrown < 1.6f);
            for (int s = 2; s < n; ++s)
                CHECK(std::fabs((far_[s] - far_[s - 1]) / (far_[1] - far_[0]) - 1) < 0.1f);
            CHECK(far_[n] > 4 * at.far &&std::fabs(far_[2 * n - 1] / far_[n + 1] - 1) < 1e-3f && std::fabs(far_[2 * n] / far_[2 * n - 1] - 1) < 1e-3f);
        }
    }
    // the cruise engine fires: the charge lets go over a part of its own time (OW 2443), so a longer charge lets go more slowly; none read: the row's clock
    {
        float at[3] = {};
        const float times[3] = {5, 10, 0};
        for (int k = 0; k < 3; ++k)
        {
            State st;
            In in = Flying(0, 80);
            in.value[kCharge] = 1, in.chargeTime = times[k];
            Life(st, in, 0, true);
            in.value[kCharge] = 0;
            for (int i = 0; i < 12; ++i)
            {
                const Out o = Life(st, in, 1 / 60.0f, false);
                at[k] = o.far * o.near;
            }
        }
        CHECK(at[1] < at[0] && at[0] < at[2]);
    }
    // cruise let go by the player: the same brake, smaller and slower than one a disruption forces
    {
        float most[2] = {}, when[2] = {};
        for (int eased : {0, 1})
        {
            State st;
            Life(st, Flying(0, 300), 0, true);
            for (int i = 1; i <= 120; ++i)
            {
                const float t = i / 60.0f;
                In in = Flying(0, 80 + 220 * std::exp(-t / 0.16f));
                in.change = -220 / 0.16f * std::exp(-t / 0.16f), in.eased = eased && i == 1;
                const float close = -std::log(Life(st, in, 1 / 60.0f, false).near);
                if (close > most[eased])
                    most[eased] = close, when[eased] = t;
            }
        }
        CHECK(most[1] > 0.3f * most[0] && most[1] < 0.75f * most[0] && when[1] > 1.4f * when[0]);
    }

    // a change of speed: the brakes on, the camera has most of its way within .2 s and the view before it, at any frame rate; then it lets go
    for (int fps : {30, 60, 180})
    {
        State st;
        In in = Flying(0, 200);
        Life(st, in, 0, true);
        in.change = -1000;
        float far = 1, wide = 0, least = 1;
        const float open = LineAt(StepsOf(200, in.marks)).wide * LineAt(StepsOf(200, in.marks), kLineLively).wide; // (the full setting's line too, OW 2424)
        for (int i = 1; i <= fps / 2; ++i)
        {
            const Out o = Life(st, in, 1.0f / fps, false);
            if (i == fps / 10)
                far = std::log(o.near), wide = std::log((1 + o.wide) / open);
            least = std::min(least, o.near);
        }
        CHECK(least < 0.75f && far < 0.5f * std::log(least) && wide < 0.8f * kPushWide / kPushFar * std::log(least));
        in.change = 0;
        Out o;
        for (int i = 0; i < fps; ++i)
            o = Life(st, in, 1.0f / fps, false);
        CHECK(o.near > 0.95f && o.near <= 1.0f);
    }

    // the shake: inside its range, the same by time at any frame rate, 15 to 30 changes of side a second, and no beat: two stretches of it are not alike
    float alike = 0, size = 0;
    int turns = 0;
    for (int i = 0; i < 6000; ++i)
    {
        const float a = Noise(i / 60.0, 7), b = Noise((i + 1) / 60.0, 7), c = Noise(i / 60.0 + 2.5, 7);
        CHECK(std::fabs(a) <= 1);
        turns += a * b < 0, alike += a * c, size += a * a;
    }
    CHECK(size > 600 && std::fabs(alike) < 0.3f * size && turns > 1500 && turns < 3000);

    const auto row = [](const char* name) { return *std::find_if(std::begin(kBlow), std::end(kBlow), [&](const Blow& b) { return std::strcmp(b.name, name) == 0; }); };
    const Blow shot = row("shot"), knocks = row("knock");
    // a hit: the camera goes the way it pushes, whatever the side, at its most within .05 s, over in a quarter second, the same at any frame rate
    for (int fps : {60, 180})
        for (const Vec& way : {Vec{0, 0, 1}, Vec{0, 0, -1}, Vec{1, 0, 0}, Vec{-1, 0, 0}, Vec{0, 1, 0}, Vec{0, -1, 0}})
        {
            State st;
            Life(st, Flying(0, 80), 0, true);
            float most = 0, when = 0, after = 0;
            for (int i = 1; i <= fps / 2; ++i)
            {
                const Out o = Life(st, i == 1 ? Struck(kShot, way) : Flying(0, 80), 1.0f / fps, false);
                const float along = o.jerk.x * way.x + o.jerk.y * way.y + o.jerk.z * way.z, t = static_cast<float>(i) / fps;
                if (along > most)
                    most = along, when = t;
                after = t > 0.25f ? std::max(after, std::max(std::fabs(along), o.placeMost)) : after;
            }
            const float full = way.z != 0 ? shot.ahead : shot.side;
            CHECK(most > 0.75f * full && most <= 1.01f * full && when <= 0.051f && after < 0.2f * full);
        }
    // ten hits a second from one side, or thirty: kicks, each back home before the next; one from the other side comes through whole
    for (int gap : {6, 2})
    {
        State st;
        Life(st, Flying(0, 80), 0, true);
        float sum = 0, most = 0, least = 0, other = 0;
        for (int i = 0; i < 360; ++i)
        {
            const Out o = Life(st, i % gap == 0 ? Struck(kShot, {0, 0, 1}) : Flying(0, 80), 1 / 60.0f, false);
            if (i >= 120)
                sum += o.jerk.z, most = std::max(most, o.jerk.z), least = std::min(least, o.jerk.z);
        }
        const float full = shot.ahead;
        // (the mean of ten kicks a second one way: .49 of a kick worked out with these springs; .55 is the line)
        CHECK(most > 0.8f * full && most < 1.1f * full && least < 0.05f * full && sum / 240 < 0.55f * full);
        for (int i = 0; i < 6; ++i)
            other = std::min(other, Life(st, i == 0 ? Struck(kShot, {0, 0, -1}) : Flying(0, 80), 1 / 60.0f, false).jerk.z);
        CHECK(other < -0.5f * full);
    }
    // a collision that throws the ship back: the camera runs up on it, two thirds of the way within .14 s, and is home again in little over a second; half as hard,
    // half as far; the same in one frame or spread over three, and at any frame rate; never past its ceiling; less on a bigger ship
    const auto knock = [](float much, int frames, int fps, float size = 1, float* third = nullptr) {
        State st;
        Life(st, Flying(0, 80), 0, true);
        float path[400], most = 0;
        const int n = 3 * fps / 2;
        for (int i = 0; i < n; ++i)
        {
            In in = i < frames ? Struck(kKnock, {0, 0, -much / frames}) : Flying(0, 80);
            in.size = size;
            most = std::max(most, path[i] = -std::log(Life(st, in, 1.0f / fps, false).near));
        }
        if (third)
        {
            *third = 0;
            while (path[static_cast<int>(*third * fps)] < 0.667f * most)
                *third += 1.0f / fps;
            CHECK(path[n - 1] < 0.12f * most);
        }
        return most;
    };
    float third = 0;
    const float hard = knock(1, 1, 180, 1, &third);
    CHECK(third < 0.14f && hard > 0.25f * -knocks.lunge / knocks.full && std::fabs(knock(0.5f, 1, 180) - hard / 2) < 2e-3f);
    CHECK(std::fabs(knock(1, 3, 180) - hard) < 0.1f * hard && std::fabs(knock(1, 1, 60) - hard) < 0.1f * hard && std::fabs(knock(1, 1, 180, 0.5f) - hard / 2) < 2e-3f);
    CHECK(knock(50, 1, 180) <= 1.01f * kLungeMost);
    // how hard a hit is felt: the more it took the more, between its ends; a light fighter whole, a freighter little less, a transport half, a battleship next to nothing
    CHECK(SeverityOf(0) == kSeverityLeast && SeverityOf(kTypical) == 1 && SeverityOf(1) == kSeverityMost && SeverityOf(0.05f) > SeverityOf(0.03f));
    CHECK(SizeOf(2.2f, 1.8f, 6.4f) == 1 &&SizeOf(10, 5, 11) > 0.85f && SizeOf(10, 5, 11) < 0.95f && SizeOf(20, 15, 60) < 0.5f && SizeOf(150, 200, 620) < 0.2f && std::fabs(SizeOf(9e9f, 1, 1) - kSizeLeast) < 1e-6f);

    // a jump's tunnel (its rim 50 to 100 m by the game's data, its back right behind the ship at first and 178 m after a second): thrown into it, at any
    // frame rate, no ship's camera sees past the open back, and none stands outside the wall
    for (const auto& h : hulls)
        for (float radius : {50.0f, 100.0f})
            for (int fps : {30, 180})
            {
                if (h[2] > 100) // (the 1 km hull: wider than the tunnel itself)
                    continue;
                const Ship rest = Rested(h, v);
                State st;
                View w = v;
                In in;
                in.value[kTunnel] = in.value[kRough] = in.pull = 1;
                for (int i = 0; i <= 5 * fps; ++i)
                {
                    const float t = static_cast<float>(i) / fps;
                    w.rim = {true, radius, std::min(0.003f * t + 0.0077f * t * t, 0.01f) * 17778};
                    in.blow[kFling - kValues] = {0, 0, i == 0 ? 1.0f : 0.0f};
                    const Out o = Life(st, in, 1.0f / fps, i == 0);
                    const Vec m = Move(st, rest, rest, w, o, 1.0f / fps, i == 0);
                    const float z = rest.mid.z - m.z, off = st.off * w.tan, wide = RimWide(w, off, z, o.wide);
                    // (a ship that fills the tunnel: as near as it may and as narrow as it may, no more to be had)
                    if (z > 1.02f * RimFar(w, off, -kTightMost))
                        continue;
                    CHECK(off * z + (z - w.rim.behind) * Corner(w, wide) <= 1.001f * radius);
                    CHECK(off * z <= 1.001f * radius);
                }
            }
    // a tunnel that could not be read: no further than the rest
    {
        State st;
        View w = v;
        w.rim.on = true;
        Out far;
        far.far = 2;
        const Ship now = Boxed(0, -6, 25, 5, 2, 6);
        CHECK(Move(st, now, now, w, far, 0, true).z >= -1e-3f && RimWide(w, 0, 25, 0.5f) == 0);
    }

    // a spin with the engine off: the side the drift began on is kept all the way round, so the ship does not cross the picture
    State spin;
    for (float turn = 0; turn <= 330; turn += 2)
        CHECK(Life(spin, Flying(-turn, 200), 1 / 45.0f, false).aside <= 0.02f); // (the slow drifts' part)

    // the swing changes sides at the crosshair's own height in half a second: the ship goes round under it, at any frame rate
    for (int fps : {60, 180})
    {
        State st;
        int on = 0;
        const Ship rest = Boxed(0, -5, 25, 5, 1.8f, 5);
        for (int i = 0; i <= fps; ++i)
        {
            const float part = std::clamp(2.0f * i / fps - 0.5f, 0.0f, 1.0f), z = 25;
            const Ship now = Boxed((0.35f - 0.7f * part) * z * v.tan, 0, z, 5, 1.8f, 5);
            const Vec m = Move(st, now, rest, v, Out(), 1.0f / fps, i == 0);
            const float x = (now.mid.x - m.x) / 5, y = (now.mid.y - m.y) / 1.8f; // (in the ship's own half sizes)
            on += x * x + y * y < 1;
        }
        CHECK(on <= fps / 20);
    }

    // the game's swing, its solver's own rule (0x519D80 to 0x519E0A), toward a side 0.35 rad off for half a second: paced, the same at any
    // frame rate and the game's at the pace itself; unpaced it is not
    const auto swing = [](int fps, float pace) {
        const Pace own = {0.04f, 0.05f};
        const float dt = 1.0f / fps;
        const Pace p = pace > 0 ? PaceOf(own, dt, pace) : own;
        float left = 0.35f, rate = 0;
        for (int i = 0; i < fps / 2; ++i)
        {
            rate = std::min({left / dt, rate + p.grow, p.most * left / dt});
            left -= rate * dt;
        }
        return left;
    };
    const float at60 = swing(60, 0);
    CHECK(std::fabs(swing(60, 60) - at60) < 1e-4f && swing(240, 0) < 0.5f * at60 && swing(60, kSwingPace) < 0.8f * at60);
    for (int fps : {30, 90, 144, 240})
        CHECK(std::fabs(swing(fps, 60) - at60) < 0.02f);

    // in between: none of ours = the game's own numbers, all of it = the timed ones
    const Pace own = {0.04f, 0.05f}, none = PaceOf(own, 1 / 240.0f, 60, 0), half = PaceOf(own, 1 / 240.0f, 60, 0.5f), all = PaceOf(own, 1 / 240.0f, 60);
    CHECK(std::fabs(none.most - own.most) < 1e-6f && none.grow == own.grow && half.most < none.most && half.most > all.most);

    // the speed's change: a steady 60 m/s a second reads so at any frame rate, and the last digit of the speed stays small at 1000
    for (int fps : {60, 180, 1000})
    {
        float push = 0, speed = 200, most = 0;
        for (int i = 0; i < fps / 2; ++i)
        {
            const float next = speed + 60.0f / fps;
            push = PushOf(push, next - speed, 1.0f / fps), speed = next;
        }
        CHECK(std::fabs(push - 60) < 1);
        for (int i = 0; i < fps; ++i) // (a speed that jitters by .02 m/s from frame to frame)
            push = PushOf(push, i % 2 ? 0.02f : -0.02f, 1.0f / fps), most = i > fps / 2 ? std::max(most, std::fabs(push)) : 0;
        CHECK(most < 2);
    }
    CHECK(std::isfinite(PushOf(0, 1, 0)));

    // another mod: one frame, or nine at 60, switch nothing off; a sixth of a second in a row does, at 300 frames a second too; five quiet
    // seconds bring FLvibed back
    Watch w, quick;
    for (int i = 0; i < 40; ++i)
        CHECK(!w.Step(i % 10 != 9, 1 / 60.0f) && !w.aside && !quick.Step(true, 1 / 300.0f));
    for (int i = 0; i < 9; ++i)
        CHECK(!w.Step(true, 1 / 60.0f));
    CHECK(w.Step(true, 1 / 60.0f) && w.aside && !w.Step(false, kQuiet / 2) && !w.Step(true, 1) && !w.Step(false, kQuiet - 1) && w.aside);
    CHECK(w.Step(false, 1.5f) && !w.aside);

    // a setting switched in flight comes in over kSwitch, at once with a cut
    Share in;
    CHECK(in.Step(true, kSwitch / 2, false) == 0.5f && in.Step(true, kSwitch, false) == 1 && in.Step(false, 0, true) == 0);

    // the same path at 30, 60 and 144 frames a second, springing or not
    for (float damp : {0.6f, 1.0f})
    {
        float at[3];
        int n = 0;
        for (int fps : {30, 60, 144})
        {
            Spring s;
            for (int i = 0; i < fps / 2; ++i)
                s.Step(1, 0.4f, damp, 1.0f / fps);
            at[n++] = s.at;
        }
        CHECK(std::fabs(at[0] - at[1]) < 1e-4f && std::fabs(at[1] - at[2]) < 1e-4f && at[0] > 0.8f);
    }
}
