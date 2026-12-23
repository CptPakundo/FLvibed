// HUD 2's own rules over a frame's facts, frame by frame with one carry: the situation the colours follow (h2_situation.h
// SituationOf), something good (GoodOf), each warning's time held (h2_gauge.h GaugeFill) and whether the context prompts rest
// (PromptsRest, here). ONE call for every caller: the
// game's adapter after its reads (h2_game.cpp RulesFill, its staged facts first) and the bench's scenes, timelines and clips
// (tools\bench\flight\scene.cpp, draw.cpp, clips.cpp; `flbench core --replay <trace> --replay-refill` holds the bench's
// call to a held world's own frames).
// A fact the caller says itself stands (`said`: the game's staged facts, `hud2 core facts`; the bench's model text and its
// timeline); the carries run all the same. The rules read a flight's facts: none docked or elsewhere, none under the
// letterbox (the game's fill reads nothing more there, h2_reads.cpp CoreFrame).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static; the caller keeps
// the carry (a load or the HUD switched off forgets it).
#pragma once
#include "h2_gauge.h"
#include "h2_situation.h"
#include "game/promptshow.h"

namespace h2
{
// the context prompts' rest (Edges::promptsRest): the one rule core\game\promptshow.h, its time from the given's clock
struct PromptCarry
{
    double t = -1e300;
    promptshow::State show;
};
struct RulesCarry
{
    SitCarry situation;
    GoodCarry good; // (a gap of a second forgets it by itself)
    GaugeCarry gauge;
    PromptCarry prompts; // (likewise: after the letterbox and a base they show on arrival)
};
// the facts the caller says itself
struct RulesSaid
{
    bool situation = false, good = false, prompts = false;
    bool gauge[kGaugeKinds] = {};
};

// Whether the context prompts rest, faded out where they stand (the maintainer, 19 Dec, "Fade, with an option"): they show
// promptshow::kHoldS seconds from a change of their set and from what the player does (Given::acted), and always with the
// option (Given::promptShow 0). A label's own range
// ("TRACTOR <ITEM> . 412 m") moving is no new prompt
inline bool PromptsRest(const Model& m, PromptCarry& c)
{
    const double t = m.given.t;
    if (!(t >= c.t && t - c.t <= 1))
        c.show = promptshow::State();
    const float dt = c.show.seen ? static_cast<float>(t - c.t) : 0.0f;
    c.t = t;
    unsigned sig = promptshow::kSeed;
    for (const Prompt& p : m.edges.prompts)
    {
        const std::wstring word = p.word.Has() ? p.word.v : std::wstring();
        sig = promptshow::Mix(sig, p.key.glyph.Has() ? p.key.glyph.v : -1);
        sig = promptshow::Mix(promptshow::Mix(sig, p.key.key.Has() ? p.key.key.v : std::wstring()), word.substr(0, word.find(wchar_t(0x00B7))));
    }
    return !promptshow::Step(c.show, m.given.promptShow, sig, m.given.acted, false, dt);
}
// what a model's own text states (the bench: a fact the model or its timeline names is known after the read; `situation`
// said by the caller, a model's situation being a number with no unknown)
inline RulesSaid SaidOf(const Model& m, bool situation)
{
    RulesSaid s;
    s.situation = situation, s.good = !m.situation.good.IsUnknown(), s.prompts = !m.edges.promptsRest.IsUnknown();
    for (int k = 0; k < kGaugeKinds; ++k)
        s.gauge[k] = !m.edges.gauge[k].since.IsUnknown();
    return s;
}

inline void RulesFill(Model& m, RulesCarry& c, const RulesSaid& said, const SitRule& rule = SitRule(), bool still = false) // (`still`: SituationOf's)
{
    if (m.given.scene != kSceneFlight || m.given.bars)
    {
        // (the bench's way here; the game does not call under the letterbox or docked: there PromptsRest's gap of a second does it)
        c.prompts = PromptCarry();
        return;
    }
    const bool rest = PromptsRest(m, c.prompts);
    if (!said.prompts)
        m.edges.promptsRest.Set(rest);
    const int sit = SituationOf(m, c.situation, rule, still);
    if (!said.situation)
        m.given.situation = sit;
    const int good = GoodOf(m, c.good, sit);
    if (!said.good)
        good ? m.situation.good.Set(good) : m.situation.good.SetNone();
    Fact<float> kept[kGaugeKinds];
    for (int k = 0; k < kGaugeKinds; ++k)
        kept[k] = m.edges.gauge[k].since;
    GaugeFill(m, c.gauge);
    for (int k = 0; k < kGaugeKinds; ++k)
        if (said.gauge[k])
            m.edges.gauge[k].since = kept[k];
}
} // namespace h2
