// HUD 2's pad LB layer facts (h2\h2_model.h Pad) filled from what the pad publishes (core\ui\lbmod.h view: the modifier's
// offer, the picker's rows; the goal panel's view when the Autopilot module publishes one) and the targeting press of
// HUD 2's own model (hud2_impl.h nearestBtn). Pure over its inputs: the caller reads the views (h2_reads.cpp).
// Fails closed: a view not published leaves its facts UNKNOWN (the kinds then draw nothing of it); a closed one is false.
#pragma once
#include "h2/h2_lb.h"
#include "h2/h2_model.h"
#include "h2_gamefill.h"
#include "ui/lbmod.h"
#include "ui/padboxes.h"

#include <algorithm>
#include <cmath>

namespace h2lbfill
{
// the views as read this frame (null: not published)
struct Views
{
    const lbmod::Offer* offer = nullptr;
    const lbmod::PickerView* picker = nullptr;
    const lbmod::GoalView* goals = nullptr;
    const h2::Fact<std::string>* icons = nullptr; // a picture an action (lbmod::Act's order; LbEntry::icon)
};
// the weapon groups' editor (null: shut); `accept`, `back`: the buttons that do so as the player has them (glyphs::Menu)
inline void Fill(const padboxes::GroupsView* v, int accept, int back, h2::GroupEdit& out)
{
    out = h2::GroupEdit();
    out.open.Set(v != nullptr);
    if (!v)
        return;
    out.group.Set(v->group), out.with.Set(static_cast<int>(v->with)), out.focus.Set(v->focus), out.accept.Set(accept), out.back.Set(back);
    for (const padboxes::GroupGun& g : v->guns)
    {
        h2::GroupGun x;
        x.name.Set(g.name), x.on.Set(g.on), x.can.Set(g.can);
        out.guns.push_back(x);
    }
}
inline void Fill(const Views& v, const hud2::Model& m, h2::Pad& out)
{
    out = h2::Pad();
    h2gamefill::Bind(out.nearest, m.nearestBtn);
    if (!m.nearestBtn.label.empty())
        out.nearestWord.Set(m.nearestBtn.label);
    out.filter.Set(m.list ? hud2::kListFilters[std::clamp(m.listFilter, 0, 4)] : L"OFF");
    if (v.offer)
    {
        const lbmod::Offer& o = *v.offer;
        out.on.Set(o.on), out.held.Set(o.held), out.shown.Set(o.shown), out.set.Set(o.set);
        out.torpedoChord.Set(o.torpedoChord);
        if (o.torpedoChord) // (each is its button only while the two make the torpedoes)
            out.modifier.Set(o.modifier), out.partner.Set(o.partner);
        for (const lbmod::Entry& e : o.entries)
        {
            h2::LbEntry x;
            x.act.Set(static_cast<int>(e.act)), x.button.Set(e.button), x.ready.Set(e.ready);
            x.word.Set(e.word);
            if (v.icons && static_cast<int>(e.act) >= 0 && static_cast<int>(e.act) < lbmod::kActs)
                x.icon = v.icons[static_cast<int>(e.act)];
            out.entries.push_back(x);
        }
        if (o.lastAct >= 0)
            out.lastAct.Set(o.lastAct), out.lastDone.Set(o.lastDone);
        else
            out.lastAct.SetNone(), out.lastDone.SetNone();
    }
    if (v.picker)
    {
        const lbmod::PickerView& p = *v.picker;
        h2::Picker& k = out.picker;
        k.open.Set(p.open);
        if (p.open)
        {
            k.cat.Set(p.cat), k.focus.Set(p.focus), k.first.Set(p.first), k.total.Set(p.total);
            for (int c = 0; c < lbmod::kPickerCats && c < 5; ++c)
                k.cats[c].rows.Set(p.counts[c]);
            for (const lbmod::PickRow& r : p.rows)
            {
                h2::PickRow x;
                x.id.Set(r.id), x.waypoint.Set(r.waypoint), x.attacker.Set(r.attacker);
                if (!r.name.empty())
                    x.name.Set(r.name);
                if (!r.verb.empty())
                    x.verb.Set(r.verb);
                if (r.range >= 0 && std::isfinite(r.range))
                    x.range.Set(r.range);
                if (r.attitude >= 0)
                    x.attitude.Set(r.attitude);
                k.rows.push_back(x);
            }
        }
    }
    if (v.goals)
    {
        const lbmod::GoalView& g = *v.goals;
        h2::Goals& k = out.goals;
        k.open.Set(g.open);
        if (g.open)
        {
            k.tab.Set(g.tab), k.focus.Set(g.focus), k.first.Set(g.first);
            if (!g.title.empty())
                k.title.Set(g.title);
            for (const lbmod::GoalRow& r : g.rows)
            {
                h2::GoalRow x;
                x.word.Set(r.word), x.line.Set(r.line), x.ready.Set(r.ready);
                k.rows.push_back(x);
            }
        }
    }
}
} // namespace h2lbfill
