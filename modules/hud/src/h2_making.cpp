// HUD 2's frame made off the game's thread, and the atlas made ahead while the game loads (h2_making.h).
#include "h2_making.h"
#include "archlook.h"
#include "h2_ahead.h"

#include "clock.h"
#include "game/fontcache.h"
#include "game/letterworker.h"
#include "h2_housetype.h"
#include "log.h"

namespace h2game
{
// The draw kit's letters (hud2_kit.h SetLook) in the type this frame wears, into fontcache's memory: the kit then only sends them
static void KitLetters(Making& k)
{
    const h2::Look& look = k.frame->LookNow();
    const std::string type(look.type, strnlen(look.type, sizeof look.type));
    const hud2kit::TypeVoice face = h2housetype::KitFace(type.c_str());
    render::Raster r;
    for (const int em : hud2kit::EmsOf(k.kit, k.frame->atlas.TypeScale(*k.in.fonts, type.c_str())))
        (void)fontcache::Rasterize(r, face.face.c_str(), em, face.weight, k.kit.chars, face.italic, fontcache::Folder());
}
std::shared_ptr<Making> Make(std::shared_ptr<Making> k)
{
    const bool asked = archlook::Read(k->lettersOnly ? "the letters made ahead" : "the frame", [k](const reticlelook::Files&) {
        const flclock::CostTimer took;
        // (its letters with it, not a moment after: a page comes whole - but no longer than this, whatever Windows does with its faces)
        letterworker::Allow(300), k->in.holdLetters = letterworker::Hold;
        auto letters = [&](h2::Frame& f) {
            return h2ahead::Every(k->m, [&](const h2::Model& made, std::string& why) { return f.Build(made, k->in, why); }, k->lettersWhy);
        };
        if (!k->frame)
            k->frame = std::make_unique<h2::Frame>();
        if (k->lettersOnly)
            k->built = letters(*k->frame), k->why = k->lettersWhy;
        else
        {
            if (k->m.given.scene == h2::kSceneFlight)
            {
                if (k->ahead && k->ahead->built && k->ahead->frame->MadeFor(k->m, k->in)) // (the same screen, layout and house: the same letters)
                    k->before = std::move(k->ahead->frame);
                else
                    k->before = std::move(k->frame), (void)letters(*k->before); // (not all of them: each is made when it is first drawn)
                k->frame = std::make_unique<h2::Frame>(), k->frame->TakeAhead(*k->before);
            }
            k->built = k->frame->Build(k->m, k->in, k->why);
        }
        if (k->built)
            KitLetters(*k);
        k->ms = took.Ms();
        k->done = true;
    });
    return asked ? k : nullptr;
}

void AheadSend(Ahead& a, renderblocks::Gpu& gpu, h2blocks::Lists& lists, void* device, int sw, int sh)
{
    if (!a.made || !a.made->done || a.sent)
        return;
    a.sent = true;
    renderblocks::Frame bf;
    uint64_t atlas = 0, light = 0; // (texel bytes sent)
    if (a.made->built && h2blocks::Make(*a.made->frame, lists, bf, sw, sh))
    {
        for (std::vector<renderblocks::Run>& layer : lists.runs)
            for (renderblocks::Run& r : layer)
                r.alpha = 0;
        bf.wash.fallback = false, bf.wash.over.factor = 0; // (nothing is drawn: no pass over the scene either)
        (void)renderblocks::Draw(gpu, device, bf);
        atlas = gpu.last.texBytes, light = gpu.last.lightBytes;
    }
    Log("hud2 core: made ahead of the flight by the worker in %.1f ms%s%s, sent: the atlas %llu KB, the light map %llu KB", a.made->ms,
        a.made->built ? "" : ": refused, ", a.made->why.c_str(), static_cast<unsigned long long>(atlas / 1024), static_cast<unsigned long long>(light / 1024));
    NewLists(lists);
}
} // namespace h2game
