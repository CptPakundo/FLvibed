// One threat's picture on the threat sphere (h2_threatmark.h).
#include "h2_threatmark.h"

#include "h2_house.h"

#include <cmath>

namespace h2
{
void ThreatMark::Settle(ModelPics* pics, const ShipPics* ships, double t, int held)
{
    baked = pics && posed && arch && pics->Want({arch, ship, static_cast<int>(lroundf(rest))}, t, pic);
    face = baked ? FaceOf(*pic.pic, eye, nose, up, held) : StandInFace(eye, nose, ship && posed);
    // (a live picture needs its turn: one not posed shows its stand-in, as the baked one would)
    asks = ships && posed && id && rest > 0, live = ShipPic();
    if (asks)
        if (const ShipPic* p = ships->Of(id, kCellMark, Px()))
            live = *p;
}
void ThreatMark::Stamp(Hash& k) const
{
    k.I(id).I(arch).I(ship).I(posed).F(at.x).F(at.y).F(len).F(rest).I(rgb).F(light).F(white).F(red).F(fresh).I(baked).I(baked ? static_cast<int64_t>(pic.stamp) : 0);
    k.I(face.Key()).F(face.co).F(face.si);
    if (asks) // (none asked: the key as before; its turn too, which moves its seat within one face)
        k.I(live.there).F(fill).F(nose.x).F(nose.y).F(nose.z).F(up.x).F(up.y).F(up.z).F(eye.yaw).F(eye.pitch).F(eye.roll);
}
void ThreatMark::StampHost(Hash& k) const
{
    if (asks && live.there)
        k.I(id).F(at.x).F(at.y).F(len).F(rest).F(fill).F(light).F(live.u0).F(live.v0).F(live.u1).F(live.v1).F(live.margin);
}
ShipSeat ThreatMark::Seat() const
{
    ShipSeat s;
    // (seen from ShipAsk's own distance, 6 of its reach: the card's mild foreshortening, near the baked model's flat view; the test
    // verb's marks stood at 3)
    s.id = id, s.use = kCellMark, s.px = Px();
    MarkTurn(eye, nose, up, s.turn, s.lamp);
    s.came = fresh, s.hit = red, s.launch = white; // (the baked mark's own moments)
    return s;
}

void DrawThreatMark(const ThreatMark& m, const MarkSlot& slot, const MarkHost& host)
{
    if (m.asks && m.live.there)
    {
        // its live picture: one quad of the host's texture, the picture's margin (its light round the ship) round its size now, as
        // light as the mark is (premultiplied); what happens to it (new, hit, launched) is in the picture itself (the look's passes)
        if (!host)
            return;
        const float k = m.len / m.rest, half = (static_cast<float>(m.Px()) / 2 + m.live.margin) * k;
        const P at[4] = {{m.at.x - half, m.at.y - half}, {m.at.x + half, m.at.y - half}, {m.at.x + half, m.at.y + half}, {m.at.x - half, m.at.y + half}};
        const uint32_t l = static_cast<uint32_t>(std::max(0.0f, std::min(1.0f, m.light)) * 255 + 0.5f);
        const float uv[8] = {m.live.u0, m.live.v0, m.live.u1, m.live.v0, m.live.u1, m.live.v1, m.live.u0, m.live.v1};
        return host(at, l << 24 | l << 16 | l << 8 | l, uv);
    }
    Hash shape;
    shape.F(m.rest).I(m.face.Key()).I(m.ship).I(m.posed).I(m.arch).I(m.baked ? static_cast<int64_t>(m.pic.stamp) : -1);
    const Pose pose = m.face.At(m.at, m.len / m.rest);
    auto in = [&](uint32_t rgb, float light) {
        if (light > 0)
            slot(Hash(shape).I(rgb), light, pose, [&](Painter& q, Lists& o) {
                if (m.baked)
                    return PaintModel(m.pic, m.face, rgb, 1, o);
                Look one = q.LookOf();
                one.fam[kFamFrame][0] = one.fam[kFamFrame][1] = rgb;
                Painter p = q.With(o, one);
                PaintStandIn(p, m.face, m.ship && m.posed, m.rest, o);
                if (!p.ok)
                    q.ok = false, q.why = p.why;
            });
    };
    in(m.rgb, m.light);
    in(kNewcomerRgb, m.fresh);
    in(0xFFFFFF, m.white);
    in(kAlarmRed, m.red);
}
} // namespace h2
