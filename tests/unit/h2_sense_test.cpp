// modules\hud\src\h2\h2_sense.h: the sensor-range cue's rule (decided 9 Dec: the bare list row and the bracket). An object joining the
// game's "near" for its kind on the beat is one event; nothing in the arrival's silence, in a lane, or out of calm; once per
// object; one group one cue (its count), the rest "+n"; a higher class replaces, a lower merges and renews once to the cap;
// an Unknown solar or an unread scanner never tells; the facts and B's list row (calm: the list hidden, its one row the cue).
#include "../../modules/hud/src/h2/h2_sense.h"
#include "../../modules/hud/src/h2/h2_elements.h" // (kElList: the calm layer's CalmHides)

#include "test.h"

#include <string>

void Test_h2_sense()
{
    using namespace h2;
    const SenseRule k;
    auto ship = [](uint32_t id, float range, int att = kNeutral, uint32_t group = 0) {
        SenseObj o;
        o.id = id, o.kind = kSenseShip, o.attitude = att, o.name = L"Ship " + std::to_wstring(id), o.range = range, o.group = group;
        return o;
    };
    auto flying = [](double t) {
        SenseIn in;
        in.t = t, in.flying = true, in.scan = 2500;
        return in;
    };
    // ---- the arrival's silence: what is near at the start is known, never told
    {
        SenseCarry c;
        SenseIn in = flying(0);
        in.objs = {ship(1, 1000)};
        SenseStep(in, k, c);
        in.t = 1.6;
        SenseStep(in, k, c);
        in.t = 3.2;
        SenseStep(in, k, c);
        in.t = 5;
        SenseStep(in, k, c);
        CHECK(!c.cue.on);
        CHECK(c.cues == 0);
        // ... a ship crossing in after it: one cue, held its hold, then gone
        in.objs = {ship(1, 1000), ship(2, 3000)};
        in.t = 6.6;
        SenseStep(in, k, c);
        CHECK(!c.cue.on); // (3000 m: outside the scanner)
        in.objs[1].range = 2400;
        in.t = 8.2;
        SenseStep(in, k, c);
        CHECK(c.cue.on && c.cue.subject.id == 2 && c.cue.count == 1 && c.cue.more == 0);
        Sense s;
        SenseFacts(c, 9.2, s);
        CHECK(s.id.Has() && s.id.v == 2 && s.range.Has() && s.age.Has() && s.age.v > 0.9f && s.age.v < 1.1f);
        in.t = 8.2 + k.hold + 0.01;
        SenseStep(in, k, c);
        CHECK(!c.cue.on);
        SenseFacts(c, in.t, s);
        CHECK(s.id.IsNone());
        // once per object: out and back in, not told again
        in.objs[1].range = 2600, in.t = 20;
        SenseStep(in, k, c);
        in.objs[1].range = 2400, in.t = 22;
        SenseStep(in, k, c);
        CHECK(!c.cue.on && c.cues == 1);
    }
    // ---- a group: one cue with its count; another faction "+n"; a hostile replaces; a neutral merges (renewed once, capped)
    {
        SenseCarry c;
        SenseIn in = flying(0);
        SenseStep(in, k, c);
        in.t = 4;
        SenseStep(in, k, c); // (the silence over, nothing near)
        in.objs = {ship(10, 2400, kNeutral, 7), ship(11, 2450, kNeutral, 7), ship(12, 2300, kNeutral, 7), ship(13, 2200, kNeutral, 9)};
        in.t = 6;
        SenseStep(in, k, c);
        CHECK(c.cue.on && c.cue.count == 3 && c.cue.more == 1);
        in.objs.push_back(ship(14, 2000, kNeutral, 5));
        in.t = 7.6;
        SenseStep(in, k, c);
        CHECK(c.cue.on && c.cue.more == 2 && c.merges == 1);
        CHECK(c.cue.end <= c.cue.t0 + k.cap + 1e-6);
        {
            // (a merge renews the end, never the rise: the bracket stays whole - a renewed age blinked it out, 9 Dec)
            Sense s;
            SenseFacts(c, 7.6, s);
            const SenseLook look;
            CHECK(s.age.Has() && s.age.v > 1.5f && SenseLight(s.age.v, s.left.v, look.rise, look.out) == 1);
        }
        in.objs.push_back(ship(15, 2100, kHostile, 3));
        in.t = 9.2;
        SenseStep(in, k, c);
        CHECK(c.cue.on && c.cue.subject.id == 15 && c.cue.cls == kSClsHostile && c.cues == 2);
    }
    // ---- not calm: no cue, the one showing ends, what came is known; a lane: nothing, then the silence
    {
        SenseCarry c;
        SenseIn in = flying(0);
        SenseStep(in, k, c);
        in.t = 4;
        SenseStep(in, k, c);
        in.objs = {ship(1, 2000)};
        in.t = 6;
        SenseStep(in, k, c);
        CHECK(c.cue.on);
        in.situation = kSitDanger, in.t = 6.1;
        SenseStep(in, k, c);
        CHECK(!c.cue.on);
        in.objs.push_back(ship(2, 2000));
        in.t = 7.6;
        SenseStep(in, k, c);
        in.situation = kSitCalm, in.t = 9.2;
        SenseStep(in, k, c);
        CHECK(!c.cue.on && c.swallowed >= 1); // (ship 2 arrived in danger: known)
        in.travel = true, in.t = 10;
        in.objs.push_back(ship(3, 2000));
        SenseStep(in, k, c);
        CHECK(!c.cue.on && c.silentUntil > 12.9);
    }
    // ---- fails closed: no scanner read, no name, an Unknown solar; a solar at 14 km, cut to the scanner in interference
    {
        SenseCarry c;
        SenseIn in = flying(0);
        in.scan = 0;
        SenseStep(in, k, c);
        in.t = 4;
        SenseStep(in, k, c);
        in.objs = {ship(1, 100)};
        in.t = 6;
        SenseStep(in, k, c);
        CHECK(!c.cue.on);
        SenseObj st;
        st.id = 50, st.kind = kSenseSolar, st.name = L"Unknown Station", st.unknown = true, st.range = 9000, st.attitude = kFriendly;
        in.scan = 2500, in.objs = {st};
        in.t = 7.6;
        SenseStep(in, k, c);
        CHECK(!c.cue.on);
        in.objs[0].unknown = false, in.objs[0].name = L"Fort Bush", in.t = 9.2;
        SenseStep(in, k, c);
        CHECK(c.cue.on && c.cue.subject.id == 50 && c.cue.cls == kSClsMet); // (met: its Unknown lifted near)
        SenseObj far = st;
        far.id = 51, far.unknown = false, far.name = L"Planet", far.range = 1500;
        CHECK(SenseNear(far, 2500, k));
        CHECK(!SenseNear(far, 1250, k)); // (0.5 interference: the scanner's 1250 m cuts the solars too)
        far.range = 14500;
        CHECK(!SenseNear(far, 2500, k));
    }
    // ---- a living cue's row for the list, in calm alone; the contacts stay whole; what the list can show a row for
    {
        Model m;
        m.given.situation = kSitCalm;
        Contact other;
        other.id.Set(99);
        m.contacts = {other};
        m.sense.id.Set(5), m.sense.name.Set(L"Liberty Navy"), m.sense.count.Set(3), m.sense.more.Set(0), m.sense.range.Set(2400);
        m.sense.age.Set(0.5f), m.sense.left.Set(3);
        Contact row;
        CHECK(CueLives(m) && CueRow(m, row) && row.id.v == 5 && row.name.v == L"Liberty Navy \x00D7" L"3" && row.range.v == 2400);
        CHECK(!row.firing.IsUnknown() && !row.firing.v && !row.hitting.IsUnknown() && !row.hitting.v); // (it never tells who fires or hits: the threat sphere does)
        CHECK(m.contacts.size() == 1 && m.contacts[0].id.v == 99);
        CHECK(ListRowOf(m, 99, row) == &m.contacts[0] && ListRowOf(m, 5, row) == &row && !ListRowOf(m, 7, row));
        m.sense.left.Set(0); // (the cue's life over: the row gone with it)
        CHECK(!CueLives(m) && !CueRow(m, row) && !ListRowOf(m, 5, row));
        m.sense.left.Set(3), m.given.situation = kSitDanger;
        CHECK(!CueLives(m) && !CueRow(m, row));
    }
    // ---- the calm reveal (OWNER_WORDS:1902, 1907): the pointer over an outline only in calm, with the keyboard and mouse,
    // mouse flight read and off; every other case fails closed (nothing revealed)
    {
        Model m;
        m.given.situation = kSitCalm, m.given.W = 1920, m.given.H = 1080;
        m.input.device.Set(kDeviceKeys), m.input.mouseFlightOn.Set(false);
        m.aim.x.Set(0.1f), m.aim.y.Set(0.9f); // (192, 972 px)
        float x = 0, y = 0;
        CHECK(CalmPointer(m, x, y) && x > 191 && x < 193 && y > 971 && y < 973);
        CHECK(CalmOver(m, false, 0, 0, 0, 18, 600, 478, 1062) && !CalmOver(m, false, 0, 0, 0, 1500, 800, 1900, 1060));
        CHECK(CalmOver(m, true, 200, 980, 20, 0, 0, 0, 0) && !CalmOver(m, true, 960, 1080, 100, 0, 0, 0, 0));
        Model k2 = m;
        k2.input.mouseFlightOn.Set(true); // (mouse flight on: the mouse steers)
        CHECK(!CalmPointer(k2, x, y) && !CalmOver(k2, false, 0, 0, 0, 18, 600, 478, 1062));
        CHECK(CalmReveals(m) && CalmReveals(k2)); // (steering or not, the list's place is kept: nothing moves)
        k2 = m, k2.input.mouseFlightOn = Fact<bool>(); // (unread)
        CHECK(!CalmPointer(k2, x, y));
        k2 = m, k2.input.device.Set(kDevicePad); // (the pad: never)
        CHECK(!CalmPointer(k2, x, y) && !CalmReveals(k2));
        k2 = m, k2.input.device = Fact<int>(); // (no device read)
        CHECK(!CalmPointer(k2, x, y));
        k2 = m, k2.aim.x = Fact<float>(); // (no pointer read)
        CHECK(!CalmPointer(k2, x, y));
        k2 = m, k2.given.situation = kSitDanger; // (not calm: nothing hidden, nothing to reveal)
        CHECK(!CalmPointer(k2, x, y) && !CalmReveals(k2) && !CalmHides(k2, kElList));
        CHECK(CalmHides(m, kElList) && !CalmHides(m, kElArch)); // (the list hidden whole in calm, a cue living or not)
    }
    // ---- the bracket's light: its rise, whole, its fade over the cue's last `out` s (ending with the row)
    CHECK(SenseLight(0.1f, 3, 0.2f, 0.5f) > 0.49f && SenseLight(0.1f, 3, 0.2f, 0.5f) < 0.51f);
    CHECK(SenseLight(2, 3, 0.2f, 0.5f) == 1);
    CHECK(SenseLight(4, 0.25f, 0.2f, 0.5f) > 0.49f && SenseLight(4, 0.25f, 0.2f, 0.5f) < 0.51f);
    CHECK(SenseLight(4, 0, 0.2f, 0.5f) == 0 && SenseLight(-1, 3, 0.2f, 0.5f) == 0);
}
