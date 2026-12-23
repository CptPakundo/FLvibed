// ONE THREAT'S PICTURE ON THE THREAT SPHERE, behind one call. The sphere (h2_sphere.cpp) says which threat it is, where it stands,
// how it lies, how large it is, whose side it is on and what is happening to it (ThreatMark); how such a thing is drawn is this
// file's alone, and nothing else of the sphere knows it: the real ship drawn live under its glowing wire (OW 10 Dec 20:39, "Same as
// the panel" 11 Dec 01:41; h2_shipcell.h) where the host has its picture (asked whenever FrameIn::ships is there), else the
// threat's own model as a baked picture (h2_modelpics.h), and until that is there the stand-in. Either picture lies in the models'
// layer (h2_paint.h kLModel: over the sphere's cues and bolts, under its missiles and words, h2_spherefire.cpp PaintFire), so live
// and baked keep one order.
// Not in it: what the sphere says round a mark (its stalk, rings, bracket, line of aim) and what flies (h2_spherefire.h).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_frame.h"
#include "h2_modelpics.h"
#include "h2_shipcell.h"
#include "h2_sphere.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace h2
{
struct ThreatMark
{
    // which threat
    uint32_t id = 0, arch = 0; // the space object; its archetype (0 unread)
    bool ship = true;          // else a solar
    // how it lies, in the own ship's frame, and the eye it is seen by
    bool posed = false; // (its nose and top were read)
    V3 nose{0, 0, 1}, up{0, 1, 0};
    Eye eye;
    // where its middle stands, how long it is (px): now, and at rest - what a picture is made at
    P at;
    float len = 0, rest = 0;
    // its state: the colour of its side (0xRRGGBB), its light; its whole lit for a moment, white (it launched), red (it hit) or
    // a new hostile's white-blue with the list's row (h2_newcomer.h); its live picture asks the same three (Seat: ShipAsk::came,
    // hit, launch), so a live mark flashes as strong and as long as the baked one (OW 1784)
    uint32_t rgb = 0xFFFFFF;
    float light = 1, white = 0, red = 0, fresh = 0;
    float fill = 1; // its live picture asked so many times `rest` (SphereLook::liveFill)
    // ---- this file's own: what Settle found
    bool baked = false;
    ModelAt pic;
    ModelFace face;
    bool asks = false; // it asks for its live picture (h2_shipcell.h; FrameIn::ships)
    ShipPic live;      // ... as the host had it after the last frame: there, it is drawn in the baked one's stead

    // before anything is drawn, once a frame: asks for its picture, picks its face. `held`: its Face() last frame (-1 none), so a
    // threat between two views does not flicker; `ships`: the live pictures, null none asked
    void Settle(ModelPics* pics, const ShipPics* ships, double t, int held);
    int Face() const { return baked ? face.Key() : -1; }
    // everything a frame with it depends on (the live slots' key)
    void Stamp(Hash& k) const;
    // ... its live picture's quad (the kept block's key: the host's quads are kept with it); nothing when it asks none
    void StampHost(Hash& k) const;
    // its seat: what it asks of the host (asked at its size at rest, drawn at its size now)
    ShipSeat Seat() const;
    int Px() const { return std::max(1, static_cast<int>(lroundf(rest * fill))); }
};
// where a live picture goes: its quad's corners (clockwise from the top left), its colour (premultiplied), its uv in the host's texture
using MarkHost = std::function<void(const P (&at)[4], uint32_t argb, const float (&uv)[8])>;
// where a shape goes: painted once for its key and then standing at its pose, so lit (h2_frame.h Slot)
using MarkSlot = std::function<void(const Hash& key, float light, const Pose& pose, const std::function<void(Painter&, Lists&)>& paint)>;
// THE ONE CALL; `host` takes its live picture's quad (null: the frame keeps the last one's: its kept block is not made again)
void DrawThreatMark(const ThreatMark& m, const MarkSlot& slot, const MarkHost& host);
} // namespace h2
