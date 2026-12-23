// modules\hud\src\h2\h2_situation.h: the frame's situation from the facts. Calm with no sign (an unknown fact is none); a
// hostile near, a missile homing, the shields down or a fall with no attacker is the danger; fired upon or hit by a placed
// attacker is the fight, the player's own guns
// only while a danger holds; the fight holds 4 s then falls to a danger still holding, else calm; a danger has no hold (OW 9
// Dec 11:23 "At once, no hold"); a clock gone back forgets.
#include "../../modules/hud/src/h2/h2_elements.h"
#include "../../modules/hud/src/h2/h2_rules.h"
#include "../../modules/hud/src/h2/h2_situation.h"

#include "test.h"

#include <string>

namespace
{
// the context prompts' rest (h2_rules.h PromptsRest; OW 2324 "Fade, with an option"), through the one call the game and the bench make
void PromptsRest()
{
    h2::RulesCarry c;
    h2::Model m;
    m.given.scene = h2::kSceneFlight, m.given.promptShow = 1;
    m.edges.prompts.resize(2);
    m.edges.prompts[0].key.glyph.Set(1), m.edges.prompts[0].word.Set(L"REVERSE");
    m.edges.prompts[1].key.key.Set(L"B"), m.edges.prompts[1].word.Set(L"TRACTOR ORE \x00B7 412 m");
    double t = 100;
    auto rests = [&](double for_s) { // (frames of a twentieth over that long; the last one's answer)
        for (const double end = t + for_s; t < end - 1e-9;)
        {
            t += 0.05, m.given.t = t;
            h2::RulesFill(m, c, h2::RulesSaid());
            m.given.acted = false;
        }
        return m.edges.promptsRest.Has() && m.edges.promptsRest.v;
    };
    CHECK(!rests(0.05)); // (on arrival they show, four seconds)
    CHECK(!rests(3.9) && rests(0.2) && rests(5));
    m.edges.prompts[1].word.Set(L"TRACTOR ORE \x00B7 398 m"); // (its range moving is no new prompt)
    CHECK(rests(0.05));
    m.given.acted = true; // (the player does something)
    CHECK(!rests(0.05) && !rests(3.8) && rests(0.3));
    const h2::Prompt gone = m.edges.prompts[1];
    m.edges.prompts.pop_back();
    CHECK(!rests(0.05) && rests(4.1));
    m.edges.prompts.push_back(gone); // (one that applies again shows again)
    CHECK(!rests(0.05) && !rests(3.8) && rests(0.3));
    m.given.promptShow = 0; // (the option: always)
    CHECK(!rests(0.05) && !rests(10));
    m.given.promptShow = 1;
    CHECK(rests(0.05));
    t += 5; // (back after a while: as an arrival; so after the letterbox)
    CHECK(!rests(0.05) && rests(4.1));
    m.given.bars = true, h2::RulesFill(m, c, h2::RulesSaid()), m.given.bars = false;
    CHECK(!rests(0.05));
    // a fact its caller says itself stands; its clock runs all the same
    h2::RulesSaid said;
    said.prompts = true;
    m.edges.promptsRest.Set(true), m.given.t = t += 0.05;
    h2::RulesFill(m, c, said);
    CHECK(m.edges.promptsRest.v && !rests(0.05));
    m.edges.promptsRest.Clear();
    CHECK(!h2::SaidOf(m, false).prompts);
    m.edges.promptsRest.Set(false);
    CHECK(h2::SaidOf(m, false).prompts);
    // the two elements they stand in fade by it, no other
    CHECK(h2::FadeOf("prompts") && h2::FadeOf("prompts")->prompts && h2::FadeOf("moves") && h2::FadeOf("moves")->prompts);
    CHECK(h2::FadeOf("warnings") && !h2::FadeOf("warnings")->prompts && !h2::FadeOf("weapons")->prompts);
}
// No element snaps (OW 2530 "Whenever a panel extends or detracts, I want that transition to be animated rather than be instant"): each
// comes and goes by the panels' one fade, or is named here as one with a motion of its own - a new element says which
void NothingSnaps()
{
    static const char* const kOwn[] = {
        "chat",                                         // the talk's light (h2_comm.h TalkIn, TalkOut)
        "objective", "subs", "sense",                   // their own clocks (h2_edges_goal.cpp, the Subtitles module, the cue)
        "navline", "middle", "travel",                  // marks in the world, no panel
    };
    int n = 0;
    const h2::ElementDef* d = h2::Elements(n);
    CHECK(n > 0);
    for (int i = 0; i < n; ++i)
    {
        bool own = false;
        for (const char* k : kOwn)
            own = own || !strcmp(k, d[i].id);
        if ((h2::FadeOf(d[i].id) != nullptr) == own)
            printf("    the element %s: %s\n", d[i].id, own ? "both a fade and a motion of its own" : "neither a fade (FadeOf) nor named as having its own motion");
        CHECK((h2::FadeOf(d[i].id) != nullptr) != own);
    }
}
} // namespace

void Test_h2_situation()
{
    using namespace h2;
    ::PromptsRest();
    ::NothingSnaps();
    auto at = [](Model& m, double t) -> Model& { return m.given.t = t, m; };
    // ---- calm: nothing known, nothing said
    {
        Model m;
        SitCarry c;
        CHECK(SituationOf(at(m, 1), c) == kSitCalm);
        m.situation.combat.Set(false), m.own.shieldState.Set(kShieldUp), m.own.shield.Set(1);
        CHECK(SituationOf(at(m, 2), c) == kSitCalm);
        // own guns firing in calm (a rock): calm
        Gun g;
        g.firing.Set(true);
        m.weapons.guns.push_back(g);
        CHECK(SituationOf(at(m, 3), c) == kSitCalm);
    }
    // ---- danger: a hostile near, then its hold, then calm
    {
        Model m;
        SitCarry c;
        m.situation.combat.Set(true);
        CHECK(SituationOf(at(m, 10), c) == kSitDanger);
        m.situation.combat.Set(false);
        CHECK(SituationOf(at(m, 10.02), c) == kSitCalm); // (no hold: calm at the first frame with no sign)
        // a hostile crossing the 2 km edge and back: the raw situation follows each frame (the look's fade smooths it)
        m.situation.combat.Set(true);
        CHECK(SituationOf(at(m, 10.04), c) == kSitDanger);
        m.situation.combat.Set(false);
        CHECK(SituationOf(at(m, 10.06), c) == kSitCalm);
        // a rule that holds (the TEST verb `hud2 core sitrule`): the hold still works
        SitCarry h;
        SitRule held;
        held.threatHoldS = 2;
        m.situation.combat.Set(true);
        CHECK(SituationOf(at(m, 20), h, held) == kSitDanger);
        m.situation.combat.Set(false);
        CHECK(SituationOf(at(m, 21.9), h, held) == kSitDanger);
        CHECK(SituationOf(at(m, 22.1), h, held) == kSitCalm);
    }
    // ---- danger: a missile homing (the list, its place read or not), the shields down
    {
        Model m;
        SitCarry c;
        m.threats.shots.resize(1);
        CHECK(SituationOf(at(m, 0.5), c) == kSitCalm); // (a shot that does not home)
        m.threats.shots[0].homing.Set(true);
        CHECK(SituationOf(at(m, 1), c) == kSitDanger);
        Model s;
        SitCarry e;
        s.own.shieldState.Set(kShieldRebuilding);
        CHECK(SituationOf(at(s, 1), e) == kSitCalm); // (no shield read: no sign)
        s.own.shield.Set(0);
        CHECK(SituationOf(at(s, 2), e) == kSitDanger);
    }
    // ---- the fight: fired upon, hit, own guns under a danger; its hold, then the danger, then calm
    {
        Model m;
        SitCarry c;
        Contact x;
        x.firing.Set(true);
        m.contacts.push_back(x);
        m.situation.combat.Set(true);
        CHECK(SituationOf(at(m, 20), c) == kSitCombat);
        m.contacts.clear();
        CHECK(SituationOf(at(m, 23.9), c) == kSitCombat); // (held 4 s)
        CHECK(SituationOf(at(m, 24.1), c) == kSitDanger); // (the hostile still near)
        m.situation.combat.Set(false);
        CHECK(SituationOf(at(m, 24.2), c) == kSitCalm); // (the danger has no hold of its own)
        // a fall with no attacker placed (a collision, a zone): the danger; a hit from a placed attacker: the fight
        m.situation.hits[0].band.Set(1), m.situation.hits[0].share.Set(0.05f);
        CHECK(SituationOf(at(m, 30), c) == kSitDanger && std::string(c.why) == "a fall, no attacker");
        m.situation.hits[0].yaw.Set(90), m.situation.hits[0].pitch.Set(0);
        CHECK(SituationOf(at(m, 30.1), c) == kSitCombat && std::string(c.why) == "hit");
        m.situation.hits[0].share.SetNone(), m.situation.hits[0].yaw.SetNone(), m.situation.hits[0].pitch.SetNone();
        // a contact's rounds landing
        Contact y;
        y.hitting.Set(true);
        m.contacts.push_back(y);
        CHECK(SituationOf(at(m, 40), c) == kSitCombat && std::string(c.why) == "fired upon");
        m.contacts.clear();
        // own guns with a hostile near
        Gun g;
        g.firing.Set(true);
        m.weapons.guns.push_back(g);
        m.situation.combat.Set(true);
        CHECK(SituationOf(at(m, 50), c) == kSitCombat && std::string(c.why) == "own guns firing");
    }
    // ---- a clock gone back forgets the fight
    {
        Model m;
        SitCarry c;
        m.situation.hits[0].share.Set(0.5f), m.situation.hits[0].yaw.Set(0), m.situation.hits[0].pitch.Set(0);
        CHECK(SituationOf(at(m, 100), c) == kSitCombat);
        m.situation.hits[0].share.SetNone();
        CHECK(SituationOf(at(m, 5), c) == kSitCalm);
    }
    // ---- paused: a frozen world is no sign, so the fight held runs out in its time and the colours are calm - with a hostile near, his
    // rounds in the air and a zone that harms the ship; the flight given back is what it is then
    {
        Model m;
        m.situation.combat.Set(true), m.edges.nn.radiation.Set(true);
        Contact foe;
        foe.id.Set(7), foe.attitude.Set(kHostile), foe.firing.Set(true);
        m.contacts.push_back(foe);
        SitCarry c;
        const SitRule k;
        auto run = [&](double t, bool still) { return m.given.t = t, SituationOf(m, c, k, still); };
        CHECK(run(1, false) == kSitCombat && run(1.1, true) == kSitCombat && run(1 + k.fightHoldS - 0.1, true) == kSitCombat);
        CHECK(run(1 + k.fightHoldS + 0.1, true) == kSitCalm && run(60, true) == kSitCalm && run(60.1, false) == kSitCombat);
    }
}
