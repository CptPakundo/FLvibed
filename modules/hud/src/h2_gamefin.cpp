// HUD 2's unit-12 facts from the game (h2_gamefin.h): the reads, then the pure rules.
#include "h2_gamefin.h"

#include "game/deckmode.h"
#include "game/equiplost.h"
#include "game/hudinfo.h"
#include "game/screens/mpchat_screen.h"
#include "hudhost.h"
#include "ui/talk.h"
#include "ui/typeblock.h"
#include "ui/uiopt.h"

namespace h2gamefin
{
void Banner(double t, bool held, Carry& c, h2::Model& out)
{
    const hudinfo::BannerShown& b = hudinfo::Banner();
    Objective({b.seq, b.seq ? static_cast<float>(flclock::WallSec() - b.at) : 1e9f, b.words, b.objective}, held, t, c, out);
}
void Update(const hud2::Model& m, const reticlemodel::Model& r, double t, Carry& c, h2::Model& out)
{
    Reads x;
    x.flight = out.given.scene == h2::kSceneFlight && r.flying;
    x.docked = out.given.scene == h2::kSceneDocked;
    x.loads = g_host->GameLoads ? g_host->GameLoads() : 0;
    if (x.flight)
    {
        // the disruption: the reticle's share (hudinfo::CruiseDisruptLeft, read this frame) and its seconds
        x.disruptRead = true;
        x.disruptShare = r.cruiseWait;
        x.disruptSeconds = r.cruiseWait > 0 ? hudinfo::CruiseDisruptSeconds() : 0.0f;
        // the items: the guns and launchers the weapons box lists this frame (h2gamefill's, by their sub-object ids), their
        // equipment from the reticle's read of the same mounts
        if (r.mountsRead)
        {
            x.wearRead = true;
            auto listed = [&out](int sub) {
                for (const h2::Gun& g : out.weapons.guns)
                    if (g.sub.Has() && g.sub.v == sub)
                        return true;
                for (const h2::Launcher& l : out.weapons.launchers)
                    if (l.sub.Has() && l.sub.v == sub)
                        return true;
                return false;
            };
            for (int g = 0; g < r.nGuns && g < reticlemodel::kMaxGuns; ++g)
            {
                if (!listed(r.guns[g].sub))
                    continue;
                WearRead d;
                d.sub = static_cast<uint32_t>(r.guns[g].sub), d.arch = r.guns[g].arch, d.kind = h2::kItemGun;
                if (d.arch)
                    d.name = hudinfo::EquipName(d.arch);
                x.wear.push_back(d);
            }
            for (int l = 0; l < r.nLaunchers && l < reticlemodel::kMaxLaunchers; ++l)
            {
                if (!listed(r.launchers[l].sub))
                    continue;
                WearRead d;
                d.sub = static_cast<uint32_t>(r.launchers[l].sub), d.arch = r.launchers[l].arch;
                d.kind = r.launchers[l].kind == reticlemodel::Kind::Launcher ? h2::kItemLauncher
                         : r.launchers[l].kind == reticlemodel::Kind::Mine   ? h2::kItemMineDropper
                                                                             : h2::kItemCmDropper;
                if (d.arch)
                    d.name = hudinfo::EquipName(d.arch);
                x.wear.push_back(d);
            }
        }
        // where each gun can shoot and whether it can toward the target (space.h PlayerGunArcs), by its mount; not read: unknown
        float at[3] = {};
        const bool target = out.target.id.Has() && out.target.id.v && space::ObjectPos(out.target.id.v, at);
        space::GunArc arcs[space::kMostGuns];
        const int n = space::PlayerGunArcs(target ? at : nullptr, arcs, space::kMostGuns);
        for (h2::Gun& g : out.weapons.guns)
            for (int i = 0; i < n; ++i)
                if (g.sub.Has() && g.sub.v == arcs[i].id)
                {
                    g.arcRight.Set(arcs[i].right), g.arcLeft.Set(arcs[i].left);
                    if (arcs[i].bears < 0)
                        g.bears.SetNone();
                    else
                        g.bears.Set(c.Bears(arcs[i].id, arcs[i].bears != 0, t));
                }
        // the destroyed events (equiplost.h), their detour put in by this, their reader (HUD 2's core drawn: the arch's ITEM
        // LOST and the weapons box's lost rows); refused: unread
        if (equiplost::Install())
            x.eventsRead = true, x.events = equiplost::Since(c.lostSeq, c.lostFirst);
    }
    Fill(x, t, c, out);
    if (x.flight)
        Banner(t, false, c, out);
    if (out.given.scene != h2::kSceneFlight)
        return;
    Hands h;
    h.run = runclock::box;
    // the game's chat line, while HUD 2 draws who is talking; the pad's letter block beside it (chatline.cpp marks it: no
    // page, no map)
    if (talk::box.core)
    {
        mpchat::LineModel line;
        const bool read = mpchat::ReadLine(line);
        h.typingRead = true, h.typingOpen = read && line.state.shown;
        if (h.typingOpen)
        {
            h.typingTo = line.state.multiplayer, h.typingWord = line.word, h.typingText = line.text, h.typingCaret = line.caret;
            h.letters = !m.kbm && typeblock::Wanted();
            const float W = static_cast<float>(out.given.W), H = static_cast<float>(out.given.H);
            const typeblock::Block b = typeblock::Pad(W, H, uiopt::Get().textSize / 100.0f, deckmode::SideW(), deckmode::LaneBottomH());
            h.lettersBox[0] = b.keys.x0 / W, h.lettersBox[1] = b.keys.y0 / H, h.lettersBox[2] = b.pills.x1 / W, h.lettersBox[3] = b.pills.y1 / H;
        }
    }
    Fill(h, out);
}
} // namespace h2gamefin
