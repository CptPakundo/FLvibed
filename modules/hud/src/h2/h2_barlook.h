// WHAT A BAR WEARS (the maintainer, OW 1697, 1362, 2210, 2306): every shield and hull bar shows the picture of the equipment of
// the ship it stands for, as the own ship's arch does - the target card's two, the target list's lines, the marked target's in
// space and the protected ship's. The model names each ship's hull and mounted shield generator by their
// archetypes' ids (Target, Contact, NeuralNet::protectArch); the host hands the picture of each, resolved once an
// archetype by the arch's own resolver (reticle_look.h ResolveBands: the install's own files; the game's host from the looks
// worker, archlook.h Worn; the bench's from kitlist); a bar asks BarPattern for its cells' CellPattern and lays it as the arch
// lays its own: the same picture rules, the house's motif, the same colour and strength. A bar whose chain broke, or whose ship
// the game does not know, draws plain and says so (ElementOut::pending), never quietly.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_kinds.h"
#include "h2_pattern.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
// The pictures handed in (FrameIn::barLooks), one a band (0 the shield, 1 the hull) and archetype; copied by its pointers: the
// host shares one between the archetypes of one effect (a picture can be 4 MB, and an install has over a hundred generators of five)
struct BarLooks
{
    struct One
    {
        int band = 0;
        uint32_t arch = 0;
        std::string item;                      // its own nickname, what is said of it (a shared look's PatternIn::item: the first one's)
        std::shared_ptr<const PatternIn> look; // (null: the host is still reading it)
    };
    std::vector<One> all;
    const One* Of(int band, uint32_t arch) const
    {
        for (const One& o : all)
            if (o.band == band && o.arch == arch)
                return &o;
        return nullptr;
    }
};
// the bars' pictures this model asks for (band, archetype), each once
std::vector<std::pair<int, uint32_t>> BarLooksAsked(const Model& m);
// one of a resolved look's two bands, as the arch takes it (reticle_look.h ResolveBands; `why`: the host's reason none came)
std::shared_ptr<const PatternIn> BarLookFrom(const reticlelook::Look* look, int band, const std::string& why);
// the pictures as text, a line each (the hosts' reports)
std::string BarLooksText(const BarLooks& looks);

// what a block that draws a bar holds of its picture in its key: two ships with one picture the same
uint64_t BarKey(const FrameIn& in, int band, const Fact<uint32_t>& arch);
// ... and an element's bars in its blocks' keys (h2_frame.cpp): the card's and the protected ship's bars stand in
// the kept block, a list row's in slots, so a row that moves makes no panel again
void BarKeys(const Model& m, const Row& row, const FrameIn& in, Hash& kept, Hash& live);

// The pattern of a straight bar's cells (BarCells', all of one size: `cell` one of them) of the ship whose hull or generator is
// `arch`; `whose` names the bar in what is said. False: plain, said. With the chrome, or where a slot is made again
bool BarPattern(Ctx& c, int band, const Fact<uint32_t>& arch, const std::vector<P>& cell, const std::string& whose, CellPattern& out);
// what is said of one left plain starts so where its ship has a picture: a fault (the bench fails the scene: flight\draw.cpp)
inline constexpr const char* kBarLost = "its picture is not on it: ";
// a resolved picture laid in a straight bar's cells (`cell` one of them) as the arch lays its band `band`'s; false with `why`
bool LayStraight(Ctx& c, int band, const PatternIn& look, const std::vector<P>& cell, const std::string& name, CellPattern& out, std::string& why);
// The weapon energy bar's cells' pattern (OW 1697: "The patterns inside meter cells are contextual, and come from the relevant
// equipment's own VFX assets, and show up as legible patterns"): the shot's picture of `gun` (the one that matters now:
// h2_middle.cpp), laid as the shield band's motif lays a picture. False: plain, said (ElementOut::pending)
bool ShotPattern(Ctx& c, const ShotLook* shot, const std::string& gun, const std::vector<P>& cell, CellPattern& out);

// ---- shared with the arch (h2_arch.cpp BandPattern)
// a band's motif: the frame's in its place, else the house's or the base's (h2_pattern.h BandMotif) for the picture `tex`; and a
// motif's strength in a lit cell
archdress::Motif MotifOfBand(const Ctx& c, int band, const archdress::Row* dr, const std::string& tex);
float LitAlpha(const archdress::Motif& m);
float AreaOf(const std::vector<P>& outline);
// a picture in one cell's tile of w x h px, rasterised once into the atlas (its uv boxes in `out`): `area` the cell's own (px, what
// the pattern may cover is a share of it), `at` a leaning cell's frame (null: upright). False: no room in the atlas
bool CellTile(Ctx& c, const PatternIn& look, const archdress::Motif& m, const std::vector<float>& motifKey, int w, int h, float area, const CellAt* at,
              CellPattern& out, std::string& drawn);
// its colours and how it lies; what is said of it
std::string CellInk(const PatternIn& look, const archdress::Motif& m, const std::string& name, int w, int h, const std::string& drawn, CellPattern& out);
} // namespace h2
