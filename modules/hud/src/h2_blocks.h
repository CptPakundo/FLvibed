// HUD 2's new renderer's frame as the device back end takes it (HUD2CORE, plan_050 unit 5): a built h2::Frame's plan turned
// into core\game\render_blocks.h's layers - per layer one block per shown element (its kept list, its id = its row's place,
// its stamp a new number whenever the renderer made that list again) with its words list (its own stamp) where its kind
// painted it (the kept list cut there: h2::ElementPieces), then the stand-ins' lists and the beats
// (h2::Frame::Buffers' order), the light layers drawn through the light map (h2_light.h), the live slots as one list, the plan's draws as runs
// (a kept run addresses the shown elements' kept lists end to end, as h2_frame.cpp Plan counts them; the live run the slots
// end to end) - the wash-out pass as its own list with what h2_wash.h gives the device (MakeWash) - and the atlas as
// its texture. The stamps are taken right after each build, whether the device then draws or
// not, so a list made in a frame the device refused is still written at the next.
// Pure (no game header, no mutable static): the game (h2_game.cpp) and the unit test (tests\unit\render_blocks_test.cpp).
#pragma once
#include "h2/h2_frame.h"
#include "h2/h2_modelpics.h"
#include "game/render_blocks.h"
#include "h2_washblocks.h"

#include <vector>

namespace h2blocks
{
static_assert(sizeof(h2::V) == sizeof(renderblocks::Vtx), "the painter's vertex is the back end's");
static_assert(h2::kLayers <= renderblocks::kLayers, "layers");
static_assert(h2::kPasses == renderblocks::kPasses, "the frame's passes");
static_assert(h2::LightMap::kCoats == renderblocks::kCoats, "the light map's coats");

struct Lists
{
    std::vector<uint32_t> stamps;      // each element's kept list's stamp
    std::vector<uint32_t> wordsStamps; // each element's words list's stamp (h2_frame.h ElementOut::words)
    uint32_t stampNext = 0;
    std::vector<std::vector<uint32_t>> subStamps; // each element's kept sub-blocks' copies' stamps (h2_frame.h Sub)
    // each element's data-unknown stand-in's lists' stamp and the StandLifeState::made it was given for
    std::vector<uint32_t> standStamps, standSeen, sweepStamps, sweepSeen;
    std::vector<renderblocks::Block> blocks[h2::kLayers];
    std::vector<const renderblocks::Vtx*> live[h2::kLayers];
    std::vector<uint32_t> liveN[h2::kLayers];
    std::vector<const void*> liveOf[h2::kLayers]; // (the lists each live run of vertices is of: the light map's question)
    std::vector<renderblocks::Run> runs[h2::kLayers];
    // the wash-out pass's: each element's kept part's stamp and the ElementOut::washMade it was given for, each of its slots'
    // parts' stamps
    std::vector<uint32_t> washStamps, washSeen;
    std::vector<std::vector<uint32_t>> washSlots;
    std::vector<renderblocks::Block> washBlocks;
    std::vector<renderblocks::Run> washRuns;
};
// (WashBlends, a Wash's reference and its fallback's passes as the back end's: h2_washblocks.h)
// The wash-out pass (h2_wash.h Wash) as the back end's Wash: its list one buffer of blocks in Frame::WashList's
// order - each shown element's kept part, then each of their slots' parts - each block's stamp new whenever its part was made
// again (the element's: ElementOut::washMade moved or the element fresh; a slot's: that, or the slot made or moved); the plan's wash
// draw one run of it (one draw a pass, as Cost::draws counts it). The alpha test's reference as the device compares it
// (8-bit, as tools\bench\flight\raster.cpp Tri). Parts not adding up to WashList: no pass (fails closed).
inline void MakeWash(const h2::Frame& fr, Lists& s, renderblocks::Wash& out)
{
    out = renderblocks::Wash();
    auto& wb = s.washBlocks;
    auto& wr = s.washRuns;
    wb.clear(), wr.clear();
    if (h2::WashDrawn(fr.LookNow().wash) == h2::kWashOff)
        return;
    const size_t n = fr.els.size();
    if (s.washStamps.size() != n)
    {
        s.washStamps.assign(n, 0), s.washSeen.assign(n, 0), s.washSlots.assign(n, {});
        for (uint32_t& st : s.washStamps)
            st = ++s.stampNext;
    }
    auto part = [&](const std::vector<h2::V>& v, uint32_t stamp) {
        wb.push_back({static_cast<uint32_t>(wb.size()), stamp, reinterpret_cast<const renderblocks::Vtx*>(v.data()), static_cast<uint32_t>(v.size())});
        return v.size();
    };
    size_t total = 0;
    for (size_t i = 0; i < n; ++i) // (the kept parts; and each element's slots' stamps moved on)
    {
        const h2::ElementOut& e = fr.els[i];
        if (!e.Guarded()) // (Frame::WashPass's elements)
            continue;
        const bool again = e.fresh || e.washMade != s.washSeen[i];
        if (again)
            s.washStamps[i] = ++s.stampNext, s.washSeen[i] = e.washMade;
        std::vector<uint32_t>& ss = s.washSlots[i];
        while (ss.size() < e.slotsUsed)
            ss.push_back(++s.stampNext);
        for (size_t k = 0; k < e.slotsUsed; ++k)
            if (again || e.slots[k].made || e.slots[k].moved)
                ss[k] = ++s.stampNext;
        total += part(e.wash, s.washStamps[i]);
    }
    for (size_t i = 0; i < n; ++i) // (the slots' parts)
    {
        const h2::ElementOut& e = fr.els[i];
        if (e.Guarded())
            for (size_t k = 0; k < e.slotsUsed; ++k)
                total += part(e.slots[k].wash, s.washSlots[i][k]);
    }
    if (total != fr.WashList().size())
        return wb.clear(), void();
    for (const h2::Draw& d : fr.plan)
        if (d.wash && d.first + d.count <= total)
        {
            wr.push_back({false, static_cast<uint32_t>(d.first), static_cast<uint32_t>(d.count)});
            wr.back().pass = static_cast<uint8_t>(d.pass);
        }
    if (wr.empty())
        return;
    renderblocks::Layer& l = out.list;
    l.blocks = wb.data(), l.nBlocks = static_cast<int>(wb.size());
    l.runs = wr.data(), l.nRuns = static_cast<int>(wr.size());
    WashBlends(fr.LookNow().wash, out);
}

// After fr.Build: the stamps moved on for what was made again, `out` filled (pointing into fr and s: valid until either
// changes). `head`, `ships`, `headGone`: the host's textures on this device (h2_pictures.h kHostHead, kHostShips, kHostHeadGone: the speaker's head, the live
// ships'); null: the draws of their quads left out. False: nothing to draw (no draw planned, or no atlas)
inline bool Make(const h2::Frame& fr, Lists& s, renderblocks::Frame& out, int sw, int sh, void* head = nullptr, void* ships = nullptr, void* headGone = nullptr)
{
    auto hostTex = [&](int id) { return id == h2::kHostShips ? ships : id == h2::kHostHeadGone ? headGone : id ? head : nullptr; };
    if (s.stamps.size() != fr.els.size() || s.wordsStamps.size() != fr.els.size())
    {
        s.stamps.assign(fr.els.size(), 0), s.wordsStamps.assign(fr.els.size(), 0);
        for (uint32_t& st : s.stamps)
            st = ++s.stampNext;
        for (uint32_t& st : s.wordsStamps)
            st = ++s.stampNext;
    }
    for (size_t i = 0; i < fr.els.size(); ++i)
    {
        if (fr.els[i].fresh)
            s.stamps[i] = ++s.stampNext;
        if (fr.els[i].freshWords)
            s.wordsStamps[i] = ++s.stampNext;
    }
    s.subStamps.resize(fr.els.size());
    for (size_t i = 0; i < fr.els.size(); ++i) // (a kept sub-block's copy made again: its stamp moves on)
    {
        const std::vector<h2::Sub>& su = fr.els[i].subs;
        while (s.subStamps[i].size() < su.size())
            s.subStamps[i].push_back(++s.stampNext);
        for (size_t k = 0; k < su.size(); ++k)
            if (su[k].moved)
                s.subStamps[i][k] = ++s.stampNext;
    }
    if (s.standStamps.size() != fr.els.size())
        s.standStamps.assign(fr.els.size(), 0), s.standSeen.assign(fr.els.size(), 0), s.sweepStamps.assign(fr.els.size(), 0), s.sweepSeen.assign(fr.els.size(), 0);
    for (size_t i = 0; i < fr.els.size(); ++i) // (a stand-in's lists made again: their blocks' stamps move on; never for its light)
    {
        const h2::StandLifeState& st = fr.els[i].stand;
        if (st.made != s.standSeen[i] || !s.standStamps[i])
            s.standStamps[i] = ++s.stampNext, s.standSeen[i] = st.made;
        if (st.sweepMade != s.sweepSeen[i] || !s.sweepStamps[i])
            s.sweepStamps[i] = ++s.stampNext, s.sweepSeen[i] = st.sweepMade;
    }
    out = renderblocks::Frame();
    const auto byte = [](float light) { return light >= 1 ? uint8_t{255} : light <= 0 ? uint8_t{0} : static_cast<uint8_t>(light * 255.0f + 0.5f); };
    out.alpha = byte(fr.Opacity());
    MakeWash(fr, s, out.wash); // (before any refusal: its stamps move on in every built frame, as the layers' above)
    const std::vector<uint32_t>& tx = fr.atlas.Texels();
    if (fr.plan.empty() || fr.atlas.Height() <= 0 || tx.size() < static_cast<size_t>(h2::Atlas::kW) * static_cast<size_t>(fr.atlas.Height()))
        return false;
    out.count = h2::kLayers;
    for (int L = 0; L < h2::kLayers; ++L)
    {
        auto& bl = s.blocks[L];
        auto& rn = s.runs[L];
        auto& lv = s.live[L];
        auto& ln = s.liveN[L];
        auto& lo = s.liveOf[L];
        bl.clear(), lv.clear(), ln.clear(), lo.clear(), rn.clear();
        for (size_t i = 0; i < fr.els.size(); ++i)
        {
            const h2::ElementOut& e = fr.els[i];
            if (!e.Drawn())
                continue;
            // its kept list's part before its words list, the words list, the kept list's part after (h2::ElementPieces:
            // Frame::Plan's order; the two after left out when empty: they add no vertex). Ids past the stand-ins' (3 ne
            // and 4 ne + its place)
            h2::Piece pc[3];
            h2::ElementPieces(e, L, pc);
            const uint32_t ids[3] = {static_cast<uint32_t>(i), static_cast<uint32_t>(3 * fr.els.size() + i), static_cast<uint32_t>(4 * fr.els.size() + i)};
            const uint32_t st[3] = {s.stamps[i], s.wordsStamps[i], s.stamps[i]};
            for (int k = 0; k < 3; ++k)
                if (!k || pc[k].n)
                    bl.push_back({ids[k], st[k], reinterpret_cast<const renderblocks::Vtx*>(pc[k].v), static_cast<uint32_t>(pc[k].n), pc[k].of, static_cast<uint32_t>(pc[k].from)});
            // its kept sub-blocks (h2::Sub), after its own lists (Frame::Plan's order): ids past every other list's, (7 + theirs) ne + i
            for (size_t k = 0; k < e.subs.size(); ++k)
                if (const h2::Lists& of = e.subs[k].v; e.subs[k].used && !of.v[L].empty())
                    bl.push_back({static_cast<uint32_t>((7 + k) * fr.els.size() + i), s.subStamps[i][k], reinterpret_cast<const renderblocks::Vtx*>(of.v[L].data()),
                                  static_cast<uint32_t>(of.v[L].size()), &of, 0});
            for (size_t k = 0; k < e.slotsUsed; ++k)
            {
                const h2::Lists& of = e.slots[k].Shown();
                const std::vector<h2::V>& sv = of.v[L];
                if (!sv.empty())
                    lv.push_back(reinterpret_cast<const renderblocks::Vtx*>(sv.data())), ln.push_back(static_cast<uint32_t>(sv.size())), lo.push_back(&of);
            }
        }
        // the stand-ins' lists, then their moving bars, after every element's kept list (Frame::Buffers' order; an empty one
        // adds no vertex: left out). Ids past the elements' (the stand-in's own block, the sweep's)
        const size_t ne = fr.els.size();
        for (int part = 0; part < 2; ++part)
            for (size_t i = 0; i < ne; ++i)
            {
                const h2::Lists& of = part ? fr.els[i].stand.sweep : fr.els[i].stand.lists;
                const std::vector<h2::V>& v = of.v[L];
                if (!v.empty())
                    bl.push_back({static_cast<uint32_t>((1 + part) * ne + i), part ? s.sweepStamps[i] : s.standStamps[i], reinterpret_cast<const renderblocks::Vtx*>(v.data()),
                                  static_cast<uint32_t>(v.size()), &of, 0});
            }
        for (size_t i = 0; i < ne; ++i) // (the new warnings' beat, h2::ElementOut::beat: made with its element's kept list, its stamp. Ids past the words': 5 ne + i)
        {
            const h2::ElementOut& e = fr.els[i];
            const std::vector<h2::V>& v = e.beat.v[L];
            if (e.Drawn() && !v.empty())
                bl.push_back({static_cast<uint32_t>(5 * ne + i), s.stamps[i], reinterpret_cast<const renderblocks::Vtx*>(v.data()), static_cast<uint32_t>(v.size()), &e.beat, 0});
        }
        // the quads of a host texture (h2::ElementOut::host: the speaker's head, a live ship), last in the layer: 6 ne + i
        auto hosts = [&](size_t i) {
            const h2::ElementOut& e = fr.els[i];
            return !e.host.empty() && ((hostTex(e.hostTex) && e.HostDrawn() && e.hostLayer == L) || (e.hostGone && hostTex(e.grow.face.tex) && e.Drawn() && L == h2::kLInk));
        };
        for (size_t i = 0; i < ne; ++i)
            if (hosts(i))
                bl.push_back({static_cast<uint32_t>(6 * ne + i), s.stamps[i], reinterpret_cast<const renderblocks::Vtx*>(fr.els[i].host.data()),
                              static_cast<uint32_t>(fr.els[i].host.size())});
        auto hostAt = [&](int element) {
            uint32_t at = 0;
            for (const renderblocks::Block& b : bl)
            {
                if (b.id == static_cast<uint32_t>(6 * ne) + static_cast<uint32_t>(element))
                    break;
                at += b.n;
            }
            return at;
        };
        for (const h2::Draw& d : fr.plan)
            if (d.layer == L && !d.wash && (!d.tex || (d.element >= 0 && hostTex(d.tex) && hosts(static_cast<size_t>(d.element))))) // (the wash-out pass: MakeWash)
            {
                renderblocks::Run r{d.element < 0, static_cast<uint32_t>(d.first) + (d.tex ? hostAt(d.element) : 0), static_cast<uint32_t>(d.count)};
                r.tex = hostTex(d.tex);
                r.alpha = byte(d.light);
                r.coat = static_cast<uint8_t>(d.coat), r.pass = static_cast<uint8_t>(d.pass);
                if (r.alpha)
                    rn.push_back(r);
            }
        renderblocks::Layer& l = out.layers[L];
        l.blocks = bl.data(), l.nBlocks = static_cast<int>(bl.size());
        l.live = lv.data(), l.liveN = ln.data(), l.liveOf = lo.data(), l.nLive = static_cast<int>(lv.size());
        l.runs = rn.data(), l.nRuns = static_cast<int>(rn.size());
        l.add = h2::LayerAdds(L), l.lit = h2::LightLayer(L), l.sheet = L == h2::kLModel;
    }
    // the light map (h2_light.h): its coats as textures, only the texels changed since the device's copy; a block's second
    // coordinates asked of the lists it is of, when it is written
    const h2::LightMap& lm = fr.LightOf();
    for (int c = 0; c < h2::LightMap::kCoats; ++c)
        out.light.texels[c] = lm.Texels(c), out.light.version[c] = lm.Version(c);
    out.light.w = h2::LightMap::kW, out.light.h = h2::LightMap::kH, out.light.ctx = &lm;
    out.light.changed = [](const void* at, int coat, uint32_t since, int box[4]) { return static_cast<const h2::LightMap*>(at)->ChangedSince(coat, since, box); };
    out.light.uv = [](const void* at, const void* of, int layer, uint32_t from, uint32_t n, float* uv) {
        static_cast<const h2::LightMap*>(at)->Uv(*static_cast<const h2::Lists*>(of), layer, from, n, uv);
    };
    out.texels = tx.data(), out.texW = h2::Atlas::kW, out.texH = fr.atlas.Height(), out.texVersion = fr.atlas.Version();
    out.texCtx = &fr.atlas; // (only the texels written since the device's copy: Atlas::ChangedSince)
    out.texChanged = [](const void* at, uint32_t since, int boxes[2][4]) { return static_cast<const h2::Atlas*>(at)->ChangedSince(since, boxes); };
    if (fr.models) // (the threats' models, a texture of their own from the first ask on)
    {
        const h2::ModelSheet from = fr.models->Sheet();
        static_assert(sizeof from.band / sizeof *from.band <= renderblocks::kBands, "the models' bands");
        out.sheet.w = from.h ? h2::ModelSheet::kW : 0, out.sheet.h = from.h;
        size_t n = 0;
        for (const h2::ModelBand& b : from.band)
            out.sheet.bands[n++] = {b.y, b.rows, b.texels, b.w, b.h, b.stamp};
    }
    out.W = sw, out.H = sh;
    return true;
}
} // namespace h2blocks
