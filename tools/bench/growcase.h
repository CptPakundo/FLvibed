// HUD 2's panels growing and shrinking (h2_grow.h): the changes its bar is held to (h2_frame.h GrowBar), each run to its rest - the contact
// list's rows, the target's card, the Neural Net's spoken line. Read by flbench core --cost (h2core.cpp) and tests\unit\h2_frame_test.cpp.
#pragma once
#include "../../modules/hud/src/h2/h2_frame.h"

#include <algorithm>
#include <vector>

namespace growcase
{
struct Worst // the most any frame of a change took, its first one with it
{
    const char* name = "";
    size_t sent = 0, draws = 0, kept = 0;
    size_t came = 0;    // ... and a frame in which a panel is first drawn: the whole of it once, glide or none (not in `sent`)
    int frames = 0;     // how many had a panel on its way
    bool rests = false; // and then none, and nothing sent
};
// `build(m)` builds a frame of `m` into `fr`; false: refused, the rest not run
template <class F> std::vector<Worst> Run(h2::Model m, const h2::Frame& fr, F&& build)
{
    std::vector<Worst> all;
    std::vector<bool> drawn; // (each element, the last frame)
    h2::NnSaid& said = m.edges.nn.said;
    auto change = [&](const char* name, int upTo, auto&& does) {
        does();
        Worst w;
        w.name = name;
        for (int i = 0; i < upTo; ++i)
        {
            m.given.t += 1 / 60.0;
            if (said.age.Has())
                said.age.v += 1 / 60.0f;
            if (!build(m))
                return all.push_back(w), false;
            const bool moves = std::any_of(fr.els.begin(), fr.els.end(), [](const h2::ElementOut& e) { return e.grow.by.On(); });
            w.frames += moves;
            bool comes = false;
            drawn.resize(fr.els.size());
            for (size_t k = 0; k < fr.els.size(); ++k)
                comes = comes || (fr.els[k].Drawn() && !drawn[k]), drawn[k] = fr.els[k].Drawn();
            if (moves)
                (comes ? w.came : w.sent) = std::max(comes ? w.came : w.sent, fr.cost.sent), w.draws = std::max(w.draws, fr.cost.draws), w.kept = std::max(w.kept, fr.cost.kept);
            w.rests = !moves && fr.cost.sent <= h2::CostBar::unchangedSent;
        }
        return all.push_back(w), true;
    };
    const h2::Fact<uint32_t> target = m.target.id;
    auto contacts = [&](bool gone) {
        for (size_t i = 0; i < m.contacts.size() / 2; ++i)
            m.contacts[i].solar.Set(gone);
    };
    if (!change("to rest", 90, [] {}))
        return all;
    all.clear();
    (void)(change("contacts go", 60, [&] { contacts(true); }) && change("contacts come", 60, [&] { contacts(false); }) &&
           change("target goes", 60, [&] { m.target.id.SetNone(); }) && change("target comes", 60, [&] { m.target.id = target; }) &&
           change("a line said", 60, [&] {
               said.text.Set(L"Warning. Your cargo has been jettisoned and is now drifting in open space behind your ship.");
               said.severity.Set(1), said.live.Set(1.5f), said.age.Set(0);
           }) &&
           change("the line ends", 120, [] {}));
    return all;
}
} // namespace growcase
