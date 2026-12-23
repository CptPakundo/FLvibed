// core\ui\hudplaces.h (pure): the places on the game's own flight HUD. The controls stand as `uiitems` read them in game on 23 Dec 2026 (HD Edition 0.8,
// SaveC702, 1920x1080, a target chosen); the other sizes are the same HUD at their height, its left half on the left edge, its right half on the right.
#include "test.h"

#include "../../core/game/promptfit.h"
#include "../../core/ui/hudplaces.h"
#include "../../core/ui/options_rules.h"

#include <string>

using namespace hudplaces;

namespace
{
struct Hud
{
    std::vector<Control> controls;
    float gauges[2] = {};
    float W = 0, H = 0;
};
Hud At(float W, float H, bool barLeft)
{
    static const Control kAll[] = {
        {"NNMissionLogButtonRoot", 1655, 26, 20}, {"NNHelpButtonRoot", 1868, 26, 20}, {"StatusCloseButton", 1555, 827, 13.1f}, {"HudRepairButton", 1618, 779, 20},
        {"UseBatteryButton", 1698, 779, 20},      {"TargetPreviousButton", 639, 929, 20}, {"TargetNextButton", 639, 973, 20}, {"TargetCloseButton", 362, 827, 13.1f},
        {"SwitchToContactList", 309, 779, 20},    {"SwitchToTarget", 261, 779, 20}, {"TargetScanButton", 166, 779, 20}, {"TargetCommButton", 119, 779, 20},
        {"NextEnemyButton", 71, 779, 20},         {"ManeuverButton0", 792, 42, 39}, {"ManeuverButton1", 904, 42, 39}, {"ManeuverButton2", 1016, 42, 39},
        {"ManeuverButton3", 1128, 42, 39},        {"FLvibedAutopilotButton", 1240, 42, 39}, {"ManeuverCruiseButton", 792, 124, 20}};
    Hud h;
    h.W = W, h.H = H;
    const float k = H / 1080;
    for (Control c : kAll)
    {
        const bool bar = c.y < 130 && c.x < 1300, right = c.x > 1400;
        c.x = bar ? (barLeft ? (c.x - 697) * k : W / 2 + (c.x - 960) * k) : right ? W - (1920 - c.x) * k : c.x * k;
        c.y *= k, c.hh *= k;
        h.controls.push_back(c);
    }
    h.gauges[0] = W / 2 + 7 * k, h.gauges[1] = 1059 * k;
    return h;
}
bool ClearOf(const Box& b, const std::vector<Box>& all)
{
    return std::none_of(all.begin(), all.end(), [&](const Box& t) { return Meets(b, t); });
}
} // namespace

void Test_hudplaces()
{
    const struct
    {
        float W, H;
        bool left;
    } sizes[] = {{1920, 1080, false}, {1920, 1080, true}, {1280, 800, true}, {1280, 1024, true}, {1280, 960, false}, {3840, 2160, true}, {2560, 1080, true}};
    for (const auto& s : sizes)
    {
        const Hud h = At(s.W, s.H, s.left);
        const std::vector<Box> panels = PanelsOf(h.controls, h.gauges, s.W, s.H);
        CHECK(panels.size() == std::size(kPanels) + 1);
        // every control lies in a panel
        for (const Control& c : h.controls)
            CHECK(!ClearOf({c.x - c.hh, std::max(c.y - c.hh, 0.0f), c.x + c.hh, c.y + c.hh}, panels));
        const float foot = FootTop(panels, s.H);
        CHECK(foot > 0.66f * s.H && foot < 0.72f * s.H);

        // a pad screen's prompts stand on the panels, clear of them, all of them, on the screen
        const float ph = 0.045f * s.H, pitch = 0.03f * s.H;
        const float wide[5] = {0.20f * s.H, 0.13f * s.H, 0.14f * s.H, 0.16f * s.H, 0.13f * s.H}, small[5] = {0.18f * s.H, 0.12f * s.H, 0.13f * s.H, 0.14f * s.H, 0.12f * s.H};
        const auto left = [&](float y0, float y1, float right)
        {
            float x = s.W * 0.05f;
            for (const Box& b : panels)
                if (b.y0 < y1 && b.y1 > y0 && b.x0 < right)
                    x = std::max(x, b.x1 >= right ? right : b.x1 + s.H * 0.012f);
            return std::min(x, right);
        };
        promptfit::LanePlaced at;
        int dropped = 0;
        promptfit::LaneLayout(s.W, s.H, 5, 2, wide, small, ph, pitch, 0, left, [](float, float, float) { return 0.0f; }, at, dropped, nullptr, 0, nullptr, foot);
        CHECK(dropped == 0);
        for (int i = 0; i < 5; ++i)
        {
            const Box pill{at.x0[i], at.cy[i] - ph / 2, at.x0[i] + at.w[i], at.cy[i] + ph / 2};
            CHECK(at.use[i] && ClearOf(pill, panels) && pill.x0 >= 0 && pill.x1 <= s.W && pill.y0 >= 0);
        }
        // ... and with no such panels the lane is where it was
        promptfit::LanePlaced before, same;
        const auto open = [&](float, float, float) { return s.W * 0.05f; };
        promptfit::LaneLayout(s.W, s.H, 5, 2, wide, small, ph, pitch, 0, open, [](float, float, float) { return 0.0f; }, before, dropped);
        promptfit::LaneLayout(s.W, s.H, 5, 2, wide, small, ph, pitch, 0, open, [](float, float, float) { return 0.0f; }, same, dropped, nullptr, 0, nullptr, 0);
        CHECK(before.mode == promptfit::LaneMode::Row && same.cy[0] == before.cy[0] && same.x0[0] == before.x0[0]);

        // the legend in a fight (a head and nine rows) with a warning of two lines at its head: clear of both, no row lost where the room has them
        std::vector<Box> taken = panels;
        const float x1 = s.W * 0.98f, x0 = x1 - 0.34f * s.H, rowH = 0.0377f * s.H, head = 0.027f * s.H;
        const Box warning{x0 - 0.1f * s.H, 0.16f * s.H, x0 + 0.1f * s.H, 0.245f * s.H};
        taken.push_back(warning);
        int rows = 9;
        float y = 0;
        CHECK(FreeRows(taken, rows, rowH, head, x0, x1, s.H / 2, 0.02f * s.H, 0.98f * s.H, 0.008f * s.H, y));
        CHECK(rows == 9 && ClearOf({x0, y, x1, y + head + rows * rowH}, taken));
        // ... and where it has not, the last ones wait and the rest stands clear
        taken.push_back({x0, 0.24f * s.H, x1, 0.42f * s.H});
        rows = 9;
        CHECK(FreeRows(taken, rows, rowH, head, x0, x1, s.H / 2, 0.02f * s.H, 0.98f * s.H, 0.008f * s.H, y));
        CHECK(rows > 0 && rows < 9 && ClearOf({x0, y, x1, y + head + rows * rowH}, taken));

        // who speaks, with the star map open in the middle (1920x1080: x 666..1256, y 160..811) and with the goal panel at the right
        const Box map{s.W / 2 - 0.273f * s.H, 0.148f * s.H, s.W / 2 + 0.273f * s.H, 0.751f * s.H}, goals{s.W * 0.98f - 0.63f * s.H, 0.16f * s.H, s.W * 0.98f, 0.69f * s.H};
        for (const Box& window : {map, goals})
        {
            std::vector<Box> before2 = panels;
            before2.push_back(window);
            float w = 0.62f * s.H, x = 0;
            const float high = 0.17f * s.H, gap = 0.006f * s.H;
            const bool found = FreeNarrower(before2, w, 0.26f * s.H, high, s.W / 2, 0, {gap, 0, s.W - gap, 0.62f * s.H}, gap, x, y);
            CHECK(found);
            CHECK(!found || ClearOf({x, y, x + w, y + high}, before2));
        }
    }
    // nothing free: said, not guessed
    float x = 0, y = 0;
    int rows = 3;
    const std::vector<Box> full{{0, 0, 100, 100}};
    CHECK(!Free(full, 10, 10, 5, 5, {0, 0, 100, 100}, 1, x, y));
    CHECK(!FreeRows(full, rows, 10, 0, 0, 50, 50, 0, 100, 1, y) && rows == 0);
    // what stands free stays where it wants to be
    CHECK(Free({{60, 60, 90, 90}}, 10, 10, 5, 7, {0, 0, 100, 100}, 1, x, y) && x == 5 && y == 7);

    // who speaks keeps his place: twenty frames in which his height follows the width he was given, as the panel's rows do, beside a window
    for (const auto& s : sizes)
    {
        std::vector<Box> stand = PanelsOf(At(s.W, s.H, s.left).controls, nullptr, s.W, s.H);
        const Box map{s.W / 2 - 0.273f * s.H, 0.148f * s.H, s.W / 2 + 0.273f * s.H, 0.751f * s.H};
        stand.push_back(map);
        Kept kept;
        const float wide = 0.62f * s.H, gap = 0.006f * s.H;
        float high = 0.17f * s.H;
        Box last;
        int moves = 0, late = 0;
        for (int frame = 0; frame < 20; ++frame)
        {
            Box at;
            const float ask = KeptHeight(kept, L"King", high);
            const bool found = FreeKept(kept, stand, wide, 0.2f * s.H, ask, s.W / 2, 0, {gap, 0, s.W - gap, 0.62f * s.H}, gap, at);
            CHECK(found && ClearOf({at.x0, at.y0, at.x1, at.y0 + ask}, stand));
            if (frame && std::memcmp(&at, &last, sizeof at))
                ++moves, late += frame > 4;
            last = at;
            high = std::max(0.17f * s.H, 0.062f * s.H * s.H / (at.x1 - at.x0)); // (the same words in fewer or more rows)
        }
        CHECK(moves <= 2 && late == 0);
        const float before3 = kept.h;
        CHECK(KeptHeight(kept, L"King", 1) == before3 && KeptHeight(kept, L"Juni", 1) == 1); // (another speaker begins anew)
    }

    // the right of way: one sees only what stands before it, and only while it is said
    Board b;
    Say(Who::Goals, {{1, 1, 2, 2}}, 1000, b), Say(Who::Legend, {{3, 3, 4, 4}}, 1000, b);
    CHECK(Before(Who::Legend, 1000, b).size() == 1 && Before(Who::Goals, 1000, b).empty() && Before(Who::Speech, 1000, b).size() == 1);
    CHECK(Before(Who::Legend, 1000 + kFreshMs + 1, b).empty() && Of(Who::Goals, 1000 + kFreshMs + 1, b).empty());

    // the options rows that do nothing on the game's own HUD
    CHECK(optrules::Acts(nullptr, false, false) && optrules::Acts("hud2", true, false) && !optrules::Acts("hud2", false, true));
    CHECK(optrules::Acts("cues", false, true) && !optrules::Acts("cues", false, false) && optrules::Acts("cues", true, false));
}
