// The maneuver row's facts and its press: h2_manfill.h.
#include "h2_manfill.h"

#include "game/gamekeys.h"
#include "game/maneuverbar.h"
#include "h2/h2_buttonnames.h"
#include "h2_edgesfill.h"
#include "h2_game.h"
#include "hud2.h"
#include "log.h"
#include "str.h"
#include "text.h"
#include "ui/views.h"

namespace h2manfill
{
namespace
{
// a button's name in the game's words, read once (its ids never change while the game runs)
const std::wstring& Word(int i, u32 ids)
{
    static struct
    {
        u32 ids = 0;
        std::wstring w;
    } kept[maneuverbar::kMost];
    if (kept[i].ids != ids)
        kept[i].ids = ids, kept[i].w = str::Upper(text::Ids(ids));
    return kept[i].w;
}
// a picture's file under the install's folder, from a path under DATA ("" none)
void Pic(h2::Fact<std::string>& f, const char* underData)
{
    if (underData && underData[0])
        f.Set(std::string("DATA\\") + underData);
    else
        f.SetNone();
}
void Add(h2::Model& out, int op, const std::wstring& word, const std::wstring& key, bool on, bool possible, const char* mesh, const char* gray)
{
    h2::Maneuver a;
    a.op.Set(op), a.on.Set(on), a.possible.Set(possible);
    Pic(a.icon, mesh), Pic(a.gray, gray);
    h2edgesfill::Line(a.word, word), h2edgesfill::Line(a.key.key, key);
    a.key.glyph.SetNone();
    out.edges.maneuvers.push_back(a);
}
} // namespace

void Fill(const hud2::Model& m, int hover, h2::Model& out)
{
    out.edges.maneuvers.clear(), out.edges.manHover.SetNone();
    out.edges.tip = h2::Tooltip{}; // (no help but this frame's hover; none here: the game's own, h2_reads.cpp HelpFill)
    if (out.given.scene != h2::kSceneFlight || !m.kbm || !h2game::Stands(-1, h2game::kManRead))
        return;
    maneuverbar::Button all[maneuverbar::kMost];
    const char* why = nullptr;
    const int n = maneuverbar::Read(all, why);
    if (n || why)
        h2game::ReadNote(h2game::kManRead, !why, why ? why : "");
    if (!n)
        return;
    bool flies = false, can = false;
    const bool ours = views::BarState(flies, can);
    // (the name under each picture: the game's own words, short already - FREE FLIGHT, GOTO, DOCK, FORMATION -, an install's
    // own language and a mod's names with them; the names table's are the same words: h2\h2_buttonnames.h)
    for (int i = 0; i < n; ++i) // (the autopilot flying by one of them: it is what runs, the one lit)
        Add(out, all[i].op, Word(i, all[i].ids), gamekeys::Word(all[i].cmd, 0), ManeuverLit(all[i].on, ours && flies), all[i].possible, all[i].mesh, all[i].gray);
    if (ours) // (its picture: ours, beside the game's EXE, as the game's bar is given it: core\host\uibtn.cpp; no grey one)
    {
        Add(out, h2::kManAutopilot, h2::ButtonWord(h2::kBnAutopilot), m.manBtn[4].key, flies, can, nullptr, nullptr);
        out.edges.maneuvers.back().icon.Set(h2::kAutopilotIcon);
    }
    h2game::Box b[maneuverbar::kMost + 1];
    if (hover >= 0 && hover < h2game::Boxes(h2::ActionKind::Maneuver, b, maneuverbar::kMost + 1))
    {
        const int op = static_cast<int>(b[hover].subject);
        out.edges.manHover.Set(op);
        // (the hover help: the game's own words of that button, its tooltip's - HUD_Maneuvers ToolTipIds, Decomp
        // hud_maneuvers.cpp:208 -, at the cell's foot; only where they say more than the name under it, as the old skin's
        // skinrules::WordHelpText: the game's four say their names, so none shows on an install that keeps them)
        std::wstring help;
        for (const h2::Maneuver& a : out.edges.maneuvers)
            for (int i = 0; i < n; ++i)
                if (a.op.v == op && all[i].op == op && str::Upper(text::Ids(all[i].ids)) != a.word.v)
                    help = text::Ids(all[i].ids);
        h2edgesfill::HelpUnder(help, b[hover].x0, b[hover].x1, b[hover].y1, out);
    }
}

void Picture(int op, h2::Fact<std::string>& f)
{
    f.SetNone();
    if (op == h2::kManAutopilot)
    {
        bool flies = false, can = false;
        if (views::BarState(flies, can))
            f.Set(h2::kAutopilotIcon);
        return;
    }
    static maneuverbar::Button made[maneuverbar::kMost];
    static int n = 0;
    static bool failed = false;
    if (!n && !failed)
    {
        const char* why = nullptr;
        n = maneuverbar::Made(made, why), failed = why != nullptr;
        if (failed)
            Log("hud2 core: the maneuvers' pictures for the pad's actions: %s (their names alone; logged once)", why);
        else if (!n)
            return f.Clear();
    }
    for (int i = 0; i < n; ++i)
        if (made[i].op == op)
            return Pic(f, made[i].mesh);
}

bool Press(void*, int op)
{
    if (op == h2::kManAutopilot)
        return views::BarClick(), true;
    return maneuverbar::Press(op);
}
} // namespace h2manfill
