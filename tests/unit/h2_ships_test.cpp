// Live ships in the HUD (modules\hud\src\h2\h2_shipcell.h, h2_shipwire.h): the shipped looks read; who has a place and whose turn it is
// (each cell by time, none waiting for ever, no more of them than fit); a pass stays inside its place; a line behind the hull is left
// out, one at its edge drawn. Made-up ships only: the game's are looked at in a held world (the card, the sphere).
#include "../../modules/hud/src/h2/h2_shipcell.h"

#include "test.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace
{
std::string Text(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
h2::ShipAsk Ask(uint32_t id, int use, int px)
{
    h2::ShipAsk a;
    a.id = id, a.use = use, a.px = px;
    return a;
}
// turned about its upright by `a`
void Turn(h2::ShipAsk& k, float a) { k.turn[0] = k.turn[8] = std::cos(a), k.turn[2] = std::sin(a), k.turn[6] = -k.turn[2]; }
} // namespace

void Test_h2_ships()
{
    // the look's file as shipped; a name it has not, a colour that is none
    const std::string file = Text(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\ships.tsv");
    h2::ShipLook look;
    std::string why;
    CHECK(!h2::ReadLook(file, "none", look, why) && !why.empty());
    CHECK(!h2::ReadLook(file + "pass\twire\tx\tpaint\tover\tall\talways\tnotacolour\t1\t0\t0\t1\tblur\n", "", look, why));
    CHECK(h2::ReadLook(file, "", look, why) && !look.passes.empty());

    // places: none over another, all inside; two pictures of one ship are two
    h2::ShipCells cells;
    h2::ShipPic pic;
    cells.Screen(1080);
    CHECK(cells.Side() == 1024);
    double t = 10;
    auto want = [&](float angle) {
        int placed = 0;
        for (uint32_t id = 1; id <= 12; ++id)
        {
            h2::ShipAsk a = Ask(id, h2::kCellMark, 70);
            Turn(a, angle + static_cast<float>(id));
            placed += cells.Want(a, t, look, pic);
        }
        h2::ShipAsk a = Ask(1, h2::kCellCard, 300);
        Turn(a, angle);
        return placed + cells.Want(a, t, look, pic);
    };
    CHECK(want(0) == 13 && cells.All().size() == 13);
    for (const h2::ShipCell& a : cells.All())
    {
        CHECK(a.x >= 0 && a.y >= 0 && a.x + a.room <= cells.Side() && a.y + a.room <= cells.Side() && a.Side() <= a.room);
        for (const h2::ShipCell& b : cells.All())
            CHECK(&a == &b || a.x + a.room <= b.x || b.x + b.room <= a.x || a.y + a.room <= b.y || b.y + b.room <= a.y);
    }

    // a second of 60 frames with every ship turning: the first pictures as they fit, then about 30 a second a mark, the card in every frame
    std::vector<h2::ShipCells::Due> due;
    std::vector<int> made(13, 0);
    for (int frame = 0; frame < 120; ++frame, t += 1.0 / 60)
    {
        want(static_cast<float>(frame) * 0.2f);
        cells.Pick(t, look, 1024, 768, due);
        for (size_t i = 0; i < due.size(); ++i)
        {
            const h2::ShipCells::Due& d = due[i];
            CHECK(d.x >= 0 && d.y >= 0 && d.x + d.side <= 1024 && d.y + d.side <= 768);
            for (size_t j = 0; j < i; ++j)
                CHECK(d.x + d.side <= due[j].x || due[j].x + due[j].side <= d.x || d.y + d.side <= due[j].y || due[j].y + due[j].side <= d.y);
            made[d.cell->ask.use == h2::kCellCard ? 0 : d.cell->ask.id] += frame >= 60;
        }
        for (const h2::ShipCells::Due& d : due)
            cells.Made(*d.cell, t);
    }
    CHECK(made[0] >= 58);
    for (size_t i = 1; i < made.size(); ++i)
        CHECK(made[i] >= 26 && made[i] <= 34);

    // ships that stand still: each as often as `calm` says
    int still = 0;
    for (int frame = 0; frame < 60; ++frame, t += 1.0 / 60)
    {
        want(50), cells.Pick(t, look, 1024, 768, due);
        for (const h2::ShipCells::Due& d : due)
            cells.Made(*d.cell, t), still += frame > 2;
    }
    CHECK(still <= 13 * static_cast<int>(look.calm + 1));

    // one that cannot be made says so, is let alone for a while and tried again; what nobody asks for goes
    want(60), cells.Pick(t, look, 1024, 768, due);
    CHECK(!due.empty());
    const uint32_t failed = due[0].cell->serial;
    cells.Failed(*due[0].cell, t, "a fault");
    auto tried = [&] { return std::any_of(due.begin(), due.end(), [&](const h2::ShipCells::Due& d) { return d.cell->serial == failed; }); };
    t += 0.1, want(61), cells.Pick(t, look, 1024, 768, due);
    CHECK(!tried());
    for (int i = 0; i < 12 && !tried(); ++i)
        t += 0.1, want(62 + static_cast<float>(i)), cells.Pick(t, look, 1024, 768, due);
    CHECK(tried());
    t += 2, cells.Pick(t, look, 1024, 768, due);
    CHECK(due.empty() && cells.All().empty());

    // the passes draw inside the cell's place alone, whatever happens to the ship
    for (const int use : {h2::kCellMark, h2::kCellCard})
    {
        h2::ShipAsk a = Ask(7, use, 90);
        a.came = a.hit = 1, a.chosen = true;
        CHECK(cells.Want(a, t, look, pic) && pic.margin >= 1);
        cells.Pick(t, look, 1024, 768, due);
        CHECK(due.size() == 1);
        std::vector<h2::PassVtx> v;
        for (const h2::CellPass& p : look.passes)
            if (h2::PassOn(p, a))
                h2::PassQuads(p, due[0], cells.Scale(), 1024, 768, v);
        CHECK(!v.empty() && v.size() % 6 == 0);
        const h2::ShipCell& c = *due[0].cell;
        CHECK(c.x == 0 && c.y == 0); // (all given back, before the first and after Clear below: the first place is free again)
        for (const h2::PassVtx& q : v)
            CHECK(q.x >= static_cast<float>(c.x) - 0.51f && q.y >= static_cast<float>(c.y) - 0.51f && q.x <= static_cast<float>(c.x + c.Side()) - 0.49f && q.y <= static_cast<float>(c.y + c.Side()) - 0.49f);
        cells.Clear();
    }

    // what a frame is handed: a picture by its ship, use and size (within a few parts of a hundred); its key moves when it comes
    h2::ShipPics handed;
    CHECK(!handed.Of(5, h2::kCellCard, 150) && handed.Key(5, h2::kCellCard) == 0);
    handed.all.push_back({5, h2::kCellCard, 150, {}});
    CHECK(handed.Of(5, h2::kCellCard, 152) && !handed.Of(5, h2::kCellCard, 200) && !handed.Of(5, h2::kCellMark, 150) && !handed.Of(6, h2::kCellCard, 150));
    const uint64_t waiting = handed.Key(5, h2::kCellCard);
    handed.all[0].pic.there = true;
    CHECK(waiting != 0 && handed.Key(5, h2::kCellCard) != 0 && handed.Key(5, h2::kCellCard) != waiting);

    // a card's seat asked of the model: only for the target it names, and only with its turn to the eye known
    h2::Frame fr;
    fr.els.emplace_back();
    fr.els[0].shown = true, fr.els[0].seats.push_back({5, h2::kCellCard, 150});
    h2::Model m;
    std::vector<h2::ShipAsk> asks;
    h2::ShipsAsked(fr, m, asks);
    CHECK(asks.empty());
    m.target.id.Set(5u);
    h2::ShipsAsked(fr, m, asks);
    CHECK(asks.empty());
    m.target.eyeYaw.Set(30.0f), m.target.eyePitch.Set(-10.0f), m.target.eyeRoll.Set(0.0f);
    h2::ShipsAsked(fr, m, asks);
    CHECK(asks.size() == 1 && asks[0].id == 5 && asks[0].use == h2::kCellCard && asks[0].px == 150 && asks[0].chosen);
    m.target.id.Set(6u);
    h2::ShipsAsked(fr, m, asks);
    CHECK(asks.empty());
    fr.els[0].shown = false, m.target.id.Set(5u);
    h2::ShipsAsked(fr, m, asks);
    CHECK(asks.empty());
    fr.els[0].shown = true;

    // why a seat shows its stand-in, said: shown, new here, no texture, no place, a fault
    h2::ShipCells host;
    host.Screen(1080);
    h2::ShipNotShown no;
    CHECK(!h2::ShipsNotShown(fr, m, handed, host, no));
    h2::ShipPics before;
    CHECK(h2::ShipsNotShown(fr, m, before, host, no) && no.id == 5 && no.use == h2::kCellCard && no.waits && !no.why.empty());
    before.why = "no texture for them";
    CHECK(h2::ShipsNotShown(fr, m, before, host, no) && !no.waits && no.why.find("no texture for them") != std::string::npos);
    before.why.clear(), before.all.push_back({5, h2::kCellCard, 150, {}}), before.all[0].pic.none = true;
    CHECK(h2::ShipsNotShown(fr, m, before, host, no) && !no.waits);
    CHECK(host.Want(asks.empty() ? Ask(5, h2::kCellCard, 150) : asks[0], t, look, pic));
    host.Pick(t, look, 1024, 768, due);
    CHECK(due.size() == 1);
    if (!due.empty())
        host.Failed(*due[0].cell, t, "a fault");
    CHECK(h2::ShipsNotShown(fr, m, before, host, no) && !no.waits && no.why.find("a fault") != std::string::npos);
    m.target.eyeRoll.Clear();
    CHECK(h2::ShipsNotShown(fr, m, before, host, no) && !no.waits && no.why.find("not asked") != std::string::npos);

    // a sphere mark's seat: its turn as the sphere's eye sees it (a body lying as the own ship: turned as the own ship's axes; its
    // nose to the right: its right wing points back, its back to our left), asked while the threats hold it, in its name's colour
    {
        const h2::Eye eye; // (the globe's: behind, 25 degrees above)
        float turn[9], lamp[9];
        h2::MarkTurn(eye, {0, 0, 1}, {0, 1, 0}, turn, lamp);
        bool same = true;
        for (int i = 0; i < 9; ++i)
            same = same && std::fabs(turn[i] - lamp[i]) < 1e-5f;
        CHECK(same);
        h2::MarkTurn(eye, {1, 0, 0}, {0, 1, 0}, turn, lamp);
        bool right = true;
        for (int r = 0; r < 3; ++r)
            right = right && std::fabs(turn[r * 3] - lamp[r * 3 + 2]) < 1e-5f && std::fabs(turn[r * 3 + 2] + lamp[r * 3]) < 1e-5f;
        CHECK(right);
        h2::Frame mf;
        mf.els.emplace_back();
        h2::ShipSeat s;
        s.id = 9, s.use = h2::kCellMark, s.px = 40, s.launch = 0.5f;
        std::copy_n(turn, 9, s.turn);
        mf.els[0].shown = true, mf.els[0].seats.push_back(s);
        h2::Model mm;
        std::vector<h2::ShipAsk> marks;
        h2::ShipsAsked(mf, mm, marks);
        CHECK(marks.empty()); // (no such threat)
        h2::ThreatBody b;
        b.id.Set(9u), b.hostile.Set(true);
        mm.threats.bodies.push_back(b);
        h2::ShipsAsked(mf, mm, marks);
        CHECK(marks.size() == 1 && marks[0].use == h2::kCellMark && marks[0].launch == 0.5f && !marks[0].chosen &&
              std::fabs(marks[0].turn[2] - turn[2]) < 1e-6f && marks[0].rgb == h2::OwnFloor(h2::StandingRgb(mm.travel.colours, h2::kHostile)));
        mm.threats.bodies[0].gone.Set(1);
        h2::ShipsAsked(mf, mm, marks);
        CHECK(marks.empty()); // (gone)
    }

    // the wire: a line whose two faces look away is not drawn, one between a face that looks here and one that does not is the outline
    h2::ShipLines lines;
    h2::ShipLine l;
    l.a = {{-1, 0, 0}}, l.b = {{1, 0, 0}}, l.bend = 90, l.faces = 2, l.sure = true;
    auto faces = [&](float z0, float z1) { l.face[0][0] = l.face[0][1] = l.face[1][0] = l.face[1][1] = 0, l.face[0][2] = z0, l.face[1][2] = z1, lines.lines.assign(1, l); };
    lines.part = {"root"}, lines.from = {0, 1};
    h2::WirePiece piece;
    piece.of = &lines, piece.at[2] = -10;
    h2::WireView view;
    view.x1 = view.y1 = 200, view.cx = view.cy = 100, view.focal = 900, view.nearZ = 8, view.farZ = 12, view.middle = 10, view.radius = 1, view.px = 200, view.side = 0xFF0000;
    std::vector<h2::WireVtx> front;
    faces(-1, -1), h2::DrawWire({piece}, view, look.wire, front);
    CHECK(front.empty());
    faces(1, -1), h2::DrawWire({piece}, view, look.wire, front);
    CHECK(front.size() == 6 && std::fabs(front[0].x - 10) < 0.01f && std::fabs(front[1].x - 190) < 0.01f && front[0].z > 0 && front[0].z < 1);
    piece.tone.gone = true, front.clear(), h2::DrawWire({piece}, view, look.wire, front);
    CHECK(front.empty()); // (shot off)
}
