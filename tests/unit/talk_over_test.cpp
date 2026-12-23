// A scene ends while somebody speaks (a launch skipped under the tower's words): the subtitle goes with its own fade, THEN HUD 2's panel comes with what is
// left of the line - never both, never a cut (the maintainer: the old one out, then the new one in). core\ui\talk.h GoesOver, PostOver.
#include "../../core/ui/subsbox.h"
#include "../../core/ui/talk.h"
#include "test.h"

#include <algorithm>

namespace
{
double g_at = 0;
double At() { return g_at; }
talk::Line Says(const wchar_t* who, float live)
{
    talk::Line l;
    l.name = who, l.text = L"This is Planet Manhattan.", l.cls = talk::kDirected, l.live = live, l.voice = live - 1;
    return l;
}
} // namespace

void Test_talk_over()
{
    // ---- a scene's line is a scene's in every one of them under HUD 2: a story's, a launch's, a docking's, a jump's tunnel, and while their bars go
    // (flight 9: a jump's stood in the older HUD's plate, cut off by the screen's edge); the classic HUD's as it was
    CHECK(subsbox::InScene(true, false, 0, true) && subsbox::InScene(false, true, 90, true) && subsbox::InScene(false, true, 0, true) && subsbox::InScene(false, false, 12, true));
    CHECK(!subsbox::InScene(false, false, 0, true));
    CHECK(subsbox::InScene(true, false, 90, false) && !subsbox::InScene(false, true, 90, false) && !subsbox::InScene(false, false, 12, false));
    using namespace talk;
    constexpr double kOut = 0.25, kFrame = 1 / 60.0;
    // ---- the frames after a skip: HUD 2 on its way for `ready` s, then drawing who speaks. The line is out before it is there, by its fade's own time
    for (const double ready : {0.0, 0.1, 0.35})
    {
        double began = -1, there = -1;
        for (int i = 0; i < 120 && there < 0; ++i)
        {
            const double t = i * kFrame;
            const bool core = t >= ready;
            switch (GoesOver(true, core, !core, began < 0 ? -1 : t - began, kOut))
            {
            case Over::kGoes:
                CHECK(began < 0);
                began = t;
                break;
            case Over::kThere: there = t; break;
            case Over::kBack: CHECK(false); break;
            case Over::kStays: break;
            }
        }
        CHECK(began == 0);                                  // (with the scene's end, not when HUD 2 is there)
        CHECK(there >= std::max(kOut, ready) - 1e-9);       // (never beside the panel)
        CHECK(there <= std::max(kOut, ready) + 2 * kFrame); // (... and no longer than it takes)
    }
    // ---- one nobody has seen waits for the panel and is there at once; in a scene, and with HUD 2 off, nothing goes over
    CHECK(GoesOver(false, false, true, -1, kOut) == Over::kStays && GoesOver(false, true, false, -1, kOut) == Over::kThere);
    CHECK(GoesOver(true, false, false, -1, kOut) == Over::kStays);
    // ---- no panel came after all: once out, it is the subtitles' again
    CHECK(GoesOver(true, false, false, 0.1, kOut) == Over::kStays && GoesOver(true, false, false, kOut, kOut) == Over::kBack);
    // ---- no motion: no time to go
    CHECK(GoesOver(true, true, false, 0, 0) == Over::kThere);
    // ---- into the box
    Box b(At);
    g_at = 10;
    PostOver(b, Says(L"Tower", 3), 0.25);
    CHECK(b.hasTop && b.top.name == L"Tower" && b.top.live == 3 && b.side.empty());
    // (another spoke while it went: he has the place, the older one stands in the side chat for the time it had left)
    b = Box(At);
    g_at = 20;
    Post(b, Says(L"Juni", 4));
    g_at = 20.1;
    PostOver(b, Says(L"Tower", 3), 0.25);
    CHECK(b.top.name == L"Juni" && b.top.start == 20 && b.side.size() == 1);
    CHECK(!b.side.empty() && b.side[0].name == L"Tower" && !b.side[0].past && b.side[0].live == 3);
    // (... but not one who says less: a story's line keeps the place it had)
    b = Box(At);
    g_at = 25;
    Line few = Says(L"Pilot", 4), story = Says(L"Juni", 3);
    few.cls = kDirected + 1, story.cls = kDirected - 1;
    b.top = few, b.top.start = 25, b.hasTop = true;
    g_at = 25.1;
    PostOver(b, story, 0.25);
    CHECK(b.top.name == L"Juni" && b.side.size() == 1 && b.side[0].name == L"Pilot");
    // (one said before it began to go is the older)
    b = Box(At);
    g_at = 30;
    Post(b, Says(L"Juni", 4));
    g_at = 31;
    PostOver(b, Says(L"Tower", 3), 0.25);
    CHECK(b.top.name == L"Tower" && b.side.size() == 1);
}
