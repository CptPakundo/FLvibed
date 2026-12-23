// modules\hud\src\h2\h2_model.h, h2_text.h (pure; HUD2CORE B1): the new HUD 2 model and its text. A fact the text does
// not name is unknown and listed; "none" is read as none; the writer's text reads back to the same text; the reader fails
// closed on every malformed line (no '=', a path no field has, a path twice, a value of another kind, a list with a hole,
// a bad quote) and leaves a fresh model; the walk visits every fact once; Check refuses a given out of range; the shared
// arrival carry numbers new ids in order and forgets old ones.
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_travel.h"

#include "test.h"

#include <set>
#include <string>
#include <vector>

namespace
{
const char* kText = "# a comment\n"
                    "given.scene = 1\n"
                    "given.w = 1920\n"
                    "given.h = 1080\n"
                    "own.hull = 0.9\n"
                    "own.shield = none\n"
                    "own.speed_unit = \"m/s\"\n"
                    "target.id = 4\n"
                    "target.name = \"Dustin \\\"D\\\" Leinenbach\"\n"
                    "contacts[1].name = \"KRESS\"\n"
                    "contacts[0].name = \"HALE\"\n"
                    "contacts[1].firing = true\n"
                    "weapons.guns[0].group = none\n"
                    "input.slots[3].glyph = 15\n"
                    "situation.hits[1].share = 0.25\n";

bool Refuses(const std::string& text, const char* needle)
{
    h2::Model m;
    std::string err;
    const bool ok = h2text::Read(text, m, err);
    return !ok && err.find(needle) != std::string::npos && h2text::Write(m) == h2text::Write(h2::Model());
}
} // namespace

void Test_h2_model()
{
    h2::Model m;
    std::string err;
    std::vector<std::string> missing;
    CHECK(h2text::Read(kText, m, err, &missing));
    CHECK(err.empty());
    CHECK(m.given.scene == h2::kSceneFlight && m.given.W == 1920 && m.given.H == 1080);
    CHECK(m.own.hull.Has() && m.own.hull.v == 0.9f);
    CHECK(m.own.shield.IsNone());
    CHECK(m.own.speed.IsUnknown());
    CHECK(m.own.speedUnit.Has() && m.own.speedUnit.v == L"m/s");
    CHECK(m.target.id.Has() && m.target.id.v == 4u);
    CHECK(m.target.name.Has() && m.target.name.v == L"Dustin \"D\" Leinenbach");
    CHECK(m.contacts.size() == 2 && m.contacts[0].name.v == L"HALE" && m.contacts[1].name.v == L"KRESS");
    CHECK(m.contacts[1].firing.Has() && m.contacts[1].firing.v && m.contacts[0].firing.IsUnknown());
    CHECK(m.weapons.guns.size() == 1 && m.weapons.guns[0].group.IsNone());
    CHECK(m.input.slots[3].glyph.Has() && m.input.slots[3].glyph.v == 15);
    CHECK(m.situation.hits[1].share.Has() && m.situation.hits[0].share.IsUnknown());
    // the unknown facts listed (a fact of a list element too)
    bool speed = false, c0firing = false;
    for (const std::string& s : missing)
        speed = speed || s == "own.speed", c0firing = c0firing || s == "contacts[0].firing";
    CHECK(speed && c0firing);
    // the writer's text reads back to the same text (floats bit for bit)
    const std::string once = h2text::Write(m);
    h2::Model back;
    CHECK(h2text::Read(once, back, err));
    CHECK(h2text::Write(back) == once);
    // the walk: every fact once, under a name of its own, the known ones as known (how many facts there are is not said here: each
    // struct's members are pinned beside its list, h2_model.h and h2_edges_model.h)
    int known = 0, twice = 0;
    std::set<std::string> names;
    h2text::Walk(m, [&](const std::string& name, h2::Known& k) { known += k != h2::Known::Unknown, twice += !names.insert(name).second; });
    CHECK(known == 11 && twice == 0);
    for (const char* name : {"own.hull", "contacts[1].firing", "input.slots[3].glyph", "situation.hits[1].share", "sense.left", "edges.nn.said.text",
                             "edges.gauge[4].since", "edges.typing.close.key"})
        CHECK(names.count(name) == 1);
    // facts laid over a model (Overlay): a fact in place of the model's, a dropped list's rows gone and the lines' own in
    // their place, the rest kept; a text that does not read leaves the overlay as it was
    h2text::Overlay o;
    h2::Model lm = m;
    CHECK(h2text::ReadOverlay("# a hull\r\nown.hull = 0.18\r\ncontacts[] =\r\ncontacts[0].name = \"MOSS\"\r\n", o, err));
    CHECK(o.Names("own.hull") && !o.Names("own.shield") && h2text::LayOver(o, lm, err));
    CHECK(lm.own.hull.v == 0.18f && lm.own.shield.IsNone() && lm.contacts.size() == 1 && lm.contacts[0].name.v == L"MOSS");
    for (const char* bad : {"# nothing\n", "own.hul = 1\n", "own.hull = 1\nown.hull = 1\n", "contacts[] = 2\n", "own.hull\n"})
        CHECK(!h2text::ReadOverlay(bad, o, err) && !err.empty() && o.facts.size() == 2);
    // a non-ASCII name round-trips through UTF-8
    h2::Model w;
    w.target.name.Set(L"Juni \x00C9tienne");
    h2::Model wb;
    CHECK(h2text::Read(h2text::Write(w), wb, err) && wb.target.name.v == L"Juni \x00C9tienne");

    // fails closed, a fresh model left
    CHECK(Refuses("own.hull 0.9\n", "no '='"));
    CHECK(Refuses("own.hul = 0.9\n", "no such field"));
    CHECK(Refuses("own.hull = 0.9\nown.hull = 0.8\n", "named twice"));
    CHECK(Refuses("own.hull = fast\n", "not a value"));
    CHECK(Refuses("own.batteries = 1.5\n", "not a value"));
    CHECK(Refuses("target.id = -3\n", "not a value"));
    CHECK(Refuses("contacts[1].name = \"A\"\n", "hole"));
    CHECK(Refuses("contacts[x].name = \"A\"\n", "bad index"));
    CHECK(Refuses("target.name = \"open\n", "not a value"));
    CHECK(Refuses("own.hull = nan\n", "not a value"));
    CHECK(Refuses("given.w = wide\n", "not a value"));

    // the bench's models (tests\unit\fixtures\hud2core) read whole
    for (const char* name : {"fight", "calm", "unknown"})
    {
        const std::string path = g_test.fixtures + "\\hud2core\\" + name + ".txt";
        FILE* f = nullptr;
        std::string text;
        if (!fopen_s(&f, path.c_str(), "rb") && f)
        {
            char buf[4096];
            for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
                text.append(buf, n);
            fclose(f);
        }
        h2::Model fm;
        std::string ferr;
        CHECK(!text.empty() && h2text::Read(text, fm, ferr) && fm.given.W == 1920);
        if (!ferr.empty())
            printf("  %s: %s\n", name, ferr.c_str());
    }

    // the given checked
    std::string why;
    CHECK(h2::Check(m.given, why));
    h2::Given g = m.given;
    g.W = 0;
    CHECK(!h2::Check(g, why));
    g = m.given, g.scene = 9;
    CHECK(!h2::Check(g, why));
    for (int view = -1; view <= h2::kViews; ++view) // (the turret's and the rear camera's frames are drawn, no other number is)
    {
        g = m.given, g.view = view;
        CHECK(h2::Check(g, why) == (view >= 0 && view < h2::kViews));
    }

    // a name's colour (h2_model.h NameRgb): the standing's, the dark hostile red lifted to the floor in its own hue
    // before any white, a light colour untouched; a character's own colour kept; unknown standing: none (the look's white)
    {
        const uint32_t red = h2::NameFloor(0xBF1D1Du);
        CHECK(h2::SrgbLum(red) >= h2::kNameFloorL && h2::SrgbLum(0xBF1D1Du) < h2::kNameFloorL);
        CHECK((red >> 16) > ((red >> 8) & 0xFFu) + 80 && ((red >> 8) & 0xFFu) == (red & 0xFFu)); // (still red)
        CHECK((red >> 16) == 0xFFu); // (its hue at its brightest first)
        CHECK(h2::NameFloor(0x5CE03Cu) == 0x5CE03Cu && h2::NameFloor(0xFFFFFFu) == 0xFFFFFFu);
        // (a mark, a ship's outline: nearer the game's own, and still seen)
        const uint32_t mark = h2::OwnFloor(0xBF1D1Du);
        CHECK(h2::SrgbLum(mark) >= h2::kOwnFloorL && (mark >> 16) == 0xFFu && (mark & 0xFFu) < 0x48u && (mark & 0xFFu) < (red & 0xFFu));
        // (a colour-blind preset's standings as far apart in lightness as it sets them)
        for (int set = h2::kSightRedGreen; set <= h2::kSightBlueYellow; ++set)
        {
            h2::GameColours g;
            g.set = set;
            CHECK(h2::StandingName(g, h2::kHostile) == h2::StandingRgb(g, h2::kHostile) && h2::StandingName(g, h2::kFriendly) == h2::StandingRgb(g, h2::kFriendly));
        }
        for (const uint32_t c : {0x3BBF1Du, 0xCE5AFFu, 0xFF7EFDu, 0x0000FFu, 0x800000u, 0x000000u}) // (the game's green, the waypoint's and the group's, a mod's any)
        {
            const uint32_t to = h2::NameFloor(c);
            CHECK(h2::SrgbLum(to) >= h2::kNameFloorL && h2::NameFloor(to) == to);
            for (const int a : {16, 8, 0}) // (what is stronger in it stays stronger)
                for (const int b : {16, 8, 0})
                    CHECK((c >> a & 0xFF) < (c >> b & 0xFF) || (to >> a & 0xFF) >= (to >> b & 0xFF));
        }
        h2::Model n;
        h2::Fact<int> hostile, unknown;
        hostile.Set(h2::kHostile);
        h2::Fact<std::wstring> king, other;
        king.Set(L"King"), other.Set(L"Roger Bailliet");
        h2::Character c;
        c.name.Set(L"King"), c.rgb.Set(0xC190F6u);
        n.characters.push_back(c);
        uint32_t rgb = 0;
        bool own = false;
        CHECK(h2::NameRgb(n, hostile, other, rgb, own) && !own && rgb == red);
        CHECK(h2::NameRgb(n, hostile, king, rgb, own) && own && rgb == 0xC190F6u);
        CHECK(!h2::NameRgb(n, unknown, other, rgb, own));
    }

    // the chosen group's guns and the target (h2_model.h GroupReaches; OW 2325): short of it only with both numbers read
    {
        h2::Model g;
        CHECK(h2::GroupReaches(g));
        g.weapons.reach.Set(600);
        CHECK(h2::GroupReaches(g)); // (no target)
        g.target.range.SetNone();
        CHECK(h2::GroupReaches(g));
        g.target.range.Set(600);
        CHECK(h2::GroupReaches(g));
        g.target.range.Set(601);
        CHECK(!h2::GroupReaches(g));
        g.given.groupCue = false; // (the setting group_cue off: always solid)
        CHECK(h2::GroupReaches(g));
        g.given.groupCue = true;
        g.weapons.reach.Set(0);
        CHECK(h2::GroupReaches(g));
        g.weapons.reach.SetNone(); // (no gun switched on)
        CHECK(h2::GroupReaches(g));
        h2::Launcher l; // (a launcher: by its own seeker's range, unread says nothing)
        CHECK(h2::LauncherReaches(g, l));
        l.reach.Set(601);
        CHECK(h2::LauncherReaches(g, l));
        l.reach.Set(600);
        CHECK(!h2::LauncherReaches(g, l));
        CHECK(h2::LauncherReaches(g, l, true)); // (in reach a moment ago: it holds a little past it)
        g.target.range.Set(620);
        CHECK(!h2::LauncherReaches(g, l, true));
        g.target.range.SetNone();
        CHECK(h2::LauncherReaches(g, l));
    }

    // a waypoint's colour is its own, the game's violet, under every colour-blind preset too, never a standing's (20-21 Dec 2026 it
    // was the friendly green: the navigation line and every waypoint's mark; the travel look takes it: h2_travel.h WaypointRgb)
    {
        h2::GameColours g;
        CHECK(h2::StandingRgb(g, h2::kSightWaypoint) == 0xCE5AFF && h2::StandingRgb(g, h2::kFriendly) == 0x3BBF1D);
        CHECK(h2::WaypointRgb(h2::TravelLook(), g, h2::Look()) == 0xCE5AFF);
        g.waypoint.Set(0x123456); // (an install's own)
        CHECK(h2::StandingRgb(g, h2::kSightWaypoint) == 0x123456);
        for (g.set = 0; g.set < h2::kSights; ++g.set)
            for (const int standing : {h2::kNeutral, h2::kHostile, h2::kFriendly})
                CHECK(h2::StandingRgb(g, h2::kSightWaypoint) != h2::StandingRgb(g, standing));
    }

    // the shared arrival carry
    h2::Arrivals a;
    CHECK(a.Of(7, 0) == 1 && a.Of(9, 1) == 2 && a.Of(7, 2) == 1);
    CHECK(a.Of(9, 20) == 2 && a.Of(9, 40) == 2 && a.Of(7, 40) == 3); // (7 was gone 38 s: forgotten, a new arrival)
}
